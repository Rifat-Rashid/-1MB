'use strict';
// One set of numbers for the sky, and what it does to the ground. The sky eases toward the chosen weather in
// a few seconds. The ground is slower: it has to cool before snow will lie, snow has to melt before earth can
// dry, and hollows have to fill. Both the picture and the physics read it.

const WEATHERS = {
  sun: {sun: 1, cloud: .08, rain: 0, snow: 0, fog: .10, wind: .30, warm: 16, night: 0},
  rain: {sun: 0, cloud: 1, rain: 1, snow: 0, fog: .42, wind: .70, warm: 9, night: 0},
  snow: {sun: .10, cloud: .8, rain: 0, snow: 1, fog: .40, wind: .38, warm: -5, night: 0},
  mist: {sun: .22, cloud: .6, rain: 0, snow: 0, fog: 1, wind: .06, warm: 5, night: 0},
  night:
      {sun: 0, cloud: .3, rain: 0, snow: 0, fog: 1, wind: .10, warm: 6, night: 1},  // moonlight through fog
};
const ROUND = {
  sun: 26,
  rain: 24,
  snow: 38
};                     // changeable weather: the order, and seconds of each
const DEEPEST = .024;  // metres of snow once it has all come down

class Weather {
  constructor(kind = 'sun') {
    this.kind = kind;
    this.auto = false;
    this.clock = 0;
    this.flash = 0;
    this.nextBolt = 6;
    this.bolt = 0;
    // for every kind of place (sunlight by sogginess, see world.js): snow in metres, wet 0..1, slush 0..1,
    // the ground's warmth in degrees, and loft, how much room the snow takes: wet snow settles
    const N = KINDS * KINDS;
    this.snow = new Float32Array(N);
    this.damp = new Float32Array(N);
    this.slush = new Float32Array(N);
    this.heat = new Float32Array(N);
    this.loft = new Float32Array(N).fill(1);
    // common kinds count for more in the averages: few places are as dry or as soggy as can be
    this.share = new Float32Array(N);
    let sum = 0;
    for (let o = 0; o < N; o++)
      sum += this.share[o] = Math.exp(-((((o % KINDS) / (KINDS - 1) - .34) / .26) ** 2));
    for (let o = 0; o < N; o++) this.share[o] /= sum;
    this.settle();
  }

  get target() {
    return WEATHERS[this.kind];
  }

  /** Jump to how it looks after hours of this weather: only for the first picture. */
  settle() {
    const t = this.target;
    this.now = {...t};
    this.snow.fill(0);
    this.damp.fill(.1);
    this.slush.fill(0);
    this.heat.fill(t.warm);
    this.loft.fill(1);
    this.ice = this.skim = this.pools = this.glaze = this.drip = 0;
    for (let k = 0; k < 320; k++) this.ground(.5);
  }

  choose(kind) {
    this.auto = kind === 'auto';
    if (this.auto)
      this.clock = 0;
    else
      this.kind = kind;
  }

  step(dt, world) {
    if (this.auto && (this.clock += dt) > (ROUND[this.kind] || 12)) {
      const all = Object.keys(ROUND);
      this.clock = 0;
      this.kind = all[(all.indexOf(this.kind) + 1) % all.length];
    }
    const n = this.now, t = this.target, ease = 1 - Math.exp(-dt / 2.2);
    for (const k in n) n[k] += (t[k] - n[k]) * ease;
    this.ground(dt);
    if (world) world.weather(dt, this);
    // far lightning, only in full rain
    this.flash *= Math.exp(-dt * 7);
    this.bolt = 0;
    if (n.rain > .9 && (this.nextBolt -= dt) < 0) {
      this.nextBolt = 9 + Math.random() * 14;
      this.flash = 1;
      this.bolt = 1;
    }
  }

