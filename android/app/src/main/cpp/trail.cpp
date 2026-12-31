// What a trail is made of, and plots of it laid out. Everything here depends on nothing but the seed and the
// place.
#include "world.h"

const V3 SUN = norm({.60, .66, -.46});
const char* const PLACES[12] = {"in the ruts",       "on the root climb", "in the rock garden",
                                "on the log stairs", "at the fork",       "on the washboard",
                                "on the side slope", "in the mud hole",   "on an easy stretch",
                                "at the ford",       "in the brook",      "in the creek bed"};
thread_local Line LINE;
constexpr int NPARTS = 9, NWATERS = 3, BAG = NPARTS + NWATERS;
constexpr double FLAT = 1.25, SOFT = .35;  // so far to each side of a water's middle the way lies level, and
                                           // then so far until it climbs as it likes
constexpr double STAIRS[] = {-.48, -.16, .16, .48}, CAMBER = .36, CAMBER_MOST = .20, CLEAR = 1.02, NEAR = 5,
                 FAR_ = 12;  // no trunk closer to the middle of the way than CLEAR; nobody on it sees farther
                             // along it than about FAR_

void course(double seed) {
  if (LINE.seed == seed) return;
  Rng r(seed * 7919 + 13);
  Line& L = LINE;
  L.seed = seed;
  double s = r() < .5 ? -1 : 1, b0 = r() * TAU, b1 = s * PI / 2 - 2.6 + (r() - .5) * .8, b2 = r() * TAU,
         b3 = r() * TAU;
  L.bend[0] = b0;
  L.bend[1] = b1;
  L.bend[2] = b2;
  L.bend[3] = b3;
  L.x = NAN;
  L.trees.clear();
  L.wild.clear();
  for (double& h : L.hill) h = r() * TAU;
  L.parts.clear();
  L.bags.clear();
}

/** Where the middle of the way runs: as a footpath does, in wide swings with tighter bends upon them, some
 * gentle and some like the turns of a path up a hill (down to a good metre of radius, ten in the world the
 * truck is a model of). Nobody can look along it: trees always stand across the view. Never the same twice.
 * The shaders do the same sum (middle). */
double middle(double x) {
  const double* b = LINE.bend;
  return smooth(.2, 6, std::abs(x)) * (1.15 * std::sin(x * .30 + b[0] + .6 * std::sin(x * .11 + b[3])) +
                                       (.52 + .33 * std::sin(x * .21 + b[3] * 1.7)) *
                                           std::sin(x * .74 + b[1] + .8 * std::sin(x * .17 + b[2])) +
                                       .06 * std::sin(x * 1.7 + b[2]));
}

/** How sharply it bends. */
static double curve(double x) {
  return (middle(x + .3) - 2 * middle(x) + middle(x - .3)) / .09;
}

/** The order of the next twelve parts: all kinds come by before one comes again. Every fourth or so is water,
 * and only in the second half of a plot, so that no plot has two. */
static const std::vector<Type>& bagOf(int b) {
  for (auto& p : LINE.bags)
    if (p.first == b) return p.second;
  Rng q(hash2(b + 999, (int)LINE.seed) * 4294967296.0);
  auto shuffle = [&](std::vector<Type> a) {
    for (int i = (int)a.size() - 1; i > 0; i--) std::swap(a[i], a[(int)(q() * (i + 1))]);
    return a;
  };
  auto bag = shuffle({RUTS, CLIMB, ROCKS, LOGS, FORK, WAVES, LEAN, HOLE, CALM}),
       wet = shuffle({FORD, BROOK, CREEK});
  for (int i = 0; i < 3; i++) bag.insert(bag.begin() + (i * 4 + (q() < .5 ? 1 : 3)), wet[i]);
  LINE.bags.emplace_back(b, std::move(bag));
  return LINE.bags.back().second;
}

/** x, less every stretch that lies level for the sake of water. */
static double walk(double x) {
  const Part& p = part(partOf(x));
  if (p.type < FORD) return x - p.lost;
  double u = x - p.x, t = std::max(0.0, std::abs(u) - FLAT) / SOFT, m = std::min(t, 1.0);
  return p.x - p.lost - FLAT - SOFT / 2 +
         sign(u) * (m * m * m * (1 - m / 2) * SOFT + std::max(0.0, t - 1) * SOFT);
}

/** Up and down like a path in the hills: long climbs and descents (a rise of a metre and more, at this scale
 * ten), short pitches upon them. It follows `walk`, which stands still at water: so water lies level and
 * nothing gets steeper for it. */
static double hills(double x) {
  const double w = walk(x), *h = LINE.hill;
  return smooth(2, 8, w) * (.95 * std::sin(w * .165 + h[0]) + .30 * std::sin(w * .42 + h[1]) +
                            .085 * std::sin(w * 1.05 + h[2]) + .02 * std::sin(w * 2.4 + h[3]));
}

/** The kinds of water. still: a broad ford, a deep one, or a marsh with tussocks. running: a brook across the
 * way, or a creek that has the way for its bed for a while. half, wide: how far it may reach along and
 * across. dish, dig: how deep the way goes down to it, and its floor. murk: how soon one cannot see the
 * bottom. rises: what rain adds. bed, of running water: it comes along a line [a, o, w, speed]: from the side
 * to a before the middle of the part, there from o across the way to the same behind it, and off to the other
 * side; w is half its width. */
static Water waterOf(const Part& p, Rng& r) {
  double at = hills(p.x), s = p.side, t = r();
  Water o;
  if (p.type == BROOK) {
    double w = .34 + r() * .16;
    o.kind = Wet::brook;
    o.half = 1.0;
    o.wide = 1.55;
    o.level = at - .070;
    o.deep = .034 + r() * .016;
    o.murk = 11;
    o.rises = .012;
    o.runs = true;
    double a = .10 + r() * .22;
    o.bed[0] = a * (r() < .5 ? -1 : 1);
    o.bed[1] = 1.15 * s;
    o.bed[2] = w;
    o.bed[3] = .30 + r() * .22;
    return o;
  }
  if (p.type == CREEK) {
    o.kind = Wet::creek;
    o.half = 1.36;
    o.wide = 1.55;
    o.level = at - .050;
    o.deep = .028 + r() * .008;
    o.murk = 13;
    o.rises = .010;
    o.runs = true;
    o.bed[0] = (r() < .5 ? -1 : 1) * .80;
    o.bed[1] = .15 * s;
    o.bed[2] = .33;
    o.bed[3] = .26 + r() * .12;
    return o;
  }
  auto still = [&](Wet k, double half, double level, double dish, double dig, double murk, double rises) {
    o.kind = k;
    o.half = half;
    o.wide = .98;
    o.level = level;
    o.dish = dish;
    o.dig = dig;
    o.murk = murk;
    o.rises = rises;
    return o;
  };
  if (t < .34) return still(Wet::marsh, 1.26, at - .056, .046, .006, 75, .008);
  if (t < .67) return still(Wet::deep, 1.05, at - .088, .112, .042, 36, .010);
  return still(Wet::pool, 1.05, at - .108, .10, .030, 42, .012);
}

