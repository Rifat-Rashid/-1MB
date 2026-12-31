'use strict';
// The truck, its load and the drive. No drawing in here, so it runs in Node as well (tests/drive.mjs).
//
// Model coordinates: origin on the ground under the middle of the wheelbase, x forward, y up, z right.

const RIG = {
  g: 9.81,
  step: 1 / 480,
  wheelR: .058,
  wheelW: .044,
  base: .150,
  track: .095,
  hub: .0525,
  cg: [.006, .080, 0],
  sprung: 1.95,
  unsprung: .20,
  inertia: [.0085, .055, .036],
  spring: 400,
  damp: 9,
  up: .027,
  down: -.030,
  tyreC: 5,
  wade: {
    air: .85,
    wheel: .9,
    shell: 1.0,
    leak: .30
  },  // in water: how much of a wheel is air, how hard wheel and shell are to pull through, how much of the
      // shell stays dry inside
  // the motor, as in a radio controlled truck. top, back: metres a second, forward and in reverse. stall:
  // newton metres at each wheel from a standstill; what is left of it falls in a straight line to nothing at
  // `free` radians a second. snap, ease, stop: how fast the speed asked for climbs from rest, near the top,
  // and falls once the trigger is let go
  top: 1.7,
  back: .9,
  feel: 1.15,
  stall: .95,
  free: 46,
  snap: 14,
  ease: 1.2,
  stop: 7.5,
  firm: .11,  // firm: how hard it pulls for each radian a second it is short of what the trigger asks; it
              // adds more by and by (haul) until a hill no longer slows it
  lash: .022,
  kick: .45,
  cog: .30,  // slack in the gears (seconds), the knock when it is taken up, and how unevenly the motor turns
             // when slow (shares of the pull)
  lock: 33 * Math.PI / 180,
  servo: 6.5,
  corner: 7.0,  // corner: at speed the wheels turn only as far as this many m/s2 to the side allow, or it
                // would fall over
  rack: {x: [-.195, .047], z: .072, floor: .2235, rail: .014},
  // a hand on the shell. Standing, it rocks the shell on its springs and no more: this far in roll, pitch
  // (radians) and up or down (metres), and never so far that a wheel runs out of spring. lost: how much of
  // the pull goes sideways into the tyres (newtons). free: turning it back over
  hand: {
    roll: .205,
    pitch: .130,
    heave: .0175,
    lost: 2.5,
    keep: 1.1,
    ease: [.5, 1.4, 60, 1.2],
    free: {pull: 330, ease: 34, most: 42, steady: .25, right: 2.4}
  },
  wide: .125,  // half as wide as it is, for trunks
  tie: 3.0,
  knot: 3.5,  // newtons: how tight it is packed, and what a knot bears before it gives
  straps: [-.095, -.008, .030],
  hook: [.079, .226],
};

// name, half size, kg, place on the rack (model x, z), level, look
const CARGO = [
  {name: 'crate', half: [.034, .0215, .029], kg: .040, at: [-.098, -.034], on: 0},
  {name: 'cool box', half: [.031, .0205, .028], kg: .036, at: [-.098, .034], on: 0},
  {name: 'tool box', half: [.036, .0170, .024], kg: .042, at: [-.018, -.034], on: 0},
  {name: 'duffel bag', half: [.040, .0190, .025], kg: .030, at: [-.014, .032], on: 0},
  {name: 'fuel can', half: [.0095, .0245, .020], kg: .022, at: [.034, -.030], on: 0},
  {name: 'water can', half: [.0095, .0245, .020], kg: .022, at: [.034, .030], on: 0},
  {name: 'tent roll', half: [.0165, .0165, .058], kg: .028, at: [-.098, 0], on: .044},
  {name: 'lantern', half: [.0125, .0185, .0125], kg: .012, at: [-.010, -.030], on: .0345},
];

const hyp = (x, y, z = 0) => Math.sqrt(
    x * x + y * y +
    z * z);  // many times quicker than Math.hypot, which guards against numbers no truck will ever see
const cross3 = (o, ax, ay, az, bx, by, bz) => {
  o[0] += ay * bz - az * by;
  o[1] += az * bx - ax * bz;
  o[2] += ax * by - ay * bx;
};

class Body {
  constructor(kg, inertia) {
    this.p = [0, 0, 0];
    this.q = [0, 0, 0, 1];
    this.v = [0, 0, 0];
    this.w = [0, 0, 0];
    this.kg = kg;
    this.I = inertia;
    this.F = [0, 0, 0];
    this.T = [0, 0, 0];
    this.R = new Float64Array(9);
    this.turn();
  }

  /** R holds the three axes one after the other: R[0..2] is where the body's x points. */
  turn() {
    const [x, y, z, w] = this.q, R = this.R;
    R[0] = 1 - 2 * (y * y + z * z);
    R[1] = 2 * (x * y + z * w);
    R[2] = 2 * (x * z - y * w);
    R[3] = 2 * (x * y - z * w);
    R[4] = 1 - 2 * (x * x + z * z);
    R[5] = 2 * (y * z + x * w);
    R[6] = 2 * (x * z + y * w);
    R[7] = 2 * (y * z - x * w);
    R[8] = 1 - 2 * (x * x + y * y);
  }

  force(fx, fy, fz, px, py, pz) {
    this.F[0] += fx;
    this.F[1] += fy;
    this.F[2] += fz;
    cross3(this.T, px - this.p[0], py - this.p[1], pz - this.p[2], fx, fy, fz);
  }

  spin(dt, drag = .4) {
    const {R, T, w, I} = this, k = 1 / (1 + drag * dt);
    for (let a = 0; a < 3; a++) {
      const o = a * 3, t = (T[0] * R[o] + T[1] * R[o + 1] + T[2] * R[o + 2]) / I[a] * dt;
      w[0] += R[o] * t;
      w[1] += R[o + 1] * t;
      w[2] += R[o + 2] * t;
    }
    for (let a = 0; a < 3; a++) w[a] = clamp(w[a] * k, -60, 60);
    const q = this.q, h = dt / 2, [x, y, z, s] = q;
    q[0] += h * (w[0] * s + w[1] * z - w[2] * y);
    q[1] += h * (w[1] * s + w[2] * x - w[0] * z);
    q[2] += h * (w[2] * s + w[0] * y - w[1] * x);
    q[3] += h * (-w[0] * x - w[1] * y - w[2] * z);
    const l = 1 / Math.hypot(q[0], q[1], q[2], q[3]);
    q[0] *= l;
    q[1] *= l;
    q[2] *= l;
    q[3] *= l;
    this.turn();
    T[0] = T[1] = T[2] = 0;
  }

  point(x, y, z) {
    const {R, p} = this;
    return [
      p[0] + R[0] * x + R[3] * y + R[6] * z, p[1] + R[1] * x + R[4] * y + R[7] * z,
      p[2] + R[2] * x + R[5] * y + R[8] * z
    ];
  }
}

function itemOf(c) {
  const [a, b, d] = c.half, k = c.kg / 3;
  const it = new Body(
      c.kg,
      [k * (b * b + d * d), k * (a * a + d * d), k * (a * a + b * b)].map(v => Math.max(v, c.kg * 1.4e-4)));
  Object.assign(it, c, {rad: hyp(a, b, d), pts: [], gone: false, where: '', slip: 0, away: 0});
  // corners, and more along the edges, so that two long things laid crosswise feel each other
  const line = h => {
    const n = Math.max(1, Math.round(h / .014)), o = [];
    for (let i = 0; i <= n; i++) o.push(-h + 2 * h * i / n);
    return o;
  };
  const seen = new Set(), put = (x, y, z) => {
    const key = [x, y, z].map(v => v.toFixed(5)).join();
    if (!seen.has(key)) {
      seen.add(key);
      it.pts.push([x, y, z]);
    }
  };
  for (const s of [-1, 1])
    for (const t of [-1, 1]) {
      for (const x of line(a)) put(x, s * b, t * d);
      for (const y of line(b)) put(s * a, y, t * d);
      for (const z of line(d)) put(s * a, t * b, z);
    }
  it.held = it.pts.map(() => ({id: -1, x: 0, y: 0, z: 0}));
  return it;
}

