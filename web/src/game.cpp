#include "game.h"
#include <cstdarg>
#include <cstdio>
#include "browser.h"
#include <cstdio>

const std::vector<float>& Bits::step(double dt, World& world) {
  data.clear();
  for (One& b : all) {
    b.age += dt;
    b.v.y -= b.fall * dt;
    if (b.kind == 2) b.v = b.v * std::exp(-dt * 2.6);
    b.p = b.p + b.v * dt;
    b.size += b.grow * dt;
    if (b.kind < 2 && b.v.y < 0 && b.p.y < std::max(world.height(b.p.x, b.p.z), world.waterAt(b.p.x, b.p.z)))
      b.age = 9e9;
    if (b.age >= b.life) continue;
    const double t = b.age / b.life, s = b.kind == 1 ? .39 : 0;
    for (double d : {b.p.x, b.p.y, b.p.z, b.size, b.colour.x, b.colour.y, b.colour.z,
                     b.alpha * (b.kind > 1 ? std::min(1., t * 6) * (1 - t) : 1), b.v.x * s, b.v.y * s,
                     b.v.z * s, (double)b.kind})
      data.push_back((float)d);
  }
  std::erase_if(all, [](const One& b) { return b.age >= b.life; });
  return data;
}

// ---- the stick

/** The base comes along when the thumb goes well past the rim, so turning back always answers at once. */
void Stick::move(double x, double y) {
  at = {x, y};
  double dx = x - base.x, dy = y - base.y, l = hyp2(dx, dy);
  const double far = R * 1.2;
  if (l > far) {
    const double k = 1 - far / l;
    base.x += dx * k;
    base.y += dy * k;
    dx *= 1 - k;
    dy *= 1 - k;
    l = far;
  }
  push = clamp((l / R - dead) / (1 - dead));
  if (l > 1) dir = {dx / l, dy / l};
}

/** A slant gives most of both; a thumb that is only a little off straight still goes straight. */
V2 Stick::ask() const {
  if (!held || push == 0) return {};
  const double x = clamp(dir.x * push * 1.22, -1, 1), y = clamp(-dir.y * push * 1.22, -1, 1);
  return {sign(y) * std::pow(std::abs(y), 1.15), sign(x) * std::pow(std::abs(x), 1.5)};
}

/** white: how white the ground is, 0 to 1. On snow the line is drawn dark. */
void StickView::step(double dt, double white) {
  auto ease = [&](double k) { return 1 - std::exp(-dt * k); };
  t += dt;
  if (s.held && s.push > .4) used = true;
  dark = lerp(dark, white > .5 ? 1 : 0, ease(3));
  double push;
  seen = 1;
  if (s.held) {  // it stands under the thumb and turns the short way round to where that is dragged
    for (int i : {0, 1}) p[i] = lerp(p[i], s.at[i], ease(34));
    force = lerp(force, s.push, ease(18));
    push = force;
    const double to = std::atan2(s.dir.x, -s.dir.y), d = std::atan2(std::sin(to - turn), std::cos(to - turn));
    turn += d * (force < .15 ? 1 : ease(18));
    t = 0;
  } else {  // at rest a circle; until it has been used once it shows how: up, and it opens
    force = lerp(force, 0, ease(12));
    push = force;
    double lift = 0;
    if (!used && force < .02) {
      turn = 0;
      const double u = std::fmod(t, 2.1);
      push = still ? 0 : .85 * smooth(.45, 1.15, u) * (u < 1.5 ? 1 : 0);
      lift = s.R * .8 * push;
      seen = still ? 1 : u < 1.5 ? smooth(0, .25, u) : 1 - smooth(1.5, 1.7, u);
      if (u >= 1.5 && !still) {
        push = .85;
        lift = s.R * .8 * push;
      }
    }
    if (used || force >= .02) {
      for (int i : {0, 1}) p[i] = lerp(p[i], rest[i], ease(9));
    } else
      p = {rest.x, rest.y - lift};
    seen *= .85;
  }
  const double open = smooth(OPEN - .10, OPEN + .10, push), fast = clamp((push - OPEN) / (1 - OPEN));
  f = {lerp(25, 35, open) + 9 * fast, lerp(2.1, 4.3, open) + .9 * fast, lerp(PI, .56 + .36 * fast, open),
       open};
}

static uint32_t blend(uint32_t a, uint32_t b, double t) {
  uint32_t o = 0;
  for (int s : {16, 8, 0}) o |= (uint32_t)iround(lerp(a >> s & 255, b >> s & 255, t)) << s;
  return o;
}

void StickView::draw(Ui& ui, double alpha) const {
  ui.arc(p.x, p.y, turn, f.r, f.w, f.half, f.open, blend(PAPER, INK, dark), seen * alpha);
}

// ---- the drive

Game::Game(const Start& s, Crew& c, const std::vector<std::shared_ptr<Plot>>& p)
    : from(s),
      crew(c),
      world(s.seed, p),
      sky(s.weather),
      truck(world),
      trip(truck),
      stage(world, truck, crew),
      thumb(stick),
      hud(*this),
      at(std::max(0., s.x)) {
  world.supply = [this](int c) { return crew.plot(world.seed, c, true); };
  world.reset(&sky);
  fresh();
}

