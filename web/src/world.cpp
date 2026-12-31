// The grid that travels with the truck, and all that wheels and weather do to it.
#include "sim.h"

World::World(double seed, std::vector<std::shared_ptr<Plot>> p) {
  const int n = w * d;
  for (auto* a : {&soil0, &mud0, &soil, &mud, &pack, &track, &solid, &leaf, &catch_}) a->resize(n);
  kind.resize(n);
  pond.resize(n);
  std::fill(levels, levels + 256, -9.f);
  std::fill(one_, one_ + KINDS * KINDS, 1.f);
  fell = none_;
  loft = one_;
  damp = none_;
  print.resize(PRINT::w * PRINT::d);
  sway.resize(w + 2);
  slants.resize(w + 2);
  tops.resize(n);
  grips.resize(n);
  topEra.resize(n);
  gripEra.resize(n);
  open(seed, std::move(p));
}

static double fullness(const std::vector<Pond>& ponds, double none) {
  if (ponds.empty()) return none;
  double a = 0;
  for (auto& q : ponds) a += q.depth / q.max;
  return a / ponds.size();
}

/** Three plots in a row, untouched: the start of a trail, or any other place on it. */
void World::open(double s, std::vector<std::shared_ptr<Plot>> p) {
  brim = fullness(ponds, 0);
  seed = s;
  course(s);
  plots = std::move(p);
  c = plots[0]->c;
  x0 = plots[0]->x0;
  trace();
  ponds.clear();
  std::fill(levels, levels + 256, -9.f);
  for (int k = 0; k < 3; k++) lay(*plots[k], k);
  trunks.clear();
  for (auto& q : plots) trunks.insert(trunks.end(), q->trunks.begin(), q->trunks.end());
  std::fill(leaf.begin(), leaf.end(), 0.f);
  reset();
}

/** Copies plot p into the k-th third of the grid. */
void World::lay(const Plot& p, int k) {
  const int W = PLOT::w, at = k * W;
  auto copy = [&](auto& to, const auto& from) {
    for (int j = 0; j < d; j++) std::copy_n(&from[j * W], W, &to[j * w + at]);
  };
  copy(soil0, p.soil);
  copy(mud0, p.mud);
  copy(soil, p.soil);
  copy(mud, p.mud);
  copy(solid, p.solid);
  copy(catch_, p.catch_);
  copy(kind, p.kind);
  const int base = slot(p.c) * PLOT::most;
  const double full = fullness(ponds, brim);
  for (int j = 0; j < d; j++)
    for (int i = 0; i < W; i++) {
      int id = p.pond[j * W + i];
      pond[j * w + at + i] = id ? id + base : 0;
    }
  for (int i = 1; i <= PLOT::most; i++) levels[base + i] = -9;
  ponds.erase(std::remove_if(ponds.begin(), ponds.end(),
                             [&](const Pond& q) { return q.id > base && q.id <= base + PLOT::most; }),
              ponds.end());
  for (Pond q : p.ponds) {
    q.id += base;
    q.depth = q.max * full;
    ponds.push_back(q);
  }  // as full as the others are by now
  for (auto* A : {&pack, &track, &leaf})
    for (int j = 0; j < d; j++) std::fill_n(&(*A)[j * w + at], W, 0.f);
  pools[k] = p.ford;
  touch(at, 0, at + W, d);
  stirred = true;
}

void World::trace() {
  for (int i = 0; i < w + 2; i++) {
    double x = x0 + i * cell;
    sway[i] = middle(x);
    slants[i] = slant(x);
  }
}

/** Moves the grid on by a plot once the truck is well into the second. Says which plot came, or null. */
std::shared_ptr<Plot> World::follow(double x) {
  if (x < x0 + PLOT::longs * 1.5) return nullptr;
  auto p = supply(c + 3);
  if (!p) return nullptr;
  const int W = PLOT::w;
  auto on = [&](auto& A) {
    std::memmove(A.data(), A.data() + W, (A.size() - W) * sizeof A[0]);
  };  // each row takes the next plot's place; what is wrong at the end of it is laid anew
  for (auto* A : {&soil0, &mud0, &soil, &mud, &pack, &track, &solid, &leaf, &catch_}) on(*A);
  on(kind);
  on(pond);
  pools[0] = pools[1];
  pools[1] = pools[2];
  pools[2] = Pool{};
  plots = {plots[1], plots[2], p};
  std::vector<Box4> left;
  for (auto r : dirty) {
    Box4 q{std::max(0, r.x - W), r.y, r.w + std::min(0, r.x - W), r.d};
    if (q.w > 0) left.push_back(q);
  }
  dirty = left;
  std::memmove(seen, seen + 8, 16 * sizeof(double));
  std::fill(seen + 16, seen + 24, sifted);
  c++;
  x0 = plots[0]->x0;
  trace();
  lay(*p, 2);
  trunks.clear();
  for (auto& q : plots) trunks.insert(trunks.end(), q->trunks.begin(), q->trunks.end());
  return p;
}

