package com.oussama.neonrift

import android.app.Activity
import android.content.Context
import android.os.Handler
import android.os.Looper
import android.util.Log
import com.android.billingclient.api.BillingClient
import com.android.billingclient.api.BillingClientStateListener
import com.android.billingclient.api.BillingFlowParams
import com.android.billingclient.api.BillingResult
import com.android.billingclient.api.ConsumeParams
import com.android.billingclient.api.PendingPurchasesParams
import com.android.billingclient.api.ProductDetails
import com.android.billingclient.api.Purchase
import com.android.billingclient.api.PurchasesUpdatedListener
import com.android.billingclient.api.QueryProductDetailsParams
import com.android.billingclient.api.QueryPurchasesParams
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.util.UUID

/**
 * In-app purchases (port of js/core/iap.js) on Google Play Billing. Four consumable shard packs.
 *  - The purchase is verified on the original Cloudflare Worker before any shards are granted
 *    ('ok' grants, 'invalid' never grants, a network/5xx/429 error leaves the purchase pending so the store
 *    re-delivers it at the next start and the player loses nothing).
 *  - A transaction id is recorded in the SAME prefs write as the shard balance (neon_meta), so a purchase can
 *    never be granted twice nor recorded without its shards; the purchase is consumed only after that write succeeded.
 *  - Pending pack purchases are processed at start-up ([init], called from NeonRiftApp).
 * Call [purchase] on the main thread with an Activity; results arrive on the main thread.
 */
object BillingBridge {
    private const val TAG = "NeonBilling"
    private const val VERIFY_URL = "https://neon-rift-verify.salhioussama601.workers.dev"  // IAP_VERIFY_URL
    private const val PACKAGE_NAME = "com.oussama.neonrift"                                  // IAP_PACKAGE_NAME
    private const val DONE_KEY = "iap_done"  // lives in neon_meta next to the balance (metaSave single write)
    private const val DONE_MAX = 100

    /** IAP_PRODUCTS: id, shards, price text shown until Play returns the localized price. */
    data class Product(val id: String, val shards: Int, val priceText: String, val popular: Boolean = false, val bestValue: Boolean = false)

    val PRODUCTS = listOf(
        Product("shards_150", 150, "\$0.99"),
        Product("shards_300", 300, "\$1.99", popular = true),
        Product("shards_500", 500, "\$2.99"),
        Product("shards_1100", 1100, "\$4.99", bestValue = true),
    )

    sealed interface Result {
        data class Success(val product: Product) : Result
        object Cancelled : Result
        data class Error(val reason: String) : Result
    }

    private val handler = Handler(Looper.getMainLooper())
    private var appContext: Context? = null
    private var client: BillingClient? = null
    private var connecting = false
    private val details = HashMap<String, ProductDetails>()
    private val callbacks = HashMap<String, (Result) -> Unit>()
    private var activeProduct: String? = null
    private val rejected = HashSet<String>()  // refused by the server this session: not re-verified on every resume (Google refunds unconsumed purchases)
    private val inFlight = HashSet<String>()  // transactions being verified right now (a resume re-query must not verify the same token twice)

    private val listener = PurchasesUpdatedListener { result, purchases ->
        when (result.responseCode) {
            BillingClient.BillingResponseCode.OK -> purchases?.forEach { handlePurchase(it) }
            BillingClient.BillingResponseCode.USER_CANCELED -> finish(activeProduct, Result.Cancelled)
            BillingClient.BillingResponseCode.ITEM_ALREADY_OWNED -> {  // an earlier purchase was never consumed (verify was unreachable, app killed...): process it now
                queryPending(); finish(activeProduct, Result.Error("pending"))
            }
            else -> finish(activeProduct, Result.Error("billing_${result.responseCode}"))
        }
    }

