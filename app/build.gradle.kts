plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
    id("org.jetbrains.kotlin.plugin.compose")
}

val ndkJobs: String = (project.findProperty("nsc.ndkJobs") as String?) ?: "1"

android {
    namespace = "com.bxiidn.narutoconnection"
    compileSdk = 35
    ndkVersion = "27.2.12479018"

    defaultConfig {
        applicationId = "com.bxiidn.narutoconnection"
        minSdk = 29
        targetSdk = 34
        versionCode = (project.findProperty("nsc.versionCode") as String?)?.toInt() ?: 1
        versionName = (project.findProperty("nsc.versionName") as String?) ?: "0.1.0-audit"
        ndk { abiFilters += listOf("arm64-v8a") }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_static", "-DCMAKE_BUILD_PARALLEL_LEVEL=$ndkJobs")
                cppFlags += listOf("-std=c++17")
            }
        }
    }

    signingConfigs {
        create("release") {
            val ksPath = System.getenv("NSC_KEYSTORE") ?: "${rootDir}/signing/public-release.jks"
            storeFile = file(ksPath)
            storePassword = System.getenv("NSC_KEYSTORE_PASSWORD") ?: "nsconnection"
            keyAlias = System.getenv("NSC_KEY_ALIAS") ?: "nsconnection"
            keyPassword = System.getenv("NSC_KEY_PASSWORD") ?: "nsconnection"
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName("release")
        }
        debug {
            applicationIdSuffix = ".debug"
            signingConfig = signingConfigs.getByName("release")
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    // libadrenotools installs its hooks from nativeLibraryDir: native libs must be extracted.
    packaging {
        jniLibs { useLegacyPackaging = true }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions { jvmTarget = "17" }
    buildFeatures {
        compose = true
        buildConfig = true
    }
}

dependencies {
    val composeBom = platform("androidx.compose:compose-bom:2024.12.01")
    implementation(composeBom)
    implementation("androidx.core:core-ktx:1.15.0")
    implementation("androidx.activity:activity-compose:1.9.3")
    implementation("androidx.lifecycle:lifecycle-runtime-ktx:2.8.7")
    implementation("androidx.lifecycle:lifecycle-viewmodel-compose:2.8.7")
    implementation("androidx.compose.ui:ui")
    implementation("androidx.compose.ui:ui-graphics")
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.compose.material3:material3")
    implementation("androidx.compose.material:material-icons-core")
    implementation("androidx.documentfile:documentfile:1.0.1")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.9.0")
}
