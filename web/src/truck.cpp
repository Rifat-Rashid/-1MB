// The truck, its tyres, its load and the drive.
#include "sim.h"
using namespace RIG;

const Cargo CARGO[LOAD] = {
    {"crate", {.034, .0215, .029}, .040, -.098, -.034, 0},
    {"cool box", {.031, .0205, .028}, .036, -.098, .034, 0},
    {"tool box", {.036, .0170, .024}, .042, -.018, -.034, 0},
    {"duffel bag", {.040, .0190, .025}, .030, -.014, .032, 0},
    {"fuel can", {.0095, .0245, .020}, .022, .034, -.030, 0},
    {"water can", {.0095, .0245, .020}, .022, .034, .030, 0},
    {"tent roll", {.0165, .0165, .058}, .028, -.098, 0, .044},
    {"lantern", {.0125, .0185, .0125}, .012, -.010, -.030, .0345},
};

// ---- tyres

static const double SIN = std::sin(TAU / TREAD::ring), COS = std::cos(TAU / TREAD::ring);

Tyre::Tyre() {
  std::fill(last, last + BLOCKS, -9);
  std::fill(low, low + BLOCKS, 9.f);
}

void Tyre::clear() {
  for (int b = 0; b < BLOCKS; b++) {
    deep[b] = along[b] = aside[b] = done[b] = 0;
    last[b] = -9;
    low[b] = 9;
  }
  n = 0;
}

/** How far to both sides of straight down (radians) a block could possibly touch: none that stands higher
 * than the highest ground about the wheel does, so those need no asking. */
double Tyre::reach(World& W, V3 C, double ay) {
  if (!W.still || W.ice > .3 || W.skim > .3) return 9;
  if (about.era != W.era || std::abs(C.x - about.x) > .02 || std::abs(C.z - about.z) > .02) {
    about.era = W.era;
    about.x = C.x;
    about.z = C.z;
    const double far = .098, cz = C.z - W.z0 - W.mid(C.x), wide = far * (1 + std::abs(W.lean(C.x)));
    const int w = W.w, i0 = clampi(ifloor((C.x - far - W.x0) / W.cell), 0, w - 1),
              i1 = clampi(iceil((C.x + far - W.x0) / W.cell), 0, w - 1),
              j0 = clampi(ifloor((cz - wide) / W.cell), 0, W.d - 1),
              j1 = clampi(iceil((cz + wide) / W.cell), 0, W.d - 1);
    double top = -99;
    for (int j = j0; j <= j1; j++)
      for (int i = i0; i <= i1; i++) top = std::max(top, W.held(j * w + i));
    about.top = top + .0016;  // and a leaf on it
  }
  const double k = (C.y - about.top - std::abs(ay) * .0177) / TREAD::tall[2];
  return k >= 1 ? 0 : k <= 0 ? 9 : std::acos(k) + .02;
}

/** Which blocks touch, and how hard. C: hub, u f a: the wheel's up, forward and axle, turn: how far it has
 * rolled, lean: where straight down is, side: 1 right, -1 left (that wheel is mounted the other way round).
 */
double Tyre::touch(World& W, V3 C, V3 u, V3 f_, V3 a, double turn_, double lean, double side) {
  using namespace TREAD;
  const double pitch = TAU / ring, wide = std::min(1.40, reach(W, C, a.y));
  double sum = 0, grips = 0, leaves = 0;
  V3 way, mean;
  int count = 0;
  deepest = 0;
  now++;
  turn = turn_;
  up = u;
  const double peak = wide < 1.40 ? about.top : 1e9, sp = side > 0 ? SIN : -SIN;
  for (int r = 0; r < 5; r++) {
    const double R = tall[r], e = side * across[r], shift = (r & 1) * .5,
                 mid = side > 0 ? lean + turn - PI / 2 : 1.5 * PI - turn - lean;
    const int i0 = iceil((mid - wide) / pitch - shift), i1 = ifloor((mid + wide) / pitch - shift);
    const double th = (i0 + shift) * pitch, t = side > 0 ? th + PI / 2 - turn : 1.5 * PI - th - turn;
    double c = std::cos(t) * R, s = std::sin(t) * R, t_;
    for (int i = i0; i <= i1; i++, t_ = c * COS - s * sp, s = s * COS + c * sp,
             c = t_) {  // from one block to the next is always the same turn
      const double y = C.y - u.y * c + f_.y * s + a.y * e;
      if (y >= peak) continue;
      const double x = C.x - u.x * c + f_.x * s + a.x * e, z = C.z - u.z * c + f_.z * s + a.z * e;
      double h = W.probe(x, z);
      const int o = W.cellAt;
      const double leaf = W.leaf[o];
      if (leaf > 0) h += leaf > 3 ? .0015 : leaf * .0005;
      if (h <= y) continue;  // leaves are something to stand on, if not much
      const double gx = -W.slopeX, gz = -W.slopeZ, m = 1 / std::sqrt(gx * gx + 1 + gz * gz),
                   pen = std::min((h - y) * m, most), f = squeeze * pen;
      const int b = ((i % ring) + ring) % ring * 5 + r;
      if (last[b] < now - 1) along[b] = aside[b] = done[b] = 0;  // it has just come down
      if (low[b] > 8) {
        fx[b] = x;
        fz[b] = z;
        low[b] = y;
      } else if (y < low[b])
        low[b] = y;
      lx[b] = x;
      lz[b] = z;
      last[b] = now;
      deep[b] = pen;
      push[b] = f;
      const double mu = W.gripHeld(o);
      hold[b] = mu;
      ids[count++] = b;
      sum += f;
      way = way + V3{gx * m * f, m * f, gz * m * f};
      mean = mean + V3{x * f, y * f, z * f};
      grips += mu * f;
      if (leaf > 0) leaves += f * std::min(1.0, leaf);
      if (pen > deepest) deepest = pen;
    }
  }
  n = count;
  N = sum;
  if (N < 1e-6) {
    leafy = 0;
    return 0;
  }
  grip = grips / N;
  leafy = leaves / N;
  dir = way * (1 / len(way));
  at = mean * (1 / N);
  return N;
}

/** Each block bends as the ground passes at (vl, vt) and lets go once it is bent further than its own grip
 * holds. press: how much harder than at rest. */
void Tyre::drag(double vl, double vt, double press, double dt) {
  using namespace TREAD;
  Fl = Ft = 0;
  double slip = 0;
  for (int k = 0; k < n; k++) {
    const int b = ids[k];
    along[b] += vl * dt;
    aside[b] += vt * dt;
    double fl = -(bend * along[b] + TREAD::damp * vl), ft = -(bend * aside[b] + TREAD::damp * vt);
    const double F = std::sqrt(fl * fl + ft * ft), limit = (double)hold[b] * push[b] * press;
    if (F > limit) {
      const double q = limit / F;
      fl *= q;
      ft *= q;
      along[b] = clamp(-fl / bend, -.012, .012);
      aside[b] = clamp(-ft / bend, -.012, .012);
      slip += push[b];
    }
    Fl += fl;
    Ft += ft;
  }
  slid = N > 0 ? slip / N : 0;
}

