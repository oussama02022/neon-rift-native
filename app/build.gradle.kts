plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

android {
    namespace = "com.oussama.neonrift"
    compileSdk = 36
    ndkVersion = "27.0.12077973"

    defaultConfig {
        applicationId = "com.oussama.neonrift"
        minSdk = 24
        targetSdk = 36
        versionCode = 30  // owner: Play shows 4.1; codes up to 28 were used (original game 26, then 27 and 28), so 30 is safely higher than anything uploaded (must exceed every code ever uploaded on any track)
        versionName = "4.1"

        ndk {
            abiFilters += listOf("arm64-v8a", "armeabi-v7a")
        }

        externalNativeBuild {
            cmake {
                cppFlags += listOf("-std=c++17", "-Wall", "-Wextra")
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    // Release signing is read from environment variables (set as GitHub secrets); without them the release build stays unsigned.
    val ksPath = System.getenv("NEON_KEYSTORE_PATH")
    signingConfigs {
        // Fixed debug key (committed on purpose) so every CI build installs over the previous one instead of failing with a signature mismatch.
        getByName("debug") {
            storeFile = file("debug.keystore")
            storePassword = "android"
            keyAlias = "androiddebugkey"
            keyPassword = "android"
        }
        if (ksPath != null) {
            create("release") {
                storeFile = file(ksPath)
                storePassword = System.getenv("NEON_KEYSTORE_PASSWORD")
                keyAlias = System.getenv("NEON_KEY_ALIAS")
                keyPassword = System.getenv("NEON_KEY_PASSWORD")
            }
        }
    }

    buildFeatures {
        buildConfig = true  // BuildConfig.DEBUG selects test vs real ad units
    }

    buildTypes {
        debug {
            applicationIdSuffix = ".dev"
            versionNameSuffix = "-dev"
            manifestPlaceholders["appLabel"] = "Neon Rift Dev"  // owner: the test build must not look like the real game on the home screen
        }
        release {
            manifestPlaceholders["appLabel"] = "Neon Rift"
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            if (ksPath != null) signingConfig = signingConfigs.getByName("release")
        }
    }

    testOptions { unitTests { isIncludeAndroidResources = true } }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions {
        jvmTarget = "17"
    }
}

dependencies {
    implementation("com.google.android.gms:play-services-games-v2:21.0.0")
    implementation("com.google.android.gms:play-services-ads:23.6.0")
    implementation("com.android.billingclient:billing-ktx:8.0.0")
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.robolectric:robolectric:4.13")
}
