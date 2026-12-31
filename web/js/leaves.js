'use strict';
// Every leaf on the trail, one by one: those that lay there from the start and those that come down while you
// play. A leaf stays where it lands until a tyre moves it.
//
// Twelve numbers a leaf, as the picture wants them: x y z size, yaw a b sheet, colour kind.
//   kind 0 lies on the soil: a tilt, b curl, and its height follows the ground     kind 4 is free: a pitch, b
//   roll, and y is its own (in the air, on water, on snow or stone)

const lit = hex => {
  const c = [16, 8, 0].map(s => (((hex >> s) & 255) / 255) ** 2.2 * .80),
        l = c[0] * .3 + c[1] * .6 + c[2] * .1;
  return c.map(v => lerp(l, v, .72));
};  // old leaves are duller than one thinks
const LEAFTONES = [
  0xa9783a, 0x99633a, 0xb99250, 0x7d5638, 0x9a5636, 0x877a48, 0x6c4a36, 0xac723c, 0x8f6840, 0x5e4838,
  0xa8844e, 0x94603e
].map(lit);

/** Those of one plot, thick on the banks and thin on the way, in order along the trail. */
function strew(P) {
  const o = [], r = rng(hash2(P.c + 7000, P.seed) * 4294967296), many = 4650,
        X = Array.from({length: many}, () => P.x0 + r() * PLOT.long).sort((a, b) => a - b);
  for (const x of X) {
    const side = r() < .5 ? -1 : 1, z = middle(x) + side * (r() < .20 ? r() * .42 : .30 + r() ** 1.6 * 2.6),
          c = LEAFTONES[r() * LEAFTONES.length | 0], t = .7 + r() * .6, y = landHeight(x, z), q = P.ford;
    if (q && x > q.x[0] && x < q.x[1] && y < q.level - .004) continue;
    const i = Math.min(PLOT.w - 1, Math.round((x - P.x0) / PLOT.cell)),
          j = Math.round((z - TRAIL.left - middle(x)) / PLOT.cell);
    if (j >= 0 && j < PLOT.d && P.solid[j * PLOT.w + i] > y - .02) continue;
    o.push(
        x, y, z, .018 + r() * .020, r() * TAU, (r() - .5) * .5, .1 + r() * .75, r() < .62 ? 0 : 1, c[0] * t,
        c[1] * t, c[2] * t, 0);
  }
  return new Float32Array(o);
}

class Leaves {
  constructor(world, room = 6000) {
    this.W = world;
    this.cap = 4650 * 3 + room;
    this.data = new Float32Array(this.cap * 12);
    this.along = new Float32Array(this.cap);
    this.bw = Math.ceil(world.w * world.cell / .05);
    this.bd = Math.ceil(world.d * world.cell / .05);
    this.head = new Int32Array(this.bw * this.bd);
    this.next = new Int32Array(this.cap);
    this.home = new Int32Array(this.cap);
    this.look = 0;
    this.t = 0;
    this.changed = [];
    this.flying = [];
    this.open();
  }

  /** The leaves of the three plots the world has now, as they lay before anyone came. */
  open() {
    let n = 0;
    this.starts = [0];
    for (const p of this.W.plots) {
      this.data.set(p.leaves, n * 12);
      n += p.leaves.length / 12;
      this.starts.push(n);
    }
    this.first = this.n = this.old = n;
    for (let i = 0; i < n; i++) this.along[i] = this.data[i * 12];
    this.moving = [];
    this.lying = [];
    this.head.fill(-1);
    this.next.fill(-1);
    this.home.fill(-1);
    this.W.leaf.fill(0);
    this.all = true;
    for (let i = 0; i < n; i++)
      this.link(i, 1);  // moving: in the air or on a tyre. lying: at rest, but on water, snow or stone, which
                        // can go from under it
  }