  /** The ground, dt seconds on. */
  ground(dt) {
    const n = this.now, K = KINDS, air = n.warm, fall = air < 3 ? n.snow * DEEPEST / 32 : 0,
          mist = smooth(.6, .95, n.fog), thaw = smooth(-1, 4, air),
          {snow, damp, slush, heat, loft, share} = this;
    let melt = 0, depth = 0, wet = 0, soft = 0, cover = 0, stir = 0;
    for (let o = 0; o < K * K; o++) {
      const sun = n.sun * (o / K | 0) / (K - 1), low = (o % K) / (K - 1), m0 = snow[o], w0 = damp[o];
      let T = heat[o];
      // leaves follow the air within seconds, soggy ground takes a while, and under snow it stays at freezing
      T += (air + 9 * sun - T) * (1 - Math.exp(-dt / lerp(1.6, 9, low)));
      if (m0 > .0004 && T > .3) T = .3;
      heat[o] = T;
      // so the first flakes melt where they land, and snow lies on leaves before it lies on earth, and on
      // earth before mud
      const holds = smooth(1.4, -1.2, T), lands = fall * holds * dt;
      // warm air takes it slowly everywhere, sun takes it fast where it falls, rain washes it down
      const heats = (.00070 * clamp((air - .5) / 15.5, 0, 1.2) + .00118 * sun * thaw +
                     .00050 * n.rain * clamp(air / 9, 0, 1.2)) *
          (.88 + .28 * low);
      const gone = Math.min(m0 + lands, heats * dt), m = Math.min(DEEPEST, m0 + lands - gone);
      snow[o] = m;
      // wet: from rain, from melting, from mist. Dry again by sun and wind, humps and leaves first
      let w = w0 +
          dt *
              (n.rain * (1.03 - w0) / lerp(4.8, 2.6, low) + (gone > 1e-9 ? (1 - w0) / 2.2 : 0) +
               (fall > 1e-5 ? n.snow * (1 - holds) * Math.max(0, .8 - w0) / 3 : 0) +
               mist * Math.max(0, .40 + .25 * low - w0) / 9);
      if (m < .0003)
        w -= dt * (1 - smooth(.05, .4, n.rain)) * (.15 + .85 * thaw) *
            (.007 + .016 * n.wind + .062 * sun + .014 * n.sun) * (1.2 - .8 * low) * (1 - mist);
      w = clamp(w, .04 + .10 * low, 1);
      damp[o] = w;
      const q =
          clamp(slush[o] + dt * ((gone > 1e-9 ? 1 / 3.2 : 0) - (lands > 1e-9 || air < 0 ? 1 / 4.5 : 0)));
      slush[o] = q;
      loft[o] = 1 - .35 * q;
      stir = Math.max(stir, Math.abs(m - m0) * 40, Math.abs(w - w0));
      const s = share[o];
      if (gone > 0) melt += s * gone;
      depth += s * m;
      wet += s * w;
      soft += s * m * q;
      cover += s * smooth(.0004, .004, m);
    }
    this.stirred = stir > 1e-6;
    this.falls = fall;
    this.melt = dt > 0 ? melt / dt : 0;
    this.depth = depth;
    this.wet = wet;
    this.thaw = depth > 1e-5 ? soft / depth : this.thaw || 0;
    this.cover = cover;
    // puddles freeze and thaw soon, open water last. Snow that lies on the ice has to go before the ice does
    this.skim = approach(
        this.skim,
        air < 0 && heat[5 * K + 10] < .5 ? 1 :
            air > .5                     ? 0 :
                                           this.skim,
        dt / (air < 0 ? 6 : 4));
    const hard = air < 0 && heat[5 * K + K - 1] < .5, lain = this.glaze;
    if (hard || lain < .002)
      this.ice = approach(this.ice, hard ? 1 : air > .5 ? 0 : this.ice, dt / (hard ? 9 : 8));
    this.glaze = this.ice < .3 ?
        0 :
        clamp(
            lain + (this.ice > .7 ? fall : 0) * dt -
                (.00070 * clamp((air - .5) / 15.5, 0, 1.2) + .0007 * n.sun * thaw + .0005 * n.rain) * dt,
            0, DEEPEST);
    if (this.ice < .5) {
      const flow = clamp(n.rain + this.melt * 650);
      this.pools = approach(this.pools, flow, dt / (flow > this.pools ? 12 : 34));
    }
    this.drip = Math.max(
        n.rain, approach(this.drip, clamp(this.melt * 500), dt / 14));  // crowns go on dripping for a while
  }
}