/** Everything as it was before the first wheel. The weather stays as it is, or starts as settled as `sky` is.
 */
void World::reset(const Weather* sky) {
  soil = soil0;
  mud = mud0;
  std::fill(track.begin(), track.end(), 0.f);
  std::fill(pack.begin(), pack.end(), 0.f);
  if (sky) {
    for (auto& p : ponds) p.depth = 0;
    for (int k = 0; k < 400; k++) fill(.5, *sky);
    weather(0, *sky);
  }
  std::fill(seen, seen + 24, sifted);
  dirty = {{0, 0, w, d}};
  stirred = true;
  for (int k = 0; k < PRINT::w / PRINT::page; k++) blank(k, -1000000000);
}

/** Height of whatever a wheel would touch at (x, z), ice included. */
double World::height(double x, double z) {
  double u = clamp((x - x0) / cell, 0, w - 1.001), v = clamp((z - z0 - mid(x)) / cell, 0, d - 1.001);
  int i = (int)u, j = (int)v, o = j * w + i;
  double a = u - i, b = v - j,
         y = (top(o) * (1 - a) + top(o + 1) * a) * (1 - b) + (top(o + w) * (1 - a) + top(o + w + 1) * a) * b;
  if (ice > .3 || skim > .3) {
    double l = waterAt(x, z);
    if (l > y) y = lerp(y, l, smooth(.3, 1, frozen));
  }
  return y;
}

/** Which way the water runs at (x, z) and how fast, metres a second. Only right after waterAt() for the same
 * place. */
V2 World::flow(double x, double z) {
  const Pool* p = pool;
  if (!p || !p->bed[3] || ice > .5) return {};
  const double* b = p->bed;
  double g = sign(b[1]), off = (z - mid(x)) * g, u = x - p->at, W = std::abs(b[1]), l = hyp2(b[0], W),
         t = clamp((u * b[0] + off * W) / (l * l), -1, 1), m = hyp2(u - t * b[0], off - t * W),
         leg = hyp2(std::abs(u - sign(off) * b[0]), std::min(std::abs(off) - W, 0.0)),
         k = smooth(-.12, .12, m - leg), v = b[3] * smooth(b[2] + .05, b[2] * .4, std::min(m, leg));
  double ox = -v * (1 - k) * b[0] / l;
  return {ox, -v * g * ((1 - k) * W / l + k) + ox * lean(x)};
}

/** Water level over (x, z), or -9. Leaves in `frozen` how hard that water is, 0 to 1. */
double World::waterAt(double x, double z) {
  int id = pond[at(x, z)];
  frozen = skim;
  pool = nullptr;
  if (id && levels[id] > -8) return levels[id];
  for (const Pool& p : pools)
    if (x > p.x[0] && x < p.x[1] && std::abs(z - mid(x)) < p.across[1]) {
      frozen = ice;
      pool = &p;
      return p.level + rise * p.rises;
    }
  return -9;
}

/** A tyre over (x, z) rolls snow flat and leaves the ground marked. `lowest(a, b)` is the height of its
 * rubber there. Returns how much snow gave way. What it does to mud, see knead. */
double World::press(double x, double z, double fx, double fz, double longs, double wide,
                    const std::function<double(double, double)>& lowest, double dt) {
  const double R = hyp2(longs, wide);
  double out = 0;
  const int i0 = clampi(ifloor((x - R - x0) / cell), 2, w - 3),
            i1 = clampi(iceil((x + R - x0) / cell), 2, w - 3);
  int j0 = d, j1 = 0;
  for (int i = i0; i <= i1; i++) {
    const double s = z0 + sway[i] - z;
    const int a0 = clampi(ifloor((-R - s) / cell), 2, d - 3), a1 = clampi(iceil((R - s) / cell), 2, d - 3);
    j0 = std::min(j0, a0);
    j1 = std::max(j1, a1);
    for (int j = a0; j <= a1; j++) {
      double px = x0 + i * cell - x, pz = s + j * cell, a = px * fx + pz * fz, b = -px * fz + pz * fx;
      if (std::abs(a) > longs || std::abs(b) > wide) continue;
      const int o = j * w + i;
      const double snow = snowAt(o), over = soil[o] + snow - lowest(a, b);
      if (over <= 0) continue;
      if (snow < .008) track[o] = std::min(1.0, track[o] + dt * 14);  // deep snow spares the leaves
      if (snow > .0005) {
        const int k = kind[o];
        const double m = (double)fell[k] * catch_[o], was = std::min(m, (double)pack[o]);
        pack[o] = was + std::min((m - was) * (1 - std::exp(-22 * dt)), over / (.62 * loft[k]));
        out += snow - snowAt(o);
      }  // snow packs to a third and stays, but no flatter than the tyre reaches
    }
  }
  touch(i0 - 1, j0 - 1, i1 + 2, j1 + 2);
  return out;
}