  /**
   * The world has moved on by a plot: the leaves of the first one go, those of the new one come, and all
   * others stay as they are.
   */
  follow() {
    const W = this.W, D = this.data, gone = this.starts[1], old = this.first, fresh = W.plots[2].leaves,
          more = fresh.length / 12, kept = old - gone, late = [], to = new Int32Array(this.n).fill(-1),
          edge = W.x0 + .02, up = new Set(this.moving.map(m => m.i));
    for (let i = gone; i < old; i++) to[i] = i - gone;
    for (let i = old; i < this.n; i++)
      if (D[i * 12] > edge || up.has(i)) {
        to[i] = kept + more + late.length;
        late.push(i);
      }
    const rest = new Float32Array(late.length * 12);
    late.forEach((i, k) => rest.set(D.subarray(i * 12, i * 12 + 12), k * 12));
    const live =
        this.moving.filter(m => to[m.i] >= 0);  // the first plot's own are far behind, whatever they do
    D.copyWithin(0, gone * 12, old * 12);
    D.set(fresh, kept * 12);
    D.set(rest, (kept + more) * 12);
    this.along.copyWithin(0, gone, old);
    for (let i = 0; i < more; i++) this.along[kept + i] = fresh[i * 12];
    this.starts = [0, this.starts[2] - gone, kept, kept + more];
    this.first = kept + more;
    this.n = this.first + late.length;
    this.old = this.first;
    for (const m of live) m.i = to[m.i];
    this.moving = live;
    this.lying = this.lying.map(i => to[i]).filter(i => i >= 0);
    this.changed = [];
    this.all = true;
    this.head.fill(-1);
    this.next.fill(-1);
    this.home.fill(-1);
    const free = new Uint8Array(this.n);
    for (const m of live) free[m.i] = 1;
    for (let i = 0; i < this.n; i++)
      if (!free[i]) {
        if (i >= kept && i < kept + more)
          this.link(i, 1);
        else
          this.enter(i);
      }
  }

  /**
   * How many of the first leaves lay before x: tells which part of them a picture needs. A tyre never
   * carries one far.
   */
  before(x) {
    let a = 0, b = this.first;
    while (a < b) {
      const m = a + b >> 1;
      if (this.along[m] < x)
        a = m + 1;
      else
        b = m;
    }
    return a;
  }

  enter(i) {
    const W = this.W, D = this.data, a = Math.floor((D[i * 12] - W.x0) / .05),
          b = Math.floor((D[i * 12 + 2] - W.z0 - W.mid(D[i * 12])) / .05);
    this.home[i] = -1;
    if (a < 0 || b < 0 || a >= this.bw || b >= this.bd) return false;
    const c = b * this.bw + a;
    this.next[i] = this.head[c];
    this.head[c] = i;
    this.home[i] = c;
    return true;
  }

  /**
   * Enters leaf i where it lies (s 1) or takes it out (s -1): for finding it again, and for the grip of the
   * ground there.
   */
  link(i, s) {
    const W = this.W, D = this.data, o = i * 12, x = D[o], z = D[o + 2];
    if (s > 0) {
      if (!this.enter(i)) return;
    } else {
      const c = this.home[i];
      if (c < 0) return;
      let k = this.head[c];
      if (k === i)
        this.head[c] = this.next[i];
      else {
        while (this.next[k] !== i) k = this.next[k];
        this.next[k] = this.next[i];
      }
      this.home[i] = -1;
    }
    const R = D[o + 3] * .34 + .003, u = (x - W.x0) / W.cell, v = (z - W.z0 - W.mid(x)) / W.cell,
          q = R / W.cell;
    for (let j = Math.max(0, Math.ceil(v - q)); j <= Math.min(W.d - 1, v + q); j++)
      for (let k = Math.max(0, Math.ceil(u - q)); k <= Math.min(W.w - 1, u + q); k++) {
        const c = j * W.w + k;
        W.leaf[c] = Math.max(0, W.leaf[c] + s * .75);
        if (W.leaf[c] < .01) W.leaf[c] = 0;
      }
  }