/** Everything back at the start of this trail, tracks gone. The weather goes on as it is. */
void Game::fresh() {
  world.reset();
  truck.fresh(at);
  trip.begin();
  trip.live = started;
  bits.all.clear();
  dirt.mud = .32;
  dirt.wet = sky.now.rain;
  dirt.snow = sky.cover * clamp(sky.depth / .012) * .85;
  view.has = false;
  for (int i = 0; i < 40; i++) truck.go(1 / 60.);
}

/** Something on the title screen has been pulled over or shaken loose. */
bool Game::messy() {
  const Body& b = truck.body;
  if (b.R[4] < .5 || hyp2(b.p.x - at, b.p.z - middle(at)) > .45) return true;
  for (Item& it : truck.items)
    if (trip.fallen(it)) return true;
  return false;
}

/** Back to the start behind a short fade. */
void Game::tidy() {
  fresh();
  stage.fallen->open();
  dirt.fade = 0;
  dirt.jump = true;
}

/** Has the other cores lay another trail, while this one is still being driven. */
void Game::plan() {
  if (!after.on) {
    after.on = true;
    after.plots.clear();
    after.seed = 1 + std::floor(chance() * 1e6);
    crew.after = after.seed;
  }
  if (after.plots.empty()) after.plots = crew.prepare(after.seed);
}

/** The roof is empty: another trail, everything packed again. */
void Game::anew() {
  after.on = false;
  at = TRAIL::start;
  world.open(after.seed, after.plots);
  after.plots.clear();
  crew.after = 0;
  stage.open();
  fresh();
  dirt.fade = 0;
  dirt.jump = true;
  hud.show();
}

void Game::start() {
  if (started) return;
  started = true;
  if (messy()) tidy();
  trip.live = true;
  view.k = 0;
  hud.show();
}

static V2 robot(Trip& t, double push, int way) {
  Truck& T = t.truck;
  const Body& b = T.body;
  if (t.phase == Trip::OVER) return {};
  const double lane = T.world.lane(b.p.x + .32, way) - b.p.z, want = std::atan2(lane, .32),
               have = std::atan2(b.R[2], b.R[0]);
  return {push, clamp((want - have) * 2.2, -1, 1)};
}

V2 Game::ask() {
  if (!started) return {};
  if (from.demo > 0) return robot(trip, from.demo, from.right ? 1 : -1);
  auto k = [&](std::initializer_list<int> c) {
    for (int q : c)
      if (auto i = keys.find(q); i != keys.end() && i->second) return 1;
    return 0;
  };
  const int up = k({KEY_UP, KEY_W}) - k({KEY_DOWN, KEY_S}),
            side = k({KEY_RIGHT, KEY_D}) - k({KEY_LEFT, KEY_A});
  V2 a{up * (k({KEY_SHIFT_LEFT, KEY_SHIFT_RIGHT}) ? 1 : .62), (double)side};
  if (stick.held) a = stick.ask();
  if (pad.on) {
    if (std::abs(pad.go) > .05) a.x = pad.go;
    if (std::abs(pad.side) > .12) a.y = pad.side;
  }
  return a;
}