/** All that touch bent alike, so that together they hold (Fl, Ft): for a wheel that a hand keeps in its
 * place. */
void Tyre::share(double l_, double t_) {
  const double k = -1 / (TREAD::bend * std::max(1, n)), l = clamp(l_ * k, -.012, .012),
               t = clamp(t_ * k, -.012, .012);
  for (int i = 0; i < n; i++) {
    along[ids[i]] = l;
    aside[ids[i]] = t;
  }
  slid = 0;
}

/** Where block b of wheel w is now. The same sum as in touch. */
V3 Tyre::spot(int b, const Wheel& w) const {
  const int r = b % 5;
  const double R = TREAD::tall[r], th = angle(b / 5, r),
               t = w.side > 0 ? th + PI / 2 - turn : 1.5 * PI - th - turn;
  return w.c - up * (std::cos(t) * R) + w.f * (std::sin(t) * R) + w.a * (w.side * TREAD::across[r]);
}

/** Those off the ground spring back. Once a picture is enough. */
void Tyre::rest(double dt) {
  const double k = std::exp(-dt * TREAD::spring);
  for (int b = 0; b < BLOCKS; b++)
    if (last[b] < now) {
      deep[b] *= k;
      along[b] *= k;
      aside[b] *= k;
    }
}

// ---- bodies

void Body::turn() {
  const double x = q[0], y = q[1], z = q[2], s = q[3];
  R[0] = 1 - 2 * (y * y + z * z);
  R[1] = 2 * (x * y + z * s);
  R[2] = 2 * (x * z - y * s);
  R[3] = 2 * (x * y - z * s);
  R[4] = 1 - 2 * (x * x + z * z);
  R[5] = 2 * (y * z + x * s);
  R[6] = 2 * (x * z + y * s);
  R[7] = 2 * (y * z - x * s);
  R[8] = 1 - 2 * (x * x + y * y);
}

void Body::spin(double dt, double drag) {
  const double k = 1 / (1 + drag * dt), h = dt / 2;
  for (int a = 0; a < 3; a++) {
    const V3 A{R[a * 3], R[a * 3 + 1], R[a * 3 + 2]};
    w = w + A * (dot(T, A) / I[a] * dt);
  }
  for (int a = 0; a < 3; a++) w[a] = clamp(w[a] * k, -60, 60);
  const double x = q[0], y = q[1], z = q[2], s = q[3];
  q[0] += h * (w.x * s + w.y * z - w.z * y);
  q[1] += h * (w.y * s + w.z * x - w.x * z);
  q[2] += h * (w.z * s + w.x * y - w.y * x);
  q[3] += h * (-w.x * x - w.y * y - w.z * z);
  const double l = 1 / std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  for (double& c : q) c *= l;
  turn();
  T = {};
}

static V3 inertiaOf(const Cargo& c) {
  const double k = c.kg / 3, m = c.kg * 1.4e-4;
  const V3 h = c.half;
  return {std::max(k * (h.y * h.y + h.z * h.z), m), std::max(k * (h.x * h.x + h.z * h.z), m),
          std::max(k * (h.x * h.x + h.y * h.y), m)};
}

Item::Item(int i) : Body(CARGO[i].kg, inertiaOf(CARGO[i])), c(&CARGO[i]), id(i), rad(len(CARGO[i].half)) {
  // corners, and more along the edges, so that two long things laid crosswise feel each other
  auto line = [](double h) {
    const int n = std::max(1, iround(h / .014));
    std::vector<double> o;
    for (int k = 0; k <= n; k++) o.push_back(-h + 2 * h * k / n);
    return o;
  };
  const V3 h = c->half;
  auto put = [&](double x, double y, double z) {
    for (const V3& p : pts)
      if (std::abs(p.x - x) < 5e-6 && std::abs(p.y - y) < 5e-6 && std::abs(p.z - z) < 5e-6) return;
    pts.push_back({x, y, z});
  };
  for (int s : {-1, 1})
    for (int t : {-1, 1}) {
      for (double x : line(h.x)) put(x, s * h.y, t * h.z);
      for (double y : line(h.y)) put(s * h.x, y, t * h.z);
      for (double z : line(h.z)) put(s * h.x, t * h.y, z);
    }
  held.resize(pts.size());
}

// ---- truck

// where the shell can touch the ground
static const V3 HULL[] = {{.225, .098, -.07},  {.225, .098, .07},  {.225, .098, 0},     {.215, .155, -.07},
                          {.215, .155, .07},   {-.225, .1, -.07},  {-.225, .1, .07},    {-.23, .15, 0},
                          {0, .072, -.04},     {0, .072, .04},     {.08, .072, 0},      {-.08, .072, 0},
                          {0, .088, -.082},    {0, .088, .082},    {.07, .088, -.082},  {.07, .088, .082},
                          {-.07, .088, -.082}, {-.07, .088, .082}, {.05, .21, -.068},   {.05, .21, .068},
                          {-.21, .21, -.068},  {-.21, .21, .068},  {.045, .238, -.075}, {.045, .238, .075},
                          {-.19, .238, -.075}, {-.19, .238, .075}, {.15, .058, 0},      {-.15, .058, 0}};

Truck::Truck(World& W) : world(W), body(sprung, inertia) {
  int n = 0;
  for (bool front : {true, false})
    for (int side : {-1, 1}) {
      Wheel& w = wheels[n++];
      w.front = front;
      w.side = side;
      w.x = front ? base : -base;
      w.z = side * track;
    }
  const double cx = (rackX[0] + rackX[1]) / 2, hx = (rackX[1] - rackX[0]) / 2,
               ry = rackFloor + rackRail / 2 - .002, hy = rackRail / 2 + .002;
  const Box all[6] = {{{-.080, .1890, 0}, {.142, .0345, .078}},
                      {{0, .126, 0}, {.224, .034, .080}},
                      {{cx, ry, -rackZ - .007}, {hx + .010, hy, .006}},
                      {{cx, ry, rackZ + .007}, {hx + .010, hy, .006}},
                      {{rackX[0] - .007, ry, 0}, {.006, hy, rackZ + .010}},
                      {{rackX[1] + .007, ry, 0}, {.006, hy, rackZ + .010}}};
  for (int i = 0; i < 6; i++) {
    boxes[i] = all[i];
    boxes[i].rad = len(all[i].h);
  }
  for (int i = 0; i < LOAD; i++) items.emplace_back(i);
  for (Item& it : items) near.push_back(&it);
  for (int i = 0; i < 3; i++) ropes[i].x = straps[i];
  put(TRAIL::start, 0);
}

