// Where Android and the game meet: the window, the fingers, the clock.
#include <EGL/egl.h>
#include <android/choreographer.h>
#include <android/log.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <unistd.h>
#include "game.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "SmallHaul", __VA_ARGS__)

/** A few short talks with the Java side. Any of them may fail on some phone, and then the default stands. */
struct Java {
  JNIEnv* e;
  jobject a;

  explicit Java(JNIEnv* e, jobject a) : e(e), a(a) {
    e->PushLocalFrame(32);
  }

  ~Java() {
    clear();
    e->PopLocalFrame(nullptr);
  }

  bool clear() {
    if (!e->ExceptionCheck()) return true;
    e->ExceptionClear();
    return false;
  }

  jmethodID find(jobject o, const char* n, const char* s) {
    jclass c = e->GetObjectClass(o);
    jmethodID m = e->GetMethodID(c, n, s);
    return clear() ? m : nullptr;
  }

  jobject get(jobject o, const char* n, const char* s) {
    jmethodID m = o ? find(o, n, s) : nullptr;
    jobject r = m ? e->CallObjectMethod(o, m) : nullptr;
    return clear() ? r : nullptr;
  }

  int number(jobject o, const char* n) {
    jmethodID m = o ? find(o, n, "()I") : nullptr;
    int r = m ? e->CallIntMethod(o, m) : 0;
    return clear() ? r : 0;
  }

  jobject window() {
    return get(a, "getWindow", "()Landroid/view/Window;");
  }

  /** Only the game on the whole screen; a swipe from the edge brings the bars back for a moment. */
  void alone() {
    jobject c = get(window(), "getInsetsController", "()Landroid/view/WindowInsetsController;");
    if (!c) return;
    if (jmethodID m = find(c, "setSystemBarsBehavior", "(I)V")) e->CallVoidMethod(c, m, 2);
    if (jmethodID m = find(c, "hide", "(I)V")) e->CallVoidMethod(c, m, 1 | 2 | 4);
    clear();
  }

  /** What a camera in the screen takes away: top, left, right, bottom. */
  void cutout(int o[4]) {
    jobject c = get(get(get(window(), "getDecorView", "()Landroid/view/View;"), "getRootWindowInsets",
                        "()Landroid/view/WindowInsets;"),
                    "getDisplayCutout", "()Landroid/view/DisplayCutout;");
    int i = 0;
    for (const char* n : {"getSafeInsetTop", "getSafeInsetLeft", "getSafeInsetRight", "getSafeInsetBottom"})
      o[i++] = number(c, n);
  }

  /** Points of the screen for each dot. */
  double dense() {
    jobject m = get(get(a, "getResources", "()Landroid/content/res/Resources;"), "getDisplayMetrics",
                    "()Landroid/util/DisplayMetrics;");
    jfieldID f = m ? e->GetFieldID(e->GetObjectClass(m), "density", "F") : nullptr;
    const float d = clear() && f ? e->GetFloatField(m, f) : 2.625f;
    return std::max(1.f, d);
  }

  bool still() {
    jclass c = e->FindClass("android/animation/ValueAnimator");
    jmethodID m = clear() ? e->GetStaticMethodID(c, "areAnimatorsEnabled", "()Z") : nullptr;
    const bool on = clear() && m ? e->CallStaticBooleanMethod(c, m) : true;
    return clear() && !on;
  }

  std::string extra(const char* key) {
    jobject i = get(a, "getIntent", "()Landroid/content/Intent;");
    jmethodID m = i ? find(i, "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;") : nullptr;
    jstring s = m ? (jstring)e->CallObjectMethod(i, m, e->NewStringUTF(key)) : nullptr;
    if (!clear() || !s) return "";
    const char* c = e->GetStringUTFChars(s, nullptr);
    std::string o = c;
    e->ReleaseStringUTFChars(s, c);
    return o;
  }
};

static void (*focusWas)(
    ANativeActivity*,
    int);  // the bars may only be sent away from the thread that owns the window, and this is called on it

