'use strict';

// Puts it together: input, camera, spray and dirt, the words on the screen, and the loop.

/** Small loose things: mud, drops, powder, dust, smoke, sparks. kind 0 clod, 1 drop, 2 puff, 3 spark. */
class Bits {
  constructor() {
    this.all = [];
    this.data = new Float32Array(700 * 12);
  }

  add(kind, p, v, size, colour, alpha, life, fall = 9.8, grow = 0) {
    if (this.all.length < 700)
      this.all.push({kind, p: [...p], v: [...v], size, colour, alpha, life, age: 0, fall, grow});
  }

  step(dt, world) {
    let n = 0;
    const d = this.data;
    for (const b of this.all) {
      b.age += dt;
      b.v[1] -= b.fall * dt;
      const drag = b.kind === 2 ? Math.exp(-dt * 2.6) : 1;
      for (let a = 0; a < 3; a++) {
        b.v[a] *= drag;
        b.p[a] += b.v[a] * dt;
      }
      b.size += b.grow * dt;
      if (b.kind < 2 && b.v[1] < 0 &&
          b.p[1] < Math.max(world.height(b.p[0], b.p[2]), world.waterAt(b.p[0], b.p[2])))
        b.age = 9e9;
      if (b.age >= b.life) continue;
      const t = b.age / b.life, s = b.kind === 1 ? .013 : 0, o = n++ * 12;
      d[o] = b.p[0];
      d[o + 1] = b.p[1];
      d[o + 2] = b.p[2];
      d[o + 3] = b.size;
      d[o + 4] = b.colour[0];
      d[o + 5] = b.colour[1];
      d[o + 6] = b.colour[2];
      d[o + 7] = b.alpha * (b.kind > 1 ? Math.min(1, t * 6) * (1 - t) : 1);
      d[o + 8] = b.v[0] * s * 30;
      d[o + 9] = b.v[1] * s * 30;
      d[o + 10] = b.v[2] * s * 30;
      d[o + 11] = b.kind;
      if (!s) d[o + 8] = d[o + 9] = d[o + 10] = 0;
    }
    this.all = this.all.filter(b => b.age < b.life);
    return d.subarray(0, n * 12);
  }
}

class Game {
  constructor(crew, seed, plots) {
    this.canvas = document.querySelector('canvas');
    this.q = new URLSearchParams(location.search);
    const w = this.q.get('weather');
    this.crew = crew;
    this.world = new World(seed, plots);
    this.world.supply = c => crew.ask('layPlot', this.world.seed, c, true);
    this.at = Math.max(0, +this.q.get('x') || TRAIL.start);
    this.sky = new Weather(WEATHERS[w] ? w : 'sun');
    this.truck = new Truck(this.world);
    this.trip = new Trip(this.truck);
    this.stage = new Stage(this.canvas, this.world, this.truck);
    this.sound = new Sound();
    this.world.reset(this.sky);
    this.bits = new Bits();
    this.keys = {};
    this.stick = new Stick();
    this.view =
        {yaw: 0, pitch: 0, zoom: 1, idle: 9, at: null, head: 0, turn: 0, mode: 'title', k: 0, eye: [0, 0, 0]};
    this.dirt = {mud: .32, wet: 0, snow: 0, brake: 1, back: 0, fade: 0, dim: 0, drops: 0, lamps: 1};
    this.frames = [];
    this.jump = true;
    this.started = false;
    this.demo = this.q.has('demo');
    this.fresh();
    this.hud = new Hud(this);
  }

  /** Everything back at the start of this trail, tracks gone. The weather goes on as it is. */
  fresh() {
    this.world.reset();
    this.truck.fresh(this.at);
    this.trip.begin();
    this.trip.live = this.started;
    this.bits.all.length = 0;
    Object.assign(
        this.dirt,
        {mud: .32, wet: this.sky.now.rain, snow: this.sky.cover * clamp(this.sky.depth / .012) * .85});
    this.view.at = null;
    for (let i = 0; i < 40; i++) this.truck.go(1 / 60);
  }

  /** Something on the title screen has been pulled over or shaken loose. */
  get messy() {
    const T = this.truck, b = T.body;
    return b.R[4] < .5 || Math.hypot(b.p[0] - this.at, b.p[2] - middle(this.at)) > .45 ||
        T.items.some(it => this.trip.fallen(it));
  }

  /** Back to the start behind a short fade. */
  tidy() {
    this.fresh();
    this.stage.fallen.open();
    this.dirt.fade = 0;
    this.jump = true;
  }

