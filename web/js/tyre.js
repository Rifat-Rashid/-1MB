'use strict';
// One tyre: 150 blocks of rubber, 30 round and 5 across. Each is squeezed, bent and dragged by the bit of
// ground that is under it, and by nothing else. What the wheel feels is only the sum of them.

const TREAD = {
  round: 30,
  across: [-.0176, -.0083, 0, .0083, .0176],
  tall:
      [.0573, .0579, .058, .0579, .0573],  // places across the tyre and how far out each row reaches, metres
  half: [.0042, .0034, .0034, .0034, .0042],  // half as wide as this
  squeeze: 100,
  bend: 60,
  damp: .36,  // newtons a metre for one block, pressed and pushed aside, and what slows it
  most: .022,
  spring: 38,  // no block gives more than this; how fast a free one springs back
};
const BLOCKS = TREAD.round * TREAD.across.length, SIN = Math.sin(TAU / TREAD.round),
      COS = Math.cos(TAU / TREAD.round);

class Tyre {
  constructor() {
    this.deep = new Float32Array(BLOCKS);
    this.along = new Float32Array(BLOCKS);
    this.aside = new Float32Array(BLOCKS);  // squeezed, bent along the way and to the side, metres
    this.push = new Float32Array(BLOCKS);
    this.hold = new Float32Array(BLOCKS);
    this.last = new Int32Array(BLOCKS).fill(-9);
    this.ids = new Int32Array(BLOCKS);
    // what each block has done to the ground since the last picture (World.knead): its lowest point, where it
    // came down and where it is now, how deep its print is by now, and the mud that sticks to it
    this.low = new Float32Array(BLOCKS).fill(9);
    this.fx = new Float64Array(BLOCKS);
    this.fz = new Float64Array(BLOCKS);
    this.lx = new Float64Array(BLOCKS);
    this.lz = new Float64Array(BLOCKS);
    this.done = new Float32Array(BLOCKS);
    this.clay = new Float32Array(BLOCKS);
    this.up = [0, 1, 0];
    this.turn = 0;
    this.n = 0;
    this.now = 0;
    this.N = 0;
    this.dir = [0, 1, 0];
    this.at = [0, 0, 0];
    this.deepest = 0;
    this.grip = 1;
    this.leafy = 0;
    this.slid = 0;
    this.Fl = this.Ft = 0;
  }

  clear() {
    this.deep.fill(0);
    this.along.fill(0);
    this.aside.fill(0);
    this.last.fill(-9);
    this.low.fill(9);
    this.done.fill(0);
    this.n = 0;
  }

  /** Block i of row r stands at this angle of the wheel; every other row is shifted by half a block. */
  static angle(i, r) {
    return (i + (r & 1) * .5) / TREAD.round * TAU;
  }

  /**
   * How far to both sides of straight down (radians) a block could possibly touch: none that stands higher
   * than the highest ground about the wheel does, so those need no asking.
   */
  reach(W, C, ay) {
    if (!W.still || W.ice > .3 || W.skim > .3) return 9;
    const q = this.about ||= {era: -1, x: 0, z: 0, top: 0};
    if (q.era !== W.era || Math.abs(C[0] - q.x) > .02 || Math.abs(C[2] - q.z) > .02) {
      q.era = W.era;
      q.x = C[0];
      q.z = C[2];
      const far = .098, w = W.w, cz = C[2] - W.z0 - W.mid(C[0]), wide = far * (1 + Math.abs(W.lean(C[0]))),
            i0 = clamp(Math.floor((C[0] - far - W.x0) / W.cell), 0, w - 1),
            i1 = clamp(Math.ceil((C[0] + far - W.x0) / W.cell), 0, w - 1),
            j0 = clamp(Math.floor((cz - wide) / W.cell), 0, W.d - 1),
            j1 = clamp(Math.ceil((cz + wide) / W.cell), 0, W.d - 1);
      let top = -99;
      for (let j = j0; j <= j1; j++)
        for (let i = i0; i <= i1; i++) {
          const h = W.held(j * w + i);
          if (h > top) top = h;
        }
      q.top = top + .0016;  // and a leaf on it
    }
    const k = (C[1] - q.top - Math.abs(ay) * .0177) / TREAD.tall[2];
    return k >= 1 ? 0 : k <= 0 ? 9 : Math.acos(k) + .02;
  }

