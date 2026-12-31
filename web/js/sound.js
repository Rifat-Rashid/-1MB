'use strict';

// All sound is made while it plays; there are no recordings. What goes on all the time (motor, tyres, rain,
// wind) runs in fixed voices that are only told what has changed, thirty times a second. What happens once (a
// stone, a drop, a bird) is a short voice of its own. Both also go into an echo of the wood.

class Sound {
  constructor() {
    try {
      this.on = localStorage.getItem('small-haul-sound') !== 'off';
    } catch {
      this.on = true;
    }
    this.next = 2;
    this.call = 6;
    this.hush = 0;
    this.wait = 0;
    this.gone = 0;
    this.drops = 0;
  }

  /** Browsers allow sound only after a touch or a key. */
  wake() {
    if (this.c) {
      if (this.c.state === 'suspended') this.c.resume();
      return;
    }
    const A = globalThis.AudioContext || globalThis.webkitAudioContext;
    if (A) this.build(new A());
  }

  build(c) {
    this.c = c;
    const rate = c.sampleRate, gain = (v, to) => {
      const g = c.createGain();
      g.gain.value = v;
      if (to) g.connect(to);
      return g;
    }, dial = p => ({p, v: p.value});
    const out = this.out = gain(this.on ? .85 : 0), press = c.createDynamicsCompressor();
    press.threshold.value = -16;
    press.ratio.value = 3.5;
    press.attack.value = .004;
    press.release.value = .18;
    out.connect(press);
    press.connect(c.destination);
    // the wood answers: a second of thinning, darkening noise, different for each ear
    {
      const n = rate * .95 | 0, b = c.createBuffer(2, n, rate), echo = c.createConvolver();
      for (let k = 0; k < 2; k++) {
        const d = b.getChannelData(k);
        let low = 0;
        for (let i = 0; i < n; i++) {
          const t = i / n;
          low += ((Math.random() * 2 - 1) - low) * (.55 - .45 * t);
          d[i] = t < .012 ? 0 : low * (1 - t) ** 3.2;
        }
      }
      echo.buffer = b;
      this.far = gain(1);
      this.far.connect(echo);
      echo.connect(gain(.9, out));
    }
    // noise with as much in every octave, as wind and water have it; two ears
    const n = rate * 4 | 0, b = this.noise = c.createBuffer(2, n, rate);
    for (let k = 0; k < 2; k++) {
      const d = b.getChannelData(k);
      let p = 0, q = 0, r = 0;
      for (let i = 0; i < n; i++) {
        const w = Math.random() * 2 - 1;
        p = .99765 * p + w * .099;
        q = .963 * q + w * .2965;
        r = .57 * r + w * 1.0526;
        d[i] = (p + q + r + w * .1848) * .30;
      }
      for (let i = 0; i < 900; i++) d[i] = lerp(d[n - 900 + i], d[i], i / 900);
    }
    const hiss = (type, f, q, to = out) => {
      const s = c.createBufferSource(), l = c.createBiquadFilter(), g = gain(0, to);
      s.buffer = b;
      s.loop = true;
      s.loopStart = 900 / rate;
      l.type = type;
      l.frequency.value = f;
      l.Q.value = q;
      s.connect(l);
      l.connect(g);
      s.start(0, Math.random() * 3);
      return {f: dial(l.frequency), g: dial(g.gain)};
    };
    this.rain = hiss('highpass', 2600, .3);
    this.patter = hiss('bandpass', 1150, .5);
    this.wind = hiss('bandpass', 230, .6);
    this.crowns = hiss('bandpass', 2400, .35);
    this.slosh = hiss('bandpass', 700, .8);
    this.brook = hiss('bandpass', 1500, .9);
    this.fire = hiss('bandpass', 1400, .4);
    this.rustle = hiss('highpass', 3600, .5);
    const osc = (type, f, to) => {
      const o = c.createOscillator();
      if (typeof type === 'string')
        o.type = type;
      else
        o.setPeriodicWave(type);
      o.frequency.value = f;
      o.connect(to);
      o.start();
      return dial(o.frequency);
    };
    // tyres: noise that swells and fades with every row of blocks that comes round
    {
      const beat = gain(.65, out);
      this.roll = hiss('bandpass', 620, .7, beat);
      this.tread = osc('sine', 20, gain(.35, beat.gain));
    }
    // motor: three poles and brushes, so every third overtone sticks out; two voices a hair apart. The filter
    // opens as it is asked to work. Gears above it, and the thin song of the speed control
    {
      const N = 25, re = new Float32Array(N), im = new Float32Array(N);
      for (let i = 1; i < N; i++) im[i] = (i % 3 ? .55 : 1.3) / i ** 1.05;
      const wave = c.createPeriodicWave(re, im), l = c.createBiquadFilter();
      l.type = 'lowpass';
      l.frequency.value = 500;
      l.Q.value = 1.4;
      const g = gain(0, out);
      l.connect(g);
      g.connect(gain(.10, this.far));
      this.motor = osc(wave, 40, l);
      this.twin = osc(wave, 40.4, l);
      this.motorCut = dial(l.frequency);
      this.motorGain = dial(g.gain);
    }
    {
      const g = gain(0, out), l = c.createBiquadFilter();
      l.type = 'lowpass';
      l.frequency.value = 3200;
      l.connect(g);
      this.gear = osc('triangle', 120, l);
      this.gearGain = dial(g.gain);
      const h = gain(0, out);
      osc('sine', 1960, h);
      this.songGain = dial(h.gain);
    }
    // crickets: three seconds that fit end to end, one to the left, one to the right, and a soft trill behind
    {
      const m = rate * 3 | 0, k = c.createBuffer(2, m, rate), L = k.getChannelData(0),
            R = k.getChannelData(1), chirp = (every, off, f, l, r) => {
              for (let s = off; s < 3; s += every)
                for (let p = 0; p < 3; p++) {
                  const a = (s + p * .034) * rate | 0, e = .021 * rate | 0;
                  for (let i = 0; i < e; i++) {
                    const v = Math.sin(TAU * f * i / rate) * Math.sin(Math.PI * i / e) ** 2;
                    L[(a + i) % m] += v * l;
                    R[(a + i) % m] += v * r;
                  }
                }
            };
      chirp(.5, .05, 4460, .9, .2);
      chirp(.75, .22, 4810, .15, .7);
      chirp(.6, .41, 4180, .22, .26);
      for (let i = 0; i < m; i++) {
        const v = Math.sin(TAU * 3300 * i / rate) * (.5 + .5 * Math.sin(TAU * 38 * i / rate)) * .07;
        L[i] += v;
        R[i] += v;
      }
      const s = c.createBufferSource(), g = gain(0, out);
      s.buffer = k;
      s.loop = true;
      s.connect(g);
      g.connect(gain(.5, this.far));
      s.start();
      this.crickets = dial(g.gain);
    }
  }