/** Spray, dust and dirt: what the wheels do, made visible. */
void Game::effects(double dt) {
  Truck& T = truck;
  World& W = world;
  const Now& n = sky.now;
  Fx& d = dirt;
  auto r = chance;
  const V3 v = T.body.v;
  const double fast = len(v);
  double mud = 0, splash = 0;
  for (Wheel& w : T.wheels) {
    const V3 F = w.f;
    auto back = [&](double p) {
      const double a = r(), b = r();
      return V3{w.c.x - F.x * .035 + (a - .5) * .03, w.c.y - RIG::wheelR + .006 + p,
                w.c.z - F.z * .035 + (b - .5) * .036};
    };
    const double rim = w.spin * RIG::wheelR, kick = clamp(std::abs(rim) + w.slip), dir = rim < 0 ? -1 : 1;
    mud += w.mudded;
    {
      const bool wet = w.mudded > .002 || (w.ground == MUD && w.load > .3);
      w.soak = approach(w.soak, wet ? .85 : 0, dt * (wet ? 2 : .06));
    }  // fresh mud shines, and dries
    {  // mud that sticks to a block flies off it when the wheel turns fast, and water takes it away
      Tyre& t = w.tyre;
      const double out = rim * rim * 9;
      for (int b = 0; b < BLOCKS; b++) {
        const double m = t.clay[b];
        if (m < .02) continue;
        if (w.wet > .3)
          t.clay[b] = m * std::exp(-dt * 5);
        else if (std::abs(rim) > .35 && r() < out * m * dt * .22) {
          const V3 p = t.spot(b, w), q = p - w.c, U = cross(w.a, F);
          if (p.y < w.c.y - .035) continue;
          const double f = dot(q, F) / RIG::wheelR, u = dot(q, U) / RIG::wheelR;
          t.clay[b] = m * .35;
          V3 go;
          for (int i = 0; i < 3; i++)
            go[i] = v[i] + (F[i] * u - U[i] * f) * rim * (.8 + r() * .3) + (r() - .5) * .12;
          bits.add(0, p, go, .0014 + m * r() * .0030, {.066, .042, .026}, 1, 1.4);
        }
      }
    }
    if (w.load > .3 && kick > .12) {
      auto go = [&](double up, double out) {
        const double x = v.x * .3 - F.x * dir * kick * out * (.4 + r() * .6), y = kick * up * (.4 + r()),
                     z = v.z * .3 - F.z * dir * kick * out * (.4 + r() * .6) + (r() - .5) * .25;
        return V3{x, y, z};
      };
      if (w.mudded > .002 || (w.ground == MUD && r() < kick * .7))
        for (int i = 0; i < 1 + w.slip * 4; i++)
          if (r() < .6)
            bits.add(0, back(.01), go(1.1, .9), .0012 + sq(r()) * .0042, {.070, .044, .027}, 1, 1.2);
      if (w.snowed > .002 || (w.ground == SNOW && r() < .5 * kick)) {
        bits.add(2, back(.01), go(.35, .5), .010, {.92, .95, 1}, .35, .8, .3, .05);
        if (r() < .7) bits.add(0, back(.01), go(.9, .8), .001 + r() * .002, {.9, .93, 1}, .95, 1);
      }
      if (w.ground == SOIL && w.damp < .4 && r() < kick * .35)
        bits.add(2, back(.004), go(.2, .4), .012, {.46, .36, .25}, .16, 1.3, -.05, .06);
      if (w.damp > .8 && (w.ground == SOIL || w.ground == STONE) && r() < kick * .7)
        bits.add(1, back(.01), go(1, .9), .0010 + r() * .0012, {1, 1, 1}, .7, .8);
    }
    if (w.wet > .05 && fast > .1) {
      splash += w.wet;
      const double y = W.waterAt(w.c.x, w.c.z);
      for (int i = 0; i < 1 + fast * 7; i++)
        if (r() < fast * 1.6) {
          const V3 p{w.c.x + F.x * .05 + (r() - .5) * .04, y + .002, w.c.z + F.z * .05 + (r() - .5) * .05},
              q{v.x * (.7 + r() * .7), fast * (.6 + r() * 1.3), v.z + w.side * fast * (.2 + r() * .9)};
          bits.add(1, p, q, .0011 + sq(r()) * .0022, {1, 1, 1}, .85, 1);
        }
    }
  }
  d.mud = clamp(d.mud + mud * .16 - dt * (splash * .02 + n.rain * .006), .12, 1);
  {
    const bool melts = d.snow > .02 && n.warm > 1;
    const double to = std::max(
        {n.rain, splash > .4 ? .7 : 0, melts ? .6 : 0, sky.kind == MISTY || sky.kind == NIGHT ? .35 : 0});
    d.wet = approach(d.wet, to, dt * (to > d.wet ? .22 : .03 + .05 * n.sun));
    d.snow = clamp(
        d.snow + dt * (n.warm < 1 ? n.snow / 26 : -(.012 + .035 * n.sun + .03 * n.rain) * clamp(n.warm / 6)) -
            std::max(0., T.shake - 14) * dt * .03,
        0, .92);
  }
  {
    const bool back = T.ask.go < -.05 || T.speed < -.02;
    d.back = approach(d.back, back, dt * 9);
    d.brake = approach(d.brake, !back && T.ask.go < .05, dt * 8);
  }
  d.drops = approach(d.drops, n.rain, dt * .3);
  d.fade = approach(d.fade, leaving ? 0 : 1, dt * (leaving ? 1.8 : 1.1));
  T.gripLoad = lerp(.58, .43, std::max(d.wet, d.snow));
  d.bits = &bits.step(dt, W);
  if (Leaves* L =
          stage.fallen.get()) {  // leaves come down where there is wind or sun, and each stays where it lands
    const V3 c = T.body.p;
    const double many = n.snow > .3 ? 0 : 26 * clamp(.3 + n.wind + n.sun * .4);
    if ((nextLeaf -= dt) < 0) {
      int up = 0;
      for (auto& m : L->moving) up += m.fresh;
      if (up < many) {
        const double x = c.x - .9 + r() * 3.4, y = c.y + 1.0 + r() * .5, z = middle(c.x) + r() * 2.9 - 1.45;
        L->drop(x, y, z, c);
        nextLeaf = jumped ? .1 + r() * .35 : 0;
      } else
        jumped = true;
    }
    d.flying = &L->step(dt, &T, sky);
  }
}