/** Empties page k of the prints. It holds stretch `at` of the trail from now on. */
void World::blank(int k, int at) {
  Page& p = pages[k];
  const int W = PRINT::page;
  if (p.j1 > p.j0) {
    for (int j = p.j0; j < p.j1; j++) std::fill_n(&print[j * PRINT::w + k * W], W, (int16_t)0);
    inked.push_back({k * W, p.j0, W, p.j1 - p.j0});
  }
  p.at = at;
  p.j0 = PRINT::d;
  p.j1 = 0;
}

/** Has clean pages ready round x. Rain, thaw and falling snow wear prints away; one page a picture is enough.
 */
void World::turnPages(double x, double dt, const Weather* sky) {
  const int n = PRINT::w / PRINT::page, W = PRINT::page;
  const double wide = W * PRINT::step;
  for (int c = ifloor((x - PRINT::reach - .1 - TRAIL::back) / wide),
           b = ifloor((x + PRINT::reach + .1 - TRAIL::back) / wide);
       c <= b; c++) {
    int k = ((c % n) + n) % n;
    if (pages[k].at != c) blank(k, c);
  }
  printed = x;
  if (!sky) return;
  worn += (sky->now.rain * .045 + sky->falls * 90 + sky->melt * 40) * dt;
  if (worn < .02) return;
  const int k = wash = (wash + 1) % n;
  Page& p = pages[k];
  const double keep = std::exp(-(worn - p.worn));
  p.worn = worn;
  if (p.j1 <= p.j0 || keep > .995) return;
  const int f = iround(keep * 4096);
  for (int j = p.j0; j < p.j1; j++) {
    int16_t* o = &print[j * PRINT::w + k * W];
    for (int i = 0; i < W; i++) o[i] = o[i] * f / 4096;
  }
  inked.push_back({k * W, p.j0, W, p.j1 - p.j0});
}

/** What a wheel's 150 blocks do to mud. Each that touched the ground since the last picture presses what is
 * under it, for itself: the mud gives way until the rubber bears the rest, and goes where this block pushes
 * it, away from the middle of the tyre, ahead of it, or along with it if the block slides. Nothing is lost:
 * all that is taken in one place is put down in another. Besides, the block leaves its print. Returns how
 * much mud was moved. */