  /** Has the other cores lay another trail, while this one is still being driven. */
  plan() {
    if (this.after) return;
    const seed = 1 + Math.random() * 1e6 | 0, n = this.after = {seed, plots: null};
    this.crew.after = seed;
    prepare(this.crew, seed).then(p => { n.plots = p; });
  }

  /** The roof is empty: another trail, everything packed again. */
  anew() {
    const n = this.after;
    this.after = null;
    this.at = TRAIL.start;
    this.world.open(n.seed, n.plots);
    this.stage.open();
    this.fresh();
    this.dirt.fade = 0;
    this.jump = true;
    this.hud.show('drive');
  }

  start() {
    this.sound.wake();
    if (this.started) return;
    this.started = true;
    if (this.messy) this.tidy();
    this.trip.live = true;
    this.view.mode = 'drive';
    this.view.k = 0;
    this.hud.show('drive');
  }

  /** The sky turns within seconds; what it does to the ground takes its time. */
  weather(kind) {
    this.sky.choose(kind);
    this.hud.sky();
  }

  ask() {
    if (!this.started) return {go: 0, side: 0};
    if (this.demo) return robot(this.trip, +this.q.get('demo') || .6, this.q.get('way') === 'right' ? 1 : -1);
    const k = this.keys, up = (k.ArrowUp || k.KeyW ? 1 : 0) - (k.ArrowDown || k.KeyS ? 1 : 0),
          side = (k.ArrowRight || k.KeyD ? 1 : 0) - (k.ArrowLeft || k.KeyA ? 1 : 0);
    let go = up * (k.ShiftLeft || k.ShiftRight ? 1 : .62), turn = side;
    if (this.stick.held) ({go, side: turn} = this.stick.ask);
    const pad = navigator.getGamepads ? [...navigator.getGamepads()].find(Boolean) : null;
    if (pad) {
      const t = (pad.buttons[7]?.value || 0) - (pad.buttons[6]?.value || 0),
            s = Math.abs(pad.axes[0]) > .12 ? pad.axes[0] : 0;
      if (Math.abs(t) > .05) go = t;
      if (s) turn = s;
    }
    return {go, side: turn};
  }