void Game::camera(double dt) {
  auto& V = view;
  const Body& b = truck.body;
  const double* R = b.R;
  const V3 p = b.p;
  const double head = std::atan2(-R[2], R[0]);
  if (!V.has) {
    V.has = true;
    V.at = p;
    V.head = head;
  }
  const bool drive = started;
  const bool grip = truck.held && std::abs(truck.speed) < .05;
  V.loose = grip ? 0 : approach(V.loose, 1, dt / .8);
  const double tag = lerp(.16, 1, V.loose);
  for (int i = 0; i < 3; i++)
    V.at[i] = lerp(V.at[i], p[i] + (i != 1 ? b.v[i] * .22 * V.loose : 0),
                   1 - std::exp(-dt * (i == 1 ? 7 : 5) * tag));
  double dh = head - V.head;
  dh = std::atan2(std::sin(dh), std::cos(dh));
  if (R[4] > .4 && !grip) V.head += dh * (1 - std::exp(-dt * 1.6));
  V.idle += dt;
  if (V.idle > 2.5 && !V.held) {
    V.yaw *= std::exp(-dt * 1.4);
    V.pitch *= std::exp(-dt * 1.4);
  }
  V.k = drive ? approach(V.k, 1, dt / 2.2) : 0;
  const double s = smooth(0, 1, V.k);
  const bool tall = hud.H > hud.W;
  // The title: the eye swings slowly round the back of the truck, from a little left of straight behind to a
  // little right of it, and back. On its way it comes nearer while the lens grows wider, so the truck only
  // swells a little and the wood behind it draws away. drive: farther back and higher, with a steady lens.
  if (!hud.still) V.turn += dt * TAU / 22;
  const double swing = std::cos(V.turn), near = std::pow((tall ? 1 + swing : 1 - swing) / 2, 1.8),
               lens = tall ? 1.35 : 1, stands = tall ? .98 * std::max(1., .7 * hud.H / hud.W) : 1.2,
               title = tall ? lerp(1.32, 1.03, near) : lerp(1.80, 1.525, near), tail = .22,
               swell = lerp(.97, 1.07, near),
               open =
                   2 *
                   std::atan(std::tan(13 * PI / 180 * lens) * (stands - tail) / ((title - tail) * swell)) /
                   lens;  // tail: from the middle of the truck to its back, which is what fills the picture
  const double yaw = lerp(.085 + .15 * swing, .20, s) + V.head + V.yaw,
               pitch = clamp(lerp(tall ? lerp(.12, .19, near) : .15, .235, s) + V.pitch, .03, 1.35),
               dist = lerp(title, tall ? 2.03 : 1.72, s) * V.zoom;
  const V3 look{V.at.x, V.at.y + lerp(tall ? .085 : .058, .092, s), V.at.z},
      f{std::cos(V.head), 0, -std::sin(V.head)},
      D{std::cos(yaw) * std::cos(pitch), -std::sin(pitch), -std::sin(yaw) * std::cos(pitch)},
      at = mad(look, f, .20 * s);
  V3 eye = mad(at, D, -dist);
  {  // no trunk between the eye and the truck: the eye steps aside, to the side it is on already
    const double ax = eye.x - at.x, az = eye.z - at.z;
    double l = hyp2(ax, az);
    if (l == 0) l = 1;
    const double sx = -az / l, sz = ax / l;
    double off = 0;
    for (const Trunk& t : world.trunks) {
      const double dx = t.x - at.x, dz = t.z - at.z, u = (dx * ax + dz * az) / l;
      if (u < .05 || u > l + t.r + .1) continue;
      const double v = dx * sx + dz * sz, need = t.r + .08 - std::abs(v);
      if (need <= 0) continue;
      const double step = need * clamp(l / u, 1, 4) *
                          (std::abs(v) < .06 && V.shy != 0 ? sign(V.shy)
                           : v > 0                         ? -1
                                                           : 1);
      if (std::abs(step) > std::abs(off)) off = step;
    }
    V.shy = lerp(V.shy, off, 1 - std::exp(-dt * 7));
    eye.x += sx * V.shy;
    eye.z += sz * V.shy;
  }
  const double g = std::max(world.height(eye.x, eye.z), landHeight(eye.x, eye.z) + sky.depth) + .045;
  if (eye.y < g) eye.y = g;
  const double j = clamp(truck.shake - 9, 0, 20) * .00012;
  for (int i = 0; i < 3; i++) eye[i] += (chance() - .5) * j;
  // focus lies on the near end of the truck when it is seen lengthways, and on its flank from the side: as a
  // photographer has it, who wants the thing itself sharp and the wood round it soft
  const V3 sight = norm(at - eye);
  const double along = std::abs(dot(sight, b.X()));
  V.rush = approach(V.rush, drive ? smooth(.7, 1.7, hyp2(b.v.x, b.v.z)) : 0, dt * 1.6);
  cam = {eye, at, lerp(open, (26 + 4 * V.rush) * PI / 180, s),
         std::max(.2, dot(V3{p.x, p.y + .01, p.z} - eye, sight) - .04 - .09 * along), lerp(.10, .20, along)};
  seen = true;
}

/** The ray from the eye through a place on the screen. */
void Game::ray(double x, double y, V3& f, V3& d) const {
  f = norm(cam.at - cam.eye);
  const V3 r = norm(cross(f, {0, 1, 0})), u = cross(r, f);
  const double t = std::tan(cam.fov * (hud.W < hud.H ? 1.35 : 1) / 2),
               X = (x / hud.W * 2 - 1) * t * hud.W / hud.H, Y = (1 - y / hud.H * 2) * t;
  d = norm(mad(mad(f, r, X), u, Y));
}

/** Takes hold of the truck under a finger, if it is there. */
bool Game::reach(double x, double y, double pad) {
  if (!seen || truck.held) return false;
  V3 f, d;
  ray(x, y, f, d);
  const double t = truck.hit(cam.eye, d, pad);
  if (t < 0) return false;
  truck.grab(mad(cam.eye, d, t));
  grip = {x, y, x, y, t * dot(d, f)};
  return true;
}

/** The hand goes as far as the finger has gone since it took hold, in the plane that faces the eye. */
void Game::carry() {
  if (!truck.held) return;
  auto at = [&](double x, double y) {
    V3 f, d;
    ray(x, y, f, d);
    return d * (grip.deep / dot(d, f));
  };
  const V3 off = at(grip.x, grip.y) - at(grip.x0, grip.y0);
  const double l = len(off);
  truck.hand.off = l > .3 ? off * (.3 / l) : off;
}

