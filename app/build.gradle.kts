plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
    id("org.jetbrains.kotlin.plugin.compose")
}

// ── خيارات تُمرَّر من سير العمل (CI) عبر -P ──
//   -PabiSplits=true            APK منفصل لكل معمارية + APK شامل
//   -PnoMinify=true             تعطيل التصغير (للتراجع إن سبّب R8 مشكلة)
//   -PversionCodeOverride=123   رقم الإصدار الداخلي
//   -PversionNameOverride=2.4   اسم الإصدار الظاهر
val abiSplits = providers.gradleProperty("abiSplits").orNull == "true"
val minify = providers.gradleProperty("noMinify").orNull != "true"

// بيانات التوقيع من متغيرات البيئة (أسرار GitHub) أو من gradle.properties المحلي
fun secret(name: String): String? =
    System.getenv(name) ?: providers.gradleProperty(name).orNull

val keystorePath = secret("KEYSTORE_FILE")
val hasReleaseKeystore = keystorePath != null && File(keystorePath).exists()

android {
    namespace = "com.ytdlppro.app"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.ytdlppro.app"
        minSdk = 24
        targetSdk = 35
        versionCode = providers.gradleProperty("versionCodeOverride").orNull?.toIntOrNull() ?: 4
        versionName = providers.gradleProperty("versionNameOverride").orNull ?: "2.3"

        // مع تقسيم المعماريات يُمنع تعريف abiFilters (تعارض في AGP)
        if (!abiSplits) {
            ndk {
                abiFilters += listOf("arm64-v8a", "armeabi-v7a")
            }
        }
    }

    splits {
        abi {
            isEnable = abiSplits
            reset()
            include("arm64-v8a", "armeabi-v7a")
            isUniversalApk = true
        }
    }

    signingConfigs {
        if (hasReleaseKeystore) {
            create("release") {
                storeFile = File(keystorePath!!)
                storePassword = secret("KEYSTORE_PASSWORD")
                keyAlias = secret("KEY_ALIAS")
                keyPassword = secret("KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = minify
            isShrinkResources = minify
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
            // بدون مفتاح إصدار يُوقَّع بمفتاح التطوير كي ينجح البناء محليًا؛
            // سير عمل الإصدار يرفض هذه الحالة صراحةً (انظر release.yml)
            signingConfig = if (hasReleaseKeystore) {
                signingConfigs.getByName("release")
            } else {
                signingConfigs.getByName("debug")
            }
        }
    }

    // فحص lint لا يُفشل البناء؛ تقريره يُرفع من CI للمراجعة
    lint {
        abortOnError = false
        checkReleaseBuilds = false
    }

    testOptions {
        unitTests.isReturnDefaultValues = true
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    kotlinOptions {
        jvmTarget = "17"
    }

    buildFeatures {
        compose = true
    }

    packaging {
        jniLibs {
            useLegacyPackaging = true
        }
    }
}

dependencies {
    implementation(platform("androidx.compose:compose-bom:2024.10.00"))
    implementation("androidx.core:core-ktx:1.13.1")
    implementation("io.coil-kt:coil-compose:2.7.0")
    implementation("androidx.activity:activity-compose:1.9.3")
    implementation("androidx.compose.ui:ui")
    implementation("androidx.compose.material3:material3")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.8.1")

    // محرك yt-dlp + ffmpeg لأندرويد
    implementation("io.github.junkfood02.youtubedl-android:library:0.17.2")
    implementation("io.github.junkfood02.youtubedl-android:ffmpeg:0.17.2")

    testImplementation("junit:junit:4.13.2")
}