  /** Spray, dust and dirt: what the wheels do, made visible. */
  effects(dt) {
    const T = this.truck, W = this.world, S = this.sky, n = S.now, d = this.dirt, B = this.bits,
          r = Math.random, v = T.body.v, fast = Math.hypot(...v);
    let mud = 0, splash = 0;
    for (const w of T.wheels) {
      const F = w.f,
            back = p =>
                [w.c[0] - F[0] * .035 + (r() - .5) * .03, w.c[1] - RIG.wheelR + .006 + p,
                 w.c[2] - F[2] * .035 + (r() - .5) * .036],
            rim = w.spin * RIG.wheelR, kick = clamp(Math.abs(rim) + w.slip), dir = Math.sign(rim) || 1;
      mud += w.mudded;
      {
        const wet = w.mudded > .002 || (w.ground === 'mud' && w.load > .3);
        w.soak = approach(w.soak || 0, wet ? .85 : 0, dt * (wet ? 2 : .06));
      }  // fresh mud shines, and dries
      // mud that sticks to a block flies off it when the wheel turns fast, and water takes it away
      {
        const t = w.tyre, out = rim * rim * 9;
        for (let b = 0; b < BLOCKS; b++) {
          const m = t.clay[b];
          if (m < .02) continue;
          if (w.wet > .3)
            t.clay[b] = m * Math.exp(-dt * 5);
          else if (r() < out * m * dt * .22 && Math.abs(rim) > .35) {
            const p = t.spot(b, w), q = [p[0] - w.c[0], p[1] - w.c[1], p[2] - w.c[2]], U = vec.cross(w.a, F);
            if (p[1] < w.c[1] - .035) continue;
            const f = vec.dot(q, F) / RIG.wheelR, u = vec.dot(q, U) / RIG.wheelR;
            t.clay[b] = m * .35;
            B.add(
                0, p,
                [0, 1, 2].map(i => v[i] + (F[i] * u - U[i] * f) * rim * (.8 + r() * .3) + (r() - .5) * .12),
                .0014 + m * r() * .0030, [.066, .042, .026], 1, 1.4);
          }
        }
      }
      if (w.load > .3 && kick > .12) {
        const go = (up, out) =>
            [v[0] * .3 - F[0] * dir * kick * out * (.4 + r() * .6), kick * up * (.4 + r()),
             v[2] * .3 - F[2] * dir * kick * out * (.4 + r() * .6) + (r() - .5) * .25];
        if (w.mudded > .002 || (w.ground === 'mud' && r() < kick * .7))
          for (let i = 0; i < 1 + w.slip * 4; i++)
            if (r() < .6)
              B.add(0, back(.01), go(1.1, .9), .0012 + r() ** 2 * .0042, [.070, .044, .027], 1, 1.2);
        if (w.snowed > .002 || (w.ground === 'snow' && r() < .5 * kick)) {
          B.add(2, back(.01), go(.35, .5), .010, [.92, .95, 1], .35, .8, .3, .05);
          if (r() < .7) B.add(0, back(.01), go(.9, .8), .001 + r() * .002, [.9, .93, 1], .95, 1);
        }
        if (w.ground === 'soil' && w.damp < .4 && r() < kick * .35)
          B.add(2, back(.004), go(.2, .4), .012, [.46, .36, .25], .16, 1.3, -.05, .06);
        if (w.damp > .8 && (w.ground === 'soil' || w.ground === 'stone') && r() < kick * .7)
          B.add(1, back(.01), go(1, .9), .0010 + r() * .0012, [1, 1, 1], .7, .8);
      }
      if (w.wet > .05 && fast > .1) {
        splash += w.wet;
        const y = W.waterAt(w.c[0], w.c[2]);
        for (let i = 0; i < 1 + fast * 7; i++)
          if (r() < fast * 1.6)
            B.add(
                1, [w.c[0] + F[0] * .05 + (r() - .5) * .04, y + .002, w.c[2] + F[2] * .05 + (r() - .5) * .05],
                [v[0] * (.7 + r() * .7), fast * (.6 + r() * 1.3), v[2] + w.side * fast * (.2 + r() * .9)],
                .0011 + r() ** 2 * .0022, [1, 1, 1], .85, 1);
      }
    }
    d.mud = clamp(d.mud + mud * .16 - dt * (splash * .02 + n.rain * .006), .12, 1);
    {
      const melts = d.snow > .02 && n.warm > 1,
            to = Math.max(
                n.rain, splash > .4 ? .7 : 0, melts ? .6 : 0,
                S.kind === 'mist' || S.kind === 'night' ? .35 : 0);
      d.wet = approach(d.wet, to, dt * (to > d.wet ? .22 : .03 + .05 * n.sun));
      d.snow = clamp(
          d.snow +
              dt * (n.warm < 1 ? n.snow / 26 : -(.012 + .035 * n.sun + .03 * n.rain) * clamp(n.warm / 6)) -
              Math.max(0, T.shake - 14) * dt * .03,
          0, .92);
    }
    {
      const back = T.ask.go < -.05 || T.speed < -.02;
      d.back = approach(d.back, back ? 1 : 0, dt * 9);
      d.brake = approach(d.brake, !back && T.ask.go < .05 ? 1 : 0, dt * 8);
    }
    d.drops = approach(d.drops, n.rain, dt * .3);
    d.fade = approach(d.fade, this.leaving ? 0 : 1, dt * (this.leaving ? 1.8 : 1.1));
    T.gripLoad = lerp(.58, .43, Math.max(d.wet, d.snow));
    d.bits = B.step(dt, W);
    // leaves come down where there is wind or sun, and each stays where it lands
    const L = this.stage.fallen;
    if (L) {
      const c = T.body.p, many = n.snow > .3 ? 0 : 26 * clamp(.3 + n.wind + n.sun * .4);
      this.next = (this.next || 0) - dt;
      if (this.next < 0) {
        let up = 0;
        for (const m of L.moving)
          if (m.fresh) up++;
        if (up < many) {
          L.drop(c[0] - .9 + r() * 3.4, c[1] + 1.0 + r() * .5, middle(c[0]) + r() * 2.9 - 1.45, c);
          this.next = this.jumped ? .1 + r() * .35 : 0;
        } else
          this.jumped = true;
      }
      d.flying = L.step(dt, T, S);
    }
  }