/** dt seconds of everything but drawing. */
void Game::step(double dt) {
  Truck& T = truck;
  {
    const V2 a = ask();
    T.ask.go = a.x;
    T.ask.side = a.y;
    if (trip.phase == Trip::OVER) {
      T.ask.go = 0;
      T.ask.side *= .3;
    }
  }
  sky.step(dt, &world);
  carry();
  world.turnPages(T.body.p.x, dt, &sky);
  T.go(dt);
  trip.step(dt);
  world.supply(world.c + 3);
  if (auto p = world.follow(T.body.p.x)) {
    T.leave();
    stage.follow(p);
  }
  if (++beat % 8 == 0) stage.reach();
  if (!started && !T.held && messy()) {
    if ((mess += dt) > 1.8) {
      mess = 0;
      tidy();
    }
  } else
    mess = 0;
  if (from.demo > 0 && trip.needsHelp) trip.help();
  if (trip.lost) {
    hud.lost(*trip.lost);
    trip.lost = nullptr;
    sound.drop();
  }
  if (started && trip.aboard() < 3) plan();
  if (trip.phase == Trip::OVER) {
    if (!told) {
      told = true;
      hud.end();
    }
    leaving = trip.calm > 2 && after.on && !after.plots.empty();
    if (leaving && dirt.fade <= 0) {
      leaving = told = false;
      anew();
    }
  }
  effects(dt);
  camera(dt);
  sound.step(dt, T, sky);
  hud.step(dt);
}

void Game::draw(double dt) {
  dirt.lamps = hud.set.light;
  stage.render(dt, cam, sky, dirt);
  dirt.jump = false;
}

/** Smaller pictures for slower machines, judged over a second or so. If a smaller picture is no quicker, the
 * size was not the trouble: put it back. */
void Game::pace(double ms) {
  auto& P = pacing;
  double& scale = stage.scale;
  if (ms > 90) {
    P.ms.clear();
    return;
  }
  P.ms.push_back(ms);
  if (P.ms.size() < 50) return;
  std::sort(P.ms.begin(), P.ms.end());
  const double m = P.ms[25];
  P.ms.clear();
  if (P.rest > 0) P.rest--;
  if (P.was) {
    const bool helped = m < P.was * .93;
    P.was = 0;
    if (!helped) {
      scale = P.from;
      P.rest = 25;
      return;
    }
  }
  if (m > 23 && scale > .56 && !P.rest) {
    P.was = m;
    P.from = scale;
    scale = std::max(.55, scale * .82);
  } else if (m < 18.5 && scale < 1 && !P.rest) {
    scale = std::min(1., scale / .82);
    P.rest = 8;
  }
}

// ---- fingers and keys

void Game::key(int c, bool down, bool again) {
  if (down)
    keys[c] = true;
  else {
    keys[c] = false;
    return;
  }
  if (again) return;
  if (c >= KEY_1 && c <= KEY_6)
    weather(c - KEY_1);
  else if (c == KEY_M)
    hud.press(Hud::EAR);
  else if (c == KEY_R)
    trip.help();
  else if (c == KEY_ESCAPE)
    hud.open = false;
  else if (c == KEY_ENTER || c == KEY_SPACE)
    start();
  else if ((c >= KEY_UP && c <= KEY_RIGHT) || c == KEY_W || c == KEY_A || c == KEY_S || c == KEY_D) {
    hud.touch = false;
    start();
  }
}

Game::Cursor Game::cursor(double x, double y) {
  if (truck.held) return HOLDING;
  const Hud::Spot s = hud.find(x, y);
  if (s == Hud::TORCH) return SLIDING;
  if (s != Hud::NONE) return s == Hud::PANEL ? PLAIN : POINTING;
  if (!seen) return PLAIN;
  V3 f, d;
  ray(x, y, f, d);
  return truck.hit(cam.eye, d, .003) < 0 ? PLAIN : GRABBING;
}

void Game::letGo() {
  keys.clear();
  stick.up();
  held.clear();
  hud.fingers.clear();
  view.held = false;
  truck.held = false;
  pad = {};
}

void Game::down(const Touch& t) {
  if (!t.mouse) hud.touch = true;
  if (hud.down(t)) return;
  hud.open = false;
  const bool thumbs = hud.touch,
             onRing = thumbs && started && trip.phase != Trip::OVER && !stick.held && thumb.over(t.x, t.y);
  if (!onRing && reach(t.x, t.y, t.mouse ? .003 : .012)) {
    held[t.id] = {true, false, false, t.x, t.y, t.x, t.y, now()};
    return;
  }
  if (!started) {
    start();
    return;
  }
  const bool drive = onRing || (thumbs && t.y > hud.H * .45 && !stick.held);
  if (drive) stick.down(t.x, t.y);
  held[t.id] = {false, drive, false, t.x, t.y, t.x, t.y, now()};
  if (!drive) view.held = true;
}

void Game::move(const Touch& t) {
  if (hud.move(t)) return;
  auto i = held.find(t.id);
  if (i == held.end()) return;
  Held& h = i->second;
  if (h.grab) {
    grip.x = t.x;
    grip.y = t.y;
    if (hyp2(t.x - h.x0, t.y - h.y0) > 6) h.moved = true;
    return;
  }
  if (h.drive)
    stick.move(t.x, t.y);
  else {
    view.yaw -= (t.x - h.x) * .006;
    view.pitch = clamp(view.pitch + (t.y - h.y) * .004, -.3, 1.1);
    view.idle = 0;
  }
  h.x = t.x;
  h.y = t.y;
}

void Game::up(const Touch& t, bool cancelled) {
  if (hud.up(t, cancelled)) return;
  auto i = held.find(t.id);
  if (i == held.end()) return;
  const Held h = i->second;
  held.erase(i);
  if (h.grab) {
    truck.held = false;
    if (!cancelled && !h.moved && now() - h.t < .3) start();
    return;
  }
  if (h.drive) stick.up();
  view.held = false;
  for (auto& [k, q] : held) view.held |= !q.drive && !q.grab;
  view.idle = 0;
}

