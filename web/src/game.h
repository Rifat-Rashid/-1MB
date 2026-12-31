#pragma once
// Puts it together: input, camera, spray and dirt, what is written on the screen, and the time that passes.
#include <map>
#include "sound.h"
#include "stage.h"
#include "ui.h"

/** Small loose things: mud, drops, powder, dust. kind 0 clod, 1 drop, 2 puff. */
struct Bits {
  struct One {
    int kind;
    V3 p, v;
    double size;
    V3 colour;
    double alpha, life, age, fall, grow;
  };

  std::vector<One> all;
  std::vector<float> data;

  void add(int kind, V3 p, V3 v, double size, V3 colour, double alpha, double life, double fall = 9.8,
           double grow = 0) {
    if (all.size() < 700) all.push_back({kind, p, v, size, colour, alpha, life, 0, fall, grow});
  }

  const std::vector<float>& step(double dt, World& world);
};

/** A round stick for a thumb, that begins wherever the thumb lands. */
struct Stick {
  double R = 58, dead = .1, push = 0;
  bool held = false;
  V2 base, at, dir{0, -1};

  void fit(double w, double h) {
    R = clamp(std::min(w, h) * .15, 48, 64);
  }

  void down(double x, double y) {
    held = true;
    base = {x, y};
    move(x, y);
  }

  void move(double x, double y);

  void up() {
    held = false;
    push = 0;
    dir = {0, -1};
  }

  V2 ask() const;  // x: -1..1 back to ahead, y: left to right
};

/** What one sees of it: one line. A circle round the thumb while it pushes gently; past `OPEN` the circle
 * opens at the back and becomes an arc ahead of the thumb, on the side it is dragged to. The faster it goes,
 * the farther out and the longer the arc. No outline, no colour, no trembling: it is read by its place and
 * its length alone. */
struct StickView {
  static constexpr double OPEN = .64;
  Stick& s;
  V2 p, rest;
  double dark = 0, force = 0, turn = 0, t = 0, seen = 0;

  struct {
    double r, w, half, open;
  } f;

  bool used = false, still = false;

  explicit StickView(Stick& s)
      : s(s) {}  // OPEN: about two thirds of the way out: until there the circle goes along with the thumb

  void where(V2 at) {
    rest = at;
    if (!s.held) p = at;
  }

  bool over(double x, double y) const {
    return hyp2(x - rest.x, y - rest.y) < 52;
  }

  void step(double dt, double white);
  void draw(Ui& ui, double alpha) const;
};

struct Game;

struct Touch {
  int id;
  double x, y;
  bool mouse;
};

/** The words, buttons and sliders. All places in dots, as in a web page. */
struct Hud {
  enum Spot { NONE, SKY, EAR = SKY + 6, TORCH, GEAR_, PANEL, COUNT, DEEP, SOFT, DRIVE, SETUP, SPOTS };

  Game& g;
  double W = 1, H = 1, top = 0, left = 0, right = 0, bottom = 0;
  Rect at[SPOTS], load, hintAt;
  bool wide = false, touch = true, open = false, still = false, drive = false;

  struct {
    double light = 1, deep = 1;
    int soft = 5;
    bool fps = false;
  } set;

  double best = 0, note = 0, hint = 0, fps = 0;
  std::string said;
  int ticks = 0;
  double from = 0;

  struct Finger {
    Spot spot;
    double x, y, from;
    bool moved;
  };

  std::map<int, Finger> fingers;
  double last = 1, held = 0;  // held: how long the headlights still show their number
  double fNote = 0, fHint = 0, fDrive = 0, fTitle = 0, fTorch = 0, fGear = 0, fCount = 0, fWait = 1,
         fSky[6] = {}, fGone[LOAD] = {}, way = 0;

  explicit Hud(Game& g) : g(g) {}

  void read();
  void keep();
  void show();
  void where(double W, double H, double top, double left, double right, double bottom);
  Spot find(double x, double y) const;
  bool down(const Touch& t);
  bool move(const Touch& t);
  bool up(const Touch& t, bool cancelled);
  void slide(Spot s, double x);
  void light(double v);
  void press(Spot s);

  void lost(const Item& it) {
    say(std::string("The ") + it.c->name + " fell off " + it.where);
  }

  void say(const std::string& t, double longs = 2.6) {
    said = t;
    note = longs;
  }

  void end();
  void step(double dt);
  void count(double now);
  void draw(Ui& ui);
  void lines(Ui& ui, const std::string& s, Font f, double cx, double y, bool above, double alpha);
};

struct Start {
  double seed = 0, x = 0, demo = 0;
  int weather = SUNNY;
  bool right = false;
};

struct Game {
  Start from;
  Crew& crew;
  World world;
  Weather sky;
  Truck truck;
  Trip trip;
  Stage stage;
  Sound sound;
  Bits bits;
  Stick stick;
  StickView thumb;
  Hud hud;
  Camera cam;
  Fx dirt;
  double at;
  bool started = false, seen = false, leaving = false, told = false, jumped = false;
  double nextLeaf = 0, mess = 0;
  int beat = 0;
  std::map<int, bool> keys;

  struct {
    double go = 0, side = 0;
    bool on = false;
  } pad;

  struct {
    double yaw = 0, pitch = 0, zoom = 1, idle = 9, head = 0, turn = 0, k = 0, loose = 1, shy = 0, rush = 0;
    V3 at;
    bool has = false, held = false;
  } view;

  struct {
    double x = 0, y = 0, x0 = 0, y0 = 0, deep = 0;
  } grip;

  struct {
    double seed = 0;
    std::vector<std::shared_ptr<Plot>> plots;
    bool on = false;
  } after;

  struct Held {
    bool grab, drive, moved;
    double x, y, x0, y0, t;
  };

  std::map<int, Held> held;

  struct {
    int rest = 0;
    double was = 0, from = 1;
    std::vector<double> ms;
  } pacing;

  Game(const Start& s, Crew& c, const std::vector<std::shared_ptr<Plot>>& p);
  void fresh();
  bool messy();
  void tidy();
  void plan();
  void anew();
  void start();

  void weather(int kind) {
    sky.choose(kind);
  }

  void step(double dt);
  void draw(double dt);
  void pace(double ms);
  void key(int code, bool down, bool again);
  void down(const Touch& t);
  void move(const Touch& t);
  void up(const Touch& t, bool cancelled);

  void wheel(double by) {
    view.zoom = clamp(view.zoom * std::exp(-by * .096), .62, 1.9);
  }

  void letGo();

  /** What the mouse should look like there. */
  enum Cursor { PLAIN, POINTING, SLIDING, GRABBING, HOLDING };

  Cursor cursor(double x, double y);

 private:
  V2 ask();
  void effects(double dt);
  void camera(double dt);
  void ray(double x, double y, V3& f, V3& d) const;
  bool reach(double x, double y, double pad);
  void carry();
};