  /**
   * A new one comes loose overhead. If there is no room left, the one that has lain longest far from the
   * truck makes way.
   */
  drop(x, y, z, far = [0, 0, 0]) {
    let i = this.n;
    if (i < this.cap)
      this.n++;
    else {
      let k = 0;
      i = -1;
      for (; k < 400; k++) {
        const c = this.old;
        this.old = this.old + 1 < this.cap ? this.old + 1 : this.first;
        if (this.home[c] >= 0 && Math.abs(this.data[c * 12] - far[0]) > 5) {
          i = c;
          break;
        }
      }
      if (i < 0) return;
      this.link(i, -1);
      this.lying = this.lying.filter(c => c !== i);
    }
    const r = Math.random, c = LEAFTONES[r() * LEAFTONES.length | 0], t = .7 + r() * .6;
    this.data.set(
        [
          x, y, z, .020 + r() * .015, r() * TAU, r() * 2 - 1, r() * 2 - 1, r() < .62 ? 0 : 1, c[0] * t,
          c[1] * t, c[2] * t, 4
        ],
        i * 12);
    this.home[i] = -1;
    this.moving.push(
        {i, v: [0, -.1, 0], w: [r() * 3 - 1.5, r() * 4 - 2, r() * 4 - 2], age: r() * 9, fresh: true});
    const D = this.data, o = i * 12, s = D[o + 3];
    D[o + 3] = 0;
    this.changed.push(i);
    this.moving[this.moving.length - 1].size = s;
  }

  /**
   * Takes a leaf up from where it lies. The big picture keeps an empty place for it while it is on its way.
   */
  lift(i, v, more) {
    const D = this.data, o = i * 12, k0 = D[o + 11] < .5,
          y = k0 ? this.W.probe(D[o], D[o + 2]) + .0012 : D[o + 1];
    this.link(i, -1);
    if (!k0) this.lying = this.lying.filter(c => c !== i);
    const r = Math.random,
          m = {i, v, w: [r() * 8 - 4, r() * 16 - 8, r() * 16 - 8], age: r() * 9, size: D[o + 3], ...more};
    D[o + 1] = y;
    D[o + 3] = 0;
    if (k0) {
      D[o + 5] = Math.atan(D[o + 5]);
      D[o + 6] = 0;
    }
    D[o + 11] = 4;
    this.moving.push(m);
    this.changed.push(i);
    return m;
  }

  /**
   * Down: on earth it lies like all the others. On water, snow, ice, stone or wood it keeps its own height.
   */
  land(m) {
    const W = this.W, D = this.data, o = m.i * 12, x = D[o], z = D[o + 2], h = W.probe(x, z), c = W.cellAt,
          l = W.waterAt(x, z);
    D[o + 3] = m.size;
    const bare = W.solid[c] < W.soil[c] && W.snowAt(c) < .0006 && l < h;
    if (bare) {
      D[o + 1] = h;
      D[o + 5] = 0;
      D[o + 6] = .25 + .4 * hash2(m.i, 4);
      D[o + 11] = 0;
    } else {
      D[o + 1] = Math.max(h, l) + .0012;
      D[o + 5] = clamp(Math.atan(W.slopeX) * (l < h), -.6, .6);
      D[o + 6] = 0;
      D[o + 11] = 4;
      this.lying.push(m.i);
    }
    this.link(m.i, 1);
    this.changed.push(m.i);
  }