  camera(dt) {
    const V = this.view, b = this.truck.body, R = b.R, p = b.p;
    const head = Math.atan2(-R[2], R[0]);
    if (!V.at) {
      V.at = [...p];
      V.head = head;
    }
    const grip = !!this.truck.hand && Math.abs(this.truck.speed) < .05;
    V.loose = grip ? 0 : approach(V.loose ?? 1, 1, dt / .8);
    const tag = lerp(.16, 1, V.loose);
    V.at = V.at.map(
        (x, i) => lerp(
            x, p[i] + (i !== 1 ? b.v[i] * .22 * V.loose : 0), 1 - Math.exp(-dt * (i === 1 ? 7 : 5) * tag)));
    let dh = head - V.head;
    dh = Math.atan2(Math.sin(dh), Math.cos(dh));
    if (R[4] > .4 && !grip) V.head += dh * (1 - Math.exp(-dt * 1.6));
    V.idle += dt;
    if (V.idle > 2.5 && !V.held) {
      V.yaw *= Math.exp(-dt * 1.4);
      V.pitch *= Math.exp(-dt * 1.4);
    }
    V.k = V.mode === 'title' ? 0 : approach(V.k, 1, dt / 2.2);
    const s = smooth(0, 1, V.k);
    V.turn += dt * (matchMedia('(prefers-reduced-motion: reduce)').matches ? 0 : .06);
    const tall = innerHeight > innerWidth;
    // title: low and close behind, a little to the right. drive: farther back and higher
    const yaw = lerp(.27 + Math.sin(V.turn) * .04, .20, s) + V.head + V.yaw,
          pitch = clamp(lerp(.15, .235, s) + V.pitch, .03, 1.35),
          dist = lerp(tall ? .98 * Math.max(1, .7 * innerHeight / innerWidth) : 1.2, tall ? 2.03 : 1.72, s) *
        V.zoom,
          look = [V.at[0], V.at[1] + lerp(tall ? .085 : .058, .092, s), V.at[2]];
    const f = [Math.cos(V.head), 0, -Math.sin(V.head)],
          D = [Math.cos(yaw) * Math.cos(pitch), -Math.sin(pitch), -Math.sin(yaw) * Math.cos(pitch)],
          side = vec.norm(vec.cross(D, [0, 1, 0])), at = vec.mad(look, f, .20 * s);
    let eye = vec.mad(at, D, -dist);
    {  // no trunk between the eye and the truck: the eye steps aside, to the side it is on already
      const ax = eye[0] - at[0], az = eye[2] - at[2], l = Math.hypot(ax, az) || 1, sx = -az / l, sz = ax / l;
      let off = 0;
      for (const [x, z, r] of this.world.trunks) {
        const dx = x - at[0], dz = z - at[2], u = (dx * ax + dz * az) / l;
        if (u < .05 || u > l + r + .1) continue;
        const v = dx * sx + dz * sz, need = r + .08 - Math.abs(v);
        if (need <= 0) continue;
        const step = need * clamp(l / u, 1, 4) *
            (Math.abs(v) < .06 && V.shy ? Math.sign(V.shy) :
                 v > 0                  ? -1 :
                                          1);
        if (Math.abs(step) > Math.abs(off)) off = step;
      }
      V.shy = lerp(V.shy || 0, off, 1 - Math.exp(-dt * 7));
      eye[0] += sx * V.shy;
      eye[2] += sz * V.shy;
    }
    const g = Math.max(this.world.height(eye[0], eye[2]), landHeight(eye[0], eye[2]) + this.sky.depth) + .045;
    if (eye[1] < g) eye[1] = g;
    const j = clamp(this.truck.shake - 9, 0, 20) * .00012;
    eye = eye.map(x => x + (Math.random() - .5) * j);
    // focus lies on the near end of the truck when it is seen lengthways, and on its flank from the side: as
    // a photographer has it, who wants the thing itself sharp and the wood round it soft
    const sight = vec.norm(vec.sub(at, eye)), along = Math.abs(vec.dot(sight, [R[0], R[1], R[2]])),
          focus = Math.max(.2, vec.dot(vec.sub([p[0], p[1] + .01, p[2]], eye), sight) - .04 - .09 * along);
    V.eye = eye;
    this.cam = {
      eye,
      at,
      fov: (26 +
            4 *
                (V.rush = approach(
                     V.rush || 0, V.mode === 'drive' ? smooth(.7, 1.7, Math.hypot(b.v[0], b.v[2])) : 0,
                     dt * 1.6))) *
          Math.PI / 180,
      focus,
      hold: lerp(.10, .20, along)
    };
  }

  /** The ray from the eye through a place on the screen. */
  ray(x, y) {
    const c = this.cam, f = vec.norm(vec.sub(c.at, c.eye)), r = vec.norm(vec.cross(f, [0, 1, 0])),
          u = vec.cross(r, f), t = Math.tan(c.fov * (innerWidth < innerHeight ? 1.35 : 1) / 2),
          X = (x / innerWidth * 2 - 1) * t * innerWidth / innerHeight, Y = (1 - y / innerHeight * 2) * t;
    return {f, d: vec.norm(vec.mad(vec.mad(f, r, X), u, Y))};
  }

  /** Takes hold of the truck under a pointer, if it is there. */
  reach(x, y, pad) {
    if (!this.cam || this.truck.hand) return false;
    const {f, d} = this.ray(x, y), t = this.truck.hit(this.cam.eye, d, pad);
    if (t === null) return false;
    this.truck.grab(vec.mad(this.cam.eye, d, t));
    this.grip = {x, y, x0: x, y0: y, deep: t * vec.dot(d, f)};
    return true;
  }

