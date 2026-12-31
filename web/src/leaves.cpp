#include "sim.h"

V3 lit(uint32_t hex) {
  double c[3];
  for (int i = 0; i < 3; i++) c[i] = std::pow(((hex >> (16 - i * 8)) & 255) / 255.0, 2.2) * .80;
  const double l = c[0] * .3 + c[1] * .6 + c[2] * .1;
  return {lerp(l, c[0], .72), lerp(l, c[1], .72), lerp(l, c[2], .72)};
}  // old leaves are duller than one thinks

const uint32_t LEAFTONES[12] = {0xa9783a, 0x99633a, 0xb99250, 0x7d5638, 0x9a5636, 0x877a48,
                                0x6c4a36, 0xac723c, 0x8f6840, 0x5e4838, 0xa8844e, 0x94603e};

static V3 toneOf(double r) {
  static const auto all = [] {
    std::array<V3, 12> a;
    for (int i = 0; i < 12; i++) a[i] = lit(LEAFTONES[i]);
    return a;
  }();
  return all[(int)(r * 12)];
}

constexpr int MANY = 4650;

/** Those of one plot, thick on the banks and thin on the way, in order along the trail. */
std::vector<float> strew(const Plot& P) {
  std::vector<float> o;
  o.reserve(MANY * 12);
  Rng r(hash2(P.c + 7000, (int)P.seed) * 4294967296.0);
  std::vector<double> X(MANY);
  for (double& x : X) x = P.x0 + r() * PLOT::longs;
  std::sort(X.begin(), X.end());
  const Pool& q = P.ford;
  for (double x : X) {
    const double side = r() < .5 ? -1 : 1, m = middle(x);
    double off;
    if (r() < .20)
      off = r() * .42;
    else
      off = .30 + std::pow(r(), 1.6) * 2.6;
    const double z = m + side * off;
    const V3 c = toneOf(r());
    const double t = .7 + r() * .6, y = landHeight(x, z);
    if (q.real && x > q.x[0] && x < q.x[1] && y < q.level - .004) continue;
    const int i = std::min(PLOT::w - 1, iround((x - P.x0) / PLOT::cell)),
              j = iround((z - TRAIL::left - m) / PLOT::cell);
    if (j >= 0 && j < PLOT::d && P.solid[j * PLOT::w + i] > y - .02) continue;
    for (double v : {x, y, z, .018 + r() * .020, r() * TAU, (r() - .5) * .5, .1 + r() * .75,
                     r() < .62 ? 0. : 1., c.x * t, c.y * t, c.z * t, 0.})
      o.push_back((float)v);
  }
  return o;
}

Leaves::Leaves(World& W, int room)
    : W(W), cap(MANY * 3 + room), bw(iceil(W.w * W.cell / .05)), bd(iceil(W.d * W.cell / .05)) {
  data.resize(cap * 12);
  along.resize(cap);
  head.resize(bw * bd);
  next.resize(cap);
  home.resize(cap);
  open();
}

/** The leaves of the three plots the world has now, as they lay before anyone came. */
void Leaves::open() {
  int k = 0, s = 1;
  starts[0] = 0;
  for (auto& p : W.plots) {
    std::copy(p->leaves.begin(), p->leaves.end(), &data[k * 12]);
    k += p->leaves.size() / 12;
    starts[s++] = k;
  }
  first = n = old = k;
  for (int i = 0; i < k; i++) along[i] = data[i * 12];
  moving.clear();
  lying.clear();
  std::fill(head.begin(), head.end(), -1);
  std::fill(next.begin(), next.end(), -1);
  std::fill(home.begin(), home.end(), -1);
  std::fill(W.leaf.begin(), W.leaf.end(), 0.f);
  all = true;
  for (int i = 0; i < k; i++) link(i, 1);
}

/** The world has moved on by a plot: the leaves of the first one go, those of the new one come, and all
 * others stay as they are. */