/** What the trail has at part k. */
Part& part(int k) {
  const size_t at = k + 1024;
  auto& all = LINE.parts;
  if (at < all.size() && all[at]) return *all[at];
  Rng r(hash2(k, (int)LINE.seed) * 4294967296.0);
  const int i = k - 2;
  const std::vector<Type>* bag = i >= 0 ? &bagOf(i / BAG) : nullptr;
  auto made = std::make_unique<Part>();
  Part* p = made.get();
  p->k = k;
  p->type = bag ? (*bag)[i % BAG] : CALM;
  p->x = TRAIL::back + TRAIL::part * (k + .5);
  p->side = r() < .5 ? -1 : 1;
  p->rough = std::min(1.95, 1.16 + .028 * std::max(0, k));
  p->beat = .27 + r() * .17;
  p->seed = r() * 4294967296.0;
  if (bag) {
    int wet = i / BAG * NWATERS;
    for (int j = 0; j < i % BAG; j++) wet += (*bag)[j] >= FORD;
    p->lost = wet * (2 * FLAT + SOFT);
  }  // metres that `walk` has stood still before this part
  // shallow hollows on the way, where rain will stand: along, off the middle, half width, depth
  for (double a : {-.8, .7}) {
    double d0 = p->x + a + (r() - .5) * .9, d1 = (r() - .5) * .7, d2 = .16 + r() * .05,
           d3 = .013 + r() * .003;
    p->dips.push_back({d0, d1, d2, d3});
  }
  if (at >= all.size()) all.resize(at + 32);
  all[at] = std::move(made);
  if (p->type >= FORD) {
    p->dips.clear();
    p->water = waterOf(*p, r);
    p->wet = true;
  }
  return *p;
}

/** How far the nearest water's middle is, along the trail; 9 if none is near. runs: only running water, which
 * has flat land beside it. */
static double toWater(double x, bool runs = false) {
  int k = partOf(x);
  double d = 9;
  for (int j = k - 1; j < k + 2; j++) {
    const Part& q = part(j);
    if (q.wet && (!runs || q.water.runs)) d = std::min(d, std::abs(x - q.x));
  }
  return d;
}

/** The path runs along a hill: how steeply the land goes up on one side and down on the other. Level where
 * water crosses, as in the bottom of a valley. */
static double hillside(double x) {
  const Part& p = part(partOf(x));
  return .34 * std::sin(x * .125 + LINE.hill[1] + .8 * std::sin(x * .05 + LINE.hill[2])) * smooth(2, 8, x) *
         smooth(1.3, 4.7, toWater(x)) * (p.type == LEAN ? 1 - .7 * bump(x - p.x, -1.6, 1.6, .6) : 1);
}

/** Running water: how far (u, off) is from the middle of its bed. u: along the trail from the middle of the
 * part, off: across from the middle of the way. The shaders do the same (bed_). */
static double bedAt(const double* b, double u, double off) {
  double s = sign(b[1]), o = std::abs(b[1]);
  off *= s;
  double t = clamp((u * b[0] + off * o) / (b[0] * b[0] + o * o), -1, 1),
         mid = hyp2(u - t * b[0], off - t * o);
  if (off < 0) {
    off = -off;
    u = -u;
  }
  return std::min(mid, hyp2(u - b[0], std::min(off - o, 0.0)));
}

static double steep(double x) {
  return std::abs(hills(x + .2) - hills(x - .2)) / .4;
}

/** Height of the way itself, along the trail. */
static double profile(double x) {
  const Part& p = part(partOf(x));
  double u = x - p.x, much = 1 - .75 * clamp(steep(x) / .40),
         y = hills(x);  // where the hill is steep already, less is put upon it
  if (p.wet)
    y -= p.water.dish * bump(u, -1.35, 1.35, .85);
  else if (p.type == CLIMB)
    y += .15 * much * bump(u, -1.55, 1.55, 1.2);
  else if (p.type == HOLE)
    y -= .06 * bump(u, -1.2, 1.2, .7);
  else if (p.type == LOGS) {
    double up = 0;
    for (double a : STAIRS) up += smooth(a - .035, a + .035, u) / 4;
    y += p.side * .15 * much * ((up - .5) * bump(u, -1.55, 1.55, .9));
  }  // four logs hold four steps, up or down
  else if (p.type == WAVES)
    y += .034 * p.beat * p.rough * std::sin(u * TAU / p.beat) *
         bump(u, -1.35, 1.35, .4);  // beat: so far from hump to hump, near what makes the springs swing
  return y;
}

/** Bends hang outward, so that the load leans the same way as it is flung. Not at a ford, whose water wants
 * level banks, nor on the side slope, which leans enough. */
static double camber(double x) {
  const Part& p = part(partOf(x));
  return clamp(curve(x) * CAMBER, -CAMBER_MOST, CAMBER_MOST) * smooth(2, 7, x) *
         smooth(1.2, 2.3, toWater(x)) * (1 - .65 * smooth(.12, .36, steep(x))) *
         (p.type == LEAN   ? smooth(1.1, 1.6, std::abs(x - p.x))
          : p.type == RUTS ? lerp(.35, 1, smooth(.9, 1.6, std::abs(x - p.x)))
                           : 1);
}

/** Middle, narrowing and height of the way at x are asked for a whole column of cells in a row: worked out
 * once. c turns a distance along z into one straight across the way. */
static Line& lineAt(double x) {
  Line& L = LINE;
  if (x != L.x) {
    L.x = x;
    L.m = middle(x);
    L.c = 1 / std::sqrt(1 + sq(slant(x)));
    L.y = profile(x);
    L.tilt = camber(x);
    L.shelf = hillside(x);
    L.high = lerp(.42, 1, smooth(1.0, 3.4, toWater(x, true)));
  }
  return L;
}

/** Water keeps within its banks: they stand higher than it all round, whatever else the ground does there.
 * Running water has its bed cut into the land. off: across from the middle of the way */
static double banks(const Part& p, double u, double off, double y) {
  const Water& w = p.water;
  const double low = w.level + .026;
  if (w.runs) {
    double d = bedAt(w.bed, u, off), h = w.bed[2], o = std::max(0.0, d - h);
    if (o < .28)
      y = lerp(d < h ? w.level - w.deep * (1 - sq(d / h)) : w.level + o * .24, y, smooth(.02, .28, o));
    return d > h ? lerp(y, std::max(y, w.level + .026 * smooth(0, .10, o)), smooth(1.58, 1.36, std::abs(u)))
                 : y;
  }
  double e = std::min(w.half - std::abs(u), w.wide - std::abs(off));
  if (e < -.3 || e > .22) return y;
  double up = low - y;
  return up > 0 ? y + up * (e > 0 ? smooth(.22, .04, e) : smooth(-.3, 0, e)) : y;
}

