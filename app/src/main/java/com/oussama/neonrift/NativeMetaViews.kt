package com.oussama.neonrift

import android.content.Context
import android.content.SharedPreferences
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.MotionEvent
import android.view.View
import kotlin.math.min

private object MetaUi {
    val bg=Color.rgb(5,8,15); val panel=Color.rgb(10,18,38); val border=Color.rgb(30,41,59)
    val text=Color.rgb(224,242,254); val muted=Color.rgb(148,163,184)
    val cyan=Color.rgb(82,247,255); val purple=Color.rgb(167,139,250)
    val green=Color.rgb(77,255,184); val gold=Color.rgb(255,209,102)
}

class NativeSettingsView(context: Context, private val language: String, private val prefs: SharedPreferences,
    private val onBack: () -> Unit, private val onLanguage: () -> Unit,\n    private val onSettingChanged: (String, Boolean) -> Unit = { _, _ -> }) : View(context) {
    private val p=Paint(Paint.ANTI_ALIAS_FLAG); private val d=resources.displayMetrics.density
    private val rows=ArrayList<Pair<String,RectF>>(); private var back=RectF(); private var pressed:String?=null
    private fun dp(v:Float)=v*d
    private fun text(c:Canvas,s:String,x:Float,y:Float,size:Float,color:Int,bold:Boolean=false) {
        p.reset(); p.isAntiAlias=true; p.color=color; p.textSize=dp(size)
        p.typeface=if(bold) android.graphics.Typeface.create("sans-serif-black",1) else android.graphics.Typeface.DEFAULT
        c.drawText(s,x,y,p)
    }
    private fun card(c:Canvas,r:RectF,edge:Int=MetaUi.border) {
        p.reset(); p.isAntiAlias=true; p.color=MetaUi.panel; p.style=Paint.Style.FILL; c.drawRoundRect(r,dp(15f),dp(15f),p)
        p.color=edge; p.style=Paint.Style.STROKE; p.strokeWidth=dp(1.2f); c.drawRoundRect(r,dp(15f),dp(15f),p)
    }
    override fun onDraw(c:Canvas) {
        super.onDraw(c); val w=width.toFloat(); val h=height.toFloat(); val pad=dp(20f); c.drawColor(MetaUi.bg)
        text(c,"NEON RIFT",pad,dp(48f),12f,MetaUi.cyan,true)
        text(c,if(language=="ar") "الإعدادات" else "SETTINGS",pad,dp(91f),27f,MetaUi.text,true)
        text(c,if(language=="ar") "تخصيص تجربة اللعب" else "CUSTOMIZE YOUR GAME",pad,dp(115f),10f,MetaUi.muted)
        rows.clear()
        val titles=if(language=="ar") listOf("الأصوات","الموسيقى","الاهتزاز","الإيقاف التلقائي عند الخروج","اللغة")
                    else listOf("Sound effects","Music","Vibration","Auto-pause on app switch","Language")
        val keys=listOf("audio_on","music_on","vibration_on","auto_pause","language")
        val top=dp(150f); val rh=dp(66f); val gap=dp(10f)
        for(i in keys.indices) {
            val r=RectF(pad,top+i*(rh+gap),w-pad,top+i*(rh+gap)+rh); rows.add(keys[i] to r)
            card(c,r,if(pressed==keys[i]) MetaUi.cyan else MetaUi.border)
            text(c,titles[i],r.left+dp(16f),r.centerY()+dp(5f),14f,MetaUi.text,true)
            if(i<4) {
                val on=prefs.getBoolean(keys[i],true); val sw=RectF(r.right-dp(66f),r.centerY()-dp(13f),r.right-dp(16f),r.centerY()+dp(13f))
                p.color=if(on) 0xff123c3e.toInt() else 0xff263244.toInt(); p.style=Paint.Style.FILL; c.drawRoundRect(sw,dp(20f),dp(20f),p)
                p.color=if(on) MetaUi.green else MetaUi.muted; c.drawCircle(if(on) sw.right-dp(13f) else sw.left+dp(13f),sw.centerY(),dp(9f),p)
                text(c,if(on) "ON" else "OFF",sw.left-dp(34f),sw.centerY()+dp(4f),9f,if(on) MetaUi.green else MetaUi.muted,true)
            } else text(c,(prefs.getString("language",language)?:language).uppercase()+"  ›",r.right-dp(76f),r.centerY()+dp(5f),12f,MetaUi.cyan,true)
        }
        back=RectF(pad,min(h-dp(72f),top+5*(rh+gap)+dp(8f)),w-pad,min(h-dp(20f),top+5*(rh+gap)+dp(58f)))
        p.color=0xff102b3b.toInt(); p.style=Paint.Style.FILL; c.drawRoundRect(back,dp(14f),dp(14f),p)
        p.color=MetaUi.cyan; p.style=Paint.Style.STROKE; c.drawRoundRect(back,dp(14f),dp(14f),p)
        val b=if(language=="ar") "العودة إلى القائمة" else "BACK TO MENU"
        p.style=Paint.Style.FILL; p.textSize=dp(14f); p.typeface=android.graphics.Typeface.DEFAULT_BOLD
        c.drawText(b,back.centerX()-p.measureText(b)/2f,back.centerY()+dp(5f),p)
    }
    override fun onTouchEvent(e:MotionEvent):Boolean {
        val hit=rows.firstOrNull{it.second.contains(e.x,e.y)}?.first ?: if(back.contains(e.x,e.y)) "back" else null
        when(e.actionMasked) {
            MotionEvent.ACTION_DOWN -> { pressed=hit; invalidate() }
            MotionEvent.ACTION_MOVE -> if(pressed!=hit) { pressed=null; invalidate() }
            MotionEvent.ACTION_UP -> { val a=pressed; pressed=null; invalidate(); if(a!=null&&a==hit) when(a) {
                "back" -> onBack(); "language" -> onLanguage()
                else -> { val enabled = !prefs.getBoolean(a,true); prefs.edit().putBoolean(a,enabled).apply(); onSettingChanged(a,enabled); invalidate() }
            } }
            MotionEvent.ACTION_CANCEL -> { pressed=null; invalidate() }
        }
        return true
    }
}