    /** Connects to Play and processes purchases left pending by an earlier session. Safe to call repeatedly. */
    fun init(context: Context) {
        appContext = context.applicationContext
        if (client?.isReady == true || connecting) return
        connecting = true
        val c = client ?: BillingClient.newBuilder(appContext!!)
            .setListener(listener)
            .enablePendingPurchases(PendingPurchasesParams.newBuilder().enableOneTimeProducts().build())
            .build().also { client = it }
        try {
            c.startConnection(object : BillingClientStateListener {
                override fun onBillingSetupFinished(r: BillingResult) {
                    connecting = false
                    if (r.responseCode != BillingClient.BillingResponseCode.OK) { Log.w(TAG, "setup failed ${r.responseCode}"); return }
                    loadDetails()
                    queryPending()
                }
                override fun onBillingServiceDisconnected() { connecting = false }
            })
        } catch (e: Throwable) { connecting = false; Log.w(TAG, "connect failed", e) }
    }

    /** iapGetProductPrice: localized Play price when known, otherwise the original price text. */
    fun price(productId: String): String =
        details[productId]?.oneTimePurchaseOfferDetails?.formattedPrice ?: PRODUCTS.firstOrNull { it.id == productId }?.priceText ?: ""

    /** iapPurchase. [onResult] is called once (success after the shards were granted and saved).
     *  Like the original it waits up to 8 s for the store to become ready (reconnecting if the service dropped) and refuses a second purchase while one is open. */
    fun purchase(activity: Activity, productId: String, onResult: (Result) -> Unit) {
        val product = PRODUCTS.firstOrNull { it.id == productId }
        if (product == null) { onResult(Result.Error("product_not_found")); return }
        if (activeProduct != null && callbacks.isNotEmpty()) { onResult(Result.Error("busy")); return }
        init(activity)
        activeProduct = productId
        callbacks[productId] = onResult
        waitReady(activity, productId, 0)
    }

    private fun waitReady(activity: Activity, productId: String, waited: Int) {
        val c = client; val pd = details[productId]
        if (c != null && c.isReady && pd != null) { launch(activity, c, pd, productId); return }
        if (waited >= 40) { finish(productId, Result.Error("not_ready")); return }  // 40 × 200 ms
        if (waited % 10 == 0) init(activity)
        handler.postDelayed({ waitReady(activity, productId, waited + 1) }, 200)
    }

    private fun launch(activity: Activity, c: BillingClient, pd: ProductDetails, productId: String) {
        val uuid = appContext?.getSharedPreferences("neon_iap", Context.MODE_PRIVATE)?.getString("uuid", null)
        val b = BillingFlowParams.newBuilder()
            .setProductDetailsParamsList(listOf(BillingFlowParams.ProductDetailsParams.newBuilder().setProductDetails(pd).build()))
        if (uuid != null) b.setObfuscatedAccountId(uuid)  // lets Google correlate purchases with this install (fraud checks)
        val r = c.launchBillingFlow(activity, b.build())
        if (r.responseCode != BillingClient.BillingResponseCode.OK) finish(productId, Result.Error("launch_${r.responseCode}"))
    }

    /** Re-checks purchases that were paid while the app was in the background (PENDING -> PURCHASED) or left unverified. Call from onResume. */
    fun recheck() { if (client?.isReady == true) queryPending() else appContext?.let { init(it) } }

    private fun loadDetails() {
        val c = client ?: return
        val list = PRODUCTS.map {
            QueryProductDetailsParams.Product.newBuilder().setProductId(it.id).setProductType(BillingClient.ProductType.INAPP).build()
        }
        c.queryProductDetailsAsync(QueryProductDetailsParams.newBuilder().setProductList(list).build()) { r, found ->
            if (r.responseCode == BillingClient.BillingResponseCode.OK) handler.post { found.productDetailsList.forEach { details[it.productId] = it } }  // Billing 8: the callback carries a QueryProductDetailsResult
        }
    }

    private fun queryPending() {
        val c = client ?: return
        c.queryPurchasesAsync(QueryPurchasesParams.newBuilder().setProductType(BillingClient.ProductType.INAPP).build()) { r, list ->
            if (r.responseCode == BillingClient.BillingResponseCode.OK) handler.post { list.forEach { handlePurchase(it) } }
        }
    }