double World::knead(Wheel& wheel, double dt) {
  Tyre& t = wheel.tyre;
  const V3 C = wheel.c;
  const double lf = hyp2(wheel.f.x, wheel.f.z), la = hyp2(wheel.a.x, wheel.a.z), Fx = wheel.f.x / lf,
               Fz = wheel.f.z / lf, Ax = wheel.a.x / la, Az = wheel.a.z / la;
  double moved = 0;
  int i0 = w, i1 = 0, j0 = d, j1 = 0, ink[4] = {PRINT::d, 0, 1000000000, -1000000000};
  for (int b = 0; b < BLOCKS; b++) {
    const double low = t.low[b];
    if (low > 8) continue;
    t.low[b] = 9;
    const int r = b % 5;
    const double x = t.lx[b], z = t.lz[b], u = (x - x0) / cell, v = (z - z0 - mid(x)) / cell;
    const int i = ifloor(u), j = ifloor(v);
    if (i < 3 || j < 3 || i > w - 5 || j > d - 5) continue;
    const int o = j * w + i, near = at(x, z);
    const double wet = std::max((double)damp[kind[near]], .75 * smooth(.006, .020, mud[near])),
                 snow = snowAt(near), sx = x - t.fx[b], sz = z - t.fz[b], slid = hyp2(sx, sz), a = u - i,
                 c = v - j,
                 hold =
                     lerp(.0036, .0012, wet) /
                     (1 +
                      260 * std::min(
                                slid,
                                .01));  // hold: how far the rubber is squeezed by what the mud can bear, the
                                        // wetter the less, and less again where a sliding block shears it
    // where to: outward from the middle of the tyre, ahead of the hub forward and behind it back, and with a
    // block that slides
    const double side = wheel.side * TREAD::across[r] / .0176,
                 ahead = clamp(((x - C.x) * Fx + (z - C.z) * Fz) / .036, -1, 1) * .55,
                 drag = std::min(1.0, slid / .004) / (slid + 1e-9) * 1.3,
                 dx = Ax * side + Fx * ahead + sx * drag, dz = Az * side + Fz * ahead + sz * drag,
                 l = hyp2(dx, dz);
    if (snow < .004 && solid[near] < soil[near]) {
      const double rate = 1 - std::exp(-dt * (14 + 900 * slid)),
                   W4[4] = {(1 - a) * (1 - c), a * (1 - c), (1 - a) * c, a * c};
      const int to[4] = {o, o + 1, o + w, o + w + 1};
      double sum = 0;
      for (int k = 0; k < 4; k++) {
        const int q = to[k];
        const double sunk = soil[q] + snow - low - hold;
        if (sunk <= 0 || mud[q] < .0006 || solid[q] > soil[q]) continue;
        const double m = std::min(mud[q] - .0005, sunk) * rate * W4[k];
        soil[q] -= m;
        mud[q] -= m;
        sum += m;
      }
      if (sum > 0) {
        moved += sum;
        if (l > .35)
          heap(x + dx / l * .0205, z + dz / l * .0205, sum, near);
        else {
          heap(x + Ax * .0205, z + Az * .0205, sum / 2, near);
          heap(x - Ax * .0205, z - Az * .0205, sum / 2, near);
        }
        i0 = std::min(i0, i);
        i1 = std::max(i1, i);
        j0 = std::min(j0, j);
        j1 = std::max(j1, j);
      }
    }
    // the print: as deep as the ground is soft, no deeper than the tread
    const double soft = solid[near] > soil[near] ? 0
                        : snow > .001            ? std::min(.0030, snow * .5)
                                                 : std::min(.0030, mud[near] * lerp(.34, .62, wet)),
                 deep = std::min(soft, .0008 + (top(near) - low) * .55);
    if (deep > .00025 && (deep > t.done[b] + .0004 || slid > .0010)) {
      const bool far = slid > .0010;
      const double over =
          imprint(x, z, far ? sx : 0, far ? sz : 0, Fx, Fz, Ax, Az, TREAD::half[r],
                  sign(TREAD::across[r]) * .3, deep, l > .01 ? dx / l : 0, l > .01 ? dz / l : 0, ink);
      if (over > 0 && snow < .001) heap(x, z, over, near);
      t.done[b] = std::max(deep, (double)t.done[b]);
    }
    if (snow < .002 && mud[near] > .005) t.clay[b] = std::min(1.0, t.clay[b] + dt * (3 + 6 * wet));
  }
  if (ink[3] > ink[2]) blot(ink);
  const int n = at(C.x, C.z);
  if (moved > 1e-7 || mud[n] > .004) {
    const int I = n % w, J = n / w;
    i0 = std::min(i0, I) - 6;
    i1 = std::max(i1, I) + 6;
    j0 = std::min(j0, J) - 6;
    j1 = std::max(j1, J) + 6;
    slump(i0, j0, i1, j1, dt);
    touch(i0 - 1, j0 - 1, i1 + 2, j1 + 2);
  }
  return moved;
}

/** Puts so much mud down at (x, z), shared by the four cells there. Not onto stone or wood: then it stays at
 * cell `from`. */