static void focus(ANativeActivity* a, int on) {
  if (focusWas) focusWas(a, on);
  if (on) Java(a->env, a->clazz).alone();
}

struct App {
  android_app* a;
  JNIEnv* env = nullptr;
  Ui ui;
  std::unique_ptr<Game> game;
  EGLDisplay dpy = EGL_NO_DISPLAY;
  EGLSurface sur = EGL_NO_SURFACE;
  EGLContext ctx = EGL_NO_CONTEXT;
  EGLConfig conf = nullptr;
  bool awake = false, asked = false, due = false, laid = false;
  int64_t frame = 0, was = 0;
  int W = 0, H = 0, n = 0;
  double dense = 1;
  int64_t spent = 0, spans = 0, sums = 0;
  int counted = 0;

  bool window() {  // a window has come: draw into it
    if (dpy == EGL_NO_DISPLAY) {
      dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
      eglInitialize(dpy, nullptr, nullptr);
      const EGLint want[] = {EGL_RENDERABLE_TYPE,
                             EGL_OPENGL_ES3_BIT,
                             EGL_SURFACE_TYPE,
                             EGL_WINDOW_BIT,
                             EGL_RED_SIZE,
                             8,
                             EGL_GREEN_SIZE,
                             8,
                             EGL_BLUE_SIZE,
                             8,
                             EGL_DEPTH_SIZE,
                             0,
                             EGL_NONE};
      EGLint k = 0;
      if (!eglChooseConfig(dpy, want, &conf, 1, &k) || !k) return false;
    }
    EGLint f;
    eglGetConfigAttrib(dpy, conf, EGL_NATIVE_VISUAL_ID, &f);
    ANativeWindow_setBuffersGeometry(a->window, 0, 0, f);
    sur = eglCreateWindowSurface(dpy, conf, a->window, nullptr);
    if (sur == EGL_NO_SURFACE) return false;
    return current();
  }