    private fun handlePurchase(p: Purchase) {
        if (p.purchaseState != Purchase.PurchaseState.PURCHASED) { p.products.firstOrNull()?.let { finish(it, Result.Error("pending")) }; return }  // PENDING: Play re-delivers it when paid
        val product = PRODUCTS.firstOrNull { it.id in p.products } ?: run { Log.w(TAG, "unknown product ${p.products}"); return }
        val ctx = appContext ?: return
        val txId = p.orderId ?: p.purchaseToken
        if (txId in doneIds(ctx)) { consume(p); finish(product.id, Result.Success(product)); return }
        if (txId in rejected || !inFlight.add(txId)) return
        Thread {
            val res = verify(ctx, product.id, p.purchaseToken, txId)
            handler.post {
                inFlight.remove(txId)
                when (res) {
                    "ok" -> grant(ctx, p, product, txId)
                    "invalid" -> { rejected.add(txId); finish(product.id, Result.Error("invalid_purchase")) }
                    else -> { finish(product.id, Result.Error("verify_unreachable")); handler.postDelayed({ queryPending() }, 60_000L) }  // left unconsumed: retried in a minute and at the next start
                }
            }
        }.start()
    }

    private fun grant(ctx: Context, p: Purchase, product: Product, txId: String) {
        val done = doneIds(ctx)
        if (txId in done) { consume(p); finish(product.id, Result.Success(product)); return }
        // One write: balance + earned total + transaction id (same semantics as MetaStore.addShards).
        val ok = ctx.getSharedPreferences("neon_meta", Context.MODE_PRIVATE).edit()
            .putInt("shards", MetaStore.shards(ctx) + product.shards)
            .putInt("earned", MetaStore.totalEarned(ctx) + product.shards)
            .putString(DONE_KEY, (done + txId).takeLast(DONE_MAX).joinToString("\n"))
            .commit()
        if (ok) { SecurityGuard.sign(ctx); consume(p); finish(product.id, Result.Success(product)) }
        else finish(product.id, Result.Error("save_failed"))  // not consumed: Play re-delivers it
    }

    private fun consume(p: Purchase) {
        client?.consumeAsync(ConsumeParams.newBuilder().setPurchaseToken(p.purchaseToken).build()) { r, _ ->
            if (r.responseCode != BillingClient.BillingResponseCode.OK) Log.w(TAG, "consume failed ${r.responseCode}")
        }
    }

    private fun doneIds(ctx: Context): List<String> =
        ctx.getSharedPreferences("neon_meta", Context.MODE_PRIVATE).getString(DONE_KEY, "")!!.split("\n").filter { it.isNotEmpty() }

    private fun finish(productId: String?, result: Result) {
        val cb = productId?.let { callbacks.remove(it) } ?: return
        if (callbacks.isEmpty()) activeProduct = null
        try { cb(result) } catch (e: Throwable) { Log.w(TAG, "callback failed", e) }
    }

    /** _iapVerifyOnServer: "ok" | "invalid" (definitive refusal) | "retry" (network / 5xx / 429). Blocking: call off the main thread. */
    private fun verify(ctx: Context, productId: String, token: String, orderId: String): String {
        if (token.isEmpty()) return "invalid"
        return try {
            val prefs = ctx.getSharedPreferences("neon_iap", Context.MODE_PRIVATE)
            val uuid = prefs.getString("uuid", null) ?: UUID.randomUUID().toString().also { prefs.edit().putString("uuid", it).apply() }
            val conn = URL(VERIFY_URL).openConnection() as HttpURLConnection
            conn.requestMethod = "POST"
            conn.connectTimeout = 15000
            conn.readTimeout = 15000
            conn.doOutput = true
            conn.setRequestProperty("Content-Type", "application/json")
            val body = JSONObject().put("productId", productId).put("purchaseToken", token).put("orderId", orderId)
                .put("packageName", PACKAGE_NAME).put("uuid", uuid).toString()
            conn.outputStream.use { it.write(body.toByteArray()) }
            val code = conn.responseCode
            if (code >= 500 || code == 429) return "retry"
            val text = (if (code < 400) conn.inputStream else conn.errorStream)?.bufferedReader()?.use { it.readText() }
            val j = try { JSONObject(text ?: "") } catch (_: Exception) { null }
            if (j != null && j.optBoolean("ok", false) && j.optString("productId") == productId) "ok" else "invalid"
        } catch (_: Exception) { "retry" }
    }
}