/** Undisturbed ground anywhere, also outside the grid. */
double landHeight(double x, double z) {
  const Line& L = lineAt(x);
  const double d = (z - L.m) * L.c, a = std::abs(d);
  const Part& p = part(partOf(x));
  const double u = x - p.x, still = p.wet ? bump(u, -1.5, 1.5, .5) * (1 - smooth(.6, 1.2, a)) : 0,
               wide = .44 + (p.type == FORK ? .22 * bump(u, -1.6, 1.6, .8) : 0);
  const double S = L.shelf * sign(d), t = std::max(0.0, a - wide - .06), fall = t * t / (t + .35);
  double y = L.y - L.tilt * clamp(d, -.7, .7) +
             S * 9 * (1 - std::exp(-fall / 9));  // the hill goes up on one side of the path and down on the
                                                 // other, where only a low edge is left
  y += ((S < 0 ? lerp(.20, .075, clamp(-S / .25)) : .20) * smooth(wide, wide + .75, a) +
        .10 * smooth(1.5, 5, a)) *
       L.high;
  y += (fbm(x * .8 + 3, z * .8, 3) - .5) * .18 * smooth(.45, 1.4, a);
  y += (fbm(x * 2.6, z * 2.6 + 9, 3) - .5) * .045 * (1 - .7 * still);
  y += (fbm(x * 9, z * 9, 2) - .5) * .010;
  if (p.type == LEAN)
    y += p.side * .19 * std::min(1.3, p.rough) * clamp(d, -.6, .6) * bump(u, -1.5, 1.5, .8);
  else if (p.type == FORK) {
    y += .06 * bump(u, -1.0, 1.0, .6) * smooth(.2, -.75, d * p.side);
    y += .052 * bump(u, -.45, .55, .16) * smooth(.08, .24, d * p.side);
  }  // one way leans, the other has a step
  else if (p.wet) {
    if (p.water.kind == Wet::marsh) y += (fbm(x * 3.4 + 20, z * 3.4, 2) - .47) * .13 * still;
    y = banks(p, u, z - L.m, y);
  }  // a marsh: tussocks, and water between them
  return y;
}

/** Soil, mud and catch (how much snow a spot collects) at one place: undisturbed land, and what years of
 * driving did to it. */
static void groundAt(double x, double z, double* out) {
  const double m = (z - lineAt(x).m) * LINE.c, a = std::abs(m);
  const int k = partOf(x);
  const Part& p = part(k);
  const double u = x - p.x;
  const Type T = p.type;
  double y = landHeight(x, z), mud = .003 + (k > 0 ? .020 : 0) *
                                                smooth(.56, .68, fbm(x * 1.7 + 11, z * 1.7 + 5, 3)) *
                                                (1 - smooth(.3, .62, a));
  // wheel ruts all along, deep where it is wet
  const double apart = T == FORK ? bump(u, -1.5, 1.5, .5) : 0,
               deep = .010 + (T == RUTS   ? .030 * bump(u, -1.3, 1.3, .4)
                              : T == HOLE ? .012 * bump(u, -1.1, 1.1, .4)
                                          : 0),
               rut = std::exp(-sq((a - .097) / .036)) * (1 - .8 * apart),
               trod = rut * deep * (.75 + .5 * noise2(x * 5, z * 5));
  y -= trod;
  for (int j = k - 1; j < k + 2; j++)
    for (const auto& q : part(j).dips) {
      double b = m - q[1], c = x - q[0];
      if (std::abs(b) < q[2] * 1.4 && std::abs(c) < q[2] * 1.4)
        y -= q[3] *
             smooth(1, .35,
                    std::sqrt(c * c + 1.44 * b * b) / (q[2] * (.72 + .6 * noise2(x * 8 + q[0], z * 8))));
    }
  if (p.wet) {
    const Water& w = p.water;
    const double off = z - LINE.m;
    if (w.runs) {
      double d = bedAt(w.bed, u, off);
      if (d < w.bed[2] + .12) {
        y += trod;
        mud = lerp(.0012, mud, smooth(w.bed[2] - .02, w.bed[2] + .12, d));
      }
      y = banks(p, u, off, y);
      if (d < w.bed[2]) y += (noise2(x * 26, z * 26) - .5) * .010 * (1 - sq(sq(d / w.bed[2])));
    } else {
      y -= w.dig * bump(u, -.95, .95, .5) * (1 - smooth(.35, .75, a));
      mud += (w.kind == Wet::marsh ? .030 : .012) * bump(u, -1.3, 1.3, .4) * (1 - smooth(.4, .8, a));
      y = banks(p, u, off, y);
    }
  } else if (T == RUTS)
    mud += .028 * bump(u, -1.4, 1.4, .5) * (1 - smooth(.26, .5, a));
  else if (T == HOLE)
    mud += .044 * bump(u, -1.25, 1.25, .4) * (1 - smooth(.35, .62, a));
  out[0] = y;
  out[1] = mud * clamp(.6 + .8 * (fbm(x * 3.1 + 40, z * 3.1, 3) - .2), .3, 1.3);
  // someone has driven here before: less lies in the ruts, so the way shows through the snow
  out[2] = (.72 + .56 * fbm(x * 4.5, z * 4.5 + 70, 3)) *
           (1 - .62 * std::min(1.0, std::exp(-sq((a - .097) / .030)) * (1 - .9 * apart)));
}

