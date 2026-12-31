plugins {
    alias(libs.plugins.android.application)
}

android {
    namespace = "com.genius.smallhaul"
    compileSdk {
        version = release(37)
    }

    defaultConfig {
        applicationId = "com.genius.smallhaul"
        minSdk = 37
        targetSdk = 37
        versionCode = 1
        versionName = "1.0"
        externalNativeBuild { cmake { arguments += "-DANDROID_STL=c++_static" } }
    }

    buildTypes {
        // phones and the emulator
        debug { ndk { abiFilters += listOf("arm64-v8a", "x86_64") } }
        // phones only. Signed with the debug key so that it can be tried at once; use your own key for the store
        release {
            ndk { abiFilters += (project.findProperty("abi") as String? ?: "arm64-v8a").split(",") } // -Pabi=x86_64 for the emulator
            signingConfig = signingConfigs.getByName("debug")
        }
    }
    packaging { jniLibs { useLegacyPackaging = true } } // the library is packed, which makes the app less than half the size
    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }
}