void World::heap(double x, double z, double much, int from) {
  const double u = clamp((x - x0) / cell, 1, w - 3), v = clamp((z - z0 - mid(x)) / cell, 1, d - 3);
  const int i = (int)u, j = (int)v, o = j * w + i;
  const double a = u - i, b = v - j;
  double sum = 0, q[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
  for (int k = 0; k < 4; k++) {
    const int c = o + (k & 1) + (k >> 1) * w;
    if (solid[c] > soil[c]) q[k] = 0;
    sum += q[k];
  }
  if (sum < .05) {
    soil[from] += much;
    mud[from] += much;
    return;
  }
  for (int k = 0; k < 4; k++)
    if (q[k]) {
      const int c = o + (k & 1) + (k >> 1) * w;
      const double m = much * q[k] / sum;
      soil[c] += m;
      mud[c] += m;
    }
}

/** The print of one block that came down at (x - sx, z - sz) and is at (x, z) now: a dent of its own shape,
 * and what it squeezes out stands round it, most of it on the side it pushes to (dx, dz). Returns what found
 * no room there, as metres on a cell of the grid. */
double World::imprint(double x, double z, double sx, double sz, double Fx, double Fz, double Ax, double Az,
                      double half, double tilt, double deep, double dx, double dz, int ink[4]) {
  constexpr double f = PRINT::step, longs = .0043;
  constexpr int W = PRINT::w, far = 5;
  const int n = std::min(6, 1 + iceil(hyp2(sx, sz) / .0024));
  const double D = -deep / PRINT::unit, brim = -D * .55, skew = lean(x);
  const int deepJ = std::min(30, far + iceil(std::abs(skew) * 4));
  float cov[11 * 61];
  double lost = 0;  // what finds no room there goes to the grid
  for (int s = 1; s <= n; s++) {
    const double back = 1 - (double)s / n, xs = x - sx * back, X = (xs - TRAIL::back) / f,
                 Z = (z - sz * back - TRAIL::left - mid(xs)) / f;
    const int I = iround(X), J = iround(Z);
    if (J < deepJ || J > PRINT::d - deepJ - 1) continue;
    double out = 0, room = 0;
    const double la = longs / f + .5, lb = half / f + .5, a0 = I - X, b0 = J - Z, gz = Az,
                 gx = Ax + skew * gz, ez = Fz - Az * tilt,
                 ex = Fx - Ax * tilt + skew * ez;  // the sheet is laid along the way like the grid. all in
                                                   // points of the sheet from here on
    for (int j = -deepJ, k = 0; j <= deepJ; j++) {
      const double pz = b0 + j;
      int16_t* row = &print[(J + j) * W];
      double g = (a0 - far) * gx + pz * gz, e = (a0 - far) * ex + pz * ez;
      for (int i = -far; i <= far; i++, k++, g += gx, e += ex) {
        const double a = la - std::abs(e), b = lb - std::abs(g), low = a < b ? a : b;
        if (low <= -2.1) {
          cov[k] = 0;
          continue;
        }  // too far out
        const double in = low <= 0 ? 0 : (a < 1 ? a : 1) * (b < 1 ? b : 1);
        double q = 0;
        if (in > 0) {
          int16_t& P = row[(I + i) & (W - 1)];
          const double v = P;
          if (v > D) {
            const double m = (v - D) * in;
            P = (int16_t)(v - m);
            out += m;
          }
        }
        if (in < 1) {
          const double m = low > .5 ? 0 : .5 - low, px = a0 + i, qz = pz + skew * px;
          q = (1 - in) * (1 - m / 2.6) *
              (1 + .75 * (px * dx + qz * dz) / (std::sqrt(px * px + qz * qz) + 1e-6));
          room += q;
        }
        cov[k] = q;
      }
    }
    if (out > 0 && room > 0)
      for (int j = -deepJ, k = 0; j <= deepJ; j++)
        for (int i = -far; i <= far; i++, k++)
          if (cov[k] > 0) {
            int16_t& P = print[(J + j) * W + ((I + i) & (W - 1))];
            const double v = P, want = v + out / room * cov[k], to = std::min(want, std::max(v, brim));
            P = (int16_t)to;
            lost += want - to;
          }
    ink[0] = std::min(ink[0], J - deepJ);
    ink[1] = std::max(ink[1], J + deepJ + 1);
    ink[2] = std::min(ink[2], I - far);
    ink[3] = std::max(ink[3], I + far + 1);
  }
  return lost * PRINT::unit / 64;
}

/** Notes where fresh print is, for the pages and for the card. */
void World::blot(const int k_[4]) {
  const int j0 = k_[0], j1 = k_[1], i0 = k_[2], i1 = k_[3], W = PRINT::page, n = PRINT::w / PRINT::page;
  for (int c = ifloor((double)i0 / W); c <= ifloor((i1 - 1.0) / W); c++) {
    Page& p = pages[((c % n) + n) % n];
    p.j0 = std::min(p.j0, j0);
    p.j1 = std::max(p.j1, j1);
  }
  for (int a = i0; a < i1;) {
    int x = a & (PRINT::w - 1), k = std::min(i1 - a, PRINT::w - x);
    inked.push_back({x, j0, k, j1 - j0});
    a += k;
  }
}

/** Mud that stands too steep runs down, the wetter the sooner. What one cell gives, its neighbour gets. */
void World::slump(int i0, int j0, int i1, int j1, double dt) {
  const double k = std::min(.24, dt * 9);
  i0 = std::max(1, i0);
  j0 = std::max(1, j0);
  i1 = std::min(w - 2, i1);
  j1 = std::min(d - 2, j1);
  for (int j = j0; j <= j1; j++)
    for (int i = i0; i <= i1; i++) {
      const int o = j * w + i;
      const double stand = cell * lerp(.95, .50, damp[kind[o]]);
      for (int q : {o + 1, o + w}) {
        const double diff = (double)soil[o] - soil[q], over = std::abs(diff) - stand;
        if (over <= 0) continue;
        const int hi = diff > 0 ? o : q, lo = diff > 0 ? q : o;
        if (mud[hi] < .0035 || solid[lo] > soil[lo] || solid[hi] > soil[hi]) continue;
        const double m = std::min(mud[hi] - .003, over * k);
        soil[hi] -= m;
        mud[hi] -= m;
        soil[lo] += m;
        mud[lo] += m;
      }
    }
}

/** Height at (x, z) like height(), and from the same four cells its slope (slopeX, slopeZ) and which cell is
 * nearest (cellAt). */
double World::probe(double x, double z) {
  double u = clamp((x - x0) / cell, 0, w - 1.001), v = clamp((z - z0 - mid(x)) / cell, 0, d - 1.001);
  const int i = (int)u, j = (int)v, o = j * w + i;
  const double a = u - i, b = v - j, p = held(o), q = held(o + 1), r = held(o + w), s = held(o + w + 1);
  cellAt = o + (a > .5 ? 1 : 0) + (b > .5 ? w : 0);
  double y = (p * (1 - a) + q * a) * (1 - b) + (r * (1 - a) + s * a) * b, k = 1;
  if (ice > .3 || skim > .3) {
    double l = waterAt(x, z);
    if (l > y) {
      double f = smooth(.3, 1, frozen);
      y = lerp(y, l, f);
      k = 1 - f;
    }
  }
  slopeZ = k * ((r - p) * (1 - a) + (s - q) * a) / cell;
  slopeX = k * ((q - p) * (1 - b) + (s - r) * b) / cell - slopeZ * slants[i];
  return y;  // a step along a row is one sideways, too
}

/** How well rubber holds on one cell: earth, stone, mud, snow, ice, and leaves, which slide on one another.
 */
double World::grip(int o) {
  const int k = kind[o], id = pond[o];
  if ((skim > .55 && id && levels[id] > soil[o] + .004) ||
      (ice > .55 && waterAt(x0 + (o % w) * cell, z0 + (o / w) * cell + sway[o % w]) > soil[o] + .004))
    return .17;
  const double all = (double)fell[k] * catch_[o], rolled = std::min(all, (double)pack[o]),
               loose = clamp((all - rolled) / .012), packed = clamp(rolled / .008) * (1 - loose),
               muddy = solid[o] > soil[o] ? 0 : clamp((mud[o] - .003) / .012), wet = damp[k];
  double mu = lerp(1.08, .86, wet);
  const double l = leaf[o];
  if (l > 0 && all < .002) mu *= lerp(1, lerp(.82, .62, wet), std::min(1.0, l));
  mu = lerp(mu, lerp(.66, .54, wet), muddy);
  mu = lerp(mu, .56, loose);
  return lerp(mu, .47, packed);
}

void World::touch(int i0, int j0, int i1, int j1) {
  i0 = clampi(i0, 0, w);
  i1 = clampi(i1, 0, w);
  j0 = clampi(j0, 0, d);
  j1 = clampi(j1, 0, d);
  if (i1 <= i0 || j1 <= j0) return;
  for (Box4& r : dirty)
    if (i0 < r.x + r.w && i1 > r.x && j0 < r.y + r.d && j1 > r.y) {
      int a = std::min(r.x, i0), b = std::min(r.y, j0);
      r.w = std::max(r.x + r.w, i1) - a;
      r.d = std::max(r.y + r.d, j1) - b;
      r.x = a;
      r.y = b;
      return;
    }  // one card transfer for what overlaps
  dirty.push_back({i0, j0, i1 - i0, j1 - j0});
}

/** Takes over what the weather has done to the ground, and lets the puddles rise and fall. */
void World::weather(double dt, const Weather& sky) {
  if (sky.stirred || skim != sky.skim || ice != sky.ice || rise != sky.pools) stirred = true;
  fell = sky.snow;
  loft = sky.loft;
  damp = sky.damp;
  ice = sky.ice;
  skim = sky.skim;
  rise = sky.pools;
  fill(dt, sky);
  for (const Pond& p : ponds) {
    float l = p.depth > .0002 ? p.floor + p.depth : -9;
    if (levels[p.id] != l) {
      levels[p.id] = l;
      stirred = true;
    }
  }
  // tracks fill in while it snows, and in a thaw they go with the snow, so that old ones do not come back
  // with the next fall. A few columns at a time
  sifted += sky.falls * dt;
  if (sky.melt > 1e-6 || sky.falls > 1e-6) {
    const int s = slice, wide = (w + 23) / 24, i0 = s * wide, i1 = std::min(w, i0 + wide);
    const double fresh = (sifted - seen[s]) * .28;
    seen[s] = sifted;
    slice = (s + 1) % 24;
    bool changed = false;
    for (int j = 0; j < d; j++)
      for (int i = i0; i < i1; i++) {
        const int o = j * w + i;
        const double p = pack[o];
        if (p > 0) {
          float q = std::max(0.0, std::min(p - fresh, (double)fell[kind[o]] * catch_[o]));
          if (q != pack[o]) {
            pack[o] = q;
            changed = true;
          }
        }
      }
    if (changed) touch(i0, 0, i1, d);
  }
}

/** Rain and melting snow run into the hollows once the ground is soaked. The deeper ones last longest. */
void World::fill(double dt, const Weather& sky) {
  if (sky.skim > .5) return;
  const Now& n = sky.now;
  const double runs = (n.rain * .00050 + sky.melt * .40) * smooth(.62, .92, sky.wet);
  for (Pond& p : ponds) {
    double q = p.depth / p.max * 8;
    int i = std::min(7, (int)q);
    double wide = lerp(p.wide[i], p.wide[i + 1], q - i);
    p.depth = clamp(p.depth + (runs * p.gain / (.14 + wide) - .00008 - .00022 * n.sun * (.35 + p.sun)) * dt,
                    0, p.max);
  }
}

/** Where a careful driver would be, across the trail. way: -1 left round the stump, 1 right. */
double World::lane(double x, int way) {
  const Part& p = part(partOf(x));
  return middle(x) + (p.type == FORK ? bump(x - p.x, -1.45, 1.55, .75) * (way < 0 ? -.37 : .36) *
                                           std::sqrt(1 + sq(slant(x)))
                                     : 0);
}

// ---- weather

const Now WEATHERS[5] = {
    {1, .08, 0, 0, .10, .30, 16, 0}, {0, 1, 1, 0, .42, .70, 9, 0}, {.10, .8, 0, 1, .40, .38, -5, 0},
    {.22, .6, 0, 0, 1, .06, 5, 0},   {0, .3, 0, 0, 1, .10, 6, 1},  // moonlight through fog
};
constexpr double ROUND[3] = {26, 24, 38};  // changeable weather: sun, rain, snow, and seconds of each

Weather::Weather(int k)
    : kind(k) {  // common kinds count for more in the averages: few places are as dry or as soggy as can be
  double sum = 0;
  for (int o = 0; o < N; o++) sum += share[o] = std::exp(-sq(((o % KINDS) / (KINDS - 1.0) - .34) / .26));
  for (float& s : share) s /= sum;
  settle();
}

/** Jump to how it looks after hours of this weather: only for the first picture. */
void Weather::settle() {
  now = WEATHERS[kind];
  for (int o = 0; o < N; o++) {
    snow[o] = 0;
    damp[o] = .1;
    slush[o] = 0;
    heat[o] = now.warm;
    loft[o] = 1;
  }
  ice = skim = pools = glaze = drip = 0;
  for (int k = 0; k < 320; k++) ground(.5);
}

void Weather::choose(int k) {
  automatic = k == AUTO;
  if (automatic)
    clock = 0;
  else
    kind = k;
}

void Weather::step(double dt, World* world) {
  if (automatic && (clock += dt) > (kind < 3 ? ROUND[kind] : 12)) {
    clock = 0;
    kind = kind < 3 ? (kind + 1) % 3 : 0;
  }
  const double ease = 1 - std::exp(-dt / 2.2);
  for (double Now::*m :
       {&Now::sun, &Now::cloud, &Now::rain, &Now::snow, &Now::fog, &Now::wind, &Now::warm, &Now::night})
    now.*m += (WEATHERS[kind].*m - now.*m) * ease;
  ground(dt);
  if (world) world->weather(dt, *this);
  flash *= std::exp(-dt * 7);
  bolt = 0;
  if (now.rain > .9 && (nextBolt -= dt) < 0) {
    nextBolt = 9 + chance() * 14;
    flash = 1;
    bolt = 1;
  }  // far lightning, only in full rain
}

/** The ground, dt seconds on. */
void Weather::ground(double dt) {
  const Now& n = now;
  constexpr int K = KINDS;
  const double air = n.warm, fall = air < 3 ? n.snow * DEEPEST / 32 : 0, mist = smooth(.6, .95, n.fog),
               thawing = smooth(-1, 4, air);
  double gone_ = 0, deep = 0, damps = 0, soft = 0, cov = 0, stir = 0;
  double toward[K];
  for (int l = 0; l < K; l++) toward[l] = 1 - std::exp(-dt / lerp(1.6, 9, l / (K - 1.0)));
  for (int o = 0; o < N; o++) {
    const double sun = n.sun * (o / K) / (K - 1), low = (o % K) / (K - 1.0), m0 = snow[o], w0 = damp[o];
    double T = heat[o];
    // leaves follow the air within seconds, soggy ground takes a while, and under snow it stays at freezing
    T += (air + 9 * sun - T) * toward[o % K];
    if (m0 > .0004 && T > .3) T = .3;
    heat[o] = T;
    // so the first flakes melt where they land, and snow lies on leaves before it lies on earth, and on earth
    // before mud
    const double holds = smooth(1.4, -1.2, T), lands = fall * holds * dt;
    // warm air takes it slowly everywhere, sun takes it fast where it falls, rain washes it down
    const double heats = (.00070 * clamp((air - .5) / 15.5, 0, 1.2) + .00118 * sun * thawing +
                          .00050 * n.rain * clamp(air / 9, 0, 1.2)) *
                         (.88 + .28 * low),
                 gone = std::min(m0 + lands, heats * dt), m = std::min(DEEPEST, m0 + lands - gone);
    snow[o] = m;
    // wet: from rain, from melting, from mist. Dry again by sun and wind, humps and leaves first
    double w = w0 + dt * (n.rain * (1.03 - w0) / lerp(4.8, 2.6, low) + (gone > 1e-9 ? (1 - w0) / 2.2 : 0) +
                          (fall > 1e-5 ? n.snow * (1 - holds) * std::max(0.0, .8 - w0) / 3 : 0) +
                          mist * std::max(0.0, .40 + .25 * low - w0) / 9);
    if (m < .0003)
      w -= dt * (1 - smooth(.05, .4, n.rain)) * (.15 + .85 * thawing) *
           (.007 + .016 * n.wind + .062 * sun + .014 * n.sun) * (1.2 - .8 * low) * (1 - mist);
    w = clamp(w, .04 + .10 * low, 1);
    damp[o] = w;
    const double q =
        clamp(slush[o] + dt * ((gone > 1e-9 ? 1 / 3.2 : 0) - (lands > 1e-9 || air < 0 ? 1 / 4.5 : 0)));
    slush[o] = q;
    loft[o] = 1 - .35 * q;
    stir = std::max(stir, std::max(std::abs(m - m0) * 40, std::abs(w - w0)));
    const double s = share[o];
    if (gone > 0) gone_ += s * gone;
    deep += s * m;
    damps += s * w;
    soft += s * m * q;
    cov += s * smooth(.0004, .004, m);
  }
  stirred = stir > 1e-6;
  falls = fall;
  melt = dt > 0 ? gone_ / dt : 0;
  depth = deep;
  wet = damps;
  if (depth > 1e-5) thaw = soft / depth;
  cover = cov;
  // puddles freeze and thaw soon, open water last. Snow that lies on the ice has to go before the ice does
  skim = approach(skim, air < 0 && heat[5 * K + 10] < .5 ? 1 : air > .5 ? 0 : skim, dt / (air < 0 ? 6 : 4));
  const bool hard = air < 0 && heat[5 * K + K - 1] < .5;
  const double lain = glaze;
  if (hard || lain < .002) ice = approach(ice, hard ? 1 : air > .5 ? 0 : ice, dt / (hard ? 9 : 8));
  glaze =
      ice < .3
          ? 0
          : clamp(lain + (ice > .7 ? fall : 0) * dt -
                      (.00070 * clamp((air - .5) / 15.5, 0, 1.2) + .0007 * n.sun * thawing + .0005 * n.rain) *
                          dt,
                  0, DEEPEST);
  if (ice < .5) {
    double flow = clamp(n.rain + melt * 650);
    pools = approach(pools, flow, dt / (flow > pools ? 12 : 34));
  }
  drip = std::max(n.rain, approach(drip, clamp(melt * 500), dt / 14));  // crowns go on dripping for a while
}
