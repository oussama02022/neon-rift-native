package com.oussama.neonrift

import android.app.Activity
import android.app.Application
import android.os.Bundle

class NeonRiftApp : Application() {
    override fun onCreate() {
        super.onCreate()
        StoryStateStore.restore(this)
        SecurityGuard.onStart(this)  // G6: verify/correct signed progress stores, init trusted clock
        BillingBridge.init(this)  // processes purchases left pending by an earlier session
        registerActivityLifecycleCallbacks(object : ActivityLifecycleCallbacks {
            override fun onActivityPaused(activity: Activity) {
                StoryStateStore.persist(activity.applicationContext)
                SecurityGuard.sign(activity.applicationContext)  // after every store has been written for this pause
            }
            override fun onActivityCreated(activity: Activity, savedInstanceState: Bundle?) {}
            override fun onActivityStarted(activity: Activity) {}
            override fun onActivityResumed(activity: Activity) { SecurityGuard.checkEnvironment(activity.applicationContext); SecurityGuard.noticeIfNeeded(activity) }
            override fun onActivityStopped(activity: Activity) {}
            override fun onActivitySaveInstanceState(activity: Activity, outState: Bundle) {}
            override fun onActivityDestroyed(activity: Activity) {}
        })
    }
}