  /** The hand goes as far as the pointer has gone since it took hold, in the plane that faces the eye. */
  carry() {
    const H = this.truck.hand, g = this.grip;
    if (!H || !g) return;
    const at = (x, y) => {
      const {f, d} = this.ray(x, y);
      return vec.mul(d, g.deep / vec.dot(d, f));
    }, off = vec.sub(at(g.x, g.y), at(g.x0, g.y0)), l = vec.len(off);
    H.off = l > .3 ? vec.mul(off, .3 / l) : off;
  }

  /** dt seconds of everything but drawing. */
  step(dt) {
    const T = this.truck;
    T.ask = this.ask();
    if (this.trip.phase === 'over') T.ask = {go: 0, side: T.ask.side * .3};
    this.sky.step(dt, this.world);
    this.carry();
    this.world.turnPages(T.body.p[0], dt, this.sky);
    T.go(dt);
    this.trip.step(dt);
    this.world.supply(this.world.c + 3);
    {
      const p = this.world.follow(T.body.p[0]);
      if (p) {
        T.leave();
        this.stage.follow(p);
      }
    }
    if ((this.beat = (this.beat || 0) + 1) % 8 === 0) this.stage.reach();
    if (!this.started && !T.hand && this.messy) {
      if ((this.mess = (this.mess || 0) + dt) > 1.8) {
        this.mess = 0;
        this.tidy();
      }
    } else
      this.mess = 0;
    if (this.demo && this.trip.needsHelp) this.trip.help();
    if (this.trip.lost) {
      this.hud.lost(this.trip.lost);
      this.trip.lost = null;
      this.sound.drop();
    }
    if (this.started && this.trip.aboard < 3) this.plan();
    if (this.trip.phase === 'over') {
      if (!this.told) {
        this.told = true;
        this.hud.end();
      }
      this.leaving = this.trip.calm > 2 && !!this.after?.plots;
      if (this.leaving && this.dirt.fade <= 0) {
        this.leaving = this.told = false;
        this.anew();
      }
    }
    this.effects(dt);
    this.camera(dt);
    this.sound.step(dt, T, this.sky, this.trip);
    this.hud.step(dt);
  }

  draw(dt) {
    this.stage.render(dt, this.cam, this.sky, {...this.dirt, jump: this.jump});
    this.jump = false;
  }

  /**
   * Smaller pictures for slower machines, judged over a second or so. If a smaller picture is no quicker,
   * the size was not the trouble: put it back.
   */
  pace(ms) {
    const S = this.stage, P = this.pacing ||= {rest: 0, was: 0, from: 1};
    if (ms > 90) {
      this.frames.length = 0;
      return;
    }
    this.frames.push(ms);
    if (this.frames.length < 50) return;
    const m = [...this.frames].sort((a, b) => a - b)[25];
    this.frames.length = 0;
    if (P.rest > 0) P.rest--;
    if (P.was) {
      const helped = m < P.was * .93;
      if (!helped) {
        S.scale = P.from;
        P.rest = 25;
      }
      P.was = 0;
      if (!helped) return;
    }
    if (m > 23 && S.scale > .56 && !P.rest) {
      P.was = m;
      P.from = S.scale;
      S.scale = Math.max(.55, S.scale * .82);
    } else if (m < 18.5 && S.scale < 1 && !P.rest) {
      S.scale = Math.min(1, S.scale / .82);
      P.rest = 8;
    }
  }

  run() {
    let was = performance.now(), n = 0;
    const tick = now => {
      const ms = now - was;
      was = now;
      const dt = Math.min(ms / 1000, .05);
      if (!document.hidden && !this.hold) {
        this.step(dt);
        this.draw(dt);
        if (++n > 30) this.pace(ms);
        this.hud.count(now);
      }
      requestAnimationFrame(tick);
    };
    requestAnimationFrame(tick);
  }