  toggle() {
    this.on = !this.on;
    try {
      localStorage.setItem('small-haul-sound', this.on ? 'on' : 'off');
    } catch { /* private window */
    }
    if (this.c) this.out.gain.setTargetAtTime(this.on ? .85 : 0, this.c.currentTime, .05);
  }

  step(dt, T, sky, trip) {
    if (this.c && this.c.state === 'running' && (this.on || this.wait > 0)) this.play(dt, T, sky, trip);
  }

  play(dt, T, sky, trip) {
    const n = sky.now, r = Math.random;
    this.hush -= dt;
    if (this.hush < 0)
      for (const [what, hard] of T.knocks)
        if (hard > .22) {
          this.knock(what, clamp(hard));
          this.hush = .07;
          break;
        }
    if (sky.bolt) this.thunder();
    if ((this.wait -= dt) > 0) return;
    const d = 1 / 30 - this.wait;
    this.wait = 1 / 30;
    const c = this.c, t = c.currentTime, to = (o, v, s = .05) => {
      if (Math.abs(v - o.v) < Math.max(1e-4, Math.abs(o.v) * .008)) return;
      o.v = v;
      o.p.setTargetAtTime(v, t, s);
    };
    let spin = 0, slip = 0, wet = 0, down = 0, leafy = 0;
    for (const w of T.wheels) {
      down += w.load > .2 ? .25 : 0;
      spin += Math.abs(w.spin) / 4;
      slip += w.slip / 4;
      wet += w.wet / 4;
      leafy += w.leafy / 4;
    }
    const v = Math.hypot(...T.body.v), x = T.body.p[0], work = clamp(T.drive * .4), W = T.wheels[2],
          kind = W.ground, turns = spin > .3 ? 1 : 0, buzz = 38 + spin * 15;
    to(this.motor, buzz, .035);
    to(this.twin, buzz * 1.007 + .3, .035);
    to(this.motorCut, 380 + spin * 34 + work * 2300, .04);
    to(this.motorGain, turns * (.020 + work * .050), .04);
    to(this.gear, 90 + spin * 41, .035);
    to(this.gearGain, turns * (.006 + Math.min(spin, 30) * .0006 + work * .006));
    to(this.songGain, work * Math.exp(-spin / 7) * .012, .03);
    to(this.tread, clamp(spin / TAU * TREAD.round, 8, 160));
    to(this.roll.f,
       kind === 'snow'      ? 1700 :
           kind === 'mud'   ? 320 :
           kind === 'ice'   ? 3000 :
           kind === 'stone' ? 900 :
                              560);
    to(this.roll.g, down * clamp(v * .20 + slip * .30, 0, .34) * (kind === 'ice' ? .35 : 1));
    to(this.rustle.g, clamp(leafy * 3) * clamp(v * 1.2 + slip) * .10 * (1 - .7 * W.damp), .03);
    to(this.slosh.g, wet * clamp(v * 1.4) * .55);
    to(this.slosh.f, 520 + 420 * clamp(v / 1.7));
    const gust = .55 + .45 * Math.sin(t * .31) * Math.sin(t * .13 + 1),
          late = .55 + .45 * Math.sin((t - .9) * .31) * Math.sin((t - .9) * .13 + 1),
          water = T.world.pools.reduce(
              (a, p) => {
                const near = clamp(1 - Math.max(p.x[0] - x, x - p.x[1], 0) / 3);
                return near * (p.bed[2] ? 1 : .35) > a[0] ? [near * (p.bed[2] ? 1 : .35), near, p] : a;
              },
              [0, 0, null]),
          ford = sky.ice > .5 ? 0 : water[0];  // a gust reaches the ground first, then the crowns answer
    to(this.rain.g, n.rain * .10, .5);
    to(this.patter.g, n.rain * .12, .5);
    to(this.wind.f, 170 + 190 * gust, .5);
    to(this.wind.g, (.02 + n.wind * .13) * gust, .5);
    to(this.crowns.g, (.003 + n.wind * .030) * late, .6);
    to(this.brook.g, ford * .042, .3);
    to(this.fire.g, 0, .3);
    to(this.crickets, n.night * (1 - .6 * clamp(v)) * .020, .6);  // they grow quiet when something drives by
    // grit under the tyres, one stone or leaf or lump at a time, as far apart as the way has them
    if ((this.gone -= (v + slip * .7) * d * down) < 0) {
      this.gone = .035 + r() * .07;
      const hard = clamp(.25 + v * .4 + slip), side = r() < .5 ? -.35 : .35;
      if (kind === 'mud')
        this.puff(230 + r() * 260, 2.5, .16 * hard, .07, 0, 'bandpass', side, 1.7);
      else if (kind === 'snow')
        this.puff(950 + r() * 900, 3, .09 * hard, .05, 0, 'bandpass', side);
      else if (kind !== 'ice')
        this.puff(
            (kind === 'stone' ? 1500 : 2300) + r() * 2400, 4, (.05 + .06 * r()) * hard, .022, 0, 'bandpass',
            side);
    }
    if (wet > .08 && v > .1 && r() < v * .5)
      this.bubble(.05 * clamp(wet * 2), 330 + r() * 500);
    else if (ford > .2 && r() < .06)
      this.bubble(.010 * ford, 600 + r() * 900);
    // drops one can tell apart: most on leaves, some on the tin roof; under wet crowns they go on for a while
    if (r() < Math.max(n.rain, clamp(sky.drip) * .35) * .55) {
      const tin = r() < .35;
      this.puff(
          tin ? 1500 + r() * 900 : 3200 + r() * 2600, tin ? 11 : 5, tin ? .10 : .055, tin ? .045 : .018, 0,
          'bandpass', r() * 1.6 - .8);
    }
    if ((this.next -= d) < 0) {
      this.next = 1.2 + r() * 5;
      if (n.night > .5) {
        if (ford > .1 && r() < .5) this.frog(ford);
      } else if (n.sun > .5 && n.rain < .1)
        this.bird(n.sun);
      else if (sky.kind === 'mist' && r() < .5)
        this.bird(.35);
    }
    if (n.night > .8 && (this.call -= d) < 0) {
      this.call = 13 + r() * 22;
      this.owl();
    }
    void trip;
  }