class Truck {
  constructor(world) {
    this.world = world;
    this.body = new Body(RIG.sprung, RIG.inertia);
    this.wheels = [];
    for (const [front, side] of [[1, -1], [1, 1], [0, -1], [0, 1]]) {
      this.wheels.push({
        front,
        side,
        x: front ? RIG.base : -RIG.base,
        z: side * RIG.track,
        s: 0,
        u: 0,
        spin: 0,
        roll: 0,
        zl: 0,
        zt: 0,
        load: 0,
        slip: 0,
        wet: 0,
        c: [0, 0, 0],
        f: [1, 0, 0],
        a: [0, 0, 1],
        foot: [0, 0, 0],
        pin: null,
        tyre: new Tyre(),
        leafy: 0,
        lift: 0,
        bull: 0,
        squash: 0,
        mudded: 0,
        snowed: 0,
        damp: 0,
        out: 0,
        fore: 0,
        dirt: .35,
        white: 0,
        ground: 'soil',
        grip: 1
      });
    }
    // where the shell can touch the ground
    this.hull = [
      [.225, .098, -.07], [.225, .098, .07],   [.225, .098, 0],     [.215, .155, -.07], [.215, .155, .07],
      [-.225, .1, -.07],  [-.225, .1, .07],    [-.23, .15, 0],      [0, .072, -.04],    [0, .072, .04],
      [.08, .072, 0],     [-.08, .072, 0],     [0, .088, -.082],    [0, .088, .082],    [.07, .088, -.082],
      [.07, .088, .082],  [-.07, .088, -.082], [-.07, .088, .082],  [.05, .21, -.068],  [.05, .21, .068],
      [-.21, .21, -.068], [-.21, .21, .068],   [.045, .238, -.075], [.045, .238, .075], [-.19, .238, -.075],
      [-.19, .238, .075], [.15, .058, 0],      [-.15, .058, 0]
    ];
    // what the load can touch: centre and half size, model coordinates
    const k = RIG.rack, cx = (k.x[0] + k.x[1]) / 2, hx = (k.x[1] - k.x[0]) / 2,
          ry = k.floor + k.rail / 2 - .002;
    this.boxes = [
      {c: [-.080, .1890, 0], h: [.142, .0345, .078]},
      {c: [0, .126, 0], h: [.224, .034, .080]},
      {c: [cx, ry, -k.z - .007], h: [hx + .010, k.rail / 2 + .002, .006]},
      {c: [cx, ry, k.z + .007], h: [hx + .010, k.rail / 2 + .002, .006]},
      {c: [k.x[0] - .007, ry, 0], h: [.006, k.rail / 2 + .002, k.z + .010]},
      {c: [k.x[1] + .007, ry, 0], h: [.006, k.rail / 2 + .002, k.z + .010]},
    ].map(b => ({...b, rad: Math.hypot(...b.h), w: [0, 0, 0]}));
    this.items = this.near = CARGO.map(itemOf);  // near: those not left behind for good
    this.ropes = RIG.straps.map(x => ({x, rest: 0, pull: 0, line: []}));
    this.ask = {go: 0, side: 0};
    this.speed = 0;
    this.steer = 0;
    this.drive = 0;
    this.shake = 0;
    this.whip = {x: 0, z: 0, vx: 0, vz: 0};
    this.left = 0;
    this.gripLoad = .55;
    this.knocks = [];
    this.hand = null;
    this.glue = 0;
    this.nod = this.cant = 0;
    this.put(TRAIL.start, 0);
  }

  model(x, y, z) {
    return this.body.point(x - RIG.cg[0], y - RIG.cg[1], z - RIG.cg[2]);
  }

  /** Sets the truck down, upright. Load that is still aboard is packed again. */
  put(x, z, yaw = 0) {
    const b = this.body, W = this.world, c = Math.cos(yaw), s = Math.sin(yaw),
          h = (a, d) => W.height(x + a * c + d * s, z - a * s + d * c);
    const fr = (h(.15, -.095) + h(.15, .095)) / 2, re = (h(-.15, -.095) + h(-.15, .095)) / 2,
          le = (h(.15, -.095) + h(-.15, -.095)) / 2, ri = (h(.15, .095) + h(-.15, .095)) / 2;
    b.q = quat.mul(
        quat.mul(quat.axis(0, 1, 0, yaw), quat.axis(0, 0, 1, Math.atan2(fr - re, .30))),
        quat.axis(1, 0, 0, Math.atan2(le - ri, .19)));
    b.v = [0, 0, 0];
    b.w = [0, 0, 0];
    b.F = [0, 0, 0];
    b.T = [0, 0, 0];
    b.turn();
    const at = Math.max((fr + re) / 2, W.height(x, z) - .03) + .004, R = b.R;
    b.p = [
      x + R[3] * RIG.cg[1] + R[0] * RIG.cg[0], at + R[4] * RIG.cg[1] + R[1] * RIG.cg[0],
      z + R[5] * RIG.cg[1] + R[2] * RIG.cg[0]
    ];
    for (const w of this.wheels)
      Object.assign(w, {s: 0, u: 0, spin: 0, zl: 0, zt: 0, pin: null, bull: 0}) && w.tyre.clear();
    this.speed = 0;
    this.steer = 0;
    for (const it of this.items)
      if (!it.gone) {
        it.p = this.model(it.at[0], RIG.rack.floor + it.on + it.half[1] + .0003, it.at[1]);
        it.q = [...b.q];
        it.v = [0, 0, 0];
        it.w = [0, 0, 0];
        it.F = [0, 0, 0];
        it.T = [0, 0, 0];
        it.turn();
        it.away = 0;
        for (const h of it.held) h.id = -1;
      }
    for (const r of this.ropes) {
      r.rest = this.span(r) - RIG.tie / 150;
      r.pull = 0;
    }
  }

  fresh(x = TRAIL.start) {
    this.near = this.items;
    for (const it of this.items) Object.assign(it, {gone: false, where: '', slip: 0});
    for (const w of this.wheels) Object.assign(w, {dirt: .35, white: 0});
    this.hand = null;
    this.put(x, middle(x), -Math.atan(slant(x)));
  }

  /**
   * The ground moves on (World.follow): what fell off and lies where there is no ground any more is out of
   * the game.
   */
  leave() {
    this.near = this.items.filter(i => !i.gone || i.p[0] > this.world.x0 + .3);
  }

  /**
   * What a ray from the eye meets first: how far along it, or null. pad makes everything a little bigger,
   * for fingers.
   */
  hit(eye, dir, pad = 0) {
    let best = null;
    const b = this.body;
    const box = (c, R, h) => {
      const d = [c[0] - eye[0], c[1] - eye[1], c[2] - eye[2]];
      let near = 0, far = 1e9;
      for (let a = 0; a < 3; a++) {
        const o = a * 3, e = R[o] * d[0] + R[o + 1] * d[1] + R[o + 2] * d[2],
              f = R[o] * dir[0] + R[o + 1] * dir[1] + R[o + 2] * dir[2], k = h[a] + pad;
        if (Math.abs(f) < 1e-9) {
          if (Math.abs(e) > k) return;
          continue;
        }
        const s = Math.sign(f) * k;
        near = Math.max(near, (e - s) / f);
        far = Math.min(far, (e + s) / f);
      }
      if (near <= far && (best === null || near < best)) best = near;
    };
    for (const k of this.boxes) box(this.model(...k.c), b.R, k.h);
    for (const w of this.wheels) box(w.c, b.R, [RIG.wheelR, RIG.wheelR, RIG.wheelW / 2]);
    for (const it of this.items)
      if (!it.gone) box(it.p, it.R, it.half);
    return best;
  }