  listen() {
    const keys = ['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space'];
    addEventListener('keydown', e => {
      if (e.metaKey || e.ctrlKey || e.altKey) return;
      const button = e.target.closest?.('button');
      if (keys.includes(e.code) && !(button && e.code === 'Space')) e.preventDefault();
      this.keys[e.code] = true;
      if (e.repeat) return;
      const pick = {
        Digit1: 'sun',
        Digit2: 'rain',
        Digit3: 'snow',
        Digit4: 'mist',
        Digit5: 'night',
        Digit6: 'auto'
      }[e.code];
      if (pick)
        this.weather(pick);
      else if (e.code === 'KeyM') {
        this.sound.wake();
        this.sound.toggle();
        this.hud.ear();
      } else if (e.code === 'KeyR')
        this.trip.help();
      else if (!button && (e.code === 'Enter' || e.code === 'Space')) {
        this.start();
      } else if (/^(Arrow|Key[WASD])/.test(e.code)) {
        this.hud.touch(false);
        this.start();
      }
    });
    addEventListener('keyup', e => { this.keys[e.code] = false; });
    const c = this.canvas, V = this.view, S = this.stick, held = new Map();
    addEventListener('blur', () => {
      this.keys = {};
      S.up();
      held.clear();
      V.held = false;
      this.truck.hand = null;
    });
    c.addEventListener('pointerdown', e => {
      this.sound.wake();
      const touch = e.pointerType !== 'mouse';
      if (touch) this.hud.touch(true);
      const thumb = touch || document.body.classList.contains('touch'),
            onRing = thumb && this.started && this.trip.phase !== 'over' && !S.held &&
          this.hud.stick.over(e.clientX, e.clientY);
      if (e.button === 0 && !onRing &&
          this.reach(e.clientX, e.clientY, e.pointerType === 'mouse' ? .003 : .012)) {
        try {
          c.setPointerCapture(e.pointerId);
        } catch { /* gone already */
        }
        held.set(e.pointerId, {grab: true, x0: e.clientX, y0: e.clientY, t: performance.now()});
        c.style.cursor = 'grabbing';
        return;
      }
      if (!this.started) {
        this.start();
        return;
      }
      try {
        c.setPointerCapture(e.pointerId);
      } catch { /* gone already */
      }
      const drive = onRing || (thumb && e.clientY > innerHeight * .45 && !S.held);
      if (drive) S.down(e.pointerId, e.clientX, e.clientY);
      held.set(e.pointerId, {drive, x: e.clientX, y: e.clientY, x0: e.clientX, y0: e.clientY});
      if (!drive) V.held = true;
    });
    c.addEventListener('pointermove', e => {
      const h = held.get(e.pointerId);
      if (!h) {
        if (e.pointerType === 'mouse' && this.cam)
          c.style.cursor =
              this.truck.hit(this.cam.eye, this.ray(e.clientX, e.clientY).d, .003) === null ? '' : 'grab';
        return;
      }
      if (h.grab) {
        this.grip.x = e.clientX;
        this.grip.y = e.clientY;
        if (Math.hypot(e.clientX - h.x0, e.clientY - h.y0) > 6) h.moved = true;
        return;
      }
      if (h.drive)
        S.move(e.clientX, e.clientY);
      else {
        V.yaw -= (e.clientX - h.x) * .006;
        V.pitch = clamp(V.pitch + (e.clientY - h.y) * .004, -.3, 1.1);
        V.idle = 0;
      }
      h.x = e.clientX;
      h.y = e.clientY;
    });
    const end = e => {
      const h = held.get(e.pointerId);
      if (!h) return;
      held.delete(e.pointerId);
      if (h.grab) {
        this.truck.hand = null;
        c.style.cursor = e.pointerType === 'mouse' ? 'grab' : '';
        if (e.type === 'pointerup' && !h.moved && performance.now() - h.t < 300) {
          if (!this.started) this.start();
        }
        return;
      }
      if (h.drive) S.up();
      V.held = [...held.values()].some(k => !k.drive && !k.grab);
      V.idle = 0;
    };
    c.addEventListener('pointerup', end);
    c.addEventListener('pointercancel', end);
    c.addEventListener('wheel', e => {
      e.preventDefault();
      V.zoom = clamp(V.zoom * Math.exp(e.deltaY * .0008), .62, 1.9);
    }, {passive: false});
    c.addEventListener('webglcontextlost', e => {
      e.preventDefault();
      this.hold = true;
      this.hud.fail('The graphics chip dropped the picture. Reload the page to go on.');
    });
  }
}

class Hud {
  constructor(game) {
    this.g = game;
    this.$ = id => document.getElementById(id);
    this.$('pips').innerHTML = CARGO.map(c => `<li title="${c.name}"></li>`).join('');
    this.pips = [...this.$('pips').children];
    for (const b of document.querySelectorAll('[data-sky]'))
      b.addEventListener('click', () => {
        game.sound.wake();
        game.weather(b.dataset.sky);
        b.blur();
      });
    this.$('go').addEventListener('click', () => game.start());
    this.$('help').addEventListener('click', () => game.trip.help());
    this.$('ear').addEventListener('click', e => {
      game.sound.wake();
      game.sound.toggle();
      this.ear();
      e.currentTarget.blur();
    });
    this.ear();
    this.sky();
    this.dials();
    this.note = 0;
    this.best = 0;
    try {
      this.best = +localStorage.getItem('small-haul-far') || 0;
    } catch { /* private window */
    }
    this.touch(matchMedia('(pointer: coarse)').matches);
    this.stick = new StickView(game.stick);
    addEventListener('resize', () => this.stick.where());
  }