/** Stones, roots and logs of one part. */
Part& props(int k) {
  Part& p = part(k);
  if (p.laid) return p;
  p.laid = true;
  Rng r(p.seed);
  auto ground = [](double x, double z) {
    double o[3];
    groundAt(x, z, o);
    return o[0];
  };
  auto rock = [&](double x, double off, double rx, double ry, double rz, double sunk) {
    double yaw = r() * TAU, z = lineAt(x).m;
    z += off / LINE.c;
    double y = ground(x, z) + ry * (1 - 2 * sunk);
    int kind = (int)(r() * 3);
    double tone = r();
    p.rocks.push_back({x, y, z, rx, ry, rz, yaw, kind, tone});
  };
  auto root = [&](double at, double lean, double thick, double from = -.75,
                  double to = .75) {  // a bent line with a thickness
    Root o;
    o.r = thick;
    double phase = r() * 9;
    for (int i = 0; i <= 16; i++) {
      double t = i / 16.0, z = lerp(from, to, t),
             xx = p.x + at + lean * z + .035 * std::sin(z * 9 + phase) + .02 * std::sin(z * 21 + phase * 2),
             Z = z / lineAt(xx).c;
      Z += LINE.m;
      o.pts.push_back({xx,
                       ground(xx, Z) + thick * (.05 + .5 * noise2(z * 4 + phase, xx)) -
                           thick * 2.4 * smooth(.42, .5, std::abs(t - .5)),
                       Z});
    }
    p.roots.push_back(std::move(o));
  };
  const Type T = p.type;
  const double s = p.side;
  auto j = [&](double a) { return a + (r() - .5) * .05; };
  if (T == ROCKS) {
    static const double S[][5] = {
        {-.7, -.10, .075, .036, .06}, {-.53, .11, .06, .034, .07}, {-.3, -.02, .055, .026, .05},
        {-.17, -.17, .07, .042, .06}, {-.05, .13, .09, .040, .07}, {.2, -.09, .06, .036, .075},
        {.37, .07, .065, .032, .05},  {.55, -.14, .08, .038, .06}, {.67, .16, .07, .044, .06},
        {.05, .29, .11, .075, .09},   {-.4, -.33, .12, .08, .09},  {.45, -.34, .10, .07, .1}};
    for (auto& q : S) {
      double x = p.x + j(q[0]), z = s * j(q[1]);
      rock(x, z, q[2], q[3] * std::min(1.45, p.rough * 1.05), q[4], .62);
    }
  }  // a readable line runs through it
  else if (T == FORK) {
    rock(p.x - .55, .02 * s, .13, .10, .09, .45);
    rock(p.x, -.03 * s, .16, .13, .10, .45);
    rock(p.x + .55, .02 * s, .10, .08, .08, .5);
    static const double S[][3] = {{-.2, -.2, .011}, {.25, .25, .012}, {.7, .1, .011}};
    for (auto& q : S)
      if (s > 0)
        root(q[0], q[1], q[2], -.85, -.12);
      else
        root(q[0], q[1], q[2], .12, .85);
  } else if (p.wet) {
    const Water& w = p.water;
    const double* b = w.bed;
    auto stone = [&](double u, double off, double q, double sunk) {
      double c = lineAt(p.x + u).c, rx = q * (1 + r() * .4), ry = q * (.50 + r() * .3),
             rz = q * (.8 + r() * .4);
      rock(p.x + u, off * c, rx, ry, rz, sunk);
    };
    if (w.runs) {  // cobbles all along the bed, larger ones at its edges, and none too large in the wheels'
                   // way
      for (int i = 0; i < 46; i++) {
        double t = r() * 2 - 1;
        bool leg = r() < .45;
        double e = (r() - .5) * 2, q = .020 + sq(r()) * .035, h = hyp2(b[0], b[1]), n = b[0] / h,
               m = sign(b[1]) * sign(t);
        if (leg) {
          double off = m * (std::abs(b[1]) + std::pow(r(), 1.6) * 6);
          stone(b[0] * sign(t) + e * b[2] * .95, off, q * 1.7, .45);
        } else
          stone(b[0] * t + e * b[2] * b[1] / h, b[1] * t - e * b[2] * n, std::min(q, .036), .58);
      }
      for (int i = 0; i < 9; i++) {
        double m = i % 2 ? 1 : -1, g = r() < .5 ? -1 : 1, u = b[0] * m + g * b[2] * (1 + r() * .25),
               off = m * sign(b[1]) * (std::max(.62, std::abs(b[1])) + r() * 2.5);
        stone(u, off, .07 + r() * .07, .42);
      }
    } else if (w.kind == Wet::marsh) {
      root(-1.0, .3 * s, .013);
      root(.9, -.2 * s, .012);
      for (int i = 0; i < 4; i++) {
        double u = (r() - .5) * 2, g = r() < .5 ? -1 : 1, off = g * (.5 + r() * .4);
        stone(u, off, .05 + r() * .04, .5);
      }
    } else {
      static const double S[][5] = {{-.6, .42, .10, .06, .08},
                                    {.4, -.45, .13, .08, .1},
                                    {.75, .40, .09, .06, .07},
                                    {-1.05, -.46, .08, .05, .07}};
      for (auto& q : S) {
        double x = p.x + j(q[0]), z = s * j(q[1]);
        rock(x, z, q[2], q[3], q[4], .5);
      }
      root(-1.3, .4 * s, .012);
    }
  } else if (T == CLIMB)
    for (int i = 0; i < 6; i++) {
      double at = -.65 + i * .25 + (r() - .5) * .06, lean = (r() - .5) * .8;
      root(at, lean, (.013 + r() * .005) * std::min(1.35, p.rough));
    }
  else if (T == LOGS)
    for (double at : STAIRS) {
      double x = p.x + at, m = middle(x), y = ground(x, m) - .004, c = lineAt(x).c * .46, l = slant(x) * c,
             h = LINE.tilt * .46;
      p.logs.push_back({{x + l, y + .002 + h, m - c},
                        {x - l, y - .002 - h, m + c},
                        (.0195 + r() * .004) * std::min(1.3, p.rough)});
    }
  else if (k > 1 && r() < .7) {
    double at = j(1.1), lean = (r() - .5) * .8;
    root(at, lean, .012);
  }
  if (k > 1 && !p.wet) {
    double n = 3 + 4.5 * p.rough + r() * 2;
    for (int i = 0; i < n; i++) {
      double q = .8 + r() * .5, h = (.0130 + r() * .0090) * p.rough * (T == LEAN ? .6 : 1),
             x = p.x + (r() - .5) * 3, g = r() < .5 ? -1 : 1, off = g * (.05 + r() * .13);
      rock(x, off, h * 2.1 * q, h, h * 2.1 / q, .30);
    }
  }                               // and single ones in the wheel tracks: a knock now left, now right
  for (int i = 0; i < 20; i++) {  // strewn along both banks, never in the way
    double x = p.x + (r() - .5) * TRAIL::part, g = r() < .5 ? -1 : 1,
           off = g * ((T == FORK ? .82 : .54) + std::pow(r(), 1.5) * .85), q = .018 + std::pow(r(), 3) * .10,
           rx = q * (1 + r() * .5), ry = q * (.55 + r() * .4), rz = q * (.9 + r() * .4);
    rock(x, off, rx, ry, rz, .5);
  }
  return p;
}

static bool inBed(double x, double z, double room) {
  const Part& p = part(partOf(x));
  return p.wet && p.water.runs && bedAt(p.water.bed, x - p.x, z - middle(x)) < p.water.bed[2] + room;
}

/** How far (x, z) is from the middle of the way, metres; more than `enough` is not looked at closely. */
static double aside(double x, double z, double enough = 1.6) {
  double d = 9;
  for (double s = x - enough; s <= x + enough; s += .08) d = std::min(d, hyp2(x - s, z - middle(s)));
  return d;
}

/** Trees of plot c by chance alone. Close ones along the way wherever it turns, and behind them more, to
 * close the view. */
static const std::vector<Tree>& wild(int c) {
  for (auto& p : LINE.wild)
    if (p.first == c) return *p.second;
  Rng r(hash2(c + 5000, (int)LINE.seed) * 4294967296.0);
  const double x0 = TRAIL::back + PLOT::longs * c;
  auto o = std::make_unique<std::vector<Tree>>();
  for (int i = 0; i < 56; i++) {
    double side = r() < .5 ? -1 : 1, x = x0 + r() * PLOT::longs,
           off = i > 41 ? 8 + r() * 10 : 1.3 + std::pow(r(), 1.35) * 7.5, R = .07 + r() * .13,
           z = middle(x) + side * off;
    if (off < 4)
      while (aside(x, z) < CLEAR + R) z += side * .1;
    if (!inBed(x, z, R * 2 + .05)) {
      double l = .7 + r() * .6;
      o->push_back({x, z, R, l, r() < .22});
    }
  }
  LINE.wild.emplace_back(c, std::move(o));
  return *LINE.wild.back().second;
}

/** Trees of plot c. Where one could still look along the way, one more stands in the gap: beside the way,
 * where the line of sight leaves it. Every plot finds its own without asking the others, so any core can do
 * it. */