/** Sets the truck down, upright. Load that is still aboard is packed again. */
void Truck::put(double x, double z, double yaw) {
  Body& b = body;
  World& W = world;
  const double C = std::cos(yaw), S = std::sin(yaw);
  auto h = [&](double a, double d) { return W.height(x + a * C + d * S, z - a * S + d * C); };
  const double fr = (h(.15, -.095) + h(.15, .095)) / 2, re = (h(-.15, -.095) + h(-.15, .095)) / 2,
               le = (h(.15, -.095) + h(-.15, -.095)) / 2, ri = (h(.15, .095) + h(-.15, .095)) / 2;
  b.q = qmul(qmul(qaxis(0, 1, 0, yaw), qaxis(0, 0, 1, std::atan2(fr - re, .30))),
             qaxis(1, 0, 0, std::atan2(le - ri, .19)));
  b.v = b.w = b.F = b.T = {};
  b.turn();
  const double at = std::max((fr + re) / 2, W.height(x, z) - .03) + .004;
  b.p = V3{x, at, z} + b.Y() * cg.y + b.X() * cg.x;
  for (Wheel& w : wheels) {
    w.s = w.u = w.spin = w.zl = w.zt = w.bull = 0;
    w.pinned = false;
    w.tyre.clear();
  }
  speed = steer = 0;
  for (Item& it : items)
    if (!it.gone) {
      it.p = model(it.c->x, rackFloor + it.c->on + it.c->half.y + .0003, it.c->z);
      it.q = b.q;
      it.v = it.w = it.F = it.T = {};
      it.turn();
      it.away = 0;
      for (auto& k : it.held) k.id = -1;
    }
  for (Rope& r : ropes) {
    r.rest = span(r) - tie / 150;
    r.pull = 0;
  }
}

void Truck::fresh(double x) {
  near.clear();
  for (Item& it : items) {
    it.gone = false;
    it.where = "";
    it.slip = 0;
    near.push_back(&it);
  }
  for (Wheel& w : wheels) {
    w.dirt = .35;
    w.white = 0;
  }
  held = false;
  put(x, middle(x), -std::atan(slant(x)));
}

/** The ground moves on (World::follow): what fell off and lies where there is no ground any more is out of
 * the game. */
void Truck::leave() {
  near.clear();
  for (Item& i : items)
    if (!i.gone || i.p.x > world.x0 + .3) near.push_back(&i);
}

/** What a ray from the eye meets first: how far along it, or -1. pad makes everything a little bigger, for
 * fingers. */
double Truck::hit(V3 eye, V3 dir, double pad) const {
  double best = -1;
  auto box = [&](V3 c, const double* R, V3 h) {
    const V3 d = c - eye;
    double close = 0, far = 1e9;
    for (int a = 0; a < 3; a++) {
      const V3 A{R[a * 3], R[a * 3 + 1], R[a * 3 + 2]};
      const double e = dot(A, d), f = dot(A, dir), k = h[a] + pad;
      if (std::abs(f) < 1e-9) {
        if (std::abs(e) > k) return;
        continue;
      }
      const double s = sign(f) * k;
      close = std::max(close, (e - s) / f);
      far = std::min(far, (e + s) / f);
    }
    if (close <= far && (best < 0 || close < best)) best = close;
  };
  for (const Box& k : boxes) box(model(k.c.x, k.c.y, k.c.z), body.R, k.h);
  for (const Wheel& w : wheels) box(w.c, body.R, {wheelR, wheelR, wheelW / 2});
  for (const Item& it : items)
    if (!it.gone) box(it.p, it.R, it.c->half);
  return best;
}

/** Takes hold at a point of the world. Whoever holds then moves hand.off, how far the hand has gone from
 * there; letting go is held = false. */
void Truck::grab(V3 P) {
  const V3 d = P - body.p;
  hand = {};
  hand.at = {dot(body.X(), d), dot(body.Y(), d), dot(body.Z(), d)};
  hand.from = P;
  hand.least = 1e9;
  for (int i = 0; i < 4; i++) {
    hand.rest[i] = wheels[i].s;
    hand.least = std::min(hand.least, wheels[i].load);
  }
  held = true;
}

void Truck::pulled(double dt) {
  Body& b = body;
  const V3 P = b.point(hand.at.x, hand.at.y, hand.at.z), w = b.w;
  const double* R = b.R;
  if (!rocked()) {  // lying down: a spring to where the hand is, strong enough to lift it, and a turn of the
                    // wrist toward upright
    const V3 v = b.v + cross(w, P - b.p), F = (hand.from + hand.off - P) * freePull - v * freeEase;
    const double l = len(F);
    b.force(F * (l > freeMost ? freeMost / l : 1), P);
    b.T = b.T - w * freeSteady;
    const double s = hyp(R[3], R[5]), t = freeRight / std::max(s, .5),
                 flip = s < .2 && R[4] < 0 ? freeRight * (R[5] > 0 ? -1 : 1) : 0;
    b.T = b.T + V3{flip * R[0] - t * R[5], flip * R[1], flip * R[2] + t * R[3]};
    for (double& r : hand.rest) r = 0;
    return;
  }
  // the pull that would bring the held point to the hand, along the axes of the four wheels, from how stiff
  // springs, tyres and the weight up there are together against roll, pitch and lift
  const double x = hand.at.x + cg.x, y = std::max(.10, hand.at.y + cg.y), z = hand.at.z,
               Kr = 2.45 * spring * track * track, Kp = 3.1 * spring * base * base, Kh = 3.4 * spring;
  const V3 X = norm(b.X() + b.Y() * nod), Z = norm(b.Z() + b.Y() * cant), Y = cross(Z, X), o = hand.off;
  double fx = Kp / (y * y) * dot(o, X), fy = dot(o, Y) / (1 / Kh + z * z / Kr + x * x / Kp),
         fz = Kr / (y * y) * dot(o, Z), roll = y * fz - z * fy, pitch = x * fy - y * fx;
  // how far that would go, against how far it may
  auto lift = [&](int i) { return fy / Kh + pitch / Kp * wheels[i].x - roll / Kr * wheels[i].z; };
  double d = std::max(
      {std::abs(roll / Kr) / handRoll, std::abs(pitch / Kp) / handPitch, std::abs(fy / Kh) / handHeave});
  for (int i = 0; i < 4; i++) {
    const double t = lift(i), room = t > 0 ? hand.rest[i] - down - .004 : RIG::up - .004 - hand.rest[i];
    d = std::max(d, std::abs(t) / std::max(.004, room));
  }
  // on a slope one wheel carries little to begin with: the nearer the lightest is to leaving the ground, the
  // less the hand pulls
  double light = 1e9, grip = 0;
  for (const Wheel& c : wheels) {
    light = std::min(light, c.load);
    grip += c.grip * c.load;
  }
  hand.least += (light - hand.least) * std::min(1.0, dt / .012);
  hand.gives = clamp(hand.gives + dt * (hand.least < handKeep ? -14 * (handKeep - hand.least) : 1.2), .3, 1);
  const double k = hand.gives / std::pow(1 + sq(sq(d)), .25);
  fx *= k;
  fy *= k;
  fz *= k;
  roll *= k;
  pitch *= k;
  for (int i = 0; i < 4; i++)
    hand.rest[i] += (clamp(wheels[i].s + lift(i), down, RIG::up) - hand.rest[i]) * std::min(1.0, dt / .35);
  // sideways the tyres get only what they hold with ease on this ground, the rest of the pull just leans the
  // shell
  double l = hyp(fx, fz);
  if (l == 0) l = 1;
  const double q = std::min({1.0, handLost / l, .4 * grip / (1 + std::abs(x) / base) / l}), gx = fx * q,
               gz = fz * q, tx = y * (fz - gz) - handEase[0] * dot(w, X),
               tz = -y * (fx - gx) - handEase[1] * dot(w, Z), ty = -handEase[3] * dot(w, Y);
  b.force(X * gx + Y * fy + Z * gz, P);
  b.F.y -= handEase[2] * b.v.y;
  b.T = b.T + X * tx + Y * ty + Z * tz;
}

