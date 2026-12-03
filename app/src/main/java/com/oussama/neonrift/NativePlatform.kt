package com.oussama.neonrift

import android.content.res.AssetManager

/** Platform bridge owned by track G: hands Android services to the native core. */
object NativePlatform {
    init {
        System.loadLibrary("neonrift")
    }

    /** Lets the C++ TextureManager read PNGs from assets/ (CONVERSION_PLAN request 3). */
    @JvmStatic
    external fun nativeSetAssetManager(mgr: AssetManager?)

    fun setAssetManager(mgr: AssetManager?) = nativeSetAssetManager(mgr)
}
