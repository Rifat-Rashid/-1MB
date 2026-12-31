#pragma once
// The trail: it has no end. A height grid travels with the truck, made of three plots in a row; before the
// last one is reached the next is ready (crew.h has other cores make it), and the first is let go. Everything
// about a place follows from the seed of the trail and from where it is, so plots fit together.
//
// The grid has separate layers, so that wheels can dig into mud and press snow flat.
//   soil   hard ground plus mud, metres          mud    how much of that is soft and can still be pressed
//   away pack   snow rolled flat, as loose metres     track  0 untouched ground, 1 driven on solid  top of
//   rocks, roots and logs (-9 where there is none); they never give way
//
// Snow and wet are not kept for each cell. Every cell is of a kind: how much sun reaches it, and how low and
// soggy it lies. The weather works out snow, wet and warmth once for each kind, so the whole wood changes
// smoothly for a few hundred sums a step.
#include "core.h"

namespace TRAIL {
constexpr double start = 0, back = -3.2, left = -1.6, part = 3.2;
}  // namespace TRAIL

namespace PLOT {
constexpr int w = 512, d = 256, most = 84;
constexpr double cell = .0125, longs = 6.4;
}  // namespace PLOT

// Prints: a second, eight times finer sheet of heights that lies on the grid, for what single blocks of
// rubber do to mud and snow. It goes round with the truck, page by page: 6.4 m of trail in all.
namespace PRINT {
constexpr int w = 4096, d = 2048, page = 128;
constexpr double step = PLOT::cell / 8, unit = 1e-6, reach = 2.9;
}  // namespace PRINT

constexpr int KINDS = 16;  // steps of sunlight, and as many of sogginess
extern const V3 SUN;       // where the sun stands

enum Type : uint8_t { RUTS, CLIMB, ROCKS, LOGS, FORK, WAVES, LEAN, HOLE, CALM, FORD, BROOK, CREEK };

extern const char* const PLACES[12];
enum class Wet : uint8_t { none, brook, creek, marsh, deep, pool };

struct Water {
  Wet kind = Wet::none;
  double half = 0, wide = 0, level = 0, deep = 0, dish = 0, dig = 0, murk = 0, rises = 0;
  bool runs = false;
  double bed[4] = {0, 1, 0, 0};
};

struct Rock {
  double x, y, z, rx, ry, rz, yaw;
  int kind;
  double tone;
};

struct Root {
  std::vector<V3> pts;
  double r;
};

struct Log {
  V3 a, b;
  double r;
};

struct Part {
  int k;
  Type type;
  double x, side, rough, beat, seed, lost = 0;
  std::vector<std::array<double, 4>> dips;
  bool wet = false;
  Water water;
  bool laid = false;
  std::vector<Rock> rocks;
  std::vector<Root> roots;
  std::vector<Log> logs;
};

struct Tree {
  double x, z, r, light;
  bool birch;
};

/** What is known about a trail. Each thread keeps its own. */
struct Line {
  double seed = -1;
  double bend[4] = {}, hill[4] = {};
  double x = NAN, m = 0, c = 1, y = 0, tilt = 0, shelf = 0, high = 1;
  std::vector<std::unique_ptr<Part>> parts;
  std::vector<std::pair<int, std::vector<Type>>> bags;
  std::vector<std::pair<int, std::unique_ptr<std::vector<Tree>>>> trees, wild;
};

extern thread_local Line LINE;
/** From now on middle(), landHeight() and the rest speak of the trail with this seed. */
void course(double seed);
double middle(double x);

inline double slant(double x) {
  return (middle(x + .05) - middle(x - .05)) / .1;
}

inline int plotOf(double x) {
  return ifloor((x - TRAIL::back) / PLOT::longs);
}

inline int partOf(double x) {
  return ifloor((x - TRAIL::back) / TRAIL::part);
}

inline double bump(double x, double a, double b, double soft) {
  return smooth(a, a + soft, x) * (1 - smooth(b - soft, b, x));
}

Part& part(int k);
Part& props(int k);
double landHeight(double x, double z);

struct Pond {
  double floor, spill, max, sun, gain, depth = 0, x = 0, z = 0;
  float wide[9] = {};
  int size, id = 0;
  std::vector<int> cells;
};

/** The water of a plot. level: how high it stands in dry weather; rain lifts it by `rises`. across: from the
 * middle of the way. x and z: a box round it all. */
struct Pool {
  Type name = CALM;
  double at = -1e6, x[2] = {-1e6, -1e6}, z[2] = {0, 0}, across[2] = {0, 0}, level = -99, rises = 0, murk = 42,
         deep = .05, bed[4] = {0, 1, 0, 0};
  bool real = false;
};

struct Trunk {
  double x, z, r;
};

struct Plot {
  double seed, x0;
  int c;
  Pool ford;
  std::vector<float> soil, mud, solid, catch_, sunny, soggy;
  std::vector<uint8_t> kind, pond, sky, place;
  std::vector<Pond> ponds;
  std::vector<float> leaves;
  std::vector<Trunk> trunks;
};