void Leaves::follow() {
  float* D = data.data();
  const auto& fresh = W.plots[2]->leaves;
  const int gone = starts[1], old_ = first, more = fresh.size() / 12, kept = old_ - gone;
  std::vector<int> late, to(n, -1);
  const double edge = W.x0 + .02;
  std::vector<uint8_t> up(n);
  for (auto& m : moving) up[m.i] = 1;
  for (int i = gone; i < old_; i++) to[i] = i - gone;
  for (int i = old_; i < n; i++)
    if (D[i * 12] > edge || up[i]) {
      to[i] = kept + more + late.size();
      late.push_back(i);
    }
  std::vector<float> rest;
  rest.reserve(late.size() * 12);
  for (int i : late) rest.insert(rest.end(), D + i * 12, D + i * 12 + 12);
  std::vector<Mover> live;
  for (auto& m : moving)
    if (to[m.i] >= 0) {
      live.push_back(m);
      live.back().i = to[m.i];
    }  // the first plot's own are far behind, whatever they do
  std::memmove(D, D + gone * 12, kept * 12 * sizeof(float));
  std::copy(fresh.begin(), fresh.end(), D + kept * 12);
  std::copy(rest.begin(), rest.end(), D + (kept + more) * 12);
  std::memmove(along.data(), along.data() + gone, kept * sizeof(float));
  for (int i = 0; i < more; i++) along[kept + i] = fresh[i * 12];
  starts[0] = 0;
  starts[1] = starts[2] - gone;
  starts[2] = kept;
  starts[3] = kept + more;
  first = kept + more;
  n = first + late.size();
  old = first;
  moving = std::move(live);
  std::vector<int> l;
  for (int i : lying)
    if (to[i] >= 0) l.push_back(to[i]);
  lying = std::move(l);
  changed.clear();
  all = true;
  std::fill(head.begin(), head.end(), -1);
  std::fill(next.begin(), next.end(), -1);
  std::fill(home.begin(), home.end(), -1);
  std::vector<uint8_t> free(n);
  for (auto& m : moving) free[m.i] = 1;
  for (int i = 0; i < n; i++)
    if (!free[i]) {
      if (i >= kept && i < kept + more)
        link(i, 1);
      else
        enter(i);
    }
}

/** How many of the first leaves lay before x: tells which part of them a picture needs. A tyre never carries
 * one far. */
int Leaves::before(double x) const {
  return std::lower_bound(along.begin(), along.begin() + first, x, [](float a, double b) { return a < b; }) -
         along.begin();
}

bool Leaves::enter(int i) {
  const float* D = &data[i * 12];
  const int a = ifloor((D[0] - W.x0) / .05), b = ifloor((D[2] - W.z0 - W.mid(D[0])) / .05);
  home[i] = -1;
  if (a < 0 || b < 0 || a >= bw || b >= bd) return false;
  const int c = b * bw + a;
  next[i] = head[c];
  head[c] = i;
  home[i] = c;
  return true;
}

/** Enters leaf i where it lies (s 1) or takes it out (s -1): for finding it again, and for the grip of the
 * ground there. */
void Leaves::link(int i, int s) {
  const float* D = &data[i * 12];
  const double x = D[0], z = D[2];
  if (s > 0) {
    if (!enter(i)) return;
  } else {
    const int c = home[i];
    if (c < 0) return;
    int k = head[c];
    if (k == i)
      head[c] = next[i];
    else {
      while (next[k] != i) k = next[k];
      next[k] = next[i];
    }
    home[i] = -1;
  }
  const double R = D[3] * .34 + .003, u = (x - W.x0) / W.cell, v = (z - W.z0 - W.mid(x)) / W.cell,
               q = R / W.cell;
  for (int j = std::max(0, iceil(v - q)); j <= std::min(W.d - 1.0, v + q); j++)
    for (int k = std::max(0, iceil(u - q)); k <= std::min(W.w - 1.0, u + q); k++) {
      float& l = W.leaf[j * W.w + k];
      l = std::max(0.0, l + s * .75);
      if (l < .01) l = 0;
    }
}

static void forget(std::vector<int>& a, int i) {
  a.erase(std::remove(a.begin(), a.end(), i), a.end());
}