/** One picture's worth of time. Fixed small steps inside; the rest is kept for the next call. */
void Truck::go(double dt) {
  left = std::min(left + dt, .1);
  knocks.clear();
  shake = 0;
  for (Wheel& w : wheels) w.mudded = w.snowed = 0;
  int n = 0;
  world.hold();
  while (left >= step) {
    tick(step);
    left -= step;
    n++;
  }
  world.free();
  if (n) {
    sink(n * step);
    for (Wheel& w : wheels) w.tyre.rest(n * step);
  }
  // the aerial swings after the body
  const V3 v = body.v;
  const double t = std::min(dt, .03), q = std::max(t, .004);
  if (!moved) {
    was = v;
    moved = true;
  }
  const double ax = (v.x - was.x) / q, az = (v.z - was.z) / q;
  was = v;
  auto swing = [&](double& h, double& vel, double a, double lean) {
    vel += (-190 * h - 2.2 * vel - clamp(a, -14, 14) * .32 - lean * 3) * t;
    h = clamp(h + vel * t, -.12, .12);
  };
  swing(whip.x, whip.vx, ax, -body.R[3]);
  swing(whip.z, whip.vz, az, -body.R[5]);
}

void Truck::tick(double dt) {
  Body& b = body;
  World& W = world;
  const double* R = b.R;
  const V3 up = b.Y(), Rx = b.X(), Rz = b.Z();
  const double want = sign(ask.go) * std::pow(std::abs(ask.go), feel) * (ask.go > 0 ? top : back) *
                      (held ? .5 : 1),
               pace = std::abs(speed);
  const bool push = want * speed >= 0 && std::abs(want) > pace;
  speed = approach(speed, want,
                   dt * (push ? held ? 1.5 : lerp(snap, ease, std::pow(clamp(pace / top), .7)) : stop));
  // the gears have some slack: when the pull changes sides the motor turns free for a moment, then they meet
  // with a knock
  {
    const double way = push ? sign(want) : pace > .05 ? -sign(speed) : 0;
    if (way && way != mesh) {
      mesh = way;
      slack = lash;
    }
    slack = std::max(0.0, slack - dt);
    knock = slack > 0 ? 1 : std::max(0.0, knock - dt / .07);
  }
  const double along = dot(b.v, Rx),
               full = std::min(lock, std::atan(corner * 2 * base / (along * along + .01)));
  steer = approach(steer, ask.side * full, dt * servo);
  double alongUp = 0;
  drive = 0;
  const bool parked = want == 0 && speed == 0;
  glue = R[4] < .7 ? 0 : rocked() ? 1 : std::max(0.0, glue - dt / .8);
  // the axles turn against the shell about points on the ground, so a wheel stays where it stands while the
  // shell leans over it
  Wheel* S = wheels;
  nod = (S[0].s + S[1].s - S[2].s - S[3].s) / (4 * base);
  const double tilts[2] = {(S[1].s - S[0].s) / (2 * track), (S[3].s - S[2].s) / (2 * track)};
  cant = (tilts[0] + tilts[1]) / 2;
  V3 flat;  // forces across the springs move the wheels too, those along them only the shell

  for (int i = 0; i < 4; i++) {
    Wheel& w = wheels[i];
    const double tilt = tilts[i >> 1], d = w.front ? steer : 0;
    w.out = w.z * (std::sqrt(1 - tilt * tilt) - 1) - hub * tilt;
    w.fore = w.x * (std::sqrt(1 - nod * nod) - 1) - hub * nod;
    const V3 C = model(w.x + w.fore, hub + w.s, w.z + w.out);
    const double cd = std::cos(d), sd = std::sin(d);
    V3 a = Rx * -sd + up * tilt + Rz * cd;
    a = a * (1 / len(a));
    V3 f = Rx * cd + Rz * sd;
    f = f - a * dot(f, a);
    f = f * (1 / len(f));
    const V3 u = cross(a, f);
    const double lean = std::atan2(-f.y, u.y);
    w.c = C;
    w.f = f;
    w.a = a;
    // the soft tyre: 150 blocks, each on its own bit of ground
    Tyre& tyre = w.tyre;
    const double N = tyre.touch(W, C, u, f, a, w.roll - nod, lean, w.side);
    const V3 n = tyre.dir, p = tyre.at;
    w.squash = tyre.deepest;
    w.leafy = tyre.leafy;
    const double vu = dot(b.v + cross(b.w, C - b.p), up), ds = w.u - vu;
    double Fs = 5.35 + spring * w.s + damp * ds;
    if (w.s > RIG::up) Fs += 5000 * (w.s - RIG::up) + 12 * std::max(0.0, ds);
    if (w.s < down) Fs += 5000 * (w.s - down) + 12 * std::min(0.0, ds);
    double hold = 0;
    // held, and for a moment after: a wheel that its spring would pluck off the ground is kept down
    if (glue > 0) {
      const double need = 1.6 - Fs - unsprung * g * up.y;
      if (need > 0 && C.y - wheelR - W.height(C.x, C.z) < .012)
        w.u -= std::min(need, 30.0) * glue / unsprung * dt;
    }
    w.load = N;
    if (N > 1e-6) {
      const V3 r = p - b.p, v = b.v + cross(b.w, r) + u * ds;
      const double vn = dot(v, n), Nn = std::max(0.0, N - tyreC * vn);
      // what is it standing on?
      const int cell = W.at(p.x, p.z);
      const double level = W.waterAt(p.x, p.z);
      const bool iced = W.frozen > .55 && level > W.soil[cell] + .004;
      const int kind = W.kind[cell];
      const double fell = (double)W.fell[kind] * W.catch_[cell],
                   rolled = std::min(fell, (double)W.pack[cell]), loose = clamp((fell - rolled) / .012),
                   packed = clamp(rolled / .008) * (1 - loose);
      const double muddy = W.solid[cell] > W.soil[cell] ? 0 : clamp((W.mud[cell] - .003) / .012);
      w.damp = W.damp[kind];
      double mu = tyre.grip;
      const double firmer = parked ? 1 + 3 * glue : 1;
      if (firmer > 1) mu = std::max(mu, 4 * glue);  // whoever holds it also keeps it from slipping away
      w.ground = iced                           ? ICE
                 : loose + packed > .4          ? SNOW
                 : muddy > .35                  ? MUD
                 : W.solid[cell] > W.soil[cell] ? STONE
                                                : SOIL;
      w.grip = mu;
      // tangents, and a brush that bends before it slides: that is what lets the truck stand on a slope
      V3 t = f - n * dot(f, n);
      t = t * (1 / len(t));
      const V3 s = cross(n, t);
      const double vl = dot(v, t) - w.spin * wheelR, vt = dot(v, s);
      // held, the foot of the wheel is pinned to a place; adding up speeds would let it creep a little with
      // every swing
      const double e = wheelR / std::sqrt(1 - a.y * a.y);
      const V3 q{C.x + a.x * a.y * e, C.y - (1 - a.y * a.y) * e, C.z + a.z * a.y * e};
      const bool pin = firmer > 1 && w.pinned;  // the lowest point of the rim
      if (pin) {
        const V3 D = q - w.pin;
        w.zl = dot(D, t);
        w.zt = dot(D, s);
      } else {
        w.zl += vl * dt;
        w.zt += vt * dt;
      }
      const double kt = 900 * firmer;
      double Fl, Ft;
      bool stays = false;
      if (firmer > 1) {  // a hand has the truck: the tyre holds as one piece
        Fl = -(kt * w.zl + 9 * firmer * vl);
        Ft = -(kt * w.zt + 9 * firmer * vt);
        const double F = hyp(Fl, Ft), most = mu * Nn;
        stays = F <= most;
        if (!stays) {
          const double k = most / F;
          Fl *= k;
          Ft *= k;
          w.zl = clamp(-Fl / kt, -.02, .02);
          w.zt = clamp(-Ft / kt, -.02, .02);
        }
        tyre.share(Fl, Ft);
        w.slip = std::abs(vl);
        if (!(pin && stays)) w.pin = q - t * w.zl - s * w.zt;
        w.pinned = true;
      } else {
        tyre.drag(vl, vt, Nn / N, dt);
        Fl = tyre.Fl;
        Ft = tyre.Ft;
        w.zl = clamp(-Fl / kt, -.02, .02);
        w.zt = clamp(-Ft / kt, -.02, .02);
        w.slip = std::abs(vl) * (.25 + .75 * tyre.slid);
        w.pinned = false;
      }
      hold = Fl;
      w.drag = .018 + .10 * muddy + .10 * loose * clamp(fell / DEEPEST);
      // springs along the shell's up, everything else straight into the shell
      const V3 G = n * Nn + t * Fl + s * Ft;
      const double fu = dot(G, up);
      const V3 E = G - up * fu;
      flat = flat + E;
      b.T = b.T + cross(r, E);
      w.u += (fu - Fs) / unsprung * dt;
    } else {
      w.u -= Fs / unsprung * dt;
      if (!parked || !glue) w.zl = w.zt = 0;
      w.slip = 0;
      w.drag = .01;
    }
    w.u -= g * up.y * dt;
    w.s = clamp(w.s + (w.u - vu) * dt, down - .008, RIG::up + .008);
    b.T = b.T + cross(C - b.p, up * Fs);
    alongUp += Fs;
    // motor, brake, rolling and wading
    const double level = W.waterAt(C.x, C.z),
                 dip = W.frozen < .5 ? clamp(level - (C.y - wheelR), 0, 2 * wheelR) : 0,
                 under = clamp(dip / (wheelR * 1.4));
    w.wet = under;
    const double turn = std::abs(w.spin), most = (held ? .42 : stall) * (slack > 0 ? .1 : 1 + kick * knock),
                 pull = most * std::max(0.0, 1 - turn / RIG::free) *
                        (1 + cog * std::sin(w.roll * 9) * std::exp(-turn / 9)),
                 lacks = speed / wheelR - w.spin;
    w.haul = want && !held && w.load > .3
                 ? clamp(w.haul + (std::abs(lacks) < 4 ? lacks * dt * .9 : 0), -.35, .35)
                 : 0;
    const double miss = firm * lacks + w.haul,
                 torque = miss * w.spin >= 0 ? clamp(miss, -pull, pull) : clamp(miss, -most, most),
                 roll = (w.drag * N + under * under * 1.8) * wheelR * clamp(w.spin * .6, -1, 1);
    w.spin += (torque - hold * wheelR - roll) / 3.0e-4 * dt;
    if (parked) w.spin = 0;
    w.roll += w.spin * dt;
    drive += std::abs(torque);  // switched off, the motor holds
    if (dip > 0) {  // the part of the wheel that is under water: it is lifted by the water it takes the place
                    // of, held back by the water it has to shove away, and its tread paddles
      const double A = wheelR,
                   V = (A * A * std::acos((A - dip) / A) -
                        (A - dip) * std::sqrt(std::max(0.0, 2 * A * dip - dip * dip))) *
                       wheelW * wadeAir,
                   lift = 1000 * g * V;
      const V2 run = W.flow(C.x, C.z);
      const double wx = b.v.x - run.x, wz = b.v.z - run.y, sp = hyp(wx, wz),
                   k = 500 * wadeWheel * wheelW * dip * sp + .18 * under,
                   s = w.spin * wheelR - (b.v.x * f.x + b.v.z * f.z),
                   row = 500 * 1.1 * 6e-4 * under * s * std::abs(s);
      const double fu = lift * up.y;
      w.u += fu / unsprung * dt;
      flat.x -= wx * k + up.x * fu - row * f.x;
      flat.y += lift - up.y * fu - b.v.y * .5 * under;
      flat.z -= wz * k + up.z * fu - row * f.z;
      w.spin -= clamp(row * wheelR / 3.0e-4 * dt, -2, 2);
    }
    if (w.bull > .01) {
      const double sp = hyp(b.v.x, b.v.z), k = w.bull * clamp(sp * 12) / (sp + 1e-4);
      flat.x -= b.v.x * k;
      flat.z -= b.v.z * k;
    }  // mud that is being shoved along pushes back
  }

  // the shell itself on stones and ground
  for (const V3& m : HULL) {
    const V3 P = model(m.x, m.y, m.z);
    const double h = W.probe(P.x, P.z);
    if (h <= P.y) continue;
    const V3 r = P - b.p, v = b.v + cross(b.w, r);
    const double sx = (W.height(P.x - .008, P.z) - W.height(P.x + .008, P.z)) / .016,
                 sz = (W.height(P.x, P.z - .008) - W.height(P.x, P.z + .008)) / .016, m1 = 1 / hyp(sx, 1, sz);
    const V3 n{sx * m1, m1, sz * m1};
    const double vn = dot(v, n), f = std::max(0.0, 2200 * std::min((h - P.y) * m1, .02) - 14 * vn);
    const V3 t = v - n * vn;
    const double tv = len(t) + 1e-6, q = std::min(.34 * f, 26 * tv) / tv;
    if (vn < -.18) knocks.push_back({true, -vn});
    const V3 F = n * f - t * q;
    const double fu = dot(F, up);
    alongUp += fu;
    flat = flat + F - up * fu;
    b.T = b.T + cross(r, F);
  }
  wade();
  load(dt);
  if (held) pulled(dt);
  {
    const double fu = dot(b.F, up);
    alongUp += fu;
    flat = flat + b.F - up * fu;
    b.F = {};
  }
  // a soft hedge at the edge of the grid
  {
    const double m = W.lean(b.p.x), c = 1 / std::sqrt(1 + m * m), off = (b.p.z - W.mid(b.p.x)) * c,
                 over = std::abs(off) - .95;
    if (over > 0) {
      const double F = sign(off) * over * 260 + (b.v.z - b.v.x * m) * c * 6;
      flat.x += F * m * c;
      flat.z -= F * c;
    }
    const double B = W.back(), E = W.front();
    if (b.p.x < B) flat.x += (B - b.p.x) * 260 - b.v.x * 6;
    if (b.p.x > E) flat.x -= (b.p.x - E) * 260 + b.v.x * 6;
  }
  // trunks are hard: three discs along the shell press against them
  for (const Trunk& t : W.trunks) {
    if (std::abs(t.x - b.p.x) > t.r + .3 || std::abs(t.z - b.p.z) > t.r + .3) continue;
    for (double at : {.12, 0., -.12}) {
      const double rx = at * R[0], rz = at * R[2], dx = b.p.x + rx - t.x, dz = b.p.z + rz - t.z;
      double l = hyp2(dx, dz);
      if (l == 0) l = 1e-6;
      const double deep = t.r + RIG::wide - l;
      if (deep <= 0) continue;
      const double nx = dx / l, nz = dz / l, vn = (b.v.x + b.w.y * rz) * nx + (b.v.z - b.w.y * rx) * nz,
                   F = std::max(0.0, 1500 * deep - 14 * vn);
      flat.x += F * nx;
      flat.z += F * nz;
      b.T = b.T + cross({rx, 0, rz}, {F * nx, 0, F * nz});
    }
  }
  V3 acc = flat * (1 / (sprung + 4 * unsprung)) + up * (alongUp / sprung);
  acc.y -= g;
  b.v = b.v + acc * dt;
  b.p = b.p + b.v * dt;
  shake = std::max(shake, len(acc));
  b.spin(dt, 1.2);
}