  /**
   * Takes hold at a point of the world. Whoever holds then moves hand.off, how far the hand has gone from
   * there; letting go is hand = null.
   */
  grab(P) {
    const {R, p} = this.body, d = [P[0] - p[0], P[1] - p[1], P[2] - p[2]];
    this.hand = {
      at: [0, 3, 6].map(o => R[o] * d[0] + R[o + 1] * d[1] + R[o + 2] * d[2]),
      from: [...P],
      off: [0, 0, 0],
      rest: this.wheels.map(w => w.s),
      least: Math.min(...this.wheels.map(w => w.load)),
      gives: 1
    };
  }

  /** Is it held while it stands? Then the wheels stay where they are and only the shell moves. */
  get rocked() {
    return !!this.hand && this.body.R[4] > .7;
  }

  pulled(dt) {
    const b = this.body, R = b.R, hand = this.hand, H = RIG.hand, P = b.point(...hand.at), w = b.w;
    if (!this.rocked) {  // lying down: a spring to where the hand is, strong enough to lift it, and a turn of
                         // the wrist toward upright
      const f = H.free, r = [P[0] - b.p[0], P[1] - b.p[1], P[2] - b.p[2]],
            v =
                [
                  b.v[0] + w[1] * r[2] - w[2] * r[1], b.v[1] + w[2] * r[0] - w[0] * r[2],
                  b.v[2] + w[0] * r[1] - w[1] * r[0]
                ],
            F = v.map((u, a) => f.pull * (hand.from[a] + hand.off[a] - P[a]) - f.ease * u),
            l = Math.hypot(...F), k = l > f.most ? f.most / l : 1;
      b.force(F[0] * k, F[1] * k, F[2] * k, P[0], P[1], P[2]);
      for (let a = 0; a < 3; a++) b.T[a] -= f.steady * w[a];
      const s = hyp(R[3], R[5]), t = f.right / Math.max(s, .5),
            flip = s < .2 && R[4] < 0 ? f.right * (R[5] > 0 ? -1 : 1) : 0;
      b.T[0] += flip * R[0] - t * R[5];
      b.T[1] += flip * R[1];
      b.T[2] += flip * R[2] + t * R[3];
      hand.rest = this.wheels.map(() => 0);
      return;
    }
    // the pull that would bring the held point to the hand, along the axes of the four wheels, from how stiff
    // springs, tyres and the weight up there are together against roll, pitch and lift
    const x = hand.at[0] + RIG.cg[0], y = Math.max(.10, hand.at[1] + RIG.cg[1]), z = hand.at[2],
          Kr = 2.45 * RIG.spring * RIG.track ** 2, Kp = 3.1 * RIG.spring * RIG.base ** 2,
          Kh = 3.4 * RIG.spring, X = vec.norm([0, 1, 2].map(a => R[a] + this.nod * R[3 + a])),
          Z = vec.norm([0, 1, 2].map(a => R[6 + a] + this.cant * R[3 + a])), Y = vec.cross(Z, X),
          o = hand.off;
    let fx = Kp / (y * y) * vec.dot(o, X), fy = vec.dot(o, Y) / (1 / Kh + z * z / Kr + x * x / Kp),
        fz = Kr / (y * y) * vec.dot(o, Z), roll = y * fz - z * fy, pitch = x * fy - y * fx;
    // how far that would go, against how far it may
    const lift = i => {
      const c = this.wheels[i];
      return fy / Kh + pitch / Kp * c.x - roll / Kr * c.z;
    };
    let d =
        Math.max(Math.abs(roll / Kr) / H.roll, Math.abs(pitch / Kp) / H.pitch, Math.abs(fy / Kh) / H.heave);
    for (let i = 0; i < 4; i++) {
      const t = lift(i), room = t > 0 ? hand.rest[i] - RIG.down - .004 : RIG.up - .004 - hand.rest[i];
      d = Math.max(d, Math.abs(t) / Math.max(.004, room));
    }
    // on a slope one wheel carries little to begin with: the nearer the lightest is to leaving the ground,
    // the less the hand pulls
    hand.least += (Math.min(...this.wheels.map(w => w.load)) - hand.least) * Math.min(1, dt / .012);
    hand.gives = clamp(hand.gives + dt * (hand.least < H.keep ? -14 * (H.keep - hand.least) : 1.2), .3, 1);
    const k = hand.gives / (1 + d ** 4) ** .25;
    fx *= k;
    fy *= k;
    fz *= k;
    roll *= k;
    pitch *= k;
    for (let i = 0; i < 4; i++)
      hand.rest[i] +=
          (clamp(this.wheels[i].s + lift(i), RIG.down, RIG.up) - hand.rest[i]) * Math.min(1, dt / .35);
    // sideways the tyres get only what they hold with ease on this ground, the rest of the pull just leans
    // the shell
    let grip = 0;
    for (const c of this.wheels) grip += c.grip * c.load;
    const l = hyp(fx, fz) || 1, q = Math.min(1, H.lost / l, .4 * grip / (1 + Math.abs(x) / RIG.base) / l),
          gx = fx * q, gz = fz * q, tx = y * (fz - gz) - H.ease[0] * vec.dot(w, X),
          tz = -y * (fx - gx) - H.ease[1] * vec.dot(w, Z);
    b.force(
        X[0] * gx + Y[0] * fy + Z[0] * gz, X[1] * gx + Y[1] * fy + Z[1] * gz,
        X[2] * gx + Y[2] * fy + Z[2] * gz, P[0], P[1], P[2]);
    b.F[1] -= H.ease[2] * b.v[1];
    const ty = -H.ease[3] * vec.dot(w, Y);
    for (let a = 0; a < 3; a++) b.T[a] += X[a] * tx + Y[a] * ty + Z[a] * tz;
  }

  /** One picture's worth of time. Fixed small steps inside; the rest is kept for the next call. */
  go(dt) {
    this.left = Math.min(this.left + dt, .1);
    this.knocks.length = 0;
    this.shake = 0;
    for (const w of this.wheels) {
      w.mudded = 0;
      w.snowed = 0;
    }
    let n = 0;
    this.world.hold();
    while (this.left >= RIG.step) {
      this.tick(RIG.step);
      this.left -= RIG.step;
      n++;
    }
    this.world.free();
    if (n) {
      this.sink(n * RIG.step);
      for (const w of this.wheels) w.tyre.rest(n * RIG.step);
    }
    // the aerial swings after the body
    const h = this.whip, R = this.body.R, v = this.body.v, t = Math.min(dt, .03);
    const ax = (v[0] - (this.was?.[0] ?? v[0])) / Math.max(t, .004),
          az = (v[2] - (this.was?.[2] ?? v[2])) / Math.max(t, .004);
    this.was = [...v];
    for (const [k, a, lean] of [['x', ax, -R[3]], ['z', az, -R[5]]]) {
      const q = 'v' + k;
      h[q] += (-190 * h[k] - 2.2 * h[q] - clamp(a, -14, 14) * .32 - lean * 3) * t;
      h[k] = clamp(h[k] + h[q] * t, -.12, .12);
    }
  }