// ---- words, buttons and sliders

static const double STOPS[8] = {16, 11, 8, 5.6, 4, 2.8, 2, 1.4};

static std::string say(const char* f, ...) {
  char s[200];
  va_list a;
  va_start(a, f);
  vsnprintf(s, sizeof s, f, a);
  va_end(a);
  return s;
}

void Hud::read() {
  char text[96] = "";
  page_read(text, sizeof text);
  double l, d, b;
  int s, n, o;
  if (sscanf(text, "%lf %lf %d %d %d %lf", &l, &d, &s, &n, &o, &b) == 6) {
    set.light = clamp(l);
    set.deep = clamp(d, 1, 5);
    set.soft = clampi(s, 0, 7);
    set.fps = n;
    g.sound.on = o;
    best = std::max(0., b);
  }
  if (set.light > 0) last = set.light;
  g.stage.deep = set.deep;
  g.stage.stop = STOPS[set.soft];
}

void Hud::keep() {
  page_keep(
      ::say("%.2f %.2f %d %d %d %.0f", set.light, set.deep, set.soft, set.fps, g.sound.on, best).c_str());
}

void Hud::show() {
  drive = true;
  hint = 7;
}

void Hud::where(double w, double h, double t, double l, double r, double b) {
  W = w;
  H = h;
  top = std::max(16., t);
  left = std::max(20., l);
  right = std::max(20., r);
  bottom = std::max(20., b);
  wide = W > 640;
  const double pad = wide ? 11 : 9, y = top;
  double x = wide ? W - right - 44 - 8 : left;
  const double each = 22 + pad * 2;
  if (wide) {
    x -= 6 + each * 6;
  }
  for (int i = 0; i < 6; i++) at[SKY + i] = {x + 3 + i * each, y + 3, each, 38};
  const double s = W - right - 44;
  at[EAR] = {s, y, 44, 44};
  at[TORCH] = {s, y + 52, 44, 44};
  at[GEAR_] = {s, y + 104, 44, 44};
  at[PANEL] = {s + 44 - 52 - 236, y + 104, 236, 166};
  const Rect& p = at[PANEL];
  at[COUNT] = {p.x, p.y + 6, p.w, 44};
  at[DEEP] = {p.x + 14, p.y + 74, p.w - 28, 26};
  at[SOFT] = {p.x + 14, p.y + 129, p.w - 28, 26};
  load = {left, wide ? top : top + 52, 0, 44};
  const bool lying = W > H;
  g.thumb.where(lying ? V2{left + 92, H - bottom - 74} : V2{W / 2, H - bottom - 66});
  g.stick.fit(W, H);
}

Hud::Spot Hud::find(double x, double y) const {
  if (open) {
    for (Spot s : {DEEP, SOFT, COUNT, PANEL})
      if (at[s].in(x, y)) return s;
  }
  if (!drive && at[DRIVE].in(x, y)) return DRIVE;
  if (at[SETUP].w && at[SETUP].in(x, y)) return SETUP;
  for (int s = SKY; s <= GEAR_; s++)
    if (at[s].in(x, y)) return (Spot)s;
  const Rect k{at[SKY].x - 3, at[SKY].y - 3, 0, 44};
  return k.y <= y && y < k.b() && x >= k.x && x < at[SKY + 5].r() + 3 ? PANEL : NONE;
}

void Hud::light(double v) {
  set.light = std::round(clamp(v) * 100) / 100;
}

void Hud::slide(Spot s, double x) {
  const double t = clamp((x - at[s].x - 9) / (at[s].w - 18));
  if (s == DEEP) {
    set.deep = 1 + std::round(t * 16) / 4;
    g.stage.deep = set.deep;
  } else {
    set.soft = iround(t * 7);
    g.stage.stop = STOPS[set.soft];
  }
}

void Hud::press(Spot s) {
  if (s >= SKY && s < SKY + 6)
    g.weather(s - SKY);
  else if (s == EAR) {
    g.sound.toggle();
    keep();
  } else if (s == GEAR_)
    open = !open;
  else if (s == COUNT) {
    set.fps = !set.fps;
    keep();
  } else if (s == DRIVE)
    g.start();
  else if (s == SETUP)
    g.trip.help();
}

bool Hud::down(const Touch& t) {
  const Spot s = find(t.x, t.y);
  if (s == NONE) return false;
  fingers[t.id] = {s, t.x, t.y, set.light, false};
  if (s == TORCH) held = 1e9;
  if (s == DEEP || s == SOFT) slide(s, t.x);
  return true;
}

bool Hud::move(const Touch& t) {
  auto i = fingers.find(t.id);
  if (i == fingers.end()) return false;
  Finger& f = i->second;
  if (f.spot == TORCH) {
    const double up = f.y - t.y;
    if (std::abs(up) > 3) f.moved = true;
    if (f.moved) light(f.from + up / 120);
  } else if (f.spot == DEEP || f.spot == SOFT)
    slide(f.spot, t.x);
  return true;
}  // a slide of 120 dots goes all the way

bool Hud::up(const Touch& t, bool cancelled) {
  auto i = fingers.find(t.id);
  if (i == fingers.end()) return false;
  const Finger f = i->second;
  fingers.erase(i);
  if (f.spot == TORCH) {
    if (!f.moved && !cancelled) light(set.light > 0 ? 0 : last);
    if (set.light > 0)
      last = set.light;
    else if (f.from > 0)
      last = f.from;
    held = .7;
    keep();
  } else if (f.spot == DEEP || f.spot == SOFT)
    keep();
  else if (!cancelled && at[f.spot].in(t.x, t.y))
    press(f.spot);
  return true;
}