/** The shell in deep water. It leaks, so it floats with only part of its room. */
void Truck::wade() {
  Body& b = body;
  World& W = world;
  if (W.waterAt(b.p.x, b.p.z) < b.p.y - .16) return;
  for (double x : {-.165, -.055, .055, .165})
    for (double z : {-.042, .042}) {
      const V3 P = model(x, .115, z);
      const double level = W.waterAt(P.x, P.z);
      if (level < -8 || W.frozen > .5) continue;
      const double s = clamp((level - P.y) / .088 + .5);
      if (s <= 0) continue;
      const V2 run = W.flow(P.x, P.z);
      const V3 v = b.v - V3{run.x, 0, run.y} + cross(b.w, P - b.p);
      const double k = s * (500 * wadeShell * .0040 * len(v) + .35),
                   lift = 1000 * g * .11 * .084 * .088 * s * wadeLeak;
      b.force({-v.x * k, lift - v.y * k * 2, -v.z * k}, P);
    }
}

/** A piece of the load in the water: eight corners, each lifted by what it takes the place of. */
void Truck::bob(Item& it) {
  World& W = world;
  const double level = W.waterAt(it.p.x, it.p.z);
  if (level < it.p.y - it.rad || W.frozen > .5) return;
  const V2 run = W.flow(it.p.x, it.p.z);
  const V3 h = it.c->half;
  const double* R = it.R;
  const double V = h.x * h.y * h.z,
               tall = .5 * (std::abs(R[1]) * h.x + std::abs(R[4]) * h.y + std::abs(R[7]) * h.z);
  it.wet = true;
  for (int c = 0; c < 8; c++) {
    const V3 P = it.point((c & 1 ? .5 : -.5) * h.x, (c & 2 ? .5 : -.5) * h.y, (c & 4 ? .5 : -.5) * h.z),
             r = P - it.p;
    const double s = clamp((level - it.p.y - r.y) / (2 * tall) + .5);
    if (s <= 0) continue;
    const V3 v = it.v - V3{run.x, 0, run.y} + cross(it.w, r);
    const double k = s * (.03 + .25 * len(v));
    it.force({-v.x * k, 1000 * g * V * s * .85 - v.y * k * 1.6, -v.z * k}, P);
  }
}