  /** Makes the card listen to us. If it has forgotten everything, all of it is sent once more. */
  bool current() {
    if (ctx != EGL_NO_CONTEXT && eglMakeCurrent(dpy, sur, sur, ctx)) return true;
    if (ctx != EGL_NO_CONTEXT) {
      eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      eglDestroyContext(dpy, ctx);
    }
    const EGLint three[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    ctx = eglCreateContext(dpy, conf, EGL_NO_CONTEXT, three);
    if (ctx == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, sur, sur, ctx)) return false;
    eglSwapInterval(dpy, 1);
    LOG("%s, %s", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    size();
    ui.load(dense);
    load();
    return true;
  }

  void size() {
    EGLint w = 0, h = 0;
    eglQuerySurface(dpy, sur, EGL_WIDTH, &w);
    eglQuerySurface(dpy, sur, EGL_HEIGHT, &h);
    if (w == W && h == H && laid) return;
    W = w;
    H = h;
    laid = game != nullptr;
    dense = Java(env, a->activity->clazz).dense();
    if (game) {
      int c[4];
      Java(env, a->activity->clazz).cutout(c);
      game->hud.where(W / dense, H / dense, c[0] / dense, c[1] / dense, c[2] / dense, c[3] / dense);
    }
  }

  void tell(double f) {
    const double w = W / dense, y = H / dense / 2 - 21;
    ui.begin(W, H);
    const std::string s = "Packing the truck";
    ui.text(s, w / 2 - ui.wide(s, TEXT) / 2, y, TEXT, PAPER);
    const Rect r{w / 2 - 95, y + 38.6, 190, 3};
    ui.box(r, 0, PAPER, .16);
    ui.box({r.x, r.y, r.w * f, r.h}, 0, YOLK);
    ui.draw(nullptr);
    eglSwapBuffers(dpy, sur);
  }

  void load() {
    const double t = now();
    tell(.03);
    if (!game) {
      makeTile();
      Start s;
      Java j(env, a->activity->clazz);
      s.seed = 1 + std::floor(chance() * 1e6);
      if (auto v = j.extra("seed"); !v.empty()) s.seed = atof(v.c_str());
      s.x = atof(j.extra("x").c_str());
      s.demo = atof(j.extra("demo").c_str());
      s.right = j.extra("way") == "right";
      const std::string w = j.extra("weather");
      int i = 0;
      for (const char* k : {"sun", "rain", "snow", "mist", "night"}) {
        if (w == k) s.weather = i;
        i++;
      }
      const int cores = sysconf(_SC_NPROCESSORS_ONLN);
      game = std::make_unique<Game>(s, clampi(cores - 2, 2, 5));
      game->hud.file = std::string(a->activity->internalDataPath) + "/settings";
      game->hud.still = j.still();
      game->hud.read();
      game->sound.open();
    }
    laid = false;
    size();
    tell(.08);
    game->stage.load(true, [this](double f) { tell(f); });
    game->hud.fWait = 1;
    game->dirt.jump = true;
    was = 0;
    n = 0;
    if (game->from.demo > 0) game->start();
    LOG("ready in %.0f ms, %d x %d at %.3f", (now() - t) * 1000, W, H, dense);
  }

  void close() {
    if (sur == EGL_NO_SURFACE) return;
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(dpy, sur);
    sur = EGL_NO_SURFACE;
  }

  void picture() {
    size();
    if (!W || !H) return;
    const double ms = was ? (frame - was) / 1e6 : 16;
    was = frame;
    const double dt = clamp(ms / 1000, .001, .05);
    Game& g = *game;
    const double t0 = now(), k = std::min(dense, 2.) / dense;
    g.stage.resize(iround(W * k), iround(H * k));
    g.step(dt);
    const double ts = now();
    g.draw(dt);
    if (++n > 30) g.pace(ms);
    g.hud.count(frame / 1e9);
    ui.begin(W, H);
    g.hud.draw(ui);
    ui.draw(&g.stage.out);
    const double t1 = now();
    if (!eglSwapBuffers(dpy, sur) && eglGetError() == EGL_CONTEXT_LOST) {
      W = 0;
      if (!current()) close();
      return;
    }
    if (g.from.demo > 0) {
      sums += (ts - t0) * 1e9;
      spent += (t1 - t0) * 1e9;
      spans += ms * 1e6;
      if (++counted == 120) {
        LOG("%.2f ms a picture, of which the processor %.2f (the game itself %.2f), scale %.2f, %.0f m, %d "
            "aboard",
            spans / 120e6, spent / 120e6, sums / 120e6, g.stage.scale, g.trip.far, g.trip.aboard());
        spent = spans = sums = counted = 0;
      }
    }
  }

  void command(int c) {
    switch (c) {
      case APP_CMD_INIT_WINDOW:
        if (a->window && !window()) LOG("no picture: %x", eglGetError());
        break;
      case APP_CMD_TERM_WINDOW:
        close();
        break;
      case APP_CMD_RESUME:
        awake = true;
        was = 0;
        if (game) game->sound.open();
        break;
      case APP_CMD_PAUSE:
        awake = false;
        if (game) {
          game->letGo();
          game->sound.close();
          game->hud.keep();
        }
        break;
      case APP_CMD_LOST_FOCUS:
        if (game) game->letGo();
        break;
      case APP_CMD_GAINED_FOCUS:
      case APP_CMD_WINDOW_RESIZED:
      case APP_CMD_CONTENT_RECT_CHANGED:
        laid = false;
        if (game) game->hud.still = Java(env, a->activity->clazz).still();
        break;
      case APP_CMD_CONFIG_CHANGED:
        laid = false;
        if (sur != EGL_NO_SURFACE && game) {
          const double d = Java(env, a->activity->clazz).dense();
          if (d != ui.dense) ui.load(dense = d);
        }
        break;
      default:
        break;
    }
  }

  int input(AInputEvent* e) {
    if (!game) return 0;
    Game& g = *game;
    if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) {
      const int k = AKeyEvent_getKeyCode(e);
      if (k == AKEYCODE_BACK && g.hud.open) {
        if (AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_UP) g.hud.open = false;
        return 1;
      }
      if (k == AKEYCODE_BACK || k == AKEYCODE_HOME || k == AKEYCODE_POWER ||
          (k >= AKEYCODE_VOLUME_UP && k <= AKEYCODE_VOLUME_DOWN) || k == AKEYCODE_VOLUME_MUTE)
        return 0;
      g.key(k, AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_DOWN, AKeyEvent_getRepeatCount(e) > 0);
      return 1;
    }
    const int all = AMotionEvent_getAction(e), what = all & AMOTION_EVENT_ACTION_MASK,
              i = all >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT & 255;
    if ((AInputEvent_getSource(e) & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK) {
      auto x = [&](int k) { return AMotionEvent_getAxisValue(e, k, 0); };
      g.pad.on = true;
      g.pad.go = std::max(x(AMOTION_EVENT_AXIS_RTRIGGER), x(AMOTION_EVENT_AXIS_GAS)) -
                 std::max(x(AMOTION_EVENT_AXIS_LTRIGGER), x(AMOTION_EVENT_AXIS_BRAKE));
      g.pad.side = x(AMOTION_EVENT_AXIS_X);
      return 1;
    }
    auto at = [&](int k) {
      return Touch{AMotionEvent_getPointerId(e, k), AMotionEvent_getX(e, k) / dense,
                   AMotionEvent_getY(e, k) / dense,
                   AMotionEvent_getToolType(e, k) == AMOTION_EVENT_TOOL_TYPE_MOUSE};
    };
    switch (what) {
      case AMOTION_EVENT_ACTION_DOWN:
      case AMOTION_EVENT_ACTION_POINTER_DOWN:
        g.down(at(i));
        break;
      case AMOTION_EVENT_ACTION_UP:
      case AMOTION_EVENT_ACTION_POINTER_UP:
        g.up(at(i), false);
        break;
      case AMOTION_EVENT_ACTION_MOVE:
        for (size_t k = 0; k < AMotionEvent_getPointerCount(e); k++) g.move(at(k));
        break;
      case AMOTION_EVENT_ACTION_CANCEL:
        for (size_t k = 0; k < AMotionEvent_getPointerCount(e); k++) g.up(at(k), true);
        break;
      case AMOTION_EVENT_ACTION_SCROLL:
        g.wheel(AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_VSCROLL, 0));
        break;
      default:
        return 0;
    }
    return 1;
  }