class NativeAchievementsView(context:Context, private val language:String, private val bestWave:Int,
    private val totalKills:Int, private val onBack:()->Unit):View(context) {
    private val p=Paint(Paint.ANTI_ALIAS_FLAG); private val d=resources.displayMetrics.density; private var back=RectF()
    private fun dp(v:Float)=v*d
    private data class Milestone(val title:String,val current:Int,val target:Int,val color:Int)
    override fun onDraw(c:Canvas) {
        super.onDraw(c); val w=width.toFloat(); val h=height.toFloat(); val pad=dp(20f); c.drawColor(MetaUi.bg)
        p.reset(); p.color=MetaUi.cyan; p.textSize=dp(12f); p.typeface=android.graphics.Typeface.DEFAULT_BOLD; c.drawText("NEON RIFT",pad,dp(48f),p)
        p.color=MetaUi.text; p.textSize=dp(27f); c.drawText(if(language=="ar") "الإنجازات" else "ACHIEVEMENTS",pad,dp(91f),p)
        p.color=MetaUi.muted; p.textSize=dp(10f); c.drawText(if(language=="ar") "تقدمك في الساحة" else "YOUR ARENA PROGRESS",pad,dp(115f),p)
        val items=if(language=="ar") listOf(
            Milestone("الوصول إلى الموجة 10",bestWave,10,MetaUi.cyan),Milestone("الوصول إلى الموجة 25",bestWave,25,MetaUi.purple),
            Milestone("الوصول إلى الموجة 50",bestWave,50,MetaUi.gold),Milestone("القضاء على 100 عدو",totalKills,100,MetaUi.green),
            Milestone("القضاء على 500 عدو",totalKills,500,MetaUi.cyan),Milestone("القضاء على 1000 عدو",totalKills,1000,MetaUi.purple))
        else listOf(
            Milestone("Reach wave 10",bestWave,10,MetaUi.cyan),Milestone("Reach wave 25",bestWave,25,MetaUi.purple),
            Milestone("Reach wave 50",bestWave,50,MetaUi.gold),Milestone("Defeat 100 enemies",totalKills,100,MetaUi.green),
            Milestone("Defeat 500 enemies",totalKills,500,MetaUi.cyan),Milestone("Defeat 1,000 enemies",totalKills,1000,MetaUi.purple))
        val top=dp(145f); val gap=dp(9f); val ch=min(dp(82f),(h-dp(225f)-gap*5)/6f)
        items.forEachIndexed { i,it ->
            val y=top+i*(ch+gap); val r=RectF(pad,y,w-pad,y+ch)
            p.color=MetaUi.panel; p.style=Paint.Style.FILL; c.drawRoundRect(r,dp(14f),dp(14f),p)
            p.color=it.color; p.style=Paint.Style.STROKE; p.strokeWidth=dp(1f); c.drawRoundRect(r,dp(14f),dp(14f),p)
            p.style=Paint.Style.FILL; p.textSize=dp(13f); p.typeface=android.graphics.Typeface.DEFAULT_BOLD; p.color=MetaUi.text
            c.drawText(it.title,r.left+dp(14f),r.top+dp(25f),p)
            val ratio=it.current.coerceIn(0,it.target).toFloat()/it.target
            p.color=0xff1e293b.toInt(); c.drawRoundRect(r.left+dp(14f),r.top+dp(42f),r.right-dp(14f),r.top+dp(48f),dp(4f),dp(4f),p)
            p.color=it.color; c.drawRoundRect(r.left+dp(14f),r.top+dp(42f),r.left+dp(14f)+(r.width()-dp(28f))*ratio,r.top+dp(48f),dp(4f),dp(4f),p)
            p.color=if(ratio>=1f) MetaUi.green else MetaUi.muted; p.textSize=dp(10f)
            c.drawText(it.current.coerceAtMost(it.target).toString()+" / "+it.target,r.left+dp(14f),r.top+dp(67f).coerceAtMost(r.bottom-dp(5f)),p)
            if(ratio>=1f) { p.color=MetaUi.green; c.drawText("✓",r.right-dp(25f),r.top+dp(25f),p) }
        }
        back=RectF(pad,h-dp(68f),w-pad,h-dp(18f)); p.color=0xff102b3b.toInt(); p.style=Paint.Style.FILL; c.drawRoundRect(back,dp(14f),dp(14f),p)
        p.color=MetaUi.cyan; p.style=Paint.Style.STROKE; c.drawRoundRect(back,dp(14f),dp(14f),p)
        val b=if(language=="ar") "العودة إلى القائمة" else "BACK TO MENU"
        p.style=Paint.Style.FILL; p.textSize=dp(14f); p.typeface=android.graphics.Typeface.DEFAULT_BOLD; c.drawText(b,back.centerX()-p.measureText(b)/2f,back.centerY()+dp(5f),p)
    }
    override fun onTouchEvent(e:MotionEvent):Boolean { if(e.actionMasked==MotionEvent.ACTION_UP&&back.contains(e.x,e.y)) onBack(); return true }
}