static const std::vector<Tree>& trees(int c) {
  for (auto& p : LINE.trees)
    if (p.first == c) return *p.second;
  std::vector<Tree> stand;
  for (int k = -2; k < 3; k++) {
    auto& w = wild(c + k);
    stand.insert(stand.end(), w.begin(), w.end());
  }
  Rng r(hash2(c + 7000, (int)LINE.seed) * 4294967296.0);
  const double x0 = TRAIL::back + PLOT::longs * c;
  auto o = std::make_unique<std::vector<Tree>>(wild(c));
  for (double way : {1., -1.})
    for (double a : {0., -4., 4., -2., 2., -6., 6., -1., 1., -3., 3., -5., 5.})
      for (double x = x0 - 13; x < x0 + PLOT::longs + 13; x += std::abs(a) < 5 ? .5 : .8) {
        const double t = std::atan(slant(x)) + a * PI / 180, dx = std::cos(t) * way, dz = std::sin(t) * way,
                     ex = x - 1.7 * dx, ez = middle(x) - 1.7 * dz;
        if ((x0 - ex) * way > FAR_ + 6 && way > 0) continue;
        double far = -1;
        for (double s = NEAR; s < FAR_ + 6; s += .25) {
          double X = ex + dx * s, Z = ez + dz * s;
          if (std::abs(Z - middle(X)) > .9 && aside(X, Z) > CLEAR + .16) {
            far = s + .1;
            break;
          }
        }  // here the line has left the way
        if (far < 0) continue;
        const double X = ex + dx * far, Z = ez + dz * far;
        if (plotOf(X) != c) continue;
        bool open = true;
        for (const Tree& q : stand) {
          double u = (q.x - ex) * dx + (q.z - ez) * dz;
          if (u > .3 && u < FAR_ && std::abs((q.x - ex) * dz - (q.z - ez) * dx) < q.r) {
            open = false;
            break;
          }
        }
        if (!open) continue;
        const double q = far + sq(r()) * std::max(0.0, FAR_ - far) * .7, R = .13 + r() * .08;
        double tx = ex + dx * q, tz = ez + dz * q;
        if (plotOf(tx) != c || aside(tx, tz) < CLEAR + R || inBed(tx, tz, R * 2)) {
          tx = X;
          tz = Z;
        }
        for (int i = 0; i < 12 && inBed(tx, tz, R); i++) {
          tx += dx * .15;
          tz += dz * .15;
        }
        if (plotOf(tx) != c || inBed(tx, tz, R) || aside(tx, tz) < CLEAR + R) continue;
        double l = .7 + r() * .6;
        Tree T{tx, tz, R, l, r() < .22};
        o->push_back(T);
        stand.push_back(T);
      }
  LINE.trees.emplace_back(c, std::move(o));
  return *LINE.trees.back().second;
}

/** How much sun comes through the crowns at a place, 0 to 1. The shaders ask the same picture in the same way
 * (dapple, sunny). */
static double sunlit(double x, double y, double z) {
  const double u = x - SUN.x / SUN.y * y, v = z - SUN.z / SUN.y * y, a = u * .10 + .13, b = v * .10 + .13;
  return smooth(.38, .60,
                (tileAt(0, a, b, 1) + tileAt(0, a, b, 2)) * .3 + tileAt(1, u * .33, v * .33, 1) * .4);
}

/** How much sky each spot of a height grid sees, 0 to 255: sixteen ways round, how high does something stand
 * in the way? */
static void skyRows(const float* h, int w, int d, float cell, uint8_t* out) {
  constexpr int ways = 16, N = 9;
  const int far[N] = {1, 2, 3, 5, 8, 12, 18, 27, 40};
  int di[ways * N], dj[ways * N];
  float inv[ways * N];
  for (int a = 0, k = 0; a < ways; a++)
    for (int f : far) {
      double t = (a + .5 * (f & 1)) / ways * 6.283185307;
      di[k] = iround(std::cos(t) * f);
      dj[k] = iround(std::sin(t) * f);
      inv[k] = 1 / (hyp2(di[k], dj[k]) * cell);
      k++;
    }
  std::vector<float> sum(w), most(w);
  for (int j = 0; j < d; j++) {
    std::fill(sum.begin(), sum.end(), 0.f);
    const float* H = h + j * w;  // a whole row at a time, which the processor does in fours
    for (int a = 0; a < ways; a++) {
      std::fill(most.begin(), most.end(), 0.f);
      for (int f = 0; f < N; f++) {
        const int k = a * N + f, s = di[k];
        const float* Q = h + clampi(j + dj[k], 0, d - 1) * w;
        const float q = inv[k];
        const int i0 = std::max(0, -s), i1 = std::min(w, w - s);
        auto one = [&](int i, int x) { most[i] = std::max(most[i], (Q[x] - H[i] - .0012f) * q); };
        for (int i = 0; i < i0; i++) one(i, 0);
        float* m = most.data();
        for (int i = i0; i < i1; i++) {
          float t = (Q[i + s] - H[i] - .0012f) * q;
          m[i] = t > m[i] ? t : m[i];
        }
        for (int i = i1; i < w; i++) one(i, w - 1);
      }
      for (int i = 0; i < w; i++) sum[i] += 1 / (1 + most[i] * most[i]);
    }
    for (int i = 0; i < w; i++) out[j * w + i] = (uint8_t)(255 * sum[i] / ways + .5f);
  }
}

/** Finds the hollows that rain cannot run out of: let water in from outside, lowest place first, and see how
 * high it must stand to get in. */
