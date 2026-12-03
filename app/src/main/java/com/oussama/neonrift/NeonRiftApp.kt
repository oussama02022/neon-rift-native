package com.oussama.neonrift

import android.app.Application

class NeonRiftApp : Application() {
    override fun onCreate() {
        super.onCreate()
        NativePlatform.setAssetManager(assets)
    }
}