  step(dt, T, sky) {
    this.t += dt;
    const W = this.W, D = this.data, r = Math.random, n = sky.now, v = T ? T.body.v : [0, 0, 0],
          fast = Math.hypot(v[0], v[2]);
    if (T)
      for (const w of T.wheels) this.meet(dt, w, v, fast);
    const stay = [];
    for (const m of this.moving) {
      const o = m.i * 12;
      m.age += dt;
      if (m.on) {  // it sticks to the tread and goes round with it until it is flung off
        const w = m.on, k = m.at - w.roll, c = Math.cos(k), s = Math.sin(k), R = RIG.wheelR + .0010,
              U = vec.cross(w.a, w.f);
        for (let a = 0; a < 3; a++) D[o + a] = w.c[a] - U[a] * c * R + w.f[a] * s * R + w.a[a] * m.z;
        D[o + 4] = Math.atan2(-w.f[2], w.f[0]);
        D[o + 5] = k;
        D[o + 6] = 0;
        const gone = Math.abs(k - m.from);
        if (gone > m.til || m.age > 12) {
          const q = w.spin * RIG.wheelR;
          m.v = [v[0] - w.f[0] * c * q, Math.max(-.2, -s * q), v[2] - w.f[2] * c * q + (r() - .5) * .2];
          m.on = null;
          m.age = r() * 9;
        }
        stay.push(m);
        continue;
      }
      if (m.rest > 0) {
        m.rest -= dt;
        const k = 1 - Math.exp(-dt * 14);
        D[o + 5] -= D[o + 5] * k;
        D[o + 6] -= D[o + 6] * k;
        D[o + 1] += (Math.max(W.probe(D[o], D[o + 2]), W.waterAt(D[o], D[o + 2])) + .0012 - D[o + 1]) * k;
        if (m.rest <= 0)
          this.land(m);
        else
          stay.push(m);
        continue;
      }
      // air holds it back far more than its weight pulls: it rocks and slides down
      const wind = .16 * n.wind, sway = .13 * Math.sin(m.age * 2.7 + m.i), slow = m.fresh ? 3 : 4.5;
      m.v[0] += ((-wind + sway) - m.v[0]) * (1 - Math.exp(-dt * slow));
      m.v[2] += ((.5 * wind + .12 * Math.cos(m.age * 2.1 + m.i * 2)) - m.v[2]) * (1 - Math.exp(-dt * slow));
      m.v[1] += (-.24 - .09 * Math.sin(m.age * 5.4) - m.v[1]) * (1 - Math.exp(-dt * (m.v[1] > 0 ? 9 : 6)));
      for (let a = 0; a < 3; a++) D[o + a] += m.v[a] * dt;
      D[o + 4] += m.w[0] * dt;
      const calm = Math.exp(-dt * .9);
      m.w[1] = (m.w[1] - Math.sin(D[o + 5]) * 26 * dt) * calm + (r() - .5) * 60 * dt;
      m.w[2] = (m.w[2] - Math.sin(D[o + 6]) * 26 * dt) * calm + (r() - .5) * 60 * dt;
      D[o + 5] += m.w[1] * dt;
      D[o + 6] += m.w[2] * dt;
      D[o + 2] = clamp(D[o + 2], -1.55, 1.55);
      D[o] = clamp(D[o], W.x0 + .05, W.x0 + W.w * W.cell - .05);
      if (D[o + 1] < Math.max(W.probe(D[o], D[o + 2]), W.waterAt(D[o], D[o + 2])) + .002) {
        m.rest = .45;
        m.v = [0, 0, 0];
        for (const a of [5, 6]) D[o + a] = Math.atan2(Math.sin(D[o + a]), Math.cos(D[o + a]));
      }
      stay.push(m);
    }
    this.moving = stay;
    this.float(dt, T, n);
    const f = this.flying;
    f.length = 0;
    for (const m of this.moving) {
      const o = m.i * 12;
      for (let k = 0; k < 12; k++) f.push(k === 3 ? m.size : D[o + k]);
    }
    return f;
  }