  tick(dt) {
    const b = this.body, W = this.world, g = RIG.g, R = b.R, up = [R[3], R[4], R[5]];
    const want = Math.sign(this.ask.go) * Math.abs(this.ask.go) ** RIG.feel *
        (this.ask.go > 0 ? RIG.top : RIG.back) * (this.hand ? .5 : 1),
          pace = Math.abs(this.speed), push = want * this.speed >= 0 && Math.abs(want) > pace;
    this.speed = approach(
        this.speed, want,
        dt * (push ? this.hand ? 1.5 : lerp(RIG.snap, RIG.ease, clamp(pace / RIG.top) ** .7) : RIG.stop));
    // the gears have some slack: when the pull changes sides the motor turns free for a moment, then they
    // meet with a knock
    {
      const way = push ? Math.sign(want) : pace > .05 ? -Math.sign(this.speed) : 0;
      if (way && way !== this.mesh) {
        this.mesh = way;
        this.slack = RIG.lash;
      }
      this.slack = Math.max(0, (this.slack || 0) - dt);
      this.knock = this.slack > 0 ? 1 : Math.max(0, (this.knock || 0) - dt / .07);
    }
    const along = b.v[0] * R[0] + b.v[1] * R[1] + b.v[2] * R[2],
          lock = Math.min(RIG.lock, Math.atan(RIG.corner * 2 * RIG.base / (along * along + .01)));
    this.steer = approach(this.steer, this.ask.side * lock, dt * RIG.servo);
    let alongUp = 0;
    this.drive = 0;
    const parked = want === 0 && this.speed === 0;
    this.glue = R[4] < .7 ? 0 : this.rocked ? 1 : Math.max(0, this.glue - dt / .8);
    // the axles turn against the shell about points on the ground, so a wheel stays where it stands while the
    // shell leans over it
    const S = this.wheels, nod = this.nod = (S[0].s + S[1].s - S[2].s - S[3].s) / (4 * RIG.base),
          tilts = [(S[1].s - S[0].s) / (2 * RIG.track), (S[3].s - S[2].s) / (2 * RIG.track)];
    this.cant = (tilts[0] + tilts[1]) / 2;
    const flat = [0, 0, 0];  // forces across the springs move the wheels too, those along them only the shell

    for (let i = 0; i < 4; i++) {
      const w = this.wheels[i], tilt = tilts[i >> 1], d = w.front ? this.steer : 0;
      w.out = w.z * (Math.sqrt(1 - tilt * tilt) - 1) - RIG.hub * tilt;
      w.fore = w.x * (Math.sqrt(1 - nod * nod) - 1) - RIG.hub * nod;
      const C = this.model(w.x + w.fore, RIG.hub + w.s, w.z + w.out), cd = Math.cos(d), sd = Math.sin(d);
      let ax = -sd * R[0] + tilt * R[3] + cd * R[6], ay = -sd * R[1] + tilt * R[4] + cd * R[7],
          az = -sd * R[2] + tilt * R[5] + cd * R[8];
      let l = 1 / hyp(ax, ay, az);
      ax *= l;
      ay *= l;
      az *= l;
      let fx = cd * R[0] + sd * R[6], fy = cd * R[1] + sd * R[7], fz = cd * R[2] + sd * R[8];
      l = fx * ax + fy * ay + fz * az;
      fx -= l * ax;
      fy -= l * ay;
      fz -= l * az;
      l = 1 / hyp(fx, fy, fz);
      fx *= l;
      fy *= l;
      fz *= l;
      const ux = ay * fz - az * fy, uy = az * fx - ax * fz, uz = ax * fy - ay * fx,
            lean = Math.atan2(-fy, uy);
      w.c = C;
      w.f = [fx, fy, fz];
      w.a = [ax, ay, az];
      // the soft tyre: 150 blocks, each on its own bit of ground (tyre.js)
      const tyre = w.tyre,
            N = tyre.touch(W, C, ux, uy, uz, fx, fy, fz, ax, ay, az, w.roll - nod, lean, w.side);
      let [nx, ny, nz] = tyre.dir, [px, py, pz] = tyre.at;
      w.squash = tyre.deepest;
      w.leafy = tyre.leafy;
      const vu = b.v[0] * up[0] + b.v[1] * up[1] + b.v[2] * up[2] +
          (b.w[1] * (C[2] - b.p[2]) - b.w[2] * (C[1] - b.p[1])) * up[0] +
          (b.w[2] * (C[0] - b.p[0]) - b.w[0] * (C[2] - b.p[2])) * up[1] +
          (b.w[0] * (C[1] - b.p[1]) - b.w[1] * (C[0] - b.p[0])) * up[2];
      const ds = w.u - vu;
      let Fs = 5.35 + RIG.spring * w.s + RIG.damp * ds;
      if (w.s > RIG.up) Fs += 5000 * (w.s - RIG.up) + 12 * Math.max(0, ds);
      if (w.s < RIG.down) Fs += 5000 * (w.s - RIG.down) + 12 * Math.min(0, ds);
      let gx = 0, gy = 0, gz = 0, hold = 0;
      // held, and for a moment after: a wheel that its spring would pluck off the ground is kept down
      if (this.glue > 0) {
        const need = 1.6 - Fs - RIG.unsprung * g * up[1];
        if (need > 0 && C[1] - RIG.wheelR - W.height(C[0], C[2]) < .012)
          w.u -= Math.min(need, 30) * this.glue / RIG.unsprung * dt;
      }
      w.load = N;
      if (N > 1e-6) {
        const rx = px - b.p[0], ry = py - b.p[1], rz = pz - b.p[2];
        const vx = b.v[0] + b.w[1] * rz - b.w[2] * ry + ds * ux,
              vy = b.v[1] + b.w[2] * rx - b.w[0] * rz + ds * uy,
              vz = b.v[2] + b.w[0] * ry - b.w[1] * rx + ds * uz;
        const vn = vx * nx + vy * ny + vz * nz, Nn = Math.max(0, N - RIG.tyreC * vn);
        // what is it standing on?
        const cell = W.at(px, pz), level = W.waterAt(px, pz),
              iced = W.frozen > .55 && level > W.soil[cell] + .004, kind = W.kind[cell],
              fell = W.fell[kind] * W.catch_[cell], rolled = Math.min(fell, W.pack[cell]),
              loose = clamp((fell - rolled) / .012), packed = clamp(rolled / .008) * (1 - loose);
        const muddy = W.solid[cell] > W.soil[cell] ? 0 : clamp((W.mud[cell] - .003) / .012),
              wet = w.damp = W.damp[kind];
        let mu = tyre.grip;
        const firm = parked ? 1 + 3 * this.glue : 1;
        if (firm > 1) mu = Math.max(mu, 4 * this.glue);  // whoever holds it also keeps it from slipping away
        w.ground = iced                  ? 'ice' :
            loose + packed > .4          ? 'snow' :
            muddy > .35                  ? 'mud' :
            W.solid[cell] > W.soil[cell] ? 'stone' :
                                           'soil';
        w.grip = mu;
        // tangents, and a brush that bends before it slides: that is what lets the truck stand on a slope
        let k = fx * nx + fy * ny + fz * nz, tx = fx - k * nx, ty = fy - k * ny, tz = fz - k * nz;
        l = 1 / hyp(tx, ty, tz);
        tx *= l;
        ty *= l;
        tz *= l;
        const sx = ny * tz - nz * ty, sy = nz * tx - nx * tz, sz = nx * ty - ny * tx;
        const vl = vx * tx + vy * ty + vz * tz - w.spin * RIG.wheelR, vt = vx * sx + vy * sy + vz * sz;
        // held, the foot of the wheel is pinned to a place; adding up speeds would let it creep a little with
        // every swing
        const e = RIG.wheelR / Math.sqrt(1 - ay * ay), qx = C[0] + ax * ay * e, qy = C[1] - (1 - ay * ay) * e,
              qz = C[2] + az * ay * e, pin = firm > 1 ? w.pin : null;  // the lowest point of the rim
        if (pin) {
          const dx = qx - pin[0], dy = qy - pin[1], dz = qz - pin[2];
          w.zl = dx * tx + dy * ty + dz * tz;
          w.zt = dx * sx + dy * sy + dz * sz;
        } else {
          w.zl += vl * dt;
          w.zt += vt * dt;
        }
        const kt = 900 * firm;
        let Fl, Ft, held = false;
        if (firm > 1) {  // a hand has the truck: the tyre holds as one piece
          Fl = -(kt * w.zl + 9 * firm * vl);
          Ft = -(kt * w.zt + 9 * firm * vt);
          const F = hyp(Fl, Ft), most = mu * Nn;
          held = F <= most;
          if (!held) {
            const q = most / F;
            Fl *= q;
            Ft *= q;
            w.zl = clamp(-Fl / kt, -.02, .02);
            w.zt = clamp(-Ft / kt, -.02, .02);
          }
          tyre.share(Fl, Ft);
          w.slip = Math.abs(vl);
        } else {
          tyre.drag(vl, vt, Nn / N, dt);
          Fl = tyre.Fl;
          Ft = tyre.Ft;
          w.zl = clamp(-Fl / kt, -.02, .02);
          w.zt = clamp(-Ft / kt, -.02, .02);
          w.slip = Math.abs(vl) * (.25 + .75 * tyre.slid);
        }
        w.pin = firm > 1 ?
            pin && held ?
            pin :
            [qx - w.zl * tx - w.zt * sx, qy - w.zl * ty - w.zt * sy, qz - w.zl * tz - w.zt * sz] :
            null;
        hold = Fl;
        w.drag = .018 + .10 * muddy + .10 * loose * clamp(fell / DEEPEST);
        gx = nx * Nn + tx * Fl + sx * Ft;
        gy = ny * Nn + ty * Fl + sy * Ft;
        gz = nz * Nn + tz * Fl + sz * Ft;
        w.foot = [px, py, pz];
        // springs along the shell's up, everything else straight into the shell
        const fu = gx * up[0] + gy * up[1] + gz * up[2], ex = gx - up[0] * fu, ey = gy - up[1] * fu,
              ez = gz - up[2] * fu;
        flat[0] += ex;
        flat[1] += ey;
        flat[2] += ez;
        cross3(b.T, rx, ry, rz, ex, ey, ez);
        w.u += (fu - Fs) / RIG.unsprung * dt;
      } else {
        w.u -= Fs / RIG.unsprung * dt;
        if (!parked || !this.glue) w.zl = w.zt = 0;
        w.slip = 0;
        w.drag = .01;
      }
      w.u -= g * up[1] * dt;
      w.s = clamp(w.s + (w.u - vu) * dt, RIG.down - .008, RIG.up + .008);
      cross3(b.T, C[0] - b.p[0], C[1] - b.p[1], C[2] - b.p[2], up[0] * Fs, up[1] * Fs, up[2] * Fs);
      alongUp += Fs;
      // motor, brake, rolling and wading
      const level = W.waterAt(C[0], C[2]),
            dip = W.frozen < .5 ? clamp(level - (C[1] - RIG.wheelR), 0, 2 * RIG.wheelR) : 0,
            under = clamp(dip / (RIG.wheelR * 1.4));
      w.wet = under;
      const turn = Math.abs(w.spin),
            most = (this.hand ? .42 : RIG.stall) * (this.slack > 0 ? .1 : 1 + RIG.kick * this.knock),
            pull = most * Math.max(0, 1 - turn / RIG.free) *
          (1 + RIG.cog * Math.sin(w.roll * 9) * Math.exp(-turn / 9)),
            short = this.speed / RIG.wheelR - w.spin,
            haul = w.haul = want && !this.hand && w.load > .3 ?
          clamp((w.haul || 0) + (Math.abs(short) < 4 ? short * dt * .9 : 0), -.35, .35) :
          0,
            miss = RIG.firm * short + haul,
            torque = miss * w.spin >= 0 ? clamp(miss, -pull, pull) : clamp(miss, -most, most),
            roll = (w.drag * N + under * under * 1.8) * RIG.wheelR * clamp(w.spin * .6, -1, 1);
      w.spin += (torque - hold * RIG.wheelR - roll) / 3.0e-4 * dt;
      if (parked) w.spin = 0;
      w.roll += w.spin * dt;
      this.drive += Math.abs(torque);  // switched off, the motor holds
      if (dip > 0) {  // the part of the wheel that is under water: it is lifted by the water it takes the
                      // place of, held back by the water it has to shove away, and its tread paddles
        const R2 = RIG.wheelR,
              V = (R2 * R2 * Math.acos((R2 - dip) / R2) -
                   (R2 - dip) * Math.sqrt(Math.max(0, 2 * R2 * dip - dip * dip))) *
            RIG.wheelW * RIG.wade.air,
              lift = 1000 * g * V, run = W.flow(C[0], C[2]), wx = b.v[0] - run[0], wz = b.v[2] - run[1],
              sp = hyp(wx, wz), k = 500 * RIG.wade.wheel * RIG.wheelW * dip * sp + .18 * under,
              s = w.spin * RIG.wheelR - (b.v[0] * fx + b.v[2] * fz),
              row = 500 * 1.1 * 6e-4 * under * s * Math.abs(s);
        w.lift = lift;
        const fu = lift * up[1];
        w.u += fu / RIG.unsprung * dt;
        flat[0] -= wx * k + up[0] * fu - row * fx;
        flat[1] += lift - up[1] * fu - b.v[1] * .5 * under;
        flat[2] -= wz * k + up[2] * fu - row * fz;
        w.spin -= clamp(row * RIG.wheelR / 3.0e-4 * dt, -2, 2);
      } else
        w.lift = 0;
      if (w.bull > .01) {
        const sp = hyp(b.v[0], b.v[2]), k = w.bull * clamp(sp * 12) / (sp + 1e-4);
        flat[0] -= b.v[0] * k;
        flat[2] -= b.v[2] * k;
      }  // mud that is being shoved along pushes back
    }

    // the shell itself on stones and ground
    for (const m of this.hull) {
      const P = this.model(m[0], m[1], m[2]), h = W.probe(P[0], P[2]);
      if (h <= P[1]) continue;
      const rx = P[0] - b.p[0], ry = P[1] - b.p[1], rz = P[2] - b.p[2],
            vx = b.v[0] + b.w[1] * rz - b.w[2] * ry, vy = b.v[1] + b.w[2] * rx - b.w[0] * rz,
            vz = b.v[2] + b.w[0] * ry - b.w[1] * rx;
      const sx = (W.height(P[0] - .008, P[2]) - W.height(P[0] + .008, P[2])) / .016,
            sz = (W.height(P[0], P[2] - .008) - W.height(P[0], P[2] + .008)) / .016, m1 = 1 / hyp(sx, 1, sz);
      const vn = (vx * sx + vy + vz * sz) * m1,
            f = Math.max(0, 2200 * Math.min((h - P[1]) * m1, .02) - 14 * vn), tx = vx - vn * sx * m1,
            ty = vy - vn * m1, tz = vz - vn * sz * m1, tv = hyp(tx, ty, tz) + 1e-6,
            q = Math.min(.34 * f, 26 * tv) / tv;
      if (vn < -.18) this.knocks.push(['shell', -vn]);
      const Fx = sx * m1 * f - tx * q, Fy = m1 * f - ty * q, Fz = sz * m1 * f - tz * q,
            fu = Fx * up[0] + Fy * up[1] + Fz * up[2];
      alongUp += fu;
      flat[0] += Fx - up[0] * fu;
      flat[1] += Fy - up[1] * fu;
      flat[2] += Fz - up[2] * fu;
      cross3(b.T, rx, ry, rz, Fx, Fy, Fz);
    }
    this.wade(dt);
    this.load(dt);
    if (this.hand) this.pulled(dt);
    {
      const f = b.F, fu = f[0] * up[0] + f[1] * up[1] + f[2] * up[2];
      alongUp += fu;
      for (let a = 0; a < 3; a++) {
        flat[a] += f[a] - up[a] * fu;
        f[a] = 0;
      }
    }
    // a soft hedge at the edge of the grid
    {
      const m = this.world.lean(b.p[0]), c = 1 / Math.sqrt(1 + m * m),
            off = (b.p[2] - this.world.mid(b.p[0])) * c, over = Math.abs(off) - .95;
      if (over > 0) {
        const F = Math.sign(off) * over * 260 + (b.v[2] - b.v[0] * m) * c * 6;
        flat[0] += F * m * c;
        flat[2] -= F * c;
      }
      const {back, front} = this.world;
      if (b.p[0] < back) flat[0] += (back - b.p[0]) * 260 - b.v[0] * 6;
      if (b.p[0] > front) flat[0] -= (b.p[0] - front) * 260 + b.v[0] * 6;
    }
    // trunks are hard: three discs along the shell press against them
    for (const [x, z, r] of W.trunks) {
      if (Math.abs(x - b.p[0]) > r + .3 || Math.abs(z - b.p[2]) > r + .3) continue;
      for (const at of [.12, 0, -.12]) {
        const rx = at * R[0], rz = at * R[2], dx = b.p[0] + rx - x, dz = b.p[2] + rz - z,
              l = Math.hypot(dx, dz) || 1e-6, deep = r + RIG.wide - l;
        if (deep <= 0) continue;
        const nx = dx / l, nz = dz / l, vn = (b.v[0] + b.w[1] * rz) * nx + (b.v[2] - b.w[1] * rx) * nz,
              F = Math.max(0, 1500 * deep - 14 * vn);
        flat[0] += F * nx;
        flat[2] += F * nz;
        cross3(b.T, rx, 0, rz, F * nx, 0, F * nz);
      }
    }
    const all = RIG.sprung + 4 * RIG.unsprung;
    let jolt = 0;
    for (let a = 0; a < 3; a++) {
      const acc = flat[a] / all + up[a] * alongUp / RIG.sprung + (a === 1 ? -g : 0);
      jolt += acc * acc;
      b.v[a] += acc * dt;
      b.p[a] += b.v[a] * dt;
    }
    this.shake = Math.max(this.shake, Math.sqrt(jolt));
    b.spin(dt, 1.2);
  }

