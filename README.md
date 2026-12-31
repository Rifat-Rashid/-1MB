SMALL HAUL
==========

A small yellow truck, a roof rack with eight things tied to it, and a forest
trail that never ends.  Get as far as you can before the roof is empty.

The whole game is smaller than 1 MB.  Yes, all of it.

    web/            the browser version.  JavaScript + WebGL 2
                    (open web/index.html, there is nothing to install)
    android/        the Android version.  C++ + OpenGL ES 3.0
    SmallHaul.apk   the Android version, ready to install
                    (64-bit ARM, API level 37 or newer)

![Rain, browser version](pics/rain-browser.jpg)

<img src="pics/rain-phone-1.jpg" width="49%" alt="Rain, Android version"> <img src="pics/rain-phone-2.jpg" width="49%" alt="Rain, Android version, load coming off">


1\. FEATURES
------------

### THE TRUCK

  * Four sprung wheels.  Grab the truck and rock it, the load rocks too.
  * Every tire is 150 separate blocks of rubber.  Each block is squeezed and
    bent by the bit of ground under it, and pushes the mud aside.
  * Eight things on the roof.  Each one can shift, slide and fall off.
  * Water drags at the truck and lifts it.
  * Metallic paint that mirrors the sky and the trees.  There is an interior.

### THE TRAIL

  * Made up while you drive.  Bends, climbs, ruts, roots, rocks, mud holes,
    brooks and puddles.  No end, and no loading after the start.
  * Leaves stay where they land until a tire moves them.
  * Roof empty?  You get a new trail.

### THE WEATHER

  * Sun, rain, snow, mist and foggy night, or let it change by itself.
  * The ground is slower than the sky.  Rain fills the hollows first.  Snow
    has to settle, then melt, then the earth has to dry.
  * The truck gets wet, muddy and snowed on.

### THE REST

  * Touch: put a thumb down and push.  Push further and you go faster.
  * Keyboard: WASD or arrows, Shift to hurry, 1-6 weather, M sound.
  * Headlight dimmer, sound switch, FPS counter, draw distance (1x to 5x)
    and background blur.


2\. HOW IT GOT THIS SMALL
-------------------------

The numbers first:

    browser version, one file, not minified      445,077 bytes
    the same, gzipped by a web server            139,595 bytes
    Android version, SmallHaul.apk               479,455 bytes

There is no trick.  The game ships no data, only the code that makes the
data.

  1. NO PICTURES.  Soil, leaf litter, rock and bark are drawn by the graphics
     card when the game starts.  It drops thousands of leaves, needles and
     twigs on a square of soil, looks at it from above and keeps the result.

  2. NO MODELS.  The truck, the load, the trees and the rocks are built in
     code from boxes, tubes and bent sheets.

  3. NO SOUND FILES.  Motor, tires, rain, wind and knocks are calculated
     while they play.

  4. NO MAP.  A trail is one number, the seed.  Everything about a place
     follows from the seed and from where the place is.

  5. NO FONTS.  The text uses a font that is already on your machine.

  6. NO ENGINE AND NO LIBRARIES.  The game talks to WebGL or OpenGL ES
     directly.  You only carry what you use.

Android only:

  7. NO JAVA OR KOTLIN CODE.  Android can start a C++ library by itself
     (NativeActivity).  The build tools still add the Kotlin library unless
     you tell them not to.  Telling them saved about 2 MB.

  8. EVERY SHADER LINE IS STORED ONCE.  Many shaders share the same lines.
     A shader is kept as a list of line numbers.  184 KB of text became
     49 KB.

  9. COMPILER SWITCHES.  Link-time optimization, unused functions removed,
     equal functions merged.  Code that runs only once, at the start, is
     built for size instead of speed.

 10. THE LIBRARY IS PACKED inside the APK: 1033 KB becomes 470 KB.

Where the bytes go in SmallHaul.apk:

    the game itself (C++ and shaders)     469,533
    everything else                         9,922
                                          -------
    total                                 479,455