  /** The headlight slider and the settings, which are kept for next time. */
  dials() {
    const g = this.g, $ = this.$, K = 'small-haul-settings', torch = $('torch'),
          S = this.set = {light: 1, fps: false, deep: 1, soft: 5}, STOPS = [16, 11, 8, 5.6, 4, 2.8, 2, 1.4];
    try {
      const o = JSON.parse(localStorage.getItem(K)) || {};
      if (o.light >= 0 && o.light <= 1) S.light = +o.light;
      if (o.deep >= 1 && o.deep <= 5) S.deep = +o.deep;
      if (STOPS[o.soft]) S.soft = o.soft;
      S.fps = o.fps === true;
    } catch { /* none yet, or a private window */
    }
    const keep = () => {
      try {
        localStorage.setItem(K, JSON.stringify(S));
      } catch { /* private window */
      }
    };
    torch.querySelector('i').append(torch.querySelector('svg').cloneNode(true));
    const show = () => {
      const p = Math.round(S.light * 100) + '%';
      g.dirt.lamps = S.light;
      torch.style.setProperty('--full', p);
      torch.querySelector('b').textContent = p;
      torch.setAttribute('aria-valuenow', Math.round(S.light * 100));
      torch.setAttribute('aria-valuetext', p);
      g.stage.deep = S.deep;
      $('deep').value = S.deep;
      $('deep').style.setProperty('--full', (S.deep - 1) * 25 + '%');
      $('reach').textContent = `${S.deep}×`;
      g.stage.stop = STOPS[S.soft];
      $('soft').value = S.soft;
      $('soft').style.setProperty('--full', S.soft / 7 * 100 + '%');
      $('stop').textContent = `f/${STOPS[S.soft]}`;
      $('count').checked = S.fps;
      $('fps').hidden = !S.fps;
    };
    const light = v => {
      S.light = Math.round(clamp(v) * 100) / 100;
      show();
    };
    let held = null, last = S.light || 1;
    torch.addEventListener('pointerdown', e => {
      if (held || e.button) return;
      e.preventDefault();
      try {
        torch.setPointerCapture(e.pointerId);
      } catch { /* gone already */
      }
      held = {id: e.pointerId, y: e.clientY, from: S.light, moved: false};
      torch.classList.add('held');
    });
    torch.addEventListener('pointermove', e => {
      if (!held || e.pointerId !== held.id) return;
      const up = held.y - e.clientY;
      if (Math.abs(up) > 3) held.moved = true;
      if (held.moved) light(held.from + up / 120);
    });  // a slide of 120 dots goes all the way
    const drop = e => {
      if (!held || e.pointerId !== held.id) return;
      const h = held;
      held = null;
      if (!h.moved && e.type === 'pointerup') light(S.light > 0 ? 0 : last);
      if (S.light > 0)
        last = S.light;
      else if (h.from > 0)
        last = h.from;
      keep();
      torch.blur();
      setTimeout(() => {
        if (!held) torch.classList.remove('held');
      }, 700);
    };
    torch.addEventListener('pointerup', drop);
    torch.addEventListener('pointercancel', drop);
    torch.addEventListener('wheel', e => {
      e.preventDefault();
      light(S.light - Math.sign(e.deltaY) * .05);
      keep();
    }, {passive: false});
    torch.addEventListener('keydown', e => {
      const to = {
        ArrowUp: S.light + .05,
        ArrowRight: S.light + .05,
        ArrowDown: S.light - .05,
        ArrowLeft: S.light - .05,
        PageUp: S.light + .2,
        PageDown: S.light - .2,
        Home: 0,
        End: 1
      }[e.key];
      if (to === undefined) return;
      e.preventDefault();
      e.stopPropagation();
      light(to);
      keep();
    });
    const open = on => {
      $('panel').hidden = !on;
      $('gear').setAttribute('aria-expanded', on);
    };
    $('gear').addEventListener('click', e => {
      open($('panel').hidden);
      e.currentTarget.blur();
    });
    g.canvas.addEventListener('pointerdown', () => open(false));
    $('panel').addEventListener('keydown', e => {
      if (e.key !== 'Escape') e.stopPropagation();
    });
    addEventListener('keydown', e => {
      if (e.key === 'Escape') open(false);
    });
    $('count').addEventListener('change', e => {
      S.fps = e.target.checked;
      show();
      keep();
    });
    $('deep').addEventListener('input', e => {
      S.deep = +e.target.value;
      show();
    });
    $('deep').addEventListener('change', keep);
    $('soft').addEventListener('input', e => {
      S.soft = +e.target.value;
      show();
    });
    $('soft').addEventListener('change', keep);
    for (const id of ['count', 'deep', 'soft'])
      $(id).addEventListener('pointerup', e => setTimeout(() => e.target.blur()));
    show();
  }

