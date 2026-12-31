#pragma once
// What the browser does for us. The other side of each of these is in browser.js.
#include <coroutine>
#include <cstddef>
#include <cstdint>
#include <utility>

extern "C" {
// the picture
void page_gl();  // makes WebGL 2 ready on the canvas; once more if the card has forgotten everything
// other cores
int crew_open(int hands);                                // how many workers there really are
void crew_send(int hand, int what, double seed, int c);  // the answer comes back through crew_done
// sound: a second copy of this program lives where the sound is made
void ears_open();
int ears_ready();
void ears_post(const void* dials, int dialBytes, const void* voices, int voiceBytes);
// what is remembered from one visit to the next
void page_read(char* to, int most);
void page_keep(const char* text);
// a flat canvas to draw leaves, icons and words on
int pen_new(int w, int h);
void pen_drop(int pen);
void pen_save(int pen);
void pen_restore(int pen);
void pen_clip(int pen, double x, double y, double w, double h);
void pen_move(int pen, double x, double y);
void pen_turn(int pen, double a);
void pen_grow(int pen, double x, double y);
void pen_begin(int pen);
void pen_to(int pen, double x, double y);
void pen_line(int pen, double x, double y);
void pen_bend(int pen, double cx, double cy, double x, double y);
void pen_curve(int pen, double ax, double ay, double bx, double by, double x, double y);
void pen_ring(int pen, double x, double y, double r);
void pen_close(int pen);
void pen_colour(int pen, double r, double g, double b, double a);
void pen_nib(int pen, double width, bool round);
void pen_fill(int pen, bool atop);
void pen_stroke(int pen, bool atop);
void pen_font(int pen, double size, bool bold);
double pen_wide(int pen, const char* text);
void pen_write(int pen, const char* text, double x, double y);
void pen_pixels(int pen, uint8_t* to);
}

/** Called from the page: must be kept, under its own name. */
#define FROM_PAGE extern "C" __attribute__((used, visibility("default")))

/** The keys the game knows, in the order in which browser.js counts them. */
enum Key {
  KEY_UP,
  KEY_DOWN,
  KEY_LEFT,
  KEY_RIGHT,
  KEY_W,
  KEY_A,
  KEY_S,
  KEY_D,
  KEY_SHIFT_LEFT,
  KEY_SHIFT_RIGHT,
  KEY_1,
  KEY_6 = KEY_1 + 5,
  KEY_M,
  KEY_R,
  KEY_ESCAPE,
  KEY_ENTER,
  KEY_SPACE
};

/** Long work done bit by bit, so that the page can draw in between. After each co_yield, `at()` says how much
 * of it is done, from 0 to 1. The same number twice: it is waiting for someone else. */
struct Steps {
  struct promise_type {
    double at = 0;

    Steps get_return_object() {
      return Steps(std::coroutine_handle<promise_type>::from_promise(*this));
    }

    std::suspend_always initial_suspend() noexcept {
      return {};
    }

    std::suspend_always final_suspend() noexcept {
      return {};
    }

    std::suspend_always yield_value(double v) {
      at = v;
      return {};
    }

    void return_void() {}

    void unhandled_exception() {}
  };

  Steps() = default;

  Steps(Steps&& o) noexcept : h(std::exchange(o.h, nullptr)) {}

  Steps& operator=(Steps&& o) noexcept {
    std::swap(h, o.h);
    return *this;
  }

  ~Steps() {
    if (h) h.destroy();
  }

  /** Does the next bit. False: that was all. */
  bool next() {
    if (!h || h.done()) return false;
    h.resume();
    return !h.done();
  }

  double at() const {
    return h ? h.promise().at : 1;
  }

 private:
  explicit Steps(std::coroutine_handle<promise_type> h) : h(h) {}

  std::coroutine_handle<promise_type> h;
};