static std::vector<Pond> hollows(Plot& P) {
  constexpr int w = PLOT::w, W = w >> 1, D = PLOT::d >> 1, n = W * D;
  const double cell = PLOT::cell;
  std::vector<float> h(n), fill(n);
  std::vector<uint8_t> seen(n), mark(n), id(n);
  std::vector<int> next(n), head(16384, -1);
  const Pool& f = P.ford;
  const double full = f.level + f.rises;
  auto inFord = [&](int c) {
    double x = P.x0 + (c % W) * 2 * cell, z = TRAIL::left + (c / W) * 2 * cell;
    return f.real && x > f.x[0] && x < f.x[1] && std::abs(z) < f.across[1];
  };  // z: from the middle of the way
  auto beside = [&](int c, auto&& go) {
    int i = c % W;
    if (i) go(c - 1);
    if (i < W - 1) go(c + 1);
    if (c >= W) go(c - W);
    if (c + W < n) go(c + W);
  };
  double base = 9;
  for (int j = 0; j < D; j++)
    for (int i = 0; i < W; i++) {
      int o = j * 2 * w + i * 2;
      double l = 9;
      for (int q : {o, o + 1, o + w, o + w + 1}) l = std::min(l, (double)std::max(P.soil[q], P.solid[q]));
      h[j * W + i] = l;
      base = std::min(base, l);
    }
  auto put = [&](int c, double l) {
    fill[c] = l;
    seen[c] = 1;
    int b = clampi(iround((l - base) * 1e4), 0, 16383);
    next[c] = head[b];
    head[b] = c;
  };
  for (int j = 0; j < D; j++)
    for (int i = 0; i < W; i++) {
      int c = j * W + i;
      if (!i || !j || i == W - 1 || j == D - 1)
        put(c, h[c]);
      else if (inFord(c) && h[c] < full)
        put(c, full);
    }
  for (int b = 0; b < 16384; b++)
    while (head[b] >= 0) {
      int c = head[b];
      head[b] = next[c];
      beside(c, [&](int q) {
        if (!seen[q]) put(q, std::max(h[q], fill[c]));
      });
    }
  // each hollow once: its floor, how deep it can get, and how wide it is when it is that deep
  std::vector<Pond> found;
  for (int c = 0; c < n; c++) {
    if (mark[c] || (double)fill[c] - h[c] < .0004) continue;
    Pond p;
    auto& cells = p.cells;
    cells.push_back(c);
    mark[c] = 1;
    for (size_t k = 0; k < cells.size(); k++) {
      int a = cells[k];
      beside(a, [&](int q) {
        if (!mark[q] && (double)fill[q] - h[q] >= .0004 && std::abs((double)fill[q] - fill[a]) < 2e-4) {
          mark[q] = 1;
          cells.push_back(q);
        }
      });
    }
    p.floor = 9;
    for (int a : cells) p.floor = std::min(p.floor, (double)h[a]);
    p.spill = fill[c];
    p.max = std::min(p.spill - p.floor - .0008, .015);
    std::vector<int> under;
    for (int a : cells)
      if (h[a] < p.floor + p.max && fill[a] < 8) under.push_back(a);
    if (p.max < .0026 || under.size() < 14 || (inFord(c) && p.spill <= full + .0005)) continue;
    const double part = 1.0 / under.size();
    p.sun = 0;
    for (int a : under) {
      for (int k = 0; k < 9; k++)
        if (h[a] <= p.floor + p.max * k / 8) p.wide[k] += part;
      p.sun += P.sunny[(a / W) * 2 * w + (a % W) * 2] * part;
    }
    p.size = (int)under.size() * 4;
    p.gain = .75 + .6 * hash2(c, 3);
    found.push_back(std::move(p));
  }
  std::stable_sort(found.begin(), found.end(),
                   [](const Pond& a, const Pond& b) { return a.size * a.max > b.size * b.max; });
  if (found.size() > PLOT::most) found.resize(PLOT::most);
  for (size_t k = 0; k < found.size(); k++) {
    Pond& p = found[k];
    for (int a : p.cells) id[a] = k + 1;
    std::vector<int> edge = p.cells;
    for (int step = 0; step < 2; step++) {
      std::vector<int> more;
      for (int a : edge)
        beside(a, [&](int q) {
          if (!id[q] && h[q] >= p.spill - .0002) {
            id[q] = k + 1;
            more.push_back(q);
          }
        });
      edge = std::move(more);
    }  // and its shore
    double sx = 0, sz = 0;
    for (int a : p.cells) {
      sx += a % W;
      sz += a / W;
    }
    p.id = k + 1;
    p.x = P.x0 + sx / p.cells.size() * 2 * cell;
    p.z = TRAIL::left + sz / p.cells.size() * 2 * cell + middle(p.x);
    p.cells = {};
  }
  for (int j = 0; j < PLOT::d; j++)
    for (int i = 0; i < w; i++) P.pond[j * w + i] = id[(j >> 1) * W + (i >> 1)];
  return found;
}

/** A square average, no slower for a wide one. */
static std::vector<float> soften(const std::vector<float>& a, int r, int W, int d) {
  std::vector<float> t(a.size()), o(a.size());
  const double k = 1.0 / (2 * r + 1);
  for (int j = 0; j < d; j++) {
    double sum = 0;
    const float* R = &a[j * W];
    for (int i = -r; i <= r; i++) sum += R[clampi(i, 0, W - 1)];
    for (int i = 0; i < W; i++) {
      t[j * W + i] = sum * k;
      sum += (double)R[std::min(W - 1, i + r + 1)] - R[std::max(0, i - r)];
    }
  }
  for (int i = 0; i < W; i++) {
    double sum = 0;
    for (int j = -r; j <= r; j++) sum += t[clampi(j, 0, d - 1) * W + i];
    for (int j = 0; j < d; j++) {
      o[j * W + i] = sum * k;
      sum += (double)t[std::min(d - 1, j + r + 1) * W + i] - t[std::max(0, j - r) * W + i];
    }
  }
  return o;
}