/** A new one comes loose overhead. If there is no room left, the one that has lain longest far from the truck
 * makes way. */
void Leaves::drop(double x, double y, double z, V3 far) {
  int i = n;
  if (i < cap)
    n++;
  else {
    i = -1;
    for (int k = 0; k < 400; k++) {
      const int c = old;
      old = old + 1 < cap ? old + 1 : first;
      if (home[c] >= 0 && std::abs(data[c * 12] - far.x) > 5) {
        i = c;
        break;
      }
    }
    if (i < 0) return;
    link(i, -1);
    forget(lying, i);
  }
  auto r = chance;
  const V3 c = toneOf(r());
  const double t = .7 + r() * .6, size = .020 + r() * .015;
  const double q[12] = {
      x, y, z, 0, r() * TAU, r() * 2 - 1, r() * 2 - 1, r() < .62 ? 0. : 1., c.x * t, c.y * t, c.z * t, 4};
  std::copy(q, q + 12, &data[i * 12]);
  home[i] = -1;
  Mover m{i, {0, -.1, 0}, {r() * 3 - 1.5, r() * 4 - 2, r() * 4 - 2}, r() * 9, size};
  m.fresh = true;
  moving.push_back(m);
  changed.push_back(i);
}

/** Takes a leaf up from where it lies. The big picture keeps an empty place for it while it is on its way. */
Leaves::Mover& Leaves::lift(int i, V3 v) {
  float* D = &data[i * 12];
  const bool k0 = D[11] < .5;
  const double y = k0 ? W.probe(D[0], D[2]) + .0012 : D[1];
  link(i, -1);
  if (!k0) forget(lying, i);
  auto r = chance;
  moving.push_back({i, v, {r() * 8 - 4, r() * 16 - 8, r() * 16 - 8}, r() * 9, D[3]});
  D[1] = y;
  D[3] = 0;
  if (k0) {
    D[5] = std::atan(D[5]);
    D[6] = 0;
  }
  D[11] = 4;
  changed.push_back(i);
  return moving.back();
}

/** Down: on earth it lies like all the others. On water, snow, ice, stone or wood it keeps its own height. */
void Leaves::land(int i, double size) {
  float* D = &data[i * 12];
  const double x = D[0], z = D[2], h = W.probe(x, z), sx = W.slopeX;
  const int c = W.cellAt;
  const double l = W.waterAt(x, z);
  D[3] = size;
  const bool bare = W.solid[c] < W.soil[c] && W.snowAt(c) < .0006 && l < h;
  if (bare) {
    D[1] = h;
    D[5] = 0;
    D[6] = .25 + .4 * hash2(i, 4);
    D[11] = 0;
  } else {
    D[1] = std::max(h, l) + .0012;
    D[5] = l < h ? clamp(std::atan(sx), -.6, .6) : 0;
    D[6] = 0;
    D[11] = 4;
    lying.push_back(i);
  }
  link(i, 1);
  changed.push_back(i);
}

