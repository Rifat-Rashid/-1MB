#pragma once
// Weather, truck, tyres, load, leaves and the drive. No drawing in here, so it can be checked without a
// screen (test.cpp).
#include "world.h"

// One set of numbers for the sky, and what it does to the ground. The sky eases toward the chosen weather in
// a few seconds. The ground is slower: it has to cool before snow will lie, snow has to melt before earth can
// dry, and hollows have to fill. Both the picture and the physics read it.
enum Kind { SUNNY, RAINY, SNOWY, MISTY, NIGHT, AUTO };

struct Now {
  double sun, cloud, rain, snow, fog, wind, warm, night;
};

extern const Now WEATHERS[5];
constexpr double DEEPEST = .024;  // metres of snow once it has all come down

struct Weather {
  static constexpr int N = KINDS * KINDS;
  int kind;
  bool automatic = false;
  double clock = 0, flash = 0, nextBolt = 6, bolt = 0;
  // for every kind of place (sunlight by sogginess, see world.h): snow in metres, wet 0..1, slush 0..1, the
  // ground's warmth in degrees, and loft, how much room the snow takes: wet snow settles
  float snow[N], damp[N], slush[N], heat[N], loft[N], share[N];
  Now now;
  bool stirred = false;
  double ice = 0, skim = 0, pools = 0, glaze = 0, drip = 0, falls = 0, melt = 0, depth = 0, wet = 0, thaw = 0,
         cover = 0;
  explicit Weather(int kind = SUNNY);
  void settle();
  void choose(int kind);
  void step(double dt, World* world);
  void ground(double dt);
};

// One tyre: 150 blocks of rubber, 30 round and 5 across. Each is squeezed, bent and dragged by the bit of
// ground that is under it, and by nothing else. What the wheel feels is only the sum of them.
namespace TREAD {
constexpr int ring = 30;
constexpr double across[5] = {-.0176, -.0083, 0, .0083, .0176},
                 tall[5] = {.0573, .0579, .058, .0579,
                            .0573};  // places across the tyre and how far out each row reaches, metres
constexpr double
    half[5] = {.0042, .0034, .0034, .0034, .0042},
    squeeze = 100, bend = 60, damp = .36, most = .022,
    spring = 38;  // half as wide as this. newtons a metre for one block, pressed and pushed aside, and what
                  // slows it. no block gives more than `most`; how fast a free one springs back
}  // namespace TREAD

constexpr int BLOCKS = 150;

struct Tyre {
  float deep[BLOCKS] = {}, along[BLOCKS] = {}, aside[BLOCKS] = {}, push[BLOCKS] = {}, hold[BLOCKS] = {};
  int last[BLOCKS], ids[BLOCKS];  // squeezed, bent along the way and to the side, metres
  // what each block has done to the ground since the last picture (World::knead): its lowest point, where it
  // came down and where it is now, how deep its print is by now, and the mud that sticks to it
  float low[BLOCKS], done[BLOCKS] = {}, clay[BLOCKS] = {};
  double fx[BLOCKS] = {}, fz[BLOCKS] = {}, lx[BLOCKS] = {}, lz[BLOCKS] = {};
  V3 up{0, 1, 0}, dir{0, 1, 0}, at;
  double turn = 0, N = 0, deepest = 0, grip = 1, leafy = 0, slid = 0, Fl = 0, Ft = 0;
  int n = 0, now = 0;

  struct {
    int era = -1;
    double x = 0, z = 0, top = 0;
  } about;

  Tyre();
  void clear();

  static double angle(int i, int r) {
    return (i + (r & 1) * .5) / TREAD::ring * TAU;
  }

  double reach(World& W, V3 C, double ay);
  double touch(World& W, V3 C, V3 u, V3 f, V3 a, double turn, double lean, double side);
  void drag(double vl, double vt, double press, double dt);
  void share(double Fl, double Ft);
  V3 spot(int b, const Wheel& w) const;
  void rest(double dt);
};