std::shared_ptr<Plot> layPlot(double seed, int c) {
  course(seed);
  constexpr int w = PLOT::w, d = PLOT::d, M = 48, W = w + 2 * M, n = W * d;
  const double cell = PLOT::cell, x0 = TRAIL::back + PLOT::longs * c, X0 = x0 - M * cell, z0 = TRAIL::left;
  std::vector<float> soil(n), mud(n), take(n), solid(n, -9.f);
  std::vector<double> sway(W);  // with a little of its neighbours, for what looks round about
  for (int i = 0; i < W; i++) {
    double x = X0 + i * cell, g[3];
    sway[i] = middle(x);
    for (int j = 0; j < d; j++) {
      int o = j * W + i;
      groundAt(x, z0 + j * cell + sway[i], g);
      soil[o] = g[0];
      mud[o] = g[1];
      take[o] = g[2];
    }
  }
  auto stamp = [&](double xa, double xb, double za, double zb, auto&& top) {
    for (int i = std::max(0, ifloor((xa - X0) / cell)), I = std::min(W - 1, iceil((xb - X0) / cell)); i <= I;
         i++) {
      double s = z0 + sway[i];
      for (int j = std::max(0, ifloor((za - s) / cell)), J = std::min(d - 1, iceil((zb - s) / cell)); j <= J;
           j++) {
        double y = top(X0 + i * cell, s + j * cell);
        int o = j * W + i;
        if (y > soil[o] - .004 && y > solid[o]) solid[o] = y;
      }
    }
  };
  auto capsule = [&](V3 a, V3 b, double rad) {
    double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
    if (l2 == 0) l2 = 1e-9;
    stamp(std::min(a.x, b.x) - rad, std::max(a.x, b.x) + rad, std::min(a.z, b.z) - rad,
          std::max(a.z, b.z) + rad, [&](double x, double z) {
            double t = clamp(((x - a.x) * dx + (z - a.z) * dz) / l2),
                   q = rad * rad - sq(x - a.x - dx * t) - sq(z - a.z - dz * t);
            return q > 0 ? lerp(a.y, b.y, t) + std::sqrt(q) : -9;
          });
  };
  auto out = std::make_shared<Plot>();
  Plot& P = *out;
  P.seed = seed;
  P.c = c;
  P.x0 = x0;
  Pool& ford = P.ford;
  for (int k = c * 2 - 1; k < c * 2 + 3; k++) {
    const Part& p = props(k);
    if (p.wet && k >= c * 2 && k < c * 2 + 2) {
      const Water& q = p.water;
      double lo = 1e9, hi = -1e9;
      for (int i = 0; i < 65; i++) {
        double m = middle(p.x + (i / 32.0 - 1) * q.half);
        lo = std::min(lo, m);
        hi = std::max(hi, m);
      }
      ford.real = true;
      ford.name = p.type;
      ford.at = p.x;
      ford.x[0] = p.x - q.half;
      ford.x[1] = p.x + q.half;
      ford.z[0] = lo - q.wide;
      ford.z[1] = hi + q.wide;
      ford.across[0] = -q.wide;
      ford.across[1] = q.wide;
      ford.level = q.level;
      ford.rises = q.rises;
      ford.murk = q.murk;
      ford.deep = q.deep ? q.deep : .05;
      if (q.runs) std::copy(q.bed, q.bed + 4, ford.bed);
    }
    for (const Rock& q : p.rocks) {
      double R = std::max(q.rx, q.rz) * 1.02, C = std::cos(q.yaw), S = std::sin(q.yaw);
      stamp(q.x - R, q.x + R, q.z - R, q.z + R, [&](double x, double z) {
        double dx = x - q.x, dz = z - q.z, a = (dx * C - dz * S) / q.rx, b = (dx * S + dz * C) / q.rz,
               e = 1 - a * a - b * b;
        return e > 0 ? q.y + q.ry * std::sqrt(e) * .97 : -9;
      });
    }
    for (const Root& q : p.roots)
      for (size_t i = 1; i < q.pts.size(); i++) capsule(q.pts[i - 1], q.pts[i], q.r);
    for (const Log& q : p.logs) capsule(q.a, q.b, q.r);
  }
  // how much sky each spot sees, and what the weather will meet there
  std::vector<float> high(n), hard(n);
  for (int o = 0; o < n; o++) {
    high[o] = std::max(soil[o], solid[o]);
    hard[o] = solid[o] > soil[o] ? 1 : 0;
  }
  std::vector<uint8_t> seen(n);
  skyRows(high.data(), W, d, (float)cell, seen.data());
  auto round = soften(soil, 7, W, d), warm = soften(hard, 3, W, d);
  constexpr int N = w * d;
  for (auto* a : {&P.soil, &P.mud, &P.solid, &P.catch_, &P.sunny, &P.soggy}) a->resize(N);
  for (auto* a : {&P.kind, &P.pond, &P.sky}) a->resize(N);
  P.place.resize(N * 4);
  for (int i = 0; i < w; i++) {
    const double x = x0 + i * cell, mid = middle(x);
    for (int j = 0; j < d; j++) {
      const double side = z0 + j * cell, z = side + mid, off = std::abs(side);
      const int q = j * W + i + M, o = j * w + i;
      P.soil[o] = soil[q];
      P.mud[o] = mud[q];
      P.solid[o] = solid[q];
      P.sky[o] = seen[q];
      double k = take[q];
      // bare trodden earth is damper than leaves, mud damper still; hollows stay wet, humps dry first
      const double way = 1 - smooth(.16, .50, off + (tileAt(0, x * .55, z * .55, 1) - .5) * .6),
                   mire = smooth(.0045, .014, mud[q]),
                   low = clamp(((double)round[q] - soil[q]) / .008, -1, 1);
      P.soggy[o] =
          clamp(.12 + .34 * way + .36 * mire + .16 * low + .30 * (tileAt(1, x * .9, z * .9, 1) - .5));
      // snow goes first where the sun falls, where it lies thin, and round stone and wood that hold the
      // warmth
      P.sunny[o] = clamp(sunlit(x, soil[q], z) * .85 + .25 * (1 - k) +
                         .30 * std::min(1.0, warm[q] * 3.0) * (1 - hard[q]));
      if (ford.real && x > ford.x[0] && x < ford.x[1] && off < ford.across[1]) {
        double up = soil[q] - ford.level;
        k *=
            up < -.006
                ? 0
                : lerp(1, lerp(.14, 1, smooth(.001, .036, up)),
                       smooth(0, .2, std::min(std::min(x - ford.x[0], ford.x[1] - x), ford.across[1] - off)));
      }
      P.catch_[o] = k;  // open water keeps none, its banks little
    }
  }
  // trees throw long shadows over the trail, and snow lasts in them
  {
    const double l = hyp2(SUN.x, SUN.z), ux = -SUN.x / l, uz = -SUN.z / l, far = 4 * l / SUN.y;
    for (int t = c - 1; t < c + 2; t++)
      for (const Tree& q : trees(t))
        if (std::abs(q.z - middle(q.x)) < 9)
          for (int i = 0; i < w; i++) {
            const double r = q.r, dx = x0 + i * cell - q.x, s = z0 + sway[i + M],
                         mid = q.z + dx * uz / ux - s,
                         half = (r + .06) / std::abs(ux);  // the strip crosses this column round mid
            for (int j = std::max(0, iceil((mid - half) / cell)),
                     e = std::min(d - 1, ifloor((mid + half) / cell));
                 j <= e; j++) {
              double dz = s + j * cell - q.z, along = dx * ux + dz * uz;
              if (along < 0 || along > far) continue;
              double across = std::abs(dx * uz - dz * ux), soft = .008 + .010 * along;
              P.sunny[j * w + i] *=
                  1 - .9 * smooth(r + soft, r - soft, across) * smooth(far, far * .6, along);
            }
          }
  }
  P.ponds = hollows(P);
  for (int o = 0; o < N; o++) {
    P.kind[o] = iround(P.sunny[o] * (KINDS - 1.0)) * KINDS + iround(P.soggy[o] * (KINDS - 1.0));
    uint8_t* q = &P.place[o * 4];
    q[0] = P.sunny[o] * 255.0 + .5;
    q[1] = P.soggy[o] * 255.0 + .5;
    q[2] = std::min(255.0, P.catch_[o] / 1.4 * 255 + .5);
    q[3] = P.pond[o] ? P.pond[o] + World::slot(c) * PLOT::most : 0;
  }
  P.leaves = strew(P);
  for (int t = c - 1; t < c + 2; t++)
    for (const Tree& q : trees(t))
      if (plotOf(q.x) == c && std::abs(q.z - middle(q.x)) < 3.2)
        P.trunks.push_back({q.x, q.z, q.r * 1.45});  // trunks: with their feet, for whoever runs into them
  P.sunny = {};
  P.soggy = {};
  return out;
}