/** Plot c of the trail with this seed: every layer of its cells, its puddles, its ford and its leaves. */
std::shared_ptr<Plot> layPlot(double seed, int c);

/** What is seen of plot c from afar, the grid not needed: the lie of the land as a mesh, trees, stones and
 * plants. Twelve numbers a copy, as the card wants them. */
struct Far {
  double seed, x0;
  int c;
  std::vector<float> v;
  std::vector<uint16_t> i;
  int fine, plain;
  std::vector<float> rocks[3], trunk[2], tall;
};

std::shared_ptr<Far> layFar(double seed, int c);
std::vector<float> strew(const Plot& P);  // leaves.cpp

struct Weather;
struct Wheel;

struct Box4 {
  int x, y, w, d;
};

struct World {
  static constexpr int w = PLOT::w * 3, d = PLOT::d;
  static constexpr double cell = PLOT::cell, z0 = TRAIL::left;
  double x0 = TRAIL::back, seed = 0;
  int c = 0;  // c: the first of its three plots
  std::vector<float> soil0, mud0, soil, mud, pack, track, solid, leaf, catch_;
  std::vector<uint8_t> kind, pond;
  std::vector<Pond> ponds;
  float levels[256];
  double slopeX = 0, slopeZ = 0;
  int cellAt = 0;
  const float *fell = nullptr, *loft = nullptr, *damp = nullptr;
  float none_[KINDS * KINDS] = {}, one_[KINDS * KINDS];
  Pool pools[3];
  const Pool* pool = nullptr;
  double frozen = 0, ice = 0, skim = 0, rise = 0, brim = 0;
  std::vector<Trunk> trunks;
  std::vector<std::shared_ptr<Plot>> plots;
  std::vector<int16_t> print;

  struct Page {
    int at = -1000000000, j0 = PRINT::d, j1 = 0;
    double worn = 0;
  } pages[PRINT::w / PRINT::page];

  std::vector<Box4> inked, dirty;
  int wash = 0;
  double worn = 0, printed = NAN;
  int slice = 0;
  double sifted = 0, seen[24] = {};
  bool stirred = true;
  std::vector<double> sway, slants;
  std::function<std::shared_ptr<Plot>(int)> supply;
  bool still = false;
  int era = 0;
  std::vector<double> tops, grips;
  std::vector<int> topEra, gripEra;

  World(double seed, std::vector<std::shared_ptr<Plot>> plots);
  void open(double seed, std::vector<std::shared_ptr<Plot>> plots);
  void lay(const Plot& p, int k);
  void trace();

  double mid(double x) const {
    double u = (x - x0) / cell;
    int i = ifloor(u);
    return i < 0 || i > w ? middle(x) : sway[i] + (sway[i + 1] - sway[i]) * (u - i);
  }

  double lean(double x) const {
    return slants[clampi(iround((x - x0) / cell), 0, w + 1)];
  }

  static int slot(int c) {
    return (c % 3 + 3) % 3;
  }

  std::shared_ptr<Plot> follow(double x);

  double back() const {
    return x0 + 1.4;
  }

  double front() const {
    return x0 + w * cell - .9;
  }

  void reset(const Weather* sky = nullptr);

  double snowAt(int o) const {
    int k = kind[o];
    double m = (double)fell[k] * catch_[o], p = pack[o];
    return (m - .62 * (m < p ? m : p)) * loft[k];
  }

  double top(int o) const {
    double s = snowAt(o), soft = soil[o] + s, hard = solid[o] + s * .55;
    return soft > hard ? soft : hard;
  }

  void hold() {
    still = true;
    era++;
  }

  void free() {
    still = false;
  }

  double held(int o) {
    if (!still) return top(o);
    if (topEra[o] != era) {
      topEra[o] = era;
      tops[o] = top(o);
    }
    return tops[o];
  }

  double gripHeld(int o) {
    if (!still) return grip(o);
    if (gripEra[o] != era) {
      gripEra[o] = era;
      grips[o] = grip(o);
    }
    return grips[o];
  }

  double height(double x, double z);
  V2 flow(double x, double z);
  double waterAt(double x, double z);

  int at(double x, double z) const {
    int i = clampi(iround((x - x0) / cell), 0, w - 1), j = clampi(iround((z - z0 - mid(x)) / cell), 0, d - 1);
    return j * w + i;
  }

  double press(double x, double z, double fx, double fz, double longs, double wide,
               const std::function<double(double, double)>& lowest, double dt);
  void blank(int k, int at);
  void turnPages(double x, double dt = 0, const Weather* sky = nullptr);
  double knead(Wheel& wheel, double dt);
  void heap(double x, double z, double much, int from);
  double imprint(double x, double z, double sx, double sz, double Fx, double Fz, double Ax, double Az,
                 double half, double lean, double deep, double dx, double dz, int ink[4]);
  void blot(const int ink[4]);
  void slump(int i0, int j0, int i1, int j1, double dt);
  double probe(double x, double z);
  double grip(int o);
  void touch(int i0, int j0, int i1, int j1);
  void weather(double dt, const Weather& sky);
  void fill(double dt, const Weather& sky);
  double lane(double x, int way = -1);
};