  void run() {
    while (!a->destroyRequested) {
      if (awake && sur != EGL_NO_SURFACE && game && !asked) {
        asked = true;
        AChoreographer_postFrameCallback64(
            AChoreographer_getInstance(),
            [](int64_t t, void* d) {
              App& p = *(App*)d;
              p.asked = false;
              p.due = true;
              p.frame = t;
            },
            this);
      }
      android_poll_source* s = nullptr;
      ALooper_pollOnce(-1, nullptr, nullptr, (void**)&s);
      if (s) s->process(a, s);
      if (due) {
        due = false;
        if (awake && sur != EGL_NO_SURFACE && game) picture();
      }
    }
    if (dpy != EGL_NO_DISPLAY) {
      close();
      game.reset();
      if (ctx != EGL_NO_CONTEXT) eglDestroyContext(dpy, ctx);
      eglTerminate(dpy);
    }
  }
};

void android_main(android_app* a) {
  App p{a};
  a->activity->vm->AttachCurrentThread(&p.env, nullptr);
  Pen::uses(p.env);
  a->userData = &p;
  a->onAppCmd = [](android_app* a, int32_t c) { ((App*)a->userData)->command(c); };
  a->onInputEvent = [](android_app* a, AInputEvent* e) { return (int32_t)((App*)a->userData)->input(e); };
  if (a->activity->callbacks->onWindowFocusChanged != focus)
    focusWas = a->activity->callbacks->onWindowFocusChanged;
  a->activity->callbacks->onWindowFocusChanged = focus;
  ANativeActivity_setWindowFlags(a->activity, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
  p.run();
  p.game.reset();
  a->activity->vm->DetachCurrentThread();
}