  /** Where one-off sounds go: to one side, and some of them into the echo. */
  place(pan, far) {
    const c = this.c, p = c.createStereoPanner ? c.createStereoPanner() : c.createGain();
    if (p.pan) p.pan.value = pan;
    p.connect(this.out);
    if (far) {
      const g = c.createGain();
      g.gain.value = far;
      p.connect(g);
      g.connect(this.far);
    }
    return p;
  }

  puff(f, q, vol, len, delay = 0, type = 'bandpass', pan = 0, slide = 1, far = .12) {
    const c = this.c, t = c.currentTime + delay, s = c.createBufferSource(), l = c.createBiquadFilter(),
          g = c.createGain();
    s.buffer = this.noise;
    l.type = type;
    l.frequency.setValueAtTime(f, t);
    if (slide !== 1) l.frequency.exponentialRampToValueAtTime(f * slide, t + len);
    l.Q.value = q;
    g.gain.setValueAtTime(0, t);
    g.gain.linearRampToValueAtTime(vol * Math.sqrt(q + 1), t + Math.min(.004, len * .2));
    g.gain.exponentialRampToValueAtTime(.0001, t + len);
    s.connect(l);
    l.connect(g);
    g.connect(this.place(pan, far));
    s.start(t, Math.random() * 3, len + .05);
  }