  /** The shell in deep water. It leaks, so it floats with only part of its room. */
  wade(dt) {
    const b = this.body, W = this.world;
    this.afloat = 0;
    if (W.waterAt(b.p[0], b.p[2]) < b.p[1] - .16) return;
    void dt;
    for (const x of [-.165, -.055, .055, .165])
      for (const z of [-.042, .042]) {
        const P = this.model(x, .115, z), level = W.waterAt(P[0], P[2]);
        if (level < -8 || W.frozen > .5) continue;
        const s = clamp((level - P[1]) / .088 + .5);
        if (s <= 0) continue;
        const r = [P[0] - b.p[0], P[1] - b.p[1], P[2] - b.p[2]], w = b.w, run = W.flow(P[0], P[2]),
              v =
                  [
                    b.v[0] - run[0] + w[1] * r[2] - w[2] * r[1], b.v[1] + w[2] * r[0] - w[0] * r[2],
                    b.v[2] - run[1] + w[0] * r[1] - w[1] * r[0]
                  ],
              k = s * (500 * RIG.wade.shell * .0040 * Math.hypot(...v) + .35),
              up = 1000 * RIG.g * .11 * .084 * .088 * s * RIG.wade.leak;
        this.afloat += up;
        b.force(-v[0] * k, up - v[1] * k * 2, -v[2] * k, P[0], P[1], P[2]);
      }
  }