// Model coordinates: origin on the ground under the middle of the wheelbase, x forward, y up, z right.
namespace RIG {
constexpr double g = 9.81, step = 1.0 / 480, wheelR = .058, wheelW = .044, base = .150, track = .095,
                 hub = .0525, sprung = 1.95, unsprung = .20, spring = 400, damp = 9, up = .027, down = -.030,
                 tyreC = 5;
constexpr V3 cg{.006, .080, 0}, inertia{.0085, .055, .036};
constexpr double wadeAir = .85, wadeWheel = .9, wadeShell = 1.0,
                 wadeLeak = .30;  // in water: how much of a wheel is air, how hard wheel and shell are to
                                  // pull through, how much of the shell stays dry inside
// the motor, as in a radio controlled truck. top, back: metres a second, forward and in reverse. stall:
// newton metres at each wheel from a standstill; what is left of it falls in a straight line to nothing at
// `free` radians a second. snap, ease, stop: how fast the speed asked for climbs from rest, near the top, and
// falls once the trigger is let go
constexpr double top = 1.7, back = .9, feel = 1.15, stall = .95, free = 46, snap = 14, ease = 1.2, stop = 7.5,
                 firm = .11;  // firm: how hard it pulls for each radian a second it is short of what the
                              // trigger asks; it adds more by and by (haul) until a hill no longer slows it
constexpr double lash = .022, kick = .45,
                 cog = .30;  // slack in the gears (seconds), the knock when it is taken up, and how unevenly
                             // the motor turns when slow (shares of the pull)
constexpr double lock = 33 * PI / 180, servo = 6.5,
                 corner = 7.0;  // corner: at speed the wheels turn only as far as this many m/s2 to the side
                                // allow, or it would fall over
constexpr double rackX[2] = {-.195, .047}, rackZ = .072, rackFloor = .2235, rackRail = .014;
// a hand on the shell. Standing, it rocks the shell on its springs and no more: this far in roll, pitch
// (radians) and up or down (metres), and never so far that a wheel runs out of spring. lost: how much of the
// pull goes sideways into the tyres (newtons). free: turning it back over
constexpr double handRoll = .205, handPitch = .130, handHeave = .0175, handLost = 2.5, handKeep = 1.1,
                 handEase[4] = {.5, 1.4, 60, 1.2}, freePull = 330, freeEase = 34, freeMost = 42,
                 freeSteady = .25, freeRight = 2.4;
constexpr double wide = .125, tie = 3.0, knot = 3.5, straps[3] = {-.095, -.008, .030},
                 hook[2] = {.079, .226};  // half as wide as it is, for trunks. newtons: how tight it is
                                          // packed, and what a knot bears before it gives
}  // namespace RIG

struct Cargo {
  const char* name;
  V3 half;
  double kg, x, z, on;
};  // half size, kg, place on the rack (model x, z), level

constexpr int LOAD = 8;
extern const Cargo CARGO[LOAD];

enum { CRATE, COOLBOX, TOOLBOX, DUFFEL, FUEL, WATER_, TENT, LANTERN };

struct Body {
  V3 p, v, w, F, T, I;
  Quat q{0, 0, 0, 1};
  double kg = 1, R[9];  // R holds the three axes one after the other: R[0..2] is where the body's x points

  Body(double kg, V3 inertia) : I(inertia), kg(kg) {
    turn();
  }

  void turn();

  void force(V3 f, V3 at) {
    F = F + f;
    T = T + cross(at - p, f);
  }

  void spin(double dt, double drag = .4);

  V3 X() const {
    return {R[0], R[1], R[2]};
  }

  V3 Y() const {
    return {R[3], R[4], R[5]};
  }

  V3 Z() const {
    return {R[6], R[7], R[8]};
  }

  V3 point(double x, double y, double z) const {
    return {p.x + R[0] * x + R[3] * y + R[6] * z, p.y + R[1] * x + R[4] * y + R[7] * z,
            p.z + R[2] * x + R[5] * y + R[8] * z};
  }
};

struct Item : Body {
  const Cargo* c;
  int id;
  double rad, slip = 0, away = 0, when = 0;
  bool gone = false, wet = false;
  const char* where = "";
  std::vector<V3> pts;

  struct Held {
    int id = -1;
    double x = 0, y = 0, z = 0;
  };

  std::vector<Held> held;
  explicit Item(int id);
};

enum Ground : uint8_t { SOIL, STONE, MUD, SNOW, ICE };

struct Wheel {
  bool front;
  double side, x, z, s = 0, u = 0, spin = 0, roll = 0, zl = 0, zt = 0, load = 0, slip = 0, wet = 0, haul = 0,
                     drag = 0;
  V3 c, f{1, 0, 0}, a{0, 0, 1};
  bool pinned = false;
  V3 pin;
  Tyre tyre;
  double leafy = 0, bull = 0, squash = 0, mudded = 0, snowed = 0, damp = 0, out = 0, fore = 0, dirt = .35,
         white = 0, grip = 1, soak = 0;
  Ground ground = SOIL;
};