  /** A note that slides through `fs` in `len` seconds. */
  note(fs, vol, len, delay, to, type = 'sine', rise = .012) {
    const c = this.c, t = c.currentTime + delay, o = c.createOscillator(), g = c.createGain();
    o.type = type;
    o.frequency.setValueAtTime(fs[0], t);
    for (let i = 1; i < fs.length; i++)
      o.frequency.exponentialRampToValueAtTime(fs[i], t + len * i / (fs.length - 1));
    g.gain.setValueAtTime(0, t);
    g.gain.linearRampToValueAtTime(vol, t + rise);
    g.gain.setValueAtTime(vol, t + Math.max(rise, len * .45));
    g.gain.exponentialRampToValueAtTime(.0001, t + len);
    o.connect(g);
    g.connect(to);
    o.start(t);
    o.stop(t + len + .02);
  }

  bubble(vol, f) {
    this.note([f, f * 1.9], vol, .055, 0, this.place(Math.random() - .5, .1), 'sine', .006);
  }

  knock(what, hard) {
    const p = Math.random() * .8 - .4;
    if (what === 'shell') {
      this.puff(150, 1.2, hard * .75, .18, 0, 'lowpass', p, .7, .2);
      this.puff(820, 5, hard * .16, .08, 0, 'bandpass', p);
      this.puff(2600, 7, hard * .05, .05, .008, 'bandpass', p);
    } else {
      this.puff(1200 + Math.random() * 1500, 7, hard * .20, .06, 0, 'bandpass', p);
      this.puff(380, 2, hard * .20, .07, 0, 'bandpass', p);
    }
  }

  bird(loud) {
    const r = Math.random, to = this.place(r() * 1.7 - .85, .5 + r() * .7), f = 2500 + r() * 1700,
          v = .016 * loud, kind = r() * 3 | 0;
    if (kind === 0)
      for (let i = 0, n = 2 + r() * 5 | 0, t = 0; i < n; i++, t += .10 + r() * .05)
        this.note([f * (1 + i % 2 * .15), f * (.8 + r() * .5)], v, .085, t, to);
    else if (kind === 1)
      for (let i = 0, n = 2 + r() * 3 | 0; i < n; i++) {
        this.note([f * 1.25, f * 1.2], v, .15, i * .42, to);
        this.note([f, f * .97], v, .20, i * .42 + .18, to);
      }  // two notes, over and over, as a tit does
    else {
      let t = 0;
      for (let i = 0, n = 7 + r() * 8 | 0; i < n; i++) {
        const g = f * (.8 + r() * .55), l = .05 + r() * .09;
        this.note([g, g * (1.1 + r() * .3), g * (.8 + r() * .2)], v * (.6 + r() * .5), l, t, to);
        t += l + .02;
      }
    }
  }

  owl() {
    const to = this.place(Math.random() * 1.6 - .8, 1.6), f = 318 + Math.random() * 40, v = .030;
    for (const [t, l, k] of [[0, .42, 1], [.95, .16, .96], [1.18, .16, 1], [1.42, .75, 1.02]]) {
      this.note([f * k * .94, f * k, f * k * .93], v, l, t, to, 'sine', .05);
      this.note([f * k * 1.88, f * k * 2, f * k * 1.86], v * .16, l, t, to, 'sine', .05);
    }
  }

  frog(near) {
    const to = this.place(Math.random() - .5, .4), n = 2 + Math.random() * 3 | 0,
          f = 520 + Math.random() * 160;
    for (let i = 0; i < n; i++)
      for (let k = 0; k < 6; k++)
        this.note([f, f * 1.12], .012 * near, .018, i * .34 + k * .022, to, 'triangle', .003);
  }

  thunder() {
    const d = .5 + Math.random() * 1.6, p = Math.random() - .5;
    this.puff(900, .4, .16, .5, d, 'lowpass', p, .2, .8);
    for (let i = 0; i < 5; i++)
      this.puff(
          62 + Math.random() * 80, .5, .85 - i * .13, 1.6 + Math.random() * 1.8,
          d + i * .30 + Math.random() * .25, 'lowpass', p * (1 - i * .2), .6, .4);
  }

  drop() {
    if (this.c) {
      this.puff(360, 2, .45, .15, 0, 'bandpass', 0, .7, .2);
      this.puff(1500, 6, .16, .08, .09);
      this.puff(700, 3, .14, .09, .17);
    }
  }

  arrive() {
    if (!this.c) return;
    const to = this.place(0, .5);
    [392, 493.9, 587.3, 784].forEach((f, i) => {
      this.note([f, f], .075, 1.2, i * .11, to, 'triangle', .02);
      this.note([f * 2, f * 2], .016, .7, i * .11, to, 'sine', .01);
    });
  }
}