  /** A piece of the load in the water: eight corners, each lifted by what it takes the place of. */
  bob(it) {
    const W = this.world, level = W.waterAt(it.p[0], it.p[2]);
    if (level < it.p[1] - it.rad || W.frozen > .5) return;
    const run = W.flow(it.p[0], it.p[2]), h = it.half, R = it.R, V = h[0] * h[1] * h[2],
          tall = .5 * (Math.abs(R[1]) * h[0] + Math.abs(R[4]) * h[1] + Math.abs(R[7]) * h[2]);
    it.wet = 1;
    for (let c = 0; c < 8; c++) {
      const x = (c & 1 ? .5 : -.5) * h[0], y = (c & 2 ? .5 : -.5) * h[1], z = (c & 4 ? .5 : -.5) * h[2],
            rx = R[0] * x + R[3] * y + R[6] * z, ry = R[1] * x + R[4] * y + R[7] * z,
            rz = R[2] * x + R[5] * y + R[8] * z, s = clamp((level - it.p[1] - ry) / (2 * tall) + .5);
      if (s <= 0) continue;
      const w = it.w,
            v =
                [
                  it.v[0] - run[0] + w[1] * rz - w[2] * ry, it.v[1] + w[2] * rx - w[0] * rz,
                  it.v[2] - run[1] + w[0] * ry - w[1] * rx
                ],
            k = s * (.03 + .25 * Math.hypot(...v));
      it.force(
          -v[0] * k, 1000 * RIG.g * V * s * .85 - v[1] * k * 1.6, -v[2] * k, it.p[0] + rx, it.p[1] + ry,
          it.p[2] + rz);
    }
  }

  /**
   * Length of a strap laid tightly over whatever stands under it. Leaves its line in r.line: [z, y, item] in
   * model coordinates.
   */
  span(r) {
    const b = this.body, B = b.R, [hz, hy] = RIG.hook, pts = [];
    for (const it of this.items) {
      if (it.gone) continue;
      const D = it.R, dx = it.p[0] - b.p[0], dy = it.p[1] - b.p[1], dz = it.p[2] - b.p[2];
      const cx = B[0] * dx + B[1] * dy + B[2] * dz + RIG.cg[0],
            cy = B[3] * dx + B[4] * dy + B[5] * dz + RIG.cg[1], cz = B[6] * dx + B[7] * dy + B[8] * dz;
      if (Math.abs(cx - r.x) > it.rad) continue;
      const e = [];
      for (let a = 0; a < 3; a++) {
        const o = a * 3, h = it.half[a];
        e.push([
          (B[0] * D[o] + B[1] * D[o + 1] + B[2] * D[o + 2]) * h,
          (B[3] * D[o] + B[4] * D[o + 1] + B[5] * D[o + 2]) * h,
          (B[6] * D[o] + B[7] * D[o + 1] + B[8] * D[o + 2]) * h
        ]);
      }
      for (let a = 0; a < 3; a++) {  // the four edges along each axis, where they cross the strap's plane
        const E = e[a], U = e[(a + 1) % 3], V = e[(a + 2) % 3];
        if (Math.abs(E[0]) < 1e-7) continue;
        for (let s = -1; s < 2; s += 2)
          for (let t = -1; t < 2; t += 2) {
            const k = (r.x - cx - s * U[0] - t * V[0]) / E[0];
            if (k < -1 || k > 1) continue;
            pts.push([
              clamp(cz + k * E[2] + s * U[2] + t * V[2], -hz + .0005, hz - .0005),
              cy + k * E[1] + s * U[1] + t * V[1], it
            ]);
          }
      }
    }
    pts.sort((p, q) => p[0] - q[0]);
    pts.push([hz, hy, null]);
    const line = [[-hz, hy, null]];
    for (const p of pts) {
      while (line.length > 1) {
        const a = line[line.length - 2], m = line[line.length - 1];
        if ((m[0] - a[0]) * (p[1] - a[1]) - (m[1] - a[1]) * (p[0] - a[0]) >= 0)
          line.pop();
        else
          break;
      }
      line.push(p);
    }
    let L = 0;
    for (let i = 1; i < line.length; i++) L += hyp(line[i][0] - line[i - 1][0], line[i][1] - line[i - 1][1]);
    r.line = line;
    return L;
  }