/** Length of a strap laid tightly over whatever stands under it. Leaves its line in r.line: (z, y, item) in
 * model coordinates. */
double Truck::span(Rope& r) {
  const Body& b = body;
  const double hz = hook[0], hy = hook[1];
  auto& pts = r.pts;
  pts.clear();
  const V3 X = b.X(), Y = b.Y(), Z = b.Z();
  for (Item& it : items) {
    if (it.gone) continue;
    const V3 D = it.p - b.p;
    const double cx = dot(X, D) + cg.x, cy = dot(Y, D) + cg.y, cz = dot(Z, D);
    if (std::abs(cx - r.x) > it.rad) continue;
    V3 e[3];
    for (int a = 0; a < 3; a++) {
      const V3 A{it.R[a * 3], it.R[a * 3 + 1], it.R[a * 3 + 2]};
      e[a] = V3{dot(X, A), dot(Y, A), dot(Z, A)} * it.c->half[a];
    }
    for (int a = 0; a < 3; a++) {
      const V3 E = e[a], U = e[(a + 1) % 3], V = e[(a + 2) % 3];
      if (std::abs(E.x) < 1e-7)
        continue;  // the four edges along each axis, where they cross the strap's plane
      for (int s = -1; s < 2; s += 2)
        for (int t = -1; t < 2; t += 2) {
          const double k = (r.x - cx - s * U.x - t * V.x) / E.x;
          if (k < -1 || k > 1) continue;
          pts.push_back({clamp(cz + k * E.z + s * U.z + t * V.z, -hz + .0005, hz - .0005),
                         cy + k * E.y + s * U.y + t * V.y, &it});
        }
    }
  }
  std::stable_sort(pts.begin(), pts.end(), [](const Rope::P& p, const Rope::P& q) { return p.z < q.z; });
  pts.push_back({hz, hy, nullptr});
  auto& line = r.line;
  line.clear();
  line.push_back({-hz, hy, nullptr});
  for (const auto& p : pts) {
    while (line.size() > 1) {
      const auto &a = line[line.size() - 2], &m = line.back();
      if ((m.z - a.z) * (p.y - a.y) - (m.y - a.y) * (p.z - a.z) >= 0)
        line.pop_back();
      else
        break;
    }
    line.push_back(p);
  }
  double L = 0;
  for (size_t i = 1; i < line.size(); i++) L += hyp(line[i].z - line[i - 1].z, line[i].y - line[i - 1].y);
  return L;
}