std::shared_ptr<Far> layFar(double seed, int c) {
  course(seed);
  auto out = std::make_shared<Far>();
  Far& F = *out;
  const double x0 = TRAIL::back + PLOT::longs * c, dx = PLOT::longs / 56;
  constexpr int nx = 56;
  F.seed = seed;
  F.c = c;
  F.x0 = x0;
  std::vector<double> half{0}, zs;
  Rng r(hash2(c + 9000, (int)seed) * 4294967296.0);
  for (double z = 0, s = .11; z < 26;) {
    z += s;
    half.push_back(z);
    if (z > 2.4) s *= 1.06;
  }  // fine by the trail, wider to the sides
  for (size_t i = half.size(); i-- > 1;) zs.push_back(-half[i]);
  zs.insert(zs.end(), half.begin(), half.end());
  const int nz = zs.size();
  std::vector<float> Y((nx + 3) * nz);
  std::vector<double> mids(nx + 3);
  for (int i = 0; i < nx + 3; i++) {
    double x = x0 + (i - 1) * dx;
    mids[i] = middle(x);
    for (int j = 0; j < nz; j++) Y[i * nz + j] = landHeight(x, zs[j] + mids[i]);
  }
  auto& v = F.v;
  v.reserve((nx + 1) * nz * 6);  // the mesh follows the way, too
  for (int i = 0; i <= nx; i++)
    for (int j = 0; j < nz; j++) {
      int o = (i + 1) * nz + j, a = std::max(0, j - 1), b = std::min(nz - 1, j + 1);
      double Z = ((double)Y[(i + 1) * nz + a] - Y[(i + 1) * nz + b]) / (zs[b] - zs[a]),
             X = ((double)Y[o - nz] - Y[o + nz] - (mids[i + 2] - mids[i]) * Z) / (2 * dx),
             l = 1 / std::sqrt(X * X + 1 + Z * Z);
      for (double q : {x0 + i * dx, (double)Y[o], zs[j] + mids[i + 1], X * l, l, Z * l})
        v.push_back((float)q);
    }
  auto quads = [&](int p, int q) {
    size_t from = F.i.size();
    for (int i = 0; i < nx; i += p)
      for (int j = 0; j < nz - 1; j += q) {
        int o = i * nz + j;
        for (int k : {o, o + q, o + p * nz + q, o, o + p * nz + q, o + p * nz}) F.i.push_back(k);
      }
    return (int)(F.i.size() - from);
  };
  F.fine = quads(1, 1);
  F.plain = quads(4, 2);
  std::vector<Rock> stones;
  auto put = [](std::vector<float>& to, std::initializer_list<double> q) {
    for (double d : q) to.push_back((float)d);
  };
  for (int k : {c * 2, c * 2 + 1})
    for (const Rock& q : props(k).rocks) {
      double t = .8 + q.tone * .4;
      stones.push_back(q);
      put(F.rocks[q.kind], {q.x, q.y, q.z, q.yaw, q.rx * 1.02, q.ry * 1.02, q.rz * 1.02, q.tone, t, t, t, 0});
    }
  {
    int k = 0;
    for (const Tree& q : trees(c)) {
      double t = q.light, yaw = r() * TAU, n = r(), C[3] = {.105 * t, .078 * t, .056 * t};
      if (q.birch) {
        C[0] = .42 * t;
        C[1] = .40 * t;
        C[2] = .36 * t;
      }
      put(F.trunk[k++ % 2], {q.x, landHeight(q.x, q.z), q.z, yaw, q.r,
                             std::abs(q.z - middle(q.x)) > 9 ? 1.8 : 1, q.r, n, C[0], C[1], C[2], 0});
    }
  }
  auto dry = [](double x, double y, double m, double z) {
    const Part& p = part(partOf(x));
    return !p.wet || std::abs(x - p.x) > p.water.half ||
           (p.water.runs && bedAt(p.water.bed, x - p.x, z - middle(x)) > p.water.bed[2] + .2) ||
           y > p.water.level + m;
  };
  auto forked = [](double x) { return part(partOf(x)).type == FORK ? .25 : 0; };
  auto free = [&](double x, double z) {
    for (const Rock& q : stones)
      if (sq(q.x - x) + sq(q.z - z) < q.rx * q.rx) return false;
    return true;
  };
  auto tuft = [&](double x, double z, int n, double kind, double s, double m) {
    double y = landHeight(x, z);
    if (!dry(x, y, m, z) || !free(x, z)) return;
    const bool low = kind < 1.5;
    for (int i = 0; i < n; i++) {
      double q = r(), a, b, e;
      if (low) {
        if (q < .75) {
          a = .062 + r() * .04;
          b = .125 + r() * .05;
          e = .024;
        } else {
          a = .20 + r() * .05;
          b = .120 + r() * .03;
          e = .040;
        }
      } else if (q < .62) {
        a = .085 + r() * .05;
        b = .130 + r() * .05;
        e = .030;
      } else if (q < .9) {
        a = .17 + r() * .06;
        b = .150 + r() * .03;
        e = .055;
      } else {
        a = .21;
        b = .150;
        e = .075;
      }
      double X = x + (r() - .5) * .012, Z = z + (r() - .5) * .012, S = s * (.7 + r() * .5),
             yaw = (double)i / n * TAU + r(), t = low ? .85 + r() * .4 : 1.15 + r() * .35,
             u = low ? 1.0 + r() * .5 : .5 + r() * .7;
      put(F.tall, {X, y - .004, Z, S, yaw, t, u, low ? 2. : 3., a, b, e, kind});
    }
  };
  for (int k = 0; k < 44; k++) {
    double x = x0 + r() * PLOT::longs, g = r() < .5 ? -1 : 1,
           z = middle(x) + g * (.78 + std::pow(r(), 1.4) * 2.6);
    int n = (int)(6 + r() * 4);
    tuft(x, z, n, 1, .16 + r() * .14, .03);
  }
  for (int k = 0; k < 262; k++) {
    double x = x0 + r() * PLOT::longs, g = r() < .5 ? -1 : 1,
           z = middle(x) + g * (.52 + std::pow(r(), 1.7) * 2.6 + forked(x));
    tuft(x, z, 3, 2, .05 + r() * .08, .012);
  }
  for (int k : {c * 2, c * 2 + 1}) {
    const Part& p = part(k);
    const Water& w = p.water;
    if (p.wet && w.kind != Wet::deep)
      for (int i = 0, n = w.kind == Wet::marsh ? 90 : 34; i < n; i++) {
        double u = (r() * 2 - 1) * w.half, g = r() < .5 ? -1 : 1,
               off = g * (w.runs ? .5 + std::pow(r(), 1.5) * 4 : .42 + r() * .62), x = p.x + u,
               z = middle(x) + off, up = landHeight(x, z) - w.level;
        if (up > -.018 && up < .05) {
          int m = (int)(4 + r() * 4);
          tuft(x, z, m, 1, .16 + r() * (w.kind == Wet::marsh ? .26 : .14), -.02);
        }
      }
  }  // rushes at the water's edge
  // young trees: a thin stem, and sprays of leaves up along it. Kind 1 and a bit: that bit, times 2.5, is how
  // high above the ground a spray grows
  for (int k = 0; k < 9; k++) {
    double x = x0 + r() * PLOT::longs, g = r() < .5 ? -1 : 1,
           z = middle(x) + g * (.98 + std::pow(r(), 1.3) * 2.4 + forked(x));
    bool fir = r() < .5;
    double H = fir ? .40 + r() * .45 : .55 + r() * .50, s = fir ? .0065 : .0048, y = landHeight(x, z);
    if (!dry(x, y, .05, z) || !free(x, z)) continue;
    {
      double yaw = r() * TAU, n = r();
      put(F.trunk[0], {x, y, z, yaw, s, H * .96 / 9, s, n, .070, .055, .042, 0});
    }
    y -= .004;
    bool gold = r() < .6;
    if (fir)
      for (int j = 0; j < 9; j++) {
        double t = j / 8.0, a = 0;
        int n = 6 - (int)(t * 2.4);
        a = r() * TAU;
        for (int i = 0; i < n; i++) {
          double e = .85 + r() * .35, L = H * lerp(.46, .10, std::pow(t, .85)) * (.85 + r() * .3);
          put(F.tall, {x, y, z, L, a + (double)i / n * TAU, lerp(-.10, .75, t * t), .30 - t * .2, 5, .046 * e,
                       .078 * e, .040 * e, 1.002 + H * lerp(.10, .95, t) / 2.5});
        }
      }
    else
      for (int j = 0; j < 19; j++) {
        double t = j / 18.0, e = .8 + r() * .4, yaw = j * 2.4 + r() * .6, a = .22 + r() * .45,
               b = .20 + r() * .3;
        put(F.tall,
            {x, y, z, H * lerp(.34, .17, t), yaw, a, b, 4, gold ? .30 * e : .115 * e,
             gold ? .165 * e : .155 * e, gold ? .040 * e : .034 * e, 1.002 + H * lerp(.24, .97, t) / 2.5});
      }
  }
  return out;
}
