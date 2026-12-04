package com.oussama.neonrift

import android.app.Activity
import android.app.Application
import android.os.Bundle

class NeonRiftApp : Application() {
    override fun onCreate() {
        super.onCreate()
        StoryStateStore.restore(this)
        BillingBridge.init(this)  // processes purchases left pending by an earlier session
        registerActivityLifecycleCallbacks(object : ActivityLifecycleCallbacks {
            override fun onActivityPaused(activity: Activity) = StoryStateStore.persist(activity.applicationContext)
            override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) {}
            override fun onActivityStarted(activity: Activity) {}
            override fun onActivityResumed(activity: Activity) {}
            override fun onActivityStopped(activity: Activity) {}
            override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) {}
            override fun onActivityDestroyed(activity: Activity) {}
        })
    }
}