void Truck::load(double dt) {
  Body& b = body;
  const double* B = b.R;
  const int n = near.size();
  World& W = world;
  for (Rope& r : ropes) {  // straps
    const double L = span(r), pull = std::max(0.0, 150 * (L - r.rest));
    r.pull = pull;
    if (pull > knot)
      r.rest += (pull - knot) / 150 * std::min(1.0, 16 * dt); /* the knot gives, and stays given */
    if (pull <= 0 || r.line.size() < 3) continue;
    for (size_t i = 0; i < r.line.size(); i++) {
      const auto& c = r.line[i];
      double fy = 0, fz = 0;
      for (int s : {-1, 1}) {
        const size_t k = i + s;
        if (k >= r.line.size()) continue;
        const double dz = r.line[k].z - c.z, dy = r.line[k].y - c.y;
        double l = std::sqrt(dz * dz + dy * dy);
        if (l == 0) l = 1;
        fz += dz / l * pull;
        fy += dy / l * pull;
      }
      const V3 P = model(r.x, c.y, c.z);
      V3 F = b.Y() * fy + b.Z() * fz;
      if (!c.it) {
        b.force(F, P);
        continue;
      }
      const V3 v = slideOf(*c.it, P);
      const double s = len(v) + 1e-6, q = std::min(.6 * std::sqrt(fy * fy + fz * fz), 1.2 * s) / s;
      c.it->force(F - v * q, P);
      b.force(v * q, P);  // cloth on cargo: it also holds a little along itself
    }
  }
  for (int i = 0; i < n; i++) {
    Item& it = *near[i];
    const bool close = len(it.p - b.p) < .42, low = it.p.y - W.probe(it.p.x, it.p.z) < it.rad + .03;
    int mates[LOAD], m = 0;
    for (int j = 0; j < n; j++)
      if (j != i) {
        const Item& o = *near[j];
        const V3 D = it.p - o.p;
        if (dot(D, D) < sq(it.rad + o.rad)) mates[m++] = j;
      }
    const V3 Dx = it.X(), Dy = it.Y(), Dz = it.Z();
    for (size_t k = 0; k < it.pts.size(); k++) {
      const V3 e = it.pts[k], r = Dx * e.x + Dy * e.y + Dz * e.z, p = it.p + r;
      int id = -1;
      double pen = 0, mu = gripLoad;
      V3 nn;
      Body* other = nullptr;
      auto inside = [&](double l0, double l1, double l2, V3 h, const double* Q, int who, Body* whose) {
        const double p0 = h.x - std::abs(l0);
        if (p0 <= 0) return;
        const double p1 = h.y - std::abs(l1);
        if (p1 <= 0) return;
        const double p2 = h.z - std::abs(l2);
        if (p2 <= 0) return;
        int a = 0;
        double q = p0, s = l0;
        if (p1 < q) {
          a = 3;
          q = p1;
          s = l1;
        }
        if (p2 < q) {
          a = 6;
          q = p2;
          s = l2;
        }
        if (q <= pen) return;
        s = s < 0 ? -1 : 1;
        pen = q;
        id = who;
        other = whose;
        nn = V3{Q[a], Q[a + 1], Q[a + 2]} * s;
      };
      if (close) {
        const V3 D = p - b.p;
        const double a0 = dot(b.X(), D) + cg.x, a1 = dot(b.Y(), D) + cg.y, a2 = dot(b.Z(), D) + cg.z;
        for (int j = 0; j < 6; j++)
          inside(a0 - boxes[j].c.x, a1 - boxes[j].c.y, a2 - boxes[j].c.z, boxes[j].h, B, 20 + j, &b);
      }  // the boxes of the truck all stand straight in its own frame, so the point is turned into that once
      for (int j = 0; j < m; j++) {
        Item& o = *near[mates[j]];
        const V3 D = p - o.p;
        if (dot(D, D) < o.rad * o.rad)
          inside(dot(o.X(), D), dot(o.Y(), D), dot(o.Z(), D), o.c->half, o.R, mates[j], &o);
      }
      if (low) {
        const double h = W.probe(p.x, p.z);
        if (h - p.y > pen) {
          pen = std::min(h - p.y, .02);
          id = 99;
          other = nullptr;
          nn = {0, 1, 0};
          mu = .6;
        }
      }
      auto& a = it.held[k];
      if (id < 0) {
        a.id = -1;
        continue;
      }
      pen = std::min(pen, .006);
      V3 v = it.v + cross(it.w, r), o = p;
      if (other) {
        o = p - other->p;
        v = v - other->v - cross(other->w, o);
      }
      const double vn = dot(v, nn), f = std::max(0.0, 420 * pen - .9 * vn);
      if (vn < -.25 && it.kg > .02) knocks.push_back({false, -vn});
      // a point that sticks is held by a small spring to where it first touched
      if (a.id != id) {
        a.id = id;
        const V3 q = other ? V3{dot(other->X(), o), dot(other->Y(), o), dot(other->Z(), o)} : o;
        a.x = q.x;
        a.y = q.y;
        a.z = q.z;
      }
      const V3 h = other ? other->X() * a.x + other->Y() * a.y + other->Z() * a.z : V3{a.x, a.y, a.z};
      V3 d = o - h;
      d = d - nn * dot(d, nn);
      V3 t = d * -220 - (v - nn * vn) * .35;
      const double T = len(t), most = mu * f;
      if (T > most) {
        t = t * (most / (T == 0 ? 1 : T));
        a.id = -1;
      }
      const V3 F = nn * f + t;
      it.force(F, p);
      if (other) other->force(F * -1, p);
    }
  }
  for (Item* q : near) {
    Item& it = *q;
    bob(it);
    it.v = it.v + it.F * (dt / it.kg);
    it.v.y -= g * dt;
    for (int a = 0; a < 3; a++) it.v[a] = clamp(it.v[a], -8, 8);
    it.p = it.p + it.v * dt;
    it.F = {};
    it.spin(dt, it.gone ? 3 : .8);
  }
}