  load(dt) {
    const b = this.body, B = b.R, items = this.near, n = items.length, W = this.world;
    // straps
    for (const r of this.ropes) {
      const L = this.span(r), pull = Math.max(0, 150 * (L - r.rest));
      r.pull = pull;
      if (pull > RIG.knot)
        r.rest += (pull - RIG.knot) / 150 * Math.min(1, 16 * dt);  // the knot gives, and stays given
      if (pull <= 0 || r.line.length < 3) continue;
      for (let i = 0; i < r.line.length; i++) {
        const c = r.line[i];
        let fy = 0, fz = 0;
        for (const o of [r.line[i - 1], r.line[i + 1]])
          if (o) {
            const dz = o[0] - c[0], dy = o[1] - c[1], l = Math.sqrt(dz * dz + dy * dy) || 1;
            fz += dz / l * pull;
            fy += dy / l * pull;
          }
        const P = this.model(r.x, c[1], c[0]);
        let Fx = B[3] * fy + B[6] * fz, Fy = B[4] * fy + B[7] * fz, Fz = B[5] * fy + B[8] * fz;
        const it = c[2];
        if (!it) {
          b.force(Fx, Fy, Fz, P[0], P[1], P[2]);
          continue;
        }
        // cloth on cargo: it also holds a little along itself
        const v = this.slideOf(it, P), s = hyp(v[0], v[1], v[2]) + 1e-6,
              q = Math.min(.6 * Math.sqrt(fy * fy + fz * fz), 1.2 * s) / s;
        Fx -= v[0] * q;
        Fy -= v[1] * q;
        Fz -= v[2] * q;
        it.force(Fx, Fy, Fz, P[0], P[1], P[2]);
        b.force(v[0] * q, v[1] * q, v[2] * q, P[0], P[1], P[2]);
      }
    }
    let x = 0, y = 0, z = 0, id = -1, pen = 0, nx = 0, ny = 0, nz = 0, other = null;
    const cg = RIG.cg, boxes = this.boxes;
    const inside = (cx, cy, cz, Q, h, who, body) => {
      const dx = x - cx, dy = y - cy, dz = z - cz, l0 = Q[0] * dx + Q[1] * dy + Q[2] * dz,
            p0 = h[0] - Math.abs(l0);
      if (p0 <= 0) return;
      const l1 = Q[3] * dx + Q[4] * dy + Q[5] * dz, p1 = h[1] - Math.abs(l1);
      if (p1 <= 0) return;
      const l2 = Q[6] * dx + Q[7] * dy + Q[8] * dz, p2 = h[2] - Math.abs(l2);
      if (p2 <= 0) return;
      let a = 0, p = p0, s = l0;
      if (p1 < p) {
        a = 3;
        p = p1;
        s = l1;
      }
      if (p2 < p) {
        a = 6;
        p = p2;
        s = l2;
      }
      if (p <= pen) return;
      s = s < 0 ? -1 : 1;
      pen = p;
      id = who;
      other = body;
      nx = Q[a] * s;
      ny = Q[a + 1] * s;
      nz = Q[a + 2] * s;
    };
    for (let i = 0; i < n; i++) {
      const it = items[i], near = hyp(it.p[0] - b.p[0], it.p[1] - b.p[1], it.p[2] - b.p[2]) < .42,
            low = it.p[1] - W.probe(it.p[0], it.p[2]) < it.rad + .03;
      const mates = [];
      for (let j = 0; j < n; j++)
        if (j !== i) {
          const o = items[j], r = it.rad + o.rad;
          if ((it.p[0] - o.p[0]) ** 2 + (it.p[1] - o.p[1]) ** 2 + (it.p[2] - o.p[2]) ** 2 < r * r)
            mates.push(j);
        }
      const D = it.R;
      for (let k = 0; k < it.pts.length; k++) {
        const e = it.pts[k], rx = D[0] * e[0] + D[3] * e[1] + D[6] * e[2],
              ry = D[1] * e[0] + D[4] * e[1] + D[7] * e[2], rz = D[2] * e[0] + D[5] * e[1] + D[8] * e[2];
        x = it.p[0] + rx;
        y = it.p[1] + ry;
        z = it.p[2] + rz;
        id = -1;
        pen = nx = ny = nz = 0;
        other = null;
        let mu = this.gripLoad;
        if (near) {  // the boxes of the truck all stand straight in its own frame, so the point is turned
                     // into that once
          const X = x - b.p[0], Y = y - b.p[1], Z = z - b.p[2], a0 = B[0] * X + B[1] * Y + B[2] * Z + cg[0],
                a1 = B[3] * X + B[4] * Y + B[5] * Z + cg[1], a2 = B[6] * X + B[7] * Y + B[8] * Z + cg[2];
          for (let j = 0; j < boxes.length; j++) {
            const q = boxes[j], h = q.h, c = q.c, l0 = a0 - c[0], p0 = h[0] - Math.abs(l0);
            if (p0 <= 0) continue;
            const l1 = a1 - c[1], p1 = h[1] - Math.abs(l1);
            if (p1 <= 0) continue;
            const l2 = a2 - c[2], p2 = h[2] - Math.abs(l2);
            if (p2 <= 0) continue;
            let a = 0, p = p0, s = l0;
            if (p1 < p) {
              a = 3;
              p = p1;
              s = l1;
            }
            if (p2 < p) {
              a = 6;
              p = p2;
              s = l2;
            }
            if (p <= pen) continue;
            s = s < 0 ? -1 : 1;
            pen = p;
            id = 20 + j;
            other = b;
            nx = B[a] * s;
            ny = B[a + 1] * s;
            nz = B[a + 2] * s;
          }
        }
        for (const j of mates) {
          const o = items[j], q0 = x - o.p[0], q1 = y - o.p[1], q2 = z - o.p[2];
          if (q0 * q0 + q1 * q1 + q2 * q2 < o.rad * o.rad) inside(o.p[0], o.p[1], o.p[2], o.R, o.half, j, o);
        }
        if (low) {
          const h = W.probe(x, z);
          if (h - y > pen) {
            pen = Math.min(h - y, .02);
            id = 99;
            other = null;
            nx = 0;
            ny = 1;
            nz = 0;
            mu = .6;
          }
        }
        const a = it.held[k];
        if (id < 0) {
          a.id = -1;
          continue;
        }
        pen = Math.min(pen, .006);
        let vx = it.v[0] + it.w[1] * rz - it.w[2] * ry, vy = it.v[1] + it.w[2] * rx - it.w[0] * rz,
            vz = it.v[2] + it.w[0] * ry - it.w[1] * rx, ox = 0, oy = 0, oz = 0, Q = null;
        if (other) {
          const qx = x - other.p[0], qy = y - other.p[1], qz = z - other.p[2];
          vx -= other.v[0] + other.w[1] * qz - other.w[2] * qy;
          vy -= other.v[1] + other.w[2] * qx - other.w[0] * qz;
          vz -= other.v[2] + other.w[0] * qy - other.w[1] * qx;
          Q = other.R;
          ox = qx;
          oy = qy;
          oz = qz;
        } else {
          ox = x;
          oy = y;
          oz = z;
        }
        const vn = vx * nx + vy * ny + vz * nz, f = Math.max(0, 420 * pen - .9 * vn);
        if (vn < -.25 && it.kg > .02) this.knocks.push(['load', -vn]);
        // a point that sticks is held by a small spring to where it first touched
        if (a.id !== id) {
          a.id = id;
          if (Q) {
            a.x = Q[0] * ox + Q[1] * oy + Q[2] * oz;
            a.y = Q[3] * ox + Q[4] * oy + Q[5] * oz;
            a.z = Q[6] * ox + Q[7] * oy + Q[8] * oz;
          } else {
            a.x = ox;
            a.y = oy;
            a.z = oz;
          }
        }
        let hx = a.x, hy = a.y, hz = a.z;
        if (Q) {
          hx = Q[0] * a.x + Q[3] * a.y + Q[6] * a.z;
          hy = Q[1] * a.x + Q[4] * a.y + Q[7] * a.z;
          hz = Q[2] * a.x + Q[5] * a.y + Q[8] * a.z;
        }
        let dx = ox - hx, dy = oy - hy, dz = oz - hz;
        const dn = dx * nx + dy * ny + dz * nz;
        dx -= dn * nx;
        dy -= dn * ny;
        dz -= dn * nz;
        let tx = -220 * dx - .35 * (vx - vn * nx), ty = -220 * dy - .35 * (vy - vn * ny),
            tz = -220 * dz - .35 * (vz - vn * nz);
        const t = Math.sqrt(tx * tx + ty * ty + tz * tz), most = mu * f;
        if (t > most) {
          const q = most / (t || 1);
          tx *= q;
          ty *= q;
          tz *= q;
          a.id = -1;
        }
        const Fx = nx * f + tx, Fy = ny * f + ty, Fz = nz * f + tz;
        it.force(Fx, Fy, Fz, x, y, z);
        if (other) other.force(-Fx, -Fy, -Fz, x, y, z);
      }
    }
    for (const it of items) {
      this.bob(it);
      const k = dt / it.kg;
      for (let a = 0; a < 3; a++) {
        it.v[a] += it.F[a] * k - (a === 1 ? RIG.g * dt : 0);
        it.v[a] = clamp(it.v[a], -8, 8);
        it.p[a] += it.v[a] * dt;
        it.F[a] = 0;
      }
      it.spin(dt, it.gone ? 3 : .8);
    }
  }