  /** What one wheel does to the leaves round its foot. */
  meet(dt, w, v, fast) {
    const W = this.W, D = this.data, r = Math.random, x = w.c[0], z = w.c[2], rim = w.spin * RIG.wheelR,
          spins = Math.abs(rim - (v[0] * w.f[0] + v[2] * w.f[2]));
    if (w.load < .2 || (fast < .02 && spins < .05)) return;
    const l = Math.hypot(w.f[0], w.f[2]) || 1, fx = w.f[0] / l, fz = w.f[2] / l,
          a0 = Math.floor((x - .07 - W.x0) / .05), a1 = Math.floor((x + .07 - W.x0) / .05),
          side = z - W.z0 - W.mid(x), more = .07 * (1 + Math.abs(W.lean(x))),
          b0 = Math.floor((side - more) / .05), b1 = Math.floor((side + more) / .05),
          dir = Math.sign(rim) || 1;
    for (let b = Math.max(0, b0); b <= Math.min(this.bd - 1, b1); b++)
      for (let a = Math.max(0, a0); a <= Math.min(this.bw - 1, a1); a++)
        for (let i = this.head[b * this.bw + a]; i >= 0;) {
          const next = this.next[i], o = i * 12, dx = D[o] - x, dz = D[o + 2] - z, p = dx * fx + dz * fz,
                q = -dx * fz + dz * fx, wet = w.damp;
          if (D[o + 11] < .5 && W.snowAt(W.at(D[o], D[o + 2])) > .003) {
            i = next;
            continue;
          }  // snow keeps what lies under it
          if (Math.abs(p) < .034 && Math.abs(q) < .027) {
            if (D[o + 11] < .5 && (D[o + 6] > .06 || Math.abs(D[o + 5]) > .03)) {
              const k = Math.exp(-dt * 30);
              D[o + 6] *= k;
              D[o + 5] *= k;
              this.changed.push(i);
            }  // pressed flat
            if (spins > .07 && r() < dt * 26 * spins * (1 - .5 * wet)) {
              const s = Math.min(spins, 2) * (.5 + r() * .6);
              this.lift(
                  i, [v[0] - fx * dir * s, .25 + s * (.3 + r() * .5), v[2] - fz * dir * s + (r() - .5) * .5]);
            }  // a wheel that spins throws them out behind
            else if (p * dir < -.012 && Math.abs(rim) > .12 && r() < dt * (1.6 + 3.2 * wet)) {
              const k = Math.asin(clamp(p / RIG.wheelR, -1, 1));
              this.lift(i, [0, 0, 0], {
                    on: w,
                    at: k + w.roll,
                    from: k,
                    til: .9 + r() * (1.1 + 1.8 * wet),
                    z: clamp(q, -.017, .017)
                  })
                  .age = 0;
            }  // some stick, more when wet
          } else if (
              fast > .28 && Math.abs(p) < .07 && Math.abs(q) < .062 &&
              r() < dt * 5 * (fast - .2) * (1 - .8 * wet))
            this.lift(i, [
              v[0] * (.2 + r() * .3), .16 + r() * .3 * fast,
              v[2] * .3 + (Math.abs(q) > .02 ? -fz * 0 + Math.sign(q) * (.15 + r() * .3) * fast * fx : 0)
            ]);  // others are blown aside
          i = next;
        }
  }

  /**
   * Leaves on water ride on it, drift and are pushed off by the truck; when what bore them goes, they sink
   * to the ground. A few each picture, those near the truck always.
   */
  float(dt, T, n) {
    const W = this.W, D = this.data, L = this.lying, p = T ? T.body.p : [0, 0, 0];
    for (let k = 0; k < L.length; k++) {
      const i = L[k], o = i * 12, near = Math.abs(D[o] - p[0]) < 2.5;
      if (!near && (k + this.look) % 30) continue;
      const h = W.probe(D[o], D[o + 2]), c = W.cellAt, l = W.waterAt(D[o], D[o + 2]),
            afloat = l > h + .0015 && W.frozen < .5, step = near ? dt : dt * 30;
      let y = Math.max(h, l) + .0012;
      if (!afloat && W.solid[c] < W.soil[c] && W.snowAt(c) < .0006 && l < h) {
        L[k] = L[L.length - 1];
        L.pop();
        k--;
        this.link(i, -1);
        this.land({i, size: D[o + 3]});
        continue;
      }
      let moved = false;
      if (afloat) {
        let ux = -.010 * n.wind + .003 * Math.sin(this.t * .4 + i),
            uz = .005 * n.wind + .003 * Math.cos(this.t * .33 + i * 2);
        if (T && near) {
          const dx = D[o] - p[0], dz = D[o + 2] - p[2], d = Math.hypot(dx, dz) + .01,
                f = Math.hypot(T.body.v[0], T.body.v[2]);
          if (d < .38 && f > .03) {
            const s = .7 * f * (1 - d / .38);
            ux += dx / d * s + T.body.v[0] * .3 * (1 - d / .38);
            uz += dz / d * s;
          }
        }
        const X = D[o] + ux * step, Z = D[o + 2] + uz * step;
        if (W.waterAt(X, Z) > W.probe(X, Z) + .001) {
          this.link(i, -1);
          D[o] = X;
          D[o + 2] = Z;
          D[o + 4] += .05 * Math.sin(this.t * .3 + i) * step;
          this.link(i, 1);
          moved = true;
        }
      }
      if (moved || Math.abs(D[o + 1] - y) > 1e-4) {
        D[o + 1] = y;
        this.changed.push(i);
      }
    }
    this.look++;
  }
}