/** How fast a piece moves over the truck at a point. */
V3 Truck::slideOf(const Item& it, V3 P) const {
  return it.v + cross(it.w, P - it.p) - body.v - cross(body.w, P - body.p);
}

/** The wheels press mud and snow. Once a picture is enough. */
void Truck::sink(double dt) {
  World& W = world;
  const double R = wheelR;
  auto idle = [](Wheel& w) { std::fill(w.tyre.low, w.tyre.low + BLOCKS, 9.f); };
  for (Wheel& w : wheels) {
    if (w.load < .3) {
      w.bull *= .7;
      idle(w);
      continue;
    }
    double l = hyp(w.f.x, w.f.z);
    if (l == 0) l = 1;
    const V3 C = w.c;
    const double tilt = w.a.y;
    if (W.waterAt(C.x, C.z) > W.soil[W.at(C.x, C.z)] + .002 && W.frozen > .55) {
      w.bull = 0;
      idle(w);
      continue;
    }
    const double slope = w.f.y / l,
                 snow = W.press(
                     C.x, C.z, w.f.x / l, w.f.z / l, .040, .023,
                     [&](double a, double b) {
                       return C.y - std::sqrt(R * R - a * a) + slope * a * .3 + tilt * b + .0032;
                     },
                     dt),
                 mud = W.knead(w, dt);
    w.mudded += mud;
    w.snowed += snow;
    {
      const double far = std::max(.0012, hyp(body.v.x, body.v.z) * dt),
                   F = 5000 * mud * W.cell * W.cell / far;
      w.bull += (std::min(F, 2.2) - w.bull) * .3;
    }  // so much mud, so far, at the strength of mud
    if (mud > 0) w.dirt = std::min(1.0, w.dirt + mud * 1.6);
    w.white = snow > 1e-4 || w.ground == SNOW ? std::min(1.0, w.white + dt * .9)
                                              : std::max(0.0, w.white - dt * (w.wet > .2 ? 3 : .25));
    if (w.wet > .3) w.dirt = std::max(.12, w.dirt - dt * .5);
  }
}

// ---- the drive

void Trip::begin() {
  const V3 p = truck.body.p;
  phase = WAITING;
  time = far = stuck = over = calm = 0;
  from = p.x;
  needsHelp = false;
  trap = {-99, 0};
  safe = {p.x, p.z};
  lost = nullptr;
}

/** Is it off the rack? */
bool Trip::fallen(Item& it) {
  const Body& b = truck.body;
  const V3 d = it.p - b.p;
  const double mx = dot(b.X(), d) + cg.x, my = dot(b.Y(), d) + cg.y, mz = dot(b.Z(), d);
  it.slip = std::max(it.slip, hyp(mx - it.c->x, mz - it.c->z));
  return my < rackFloor - .004 || mx < rackX[0] - .03 || mx > rackX[1] + .03 || std::abs(mz) > rackZ + .022;
}

void Trip::step(double dt) {
  Truck& T = truck;
  const Body& b = T.body;
  const double x = b.p.x, up = b.R[4], fast = len(b.v);
  if (phase == WAITING) {
    if (std::abs(T.ask.go) > .1) phase = DRIVING;
    return;
  }
  if (phase == OVER) {
    calm += dt;
    return;
  }
  for (Item& it : T.items) {
    if (it.gone) continue;
    it.away = fallen(it) ? it.away + dt : 0;
    if (it.away > .35) {
      it.gone = true;
      it.when = time;
      it.where = PLACES[part(partOf(x)).type];
      lost = &it;
    }
  }
  time += dt;
  far = std::max(far, x - from);
  if (!aboard()) {
    phase = OVER;
    calm = 0;
    needsHelp = false;
    return;
  }  // the roof is empty
  over = up < .35 ? over + dt : std::max(0.0, over - dt * 3);
  stuck = std::abs(T.ask.go) > .3 && fast < .025 ? stuck + dt : std::max(0.0, stuck - dt * 2);
  needsHelp = over > .9 || stuck > 2.5;
  if (up > .93 && stuck < .2 && x > safe.x + .25 && std::abs(b.p.z - middle(x)) < .6) safe = {x, b.p.z};
}

/** Back on its wheels, a little before the trouble. What fell stays where it fell. */
void Trip::help() {
  if (phase != DRIVING) return;
  const bool again = std::abs(safe.x - trap.x) < 1.2;
  if (again) {
    trap.x = std::max(trap.x, safe.x);
    trap.n++;
  } else
    trap = {safe.x, 0};  // a second time at the same place, and it is set down farther on, past what tips it
  World& W = truck.world;
  const double x = std::max(W.back(), trap.n ? trap.x + .5 * trap.n : safe.x - (stuck > 1 ? .15 : .05)),
               m = middle(x), yaw = -std::atan(slant(x)), C = std::cos(yaw), N = std::sin(yaw),
               close = clamp(safe.z, m - .45, m + .45);
  // the most level place across the way, near ones first: a stone under one wheel would only tip it over
  // again
  double z = close, best = 1e9;
  for (double c : {close, W.lane(x, -1), W.lane(x, 1), close - .1, close + .1, close - .2, close + .2,
                   close - .3, close + .3}) {
    double lo = 1e9, hi = -1e9;
    for (auto [a, b] : {std::pair{.15, -.095}, {.15, .095}, {-.15, -.095}, {-.15, .095}, {0., 0.}}) {
      double h = W.height(x + a * C + b * N, c - a * N + b * C);
      lo = std::min(lo, h);
      hi = std::max(hi, h);
    }
    const double rough = hi - lo + std::abs(c - close) * .06;
    if (std::abs(c - m) < .5 && rough < best - .004) {
      best = rough;
      z = c;
    }
  }
  truck.put(x, z, yaw);
  over = stuck = 0;
  needsHelp = false;
  const double y = std::max(W.back(), x - .3);
  safe = {y, middle(y)};
}