  /** How fast a piece moves over the truck at a point. */
  slideOf(it, P) {
    const v = [0, 0, 0];
    for (const [o, s] of [[it, 1], [this.body, -1]]) {
      const x = P[0] - o.p[0], y = P[1] - o.p[1], z = P[2] - o.p[2];
      v[0] += s * (o.v[0] + o.w[1] * z - o.w[2] * y);
      v[1] += s * (o.v[1] + o.w[2] * x - o.w[0] * z);
      v[2] += s * (o.v[2] + o.w[0] * y - o.w[1] * x);
    }
    return v;
  }

  /** The wheels press mud and snow. Once a picture is enough. */
  sink(dt) {
    const W = this.world, R = RIG.wheelR;
    for (const w of this.wheels) {
      if (w.load < .3) {
        w.bull *= .7;
        w.tyre.low.fill(9);
        continue;
      }
      const l = hyp(w.f[0], w.f[2]) || 1, C = w.c, tilt = w.a[1],
            iced = W.waterAt(C[0], C[2]) > W.soil[W.at(C[0], C[2])] + .002 && W.frozen > .55;
      if (iced) {
        w.bull = 0;
        w.tyre.low.fill(9);
        continue;
      }
      const slope = w.f[1] / l,
            got = W.press(
                C[0], C[2], w.f[0] / l, w.f[2] / l, .040, .023,
                (a, b) => C[1] - Math.sqrt(R * R - a * a) + slope * a * .3 + tilt * b + .0032, dt),
            mud = W.knead(w, dt);
      w.mudded += mud;
      w.snowed += got.snow;
      {
        const far = Math.max(.0012, hyp(this.body.v[0], this.body.v[2]) * dt),
              F = 5000 * mud * W.cell * W.cell / far;
        w.bull += (Math.min(F, 2.2) - w.bull) * .3;
      }  // so much mud, so far, at the strength of mud
      if (mud > 0) w.dirt = Math.min(1, w.dirt + mud * 1.6);
      w.white = got.snow > 1e-4 || w.ground === 'snow' ? Math.min(1, w.white + dt * .9) :
                                                         Math.max(0, w.white - dt * (w.wet > .2 ? 3 : .25));
      if (w.wet > .3) w.dirt = Math.max(.12, w.dirt - dt * .5);
    }
  }
}

/** A drive for as long as there is anything on the roof: how far, how long, and what is still aboard. */
class Trip {
  constructor(truck) {
    this.truck = truck;
    this.attempt = 0;
    this.begin();
  }

  begin() {
    Object.assign(this, {
      phase: 'waiting',
      time: 0,
      far: 0,
      from: this.truck.body.p[0],
      rolled: 0,
      needsHelp: false,
      stuck: 0,
      over: 0,
      calm: 0,
      trap: {x: -99, n: 0},
      safe: {x: this.truck.body.p[0], z: this.truck.body.p[2]},
      attempt: this.attempt + 1
    });
  }

  get aboard() {
    return this.truck.items.filter(i => !i.gone).length;
  }

  /** Is it off the rack? */
  fallen(it) {
    const b = this.truck.body, B = b.R, dx = it.p[0] - b.p[0], dy = it.p[1] - b.p[1], dz = it.p[2] - b.p[2],
          mx = B[0] * dx + B[1] * dy + B[2] * dz + RIG.cg[0],
          my = B[3] * dx + B[4] * dy + B[5] * dz + RIG.cg[1], mz = B[6] * dx + B[7] * dy + B[8] * dz;
    it.slip = Math.max(it.slip, hyp(mx - it.at[0], mz - it.at[1]));
    return my < RIG.rack.floor - .004 || mx < RIG.rack.x[0] - .03 || mx > RIG.rack.x[1] + .03 ||
        Math.abs(mz) > RIG.rack.z + .022;
  }

  step(dt) {
    const T = this.truck, b = T.body, x = b.p[0], up = b.R[4], fast = Math.hypot(...b.v);
    if (this.phase === 'waiting') {
      if (Math.abs(T.ask.go) > .1) this.phase = 'driving';
      return;
    }
    if (this.phase === 'over') {
      this.calm += dt;
      return;
    }
    for (const it of T.items) {
      if (it.gone) continue;
      it.away = this.fallen(it) ? it.away + dt : 0;
      if (it.away > .35) {
        it.gone = true;
        it.when = this.time;
        it.where = Trip.name(x);
        this.lost = it;
      }
    }
    this.time += dt;
    this.far = Math.max(this.far, x - this.from);
    if (!this.aboard) {
      this.phase = 'over';
      this.calm = 0;
      this.needsHelp = false;
      return;
    }  // the roof is empty
    this.over = up < .35 ? this.over + dt : Math.max(0, this.over - dt * 3);
    this.stuck = Math.abs(T.ask.go) > .3 && fast < .025 ? this.stuck + dt : Math.max(0, this.stuck - dt * 2);
    this.needsHelp = this.over > .9 || this.stuck > 2.5;
    if (up > .93 && this.stuck < .2 && x > this.safe.x + .25 && Math.abs(b.p[2] - middle(x)) < .6)
      this.safe = {x, z: b.p[2]};
  }

  /** Back on its wheels, a little before the trouble. What fell stays where it fell. */
  help() {
    if (this.phase !== 'driving') return;
    // a second time at the same place, and it is set down farther on, past what tips it
    const again = Math.abs(this.safe.x - this.trap.x) < 1.2;
    this.trap = again ? {x: Math.max(this.trap.x, this.safe.x), n: this.trap.n + 1} : {x: this.safe.x, n: 0};
    const W = this.truck.world,
          x = Math.max(
              W.back,
              this.trap.n ? this.trap.x + .5 * this.trap.n : this.safe.x - (this.stuck > 1 ? .15 : .05)),
          m = middle(x), yaw = -Math.atan(slant(x)), C = Math.cos(yaw), N = Math.sin(yaw),
          near = clamp(this.safe.z, m - .45, m + .45);
    this.rolled += this.over > .5 ? 1 : 0;
    // the most level place across the way, near ones first: a stone under one wheel would only tip it over
    // again
    let z = near, best = 1e9;
    for (const c
             of [near, W.lane(x, -1), W.lane(x, 1), near - .1, near + .1, near - .2, near + .2, near - .3,
                 near + .3]) {
      const h = [[.15, -.095], [.15, .095], [-.15, -.095], [-.15, .095], [0, 0]].map(
                ([a, b]) => W.height(x + a * C + b * N, c - a * N + b * C)),
            rough = Math.max(...h) - Math.min(...h) + Math.abs(c - near) * .06;
      if (Math.abs(c - m) < .5 && rough < best - .004) {
        best = rough;
        z = c;
      }
    }
    this.truck.put(x, z, yaw);
    this.over = this.stuck = 0;
    this.needsHelp = false;
    {
      const y = Math.max(W.back, x - .3);
      this.safe = {x: y, z: middle(y)};
    }
  }

  static name(x) {
    return PLACES[part(partOf(x)).type];
  }
}

/** Hands that drive by themselves: for tests, and for ?demo. */
function robot(trip, push = .6, way = -1) {
  const T = trip.truck, b = T.body, R = b.R, x = b.p[0], lane = trip.truck.world.lane(x + .32, way) - b.p[2],
        want = Math.atan2(lane, .32), have = Math.atan2(R[2], R[0]);
  if (trip.phase === 'over') return {go: 0, side: 0};
  return {go: push, side: clamp((want - have) * 2.2, -1, 1)};
}