  /**
   * Which blocks touch, and how hard. C: hub, u f a: the wheel's up, forward and axle, turn: how far it has
   * rolled, lean: where straight down is, side: 1 right, -1 left (that wheel is mounted the other way round).
   */
  touch(W, C, ux, uy, uz, fx, fy, fz, ax, ay, az, turn, lean, side) {
    const T = TREAD, pitch = TAU / T.round, wide = Math.min(1.40, this.reach(W, C, ay));
    let N = 0, nx = 0, ny = 0, nz = 0, px = 0, py = 0, pz = 0, n = 0, deepest = 0, grip = 0, leafy = 0,
        t_ = 0;
    this.now++;
    this.turn = turn;
    this.up[0] = ux;
    this.up[1] = uy;
    this.up[2] = uz;
    const peak = wide < 1.40 ? this.about.top : 1e9;
    for (let r = 0; r < 5; r++) {
      const R = T.tall[r], e = side * T.across[r], shift = (r & 1) * .5,
            mid = side > 0 ? lean + turn - Math.PI / 2 : 1.5 * Math.PI - turn - lean,
            i0 = Math.ceil((mid - wide) / pitch - shift), i1 = Math.floor((mid + wide) / pitch - shift);
      const th = (i0 + shift) * pitch, t = side > 0 ? th + Math.PI / 2 - turn : 1.5 * Math.PI - th - turn;
      let c = Math.cos(t) * R, s = Math.sin(t) * R;
      const sp = side > 0 ? SIN : -SIN;
      for (let i = i0; i <= i1; i++, t_ = c * COS - s * sp, s = s * COS + c * sp,
               c = t_) {  // from one block to the next is always the same turn
        const y = C[1] - uy * c + fy * s + ay * e;
        if (y >= peak) continue;
        const x = C[0] - ux * c + fx * s + ax * e, z = C[2] - uz * c + fz * s + az * e;
        let h = W.probe(x, z);
        const o = W.cellAt, leaf = W.leaf[o];
        if (leaf > 0) h += leaf > 3 ? .0015 : leaf * .0005;
        if (h <= y) continue;  // leaves are something to stand on, if not much
        const gx = -W.slopeX, gz = -W.slopeZ, m = 1 / Math.sqrt(gx * gx + 1 + gz * gz),
              pen = Math.min((h - y) * m, T.most), f = T.squeeze * pen,
              b = ((i % T.round) + T.round) % T.round * 5 + r;
        if (this.last[b] < this.now - 1)
          this.along[b] = this.aside[b] = this.done[b] = 0;  // it has just come down
        if (this.low[b] > 8) {
          this.fx[b] = x;
          this.fz[b] = z;
          this.low[b] = y;
        } else if (y < this.low[b])
          this.low[b] = y;
        this.lx[b] = x;
        this.lz[b] = z;
        this.last[b] = this.now;
        this.deep[b] = pen;
        this.push[b] = f;
        const mu = this.hold[b] = W.gripHeld(o);
        this.ids[n++] = b;
        N += f;
        nx += gx * m * f;
        ny += m * f;
        nz += gz * m * f;
        px += x * f;
        py += y * f;
        pz += z * f;
        grip += mu * f;
        if (leaf > 0) leafy += f * Math.min(1, leaf);
        if (pen > deepest) deepest = pen;
      }
    }
    this.n = n;
    this.N = N;
    this.deepest = deepest;
    if (N < 1e-6) {
      this.leafy = 0;
      return 0;
    }
    this.grip = grip / N;
    this.leafy = leafy / N;
    const l = 1 / Math.sqrt(nx * nx + ny * ny + nz * nz);
    this.dir[0] = nx * l;
    this.dir[1] = ny * l;
    this.dir[2] = nz * l;
    this.at[0] = px / N;
    this.at[1] = py / N;
    this.at[2] = pz / N;
    return N;
  }

  /**
   * Each block bends as the ground passes at (vl, vt) and lets go once it is bent further than its own grip
   * holds. press: how much harder than at rest.
   */
  drag(vl, vt, press, dt) {
    const T = TREAD;
    let Fl = 0, Ft = 0, slid = 0;
    for (let k = 0; k < this.n; k++) {
      const b = this.ids[k];
      this.along[b] += vl * dt;
      this.aside[b] += vt * dt;
      let fl = -(T.bend * this.along[b] + T.damp * vl), ft = -(T.bend * this.aside[b] + T.damp * vt);
      const F = Math.sqrt(fl * fl + ft * ft), most = this.hold[b] * this.push[b] * press;
      if (F > most) {
        const q = most / F;
        fl *= q;
        ft *= q;
        this.along[b] = clamp(-fl / T.bend, -.012, .012);
        this.aside[b] = clamp(-ft / T.bend, -.012, .012);
        slid += this.push[b];
      }
      Fl += fl;
      Ft += ft;
    }
    this.Fl = Fl;
    this.Ft = Ft;
    this.slid = this.N > 0 ? slid / this.N : 0;
  }

  /**
   * All that touch bent alike, so that together they hold (Fl, Ft): for a wheel that a hand keeps in its
   * place.
   */
  share(Fl, Ft) {
    const k = -1 / (TREAD.bend * Math.max(1, this.n)), l = clamp(Fl * k, -.012, .012),
          t = clamp(Ft * k, -.012, .012);
    for (let i = 0; i < this.n; i++) {
      const b = this.ids[i];
      this.along[b] = l;
      this.aside[b] = t;
    }
    this.slid = 0;
  }

  /** Those off the ground spring back. Once a picture is enough. */
  /** Where block b of wheel w is now. The same sum as in touch. */
  spot(b, w) {
    const r = b % 5, R = TREAD.tall[r], th = ((b / 5 | 0) + (r & 1) * .5) * TAU / TREAD.round,
          t = w.side > 0 ? th + Math.PI / 2 - this.turn : 1.5 * Math.PI - th - this.turn, c = Math.cos(t) * R,
          s = Math.sin(t) * R, U = this.up, F = w.f, A = w.a, e = w.side * TREAD.across[r];
    return [0, 1, 2].map(i => w.c[i] - U[i] * c + F[i] * s + A[i] * e);
  }

  rest(dt) {
    const k = Math.exp(-dt * TREAD.spring);
    for (let b = 0; b < BLOCKS; b++)
      if (this.last[b] < this.now) {
        this.deep[b] *= k;
        this.along[b] *= k;
        this.aside[b] *= k;
      }
  }
}