/** Nothing left on the roof: how far it went. */
void Hud::end() {
  const double far = std::floor(g.trip.far), was = best;
  const bool more = far > was;
  if (more && !(g.from.demo > 0) && !(g.from.x > 0)) {
    best = far;
    keep();
    if (was) g.sound.arrive();
  }
  say(::say("The roof is empty after %.0f m. ", far) + (!was   ? "A new trail is on its way"
                                                        : more ? "Your farthest yet"
                                                               : ::say("Your farthest: %.0f m", was)),
      5);
}

/** Pictures a second, told twice a second. */
void Hud::count(double t) {
  if (!set.fps) {
    ticks = 0;
    return;
  }
  if (!ticks++)
    from = t;
  else if (t - from >= .5) {
    fps = std::round((ticks - 1) / (t - from));
    ticks = 1;
    from = t;
  }
}

void Hud::step(double dt) {
  const Trip& t = g.trip;
  g.thumb.still = still;
  g.thumb.step(dt, smooth(.0008, .0020, g.sky.depth));
  if (note > 0) note -= dt;
  if (hint > 0 && t.phase == Trip::DRIVING) hint -= dt;
  if (held > 0 && held < 1e8) held -= dt;
  auto go = [&](double& v, bool on, double secs) { v = approach(v, on, still ? 1 : dt / secs); };
  go(fNote, note > 0, .4);
  go(fHint, drive && hint > 0 && !open && note <= 0, .4);
  go(fDrive, drive, .5);
  go(fTitle, !drive, .6);
  go(fTorch, held > 0, .2);
  go(fGear, open, .3);
  go(fCount, set.fps, .2);
  go(fWait, false, .9);
  for (int i = 0; i < 6; i++) go(fSky[i], (g.sky.automatic ? AUTO : g.sky.kind) == i, .2);
  for (int i = 0; i < LOAD; i++) go(fGone[i], g.truck.items[i].gone, .5);
}

/** Words in the middle, in as many lines as they need. above: y is where they end. */
void Hud::lines(Ui& ui, const std::string& s, Font f, double cx, double y, bool above, double alpha) {
  if (alpha <= 0) return;
  const double most = W * .92 - 32, high = Ui::size(f) * 1.45;
  std::vector<std::string> rows{""};
  for (size_t i = 0; i < s.size();) {
    const size_t e = std::min(s.find(' ', i), s.size());
    const std::string w = s.substr(i, e - i), t = rows.back().empty() ? w : rows.back() + " " + w;
    if (ui.wide(t, f) > most)
      rows.push_back(w);
    else
      rows.back() = t;
    i = e + 1;
  }
  double wide = 0;
  for (auto& r : rows) wide = std::max(wide, ui.wide(r, f));
  const double h = rows.size() * high + 18;
  if (above) y -= h;
  ui.glass({cx - wide / 2 - 16, y, wide + 32, h}, 12, alpha);
  for (size_t i = 0; i < rows.size(); i++)
    ui.text(rows[i], cx - ui.wide(rows[i], f) / 2, y + 9 + i * high, f, PAPER, alpha);
}

static double soft(double t) {
  return t * t * (3 - 2 * t);
}