const std::vector<float>& Leaves::step(double dt, const Truck* T, const Weather& sky) {
  t += dt;
  auto r = chance;
  const Now& s = sky.now;
  const V3 v = T ? T->body.v : V3{};
  const double fast = hyp2(v.x, v.z);
  if (T)
    for (const Wheel& w : T->wheels) meet(dt, w, v, fast);
  size_t stay = 0;
  auto keep = [&](const Mover& m) { moving[stay++] = m; };
  for (size_t q_ = 0; q_ < moving.size(); q_++) {
    Mover m = moving[q_];
    float* D = &data[m.i * 12];
    m.age += dt;
    auto ground = [&] { return std::max(W.probe(D[0], D[2]), W.waterAt(D[0], D[2])); };
    if (m.on) {  // it sticks to the tread and goes round with it until it is flung off
      const Wheel& w = *m.on;
      const double k = m.at - w.roll, c = std::cos(k), s = std::sin(k), R = RIG::wheelR + .0010;
      const V3 P = w.c - cross(w.a, w.f) * (c * R) + w.f * (s * R) + w.a * m.z;
      for (int a = 0; a < 3; a++) D[a] = P[a];
      D[4] = std::atan2(-w.f.z, w.f.x);
      D[5] = k;
      D[6] = 0;
      if (std::abs(k - m.from) > m.til || m.age > 12) {
        const double q = w.spin * RIG::wheelR;
        m.v = {v.x - w.f.x * c * q, std::max(-.2, -s * q), v.z - w.f.z * c * q + (r() - .5) * .2};
        m.on = nullptr;
        m.age = r() * 9;
      }
      keep(m);
      continue;
    }
    if (m.rest > 0) {
      m.rest -= dt;
      const double k = 1 - std::exp(-dt * 14);
      D[5] -= D[5] * k;
      D[6] -= D[6] * k;
      D[1] += (ground() + .0012 - D[1]) * k;
      if (m.rest <= 0)
        land(m.i, m.size);
      else
        keep(m);
      continue;
    }
    // air holds it back far more than its weight pulls: it rocks and slides down
    const double wind = .16 * s.wind, sway = .13 * std::sin(m.age * 2.7 + m.i),
                 slow = 1 - std::exp(-dt * (m.fresh ? 3 : 4.5));
    m.v.x += ((-wind + sway) - m.v.x) * slow;
    m.v.z += ((.5 * wind + .12 * std::cos(m.age * 2.1 + m.i * 2)) - m.v.z) * slow;
    m.v.y += (-.24 - .09 * std::sin(m.age * 5.4) - m.v.y) * (1 - std::exp(-dt * (m.v.y > 0 ? 9 : 6)));
    for (int a = 0; a < 3; a++) D[a] += m.v[a] * dt;
    D[4] += m.w[0] * dt;
    const double calm = std::exp(-dt * .9);
    for (int a : {1, 2}) {
      m.w[a] = (m.w[a] - std::sin(D[4 + a]) * 26 * dt) * calm + (r() - .5) * 60 * dt;
      D[4 + a] += m.w[a] * dt;
    }
    D[0] = clamp(D[0], W.x0 + .05, W.x0 + W.w * W.cell - .05);
    {
      const double c = W.mid(D[0]);
      D[2] = clamp(D[2], c - 1.55, c + 1.55);
    }
    if (D[1] < ground() + .002) {
      m.rest = .45;
      m.v = {};
      for (int a : {5, 6}) D[a] = std::atan2(std::sin(D[a]), std::cos(D[a]));
    }
    keep(m);
  }
  moving.resize(stay);
  drift(dt, T, s);
  flying.clear();
  for (const Mover& m : moving) {
    const float* D = &data[m.i * 12];
    for (int k = 0; k < 12; k++) flying.push_back(k == 3 ? (float)m.size : D[k]);
  }
  return flying;
}

