plugins {
    id("com.android.application") version "9.5.0"
}

val sampleBuild = rootProject.file("../../build/android_triangle")
layout.buildDirectory.set(sampleBuild.resolve("app"))

android {
    namespace = "org.vulkgraph.samples.android_triangle"
    compileSdk = 35
    ndkVersion = "29.0.14206865"
    enableKotlin = false

    defaultConfig {
        applicationId = "org.vulkgraph.samples.android_triangle"
        minSdk = 33
        targetSdk = 35
        versionCode = 1
        versionName = "1.0"

        ndk.abiFilters += "arm64-v8a"
        externalNativeBuild.cmake {
            arguments += listOf(
                "-DWINDOW_BACKEND=ANDROID",
                "-DENABLE_SAMPLES=ON",
                "-DENABLE_TOOLING=OFF",
                "-DENABLE_SLANG=OFF",
                "-DANDROID_STL=c++_static",
            )
            targets += "android_triangle"
        }
    }

    externalNativeBuild.cmake {
        path = rootProject.file("../../CMakeLists.txt")
        version = "3.31.6"
        buildStagingDirectory = sampleBuild.resolve("native")
    }
}