void Hud::draw(Ui& ui) {
  const Trip& t = g.trip;
  const double on = soft(fDrive);
  {  // the load, and how far
    const Font f = wide ? CLOCK_WIDE : CLOCK;
    const std::string far = ::say("%.0f m", std::floor(t.far));
    const double gap = wide ? 14 : 11, w = std::max(ui.wide(far, f), 3.2 * ui.wide("0", f));
    load.w = 14 + 56 + gap + w + 12;
    ui.glass(load, 12, on);
    for (int i = 0; i < LOAD; i++) {
      const double k = soft(fGone[i]), s = 1 - .28 * k, x = load.x + 14 + i % 4 * 15,
                   y = load.y + 11 + i / 4 * 13;
      const Rect r{x + 5.5 * (1 - s), y + 4.5 * (1 - s), 11 * s, 9 * s};
      ui.shade({r.x, r.y + 1, r.w, r.h}, 2, .35 * on);
      ui.spin(r, 2, blend(YOLK, PAPER, std::min(1., k * 1.7)), lerp(1, .22, std::min(1., k * 1.7)) * on,
              14 * PI / 180 * k);
    }
    ui.text(far, load.x + 14 + 56 + gap, load.y + 22 - Ui::size(f) * .725, f, PAPER, on);
  }
  const Rect a = at[SKY];
  double label = 0;
  static const char* const NAMES[6] = {"Sun", "Rain", "Snow", "Mist", "Night", "Changing"};
  double wides[6];
  for (int i = 0; i < 6; i++) label += wides[i] = wide ? soft(fSky[i]) * (7 + ui.wide(NAMES[i], TEXT)) : 0;
  {
    const double each = wide ? 44 : 40;
    double x = wide ? W - right - 52 - 6 - 6 * each - label : left;
    ui.glass({x, a.y - 3, each * 6 + label + 6, 44}, 12);
    x += 3;
    for (int i = 0; i < 6; i++) {
      const double w = each + wides[i], k = fSky[i];
      at[SKY + i] = {x, a.y, w, 38};
      ui.box(at[SKY + i], 9, PAPER, k);
      const uint32_t c = blend(PAPER, INK, k);
      ui.icon(I_SUN + i, x + (wide ? 11 : 9) + 11, a.y + 19, c, lerp(.78, 1, k));
      if (wides[i]) ui.text(NAMES[i], x + 11 + 22 + 7, a.y + 19 - 12.3, TEXT, c, k * k);
      x += w;
    }
  }
  const Rect e = at[EAR], l = at[TORCH], c = at[GEAR_];
  ui.glass(e, 12);
  ui.icon(g.sound.on ? I_EAR : I_MUTE, e.cx(), e.cy(), PAPER);
  ui.glass(l, 12);
  ui.icon(I_TORCH, l.cx(), l.cy(), PAPER);
  {
    const double y = l.y + 3 + 38 * (1 - set.light);
    if (set.light > 0) {
      ui.box({l.x + 3, l.y + 3, 38, 38}, 9, PAPER, 1, y);
      ui.icon(I_TORCH, l.cx(), l.cy(), INK, 1, 0, y);
    }
  }  // the headlights: the button fills up like a glass, and the picture turns dark where it is filled
  if (fTorch > 0) {
    const std::string s = ::say("%.0f%%", set.light * 100);
    const double w = ui.wide(s, TEXT) + 20;
    ui.glass({l.x - 8 - w, l.cy() - 17, w, 34}, 9, fTorch);
    ui.text(s, l.x - 8 - w + 10, l.cy() - 12, TEXT, PAPER, fTorch);
  }
  ui.glass(c, 12);
  ui.icon(I_GEAR, c.cx(), c.cy(), PAPER, 1, PI / 4 * soft(fGear));
  if (open) {
    const Rect p = at[PANEL];
    ui.glass(p, 12);
    const double x = p.x + 14, r = p.r() - 14;
    ui.text("Show FPS", x, p.y + 16, TEXT, PAPER);
    {
      const double k = soft(fCount);
      const Rect s{r - 42, p.y + 16, 42, 24};
      ui.box(s, 9, PAPER, lerp(.22, 1, k));
      ui.box({s.x + 3 + 18 * k, s.y + 3, 18, 18}, 6, blend(PAPER, INK, k));
    }
    auto dial = [&](Spot s, const char* name, const std::string& v, double k) {
      const Rect q = at[s];
      ui.text(name, x, q.y - 24, TEXT, PAPER);
      ui.text(v, r - ui.wide(v, TEXT), q.y - 24, TEXT, PAPER);
      const double y = q.y + 12, to = q.x + 9 + (q.w - 18) * k;
      ui.box({q.x, y - 3, q.w, 6}, 0, PAPER, .22);
      ui.box({q.x, y - 3, q.w * k, 6}, 0, PAPER);
      ui.box({to - 12, y - 15, 24, 30}, 9, GLASS, .55);
      ui.box({to - 9, y - 12, 18, 24}, 6, PAPER);
    };
    dial(DEEP, "Draw distance", ::say("%g\x7f", set.deep), (set.deep - 1) / 4);
    dial(SOFT, "Background blur", ::say("f/%g", STOPS[set.soft]), set.soft / 7.);
  }
  {
    const double w = ui.wide("Drive", GO) + 68, k = soft(fTitle), h = 52,
                 y = H - std::max(H * .05, std::max(30., bottom + 10)) - h;
    at[DRIVE] = {W / 2 - w / 2, y, w, h};
    ui.box({W / 2 - w / 2, y + 10 * (1 - k), w, h}, 10, YOLK, k);
    ui.text("Drive", W / 2 - w / 2 + 34, y + 12 + 10 * (1 - k), GO, INK, k);
  }
  lines(ui, said, NOTE, W / 2, wide ? H * .17 : std::max(H * .17, c.b() + 10), false, soft(fNote));
  lines(ui,
        touch ? "Thumb on the ring, push to drive. Grab the truck to rock it"
              : "W A S D or arrows to drive, Shift to hurry. Grab the truck to rock it on its springs, drag "
                "beside it to look round",
        TEXT, W / 2, touch ? H * .38 : H - std::max(34., bottom), true, soft(fHint));
  at[SETUP] = {};
  if (t.needsHelp && t.phase == Trip::DRIVING) {
    const double w = ui.wide("Set it upright", HELP) + 40,
                 y = H - (touch ? std::max(H * .16, 160.) : H * .16) - 48;
    at[SETUP] = {W / 2 - w / 2, y, w, 48};
    ui.box(at[SETUP], 10, PAPER);
    ui.text("Set it upright", W / 2 - w / 2 + 20, y + 12, HELP, INK);
  }
  if (touch) g.thumb.draw(ui, on);
  ui.box({0, H - 3, W, 3}, 0, PAPER, .14 * on);
  if (best > 0)
    ui.box({0, H - 3, W * clamp(t.far / best), 3}, 0, YOLK,
           on);  // the line below fills up to the farthest drive so far
  if (set.fps) {
    const std::string s = ::say("%.0f FPS", fps);
    const double w = ui.wide(s, SMALL) + 22, h = 31;
    ui.glass({W - right - w, H - bottom - h, w, h}, 12);
    ui.text(s, W - right - w + 11, H - bottom - h + 5, SMALL, PAPER);
  }
  if (fWait > 0) ui.box({0, 0, W, H}, 0, NIGHTFALL, soft(fWait));
}