/** What one wheel does to the leaves round its foot. */
void Leaves::meet(double dt, const Wheel& w, V3 v, double fast) {
  auto r = chance;
  const double x = w.c.x, z = w.c.z, rim = w.spin * RIG::wheelR,
               spins = std::abs(rim - (v.x * w.f.x + v.z * w.f.z));
  if (w.load < .2 || (fast < .02 && spins < .05)) return;
  double l = hyp2(w.f.x, w.f.z);
  if (l == 0) l = 1;
  const double fx = w.f.x / l, fz = w.f.z / l, side = z - W.z0 - W.mid(x),
               more = .07 * (1 + std::abs(W.lean(x))), dir = rim < 0 ? -1 : 1, wet = w.damp;
  const int a0 = ifloor((x - .07 - W.x0) / .05), a1 = ifloor((x + .07 - W.x0) / .05),
            b0 = ifloor((side - more) / .05), b1 = ifloor((side + more) / .05);
  for (int b = std::max(0, b0); b <= std::min(bd - 1, b1); b++)
    for (int a = std::max(0, a0); a <= std::min(bw - 1, a1); a++)
      for (int i = head[b * bw + a], after; i >= 0; i = after) {
        after = next[i];
        float* D = &data[i * 12];
        const double dx = D[0] - x, dz = D[2] - z, p = dx * fx + dz * fz, q = -dx * fz + dz * fx;
        if (D[11] < .5 && W.snowAt(W.at(D[0], D[2])) > .003) continue;  // snow keeps what lies under it
        if (std::abs(p) < .034 && std::abs(q) < .027) {
          if (D[11] < .5 && (D[6] > .06 || std::abs(D[5]) > .03)) {
            const double k = std::exp(-dt * 30);
            D[6] *= k;
            D[5] *= k;
            changed.push_back(i);
          }  // pressed flat
          if (spins > .07 && r() < dt * 26 * spins * (1 - .5 * wet)) {
            const double s = std::min(spins, 2.0) * (.5 + r() * .6);
            lift(i, {v.x - fx * dir * s, .25 + s * (.3 + r() * .5), v.z - fz * dir * s + (r() - .5) * .5});
          }  // a wheel that spins throws them out behind
          else if (p * dir < -.012 && std::abs(rim) > .12 && r() < dt * (1.6 + 3.2 * wet)) {
            const double k = std::asin(clamp(p / RIG::wheelR, -1, 1));
            Mover& m = lift(i, {});
            m.on = &w;
            m.at = k + w.roll;
            m.from = k;
            m.til = .9 + r() * (1.1 + 1.8 * wet);
            m.z = clamp(q, -.017, .017);
            m.age = 0;
          }  // some stick, more when wet
        } else if (fast > .28 && std::abs(p) < .07 && std::abs(q) < .062 &&
                   r() < dt * 5 * (fast - .2) * (1 - .8 * wet)) {
          const double e = v.x * (.2 + r() * .3), u = .16 + r() * .3 * fast;
          lift(i, {e, u, v.z * .3 + (std::abs(q) > .02 ? sign(q) * (.15 + r() * .3) * fast * fx : 0)});
        }  // others are blown aside
      }
}

/** Leaves on water ride on it, drift and are pushed off by the truck; when what bore them goes, they sink to
 * the ground. A few each picture, those near the truck always. */
void Leaves::drift(double dt, const Truck* T, const Now& s) {
  auto& L = lying;
  const V3 p = T ? T->body.p : V3{};
  for (size_t k = 0; k < L.size(); k++) {
    const int i = L[k];
    float* D = &data[i * 12];
    const bool near = std::abs(D[0] - p.x) < 2.5;
    if (!near && (k + look) % 30) continue;
    const double h = W.probe(D[0], D[2]);
    const int c = W.cellAt;
    const double l = W.waterAt(D[0], D[2]), step = near ? dt : dt * 30, y = std::max(h, l) + .0012;
    const bool afloat = l > h + .0015 && W.frozen < .5;
    if (!afloat && W.solid[c] < W.soil[c] && W.snowAt(c) < .0006 && l < h) {
      L[k] = L.back();
      L.pop_back();
      k--;
      link(i, -1);
      land(i, D[3]);
      continue;
    }
    bool moved = false;
    if (afloat) {
      double ux = -.010 * s.wind + .003 * std::sin(t * .4 + i),
             uz = .005 * s.wind + .003 * std::cos(t * .33 + i * 2);
      if (T && near) {
        const V3 v = T->body.v;
        const double dx = D[0] - p.x, dz = D[2] - p.z, d = hyp2(dx, dz) + .01, f = hyp2(v.x, v.z);
        if (d < .38 && f > .03) {
          const double q = .7 * f * (1 - d / .38);
          ux += dx / d * q + v.x * .3 * (1 - d / .38);
          uz += dz / d * q;
        }
      }
      const double X = D[0] + ux * step, Z = D[2] + uz * step;
      if (W.waterAt(X, Z) > W.probe(X, Z) + .001) {
        link(i, -1);
        D[0] = X;
        D[2] = Z;
        D[4] += .05 * std::sin(t * .3 + i) * step;
        link(i, 1);
        moved = true;
      }
    }
    if (moved || std::abs(D[1] - y) > 1e-4) {
      D[1] = y;
      changed.push_back(i);
    }
  }
  look++;
}
