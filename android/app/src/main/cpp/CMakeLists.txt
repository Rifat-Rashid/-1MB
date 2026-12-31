cmake_minimum_required(VERSION 3.22.1)
project(smallhaul C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
add_library(smallhaul SHARED
        main.cpp game.cpp ui.cpp stage.cpp scans.cpp gfx.cpp pen.cpp sound.cpp crew.cpp    # what one sees and hears
        core.cpp trail.cpp world.cpp truck.cpp leaves.cpp mesh.cpp models.cpp              # what goes on
        ${GLUE}/android_native_app_glue.c)
target_include_directories(smallhaul PRIVATE ${GLUE})

# Laying a trail is far too slow unless optimised, so debug builds are too. No fused sums: a trail with a given seed must be the same on every phone.
target_compile_options(smallhaul PRIVATE -Wall -O2 -ffp-contract=off -fvisibility=hidden -ffunction-sections -fdata-sections $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
set_source_files_properties(models.cpp mesh.cpp PROPERTIES COMPILE_OPTIONS -Oz)    # runs once, when the game opens
target_link_options(smallhaul PRIVATE -u ANativeActivity_onCreate -Wl,--gc-sections)
if (NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(smallhaul PRIVATE -flto -fno-unwind-tables -fno-asynchronous-unwind-tables)
    target_link_options(smallhaul PRIVATE -flto -Wl,--icf=safe -Wl,-O2)
endif ()
target_link_libraries(smallhaul EGL GLESv3 aaudio jnigraphics android log)