struct Rope {
  double x, rest = 0, pull = 0;

  struct P {
    double z, y;
    Item* it;
  };

  std::vector<P> line, pts;
};

struct Knock {
  bool shell;
  double hard;
};

struct Hand {
  V3 at, from, off;
  double rest[4], least, gives = 1;
};

struct Truck {
  World& world;
  Body body;
  Wheel wheels[4];
  std::vector<Item> items;
  std::vector<Item*> near;
  Rope ropes[3];

  struct Box {
    V3 c, h;
    double rad;
  } boxes[6];  // near: those not left behind for good. boxes: what the load can touch, centre and half size,
               // model coordinates

  struct {
    double go = 0, side = 0;
  } ask;

  struct {
    double x = 0, z = 0, vx = 0, vz = 0;
  } whip;

  double speed = 0, steer = 0, drive = 0, shake = 0, left = 0, gripLoad = .55, glue = 0, nod = 0, cant = 0,
         mesh = 0, slack = 0, knock = 0;
  std::vector<Knock> knocks;
  bool held = false;
  Hand hand;
  bool moved = false;
  V3 was;
  explicit Truck(World& world);
  Truck(const Truck&) = delete;

  V3 model(double x, double y, double z) const {
    return body.point(x - RIG::cg.x, y - RIG::cg.y, z - RIG::cg.z);
  }

  void put(double x, double z, double yaw = 0);
  void fresh(double x = TRAIL::start);
  void leave();
  double hit(V3 eye, V3 dir, double pad = 0) const;
  void grab(V3 P);

  bool rocked() const {
    return held && body.R[4] > .7;
  }

  void go(double dt);

 private:
  void pulled(double dt);
  void tick(double dt);
  void wade();
  void bob(Item& it);
  double span(Rope& r);
  void load(double dt);
  V3 slideOf(const Item& it, V3 P) const;
  void sink(double dt);
};

/** A drive for as long as there is anything on the roof: how far, how long, and what is still aboard. */
struct Trip {
  enum Phase { WAITING, DRIVING, OVER };

  Truck& truck;
  Phase phase;
  double time, far, from, stuck, over, calm;
  bool needsHelp, live = false;

  struct {
    double x;
    int n;
  } trap;

  struct {
    double x, z;
  } safe;

  Item* lost = nullptr;

  explicit Trip(Truck& t) : truck(t) {
    begin();
  }

  void begin();

  int aboard() const {
    int n = 0;
    for (auto& i : truck.items) n += !i.gone;
    return n;
  }

  bool fallen(Item& it);
  void step(double dt);
  void help();
};

// Every leaf on the trail, one by one: those that lay there from the start and those that come down while you
// play. A leaf stays where it lands until a tyre moves it. Twelve numbers a leaf, as the picture wants them:
// x y z size, yaw a b sheet, colour kind.
//   kind 0 lies on the soil: a tilt, b curl, and its height follows the ground     kind 4 is free: a pitch, b
//   roll, and y is its own (in the air, on water, on snow or stone)
V3 lit(uint32_t hex);
extern const uint32_t LEAFTONES[12];

struct Leaves {
  struct Mover {
    int i;
    V3 v;
    double w[3], age, size;
    bool fresh = false;
    const Wheel* on = nullptr;
    double at = 0, from = 0, til = 0, z = 0, rest = 0;
  };

  World& W;
  int cap, bw, bd, n = 0, first = 0, old = 0, look = 0, starts[4] = {};
  double t = 0;
  std::vector<float> data, along;
  std::vector<int> head, next, home, changed, lying;
  std::vector<Mover> moving;
  std::vector<float> flying;
  bool all = true;  // moving: in the air or on a tyre. lying: at rest, but on water, snow or stone, which can
                    // go from under it
  explicit Leaves(World& W, int room = 6000);
  void open();
  void follow();
  int before(double x) const;
  void drop(double x, double y, double z, V3 far);
  const std::vector<float>& step(double dt, const Truck* T, const Weather& sky);

 private:
  bool enter(int i);
  void link(int i, int s);
  Mover& lift(int i, V3 v);
  void land(int i, double size);
  void meet(double dt, const Wheel& w, V3 v, double fast);
  void drift(double dt, const Truck* T, const Now& n);
};