  /** Pictures a second, told twice a second. */
  count(now) {
    if (!this.set.fps) {
      this.ticks = null;
      return;
    }
    const t = this.ticks ||= {n: 0, from: now};
    t.n++;
    if (now - t.from >= 500) {
      this.$('fps').textContent = `${Math.round((t.n - 1 || 1) * 1000 / (now - t.from))} FPS`;
      t.n = 1;
      t.from = now;
    }
  }

  /** Shows the joystick and its words while a finger is what plays, and the keys while a keyboard is. */
  touch(on) {
    document.body.classList.toggle('touch', on);
  }

  show(mode) {
    document.body.dataset.mode = mode;
    if (mode === 'drive') {
      this.hint = 7;
      this.$('hint').classList.add('on');
    }
  }

  ear() {
    this.$('ear').setAttribute('aria-pressed', this.g.sound.on);
    this.$('ear').setAttribute('aria-label', this.g.sound.on ? 'Sound on' : 'Sound off');
  }

  sky() {
    const s = this.g.sky, k = s.auto ? 'auto' : s.kind;
    for (const b of document.querySelectorAll('[data-sky]'))
      b.setAttribute('aria-pressed', b.dataset.sky === k);
  }

  lost(it) {
    this.say(`The ${it.name} fell off ${it.where}`);
  }

  say(t, long = 2.6) {
    const e = this.$('note');
    e.textContent = t;
    e.classList.add('on');
    this.note = long;
  }

  step(dt) {
    const t = this.g.trip;
    this.stick.step(dt, smooth(.0008, .0020, this.g.sky.depth));
    t.truck.items.forEach((it, i) => this.pips[i].classList.toggle('gone', it.gone));
    const s = `${Math.floor(t.far)} m`;
    if (s !== this.was) {
      this.$('clock').textContent = this.was = s;
      this.$('way').style.transform = `scaleX(${this.best ? clamp(t.far / this.best).toFixed(3) : 0})`;
    }  // the line below fills up to the farthest drive so far
    if (this.note > 0 && (this.note -= dt) <= 0) this.$('note').classList.remove('on');
    if (this.hint > 0 && t.phase === 'driving' && (this.hint -= dt) <= 0)
      this.$('hint').classList.remove('on');
    const help = !!t.needsHelp && t.phase === 'driving';
    if (help !== this.helps) {
      this.helps = help;
      this.$('help').hidden = !help;
    }
  }

  /** Nothing left on the roof: how far it went. */
  end() {
    const far = Math.floor(this.g.trip.far), was = this.best, more = far > was;
    if (more && !this.g.demo && !this.g.q.has('x')) {
      this.best = far;
      try {
        localStorage.setItem('small-haul-far', far);
      } catch { /* private window */
      }
      if (was) this.g.sound.arrive();
    }
    this.say(
        `The roof is empty after ${far} m. ${
            !was     ? 'A new trail is on its way' :
                more ? 'Your farthest yet' :
                       `Your farthest: ${was} m`}`,
        5);
  }

  fail(text) {
    document.body.dataset.mode = 'fail';
    this.$('fail').textContent = text;
  }
}

(async () => {
  const bar = document.querySelector('#wait i'), tell = f => { bar.style.transform = `scaleX(${f})`; };
  try {
    tell(.03);
    await new Promise(r => setTimeout(r, 30));
    const crew = new Crew(), q = new URLSearchParams(location.search),
          seed = +q.get('seed') || 1 + Math.random() * 1e6 | 0;
    TILE.data = await crew.run('noiseTile', [TILE.n]);
    await crew.learn(TILE.data);
    course(seed);
    const plots = await prepare(crew, seed, Math.max(0, plotOf(+q.get('x') || 0) - 1));
    tell(.08);
    const g = globalThis.GAME = new Game(crew, seed, plots);
    await g.stage.load(tell, crew);
    g.listen();
    g.step(1 / 60);
    g.draw(1 / 60);
    tell(1);
    g.ready = performance.now();
    addEventListener('resize', () => g.stage.resize());
    document.body.dataset.mode = 'title';
    if (g.demo) g.start();
    g.run();
  } catch (e) {
    console.error(e);
    document.body.dataset.mode = 'fail';
    document.getElementById('fail').textContent = e.message.split('\n')[0];
  }
})();
