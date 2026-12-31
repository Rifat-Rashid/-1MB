'use strict';

// Work for the other cores, while the page loads and while you drive: the noise picture, and the trail ahead,
// plot by plot. The same functions run here if a browser gives no workers, and in the tests.

/**
 * Sky seen from rows j0 to j1 of a height grid, 0 to 255: sixteen ways round, how high does something stand
 * in the way?
 */
function skyRows(h, w, d, cell, j0, j1) {
  const out = new Uint8Array((j1 - j0) * w), far = [1, 2, 3, 5, 8, 12, 18, 27, 40], ways = 16, step = [];
  for (let a = 0; a < ways; a++)
    for (const f of far) {
      const t = (a + .5 * (f & 1)) / ways * 6.283185307, i = Math.round(Math.cos(t) * f),
            j = Math.round(Math.sin(t) * f);
      step.push(i, j, 1 / (Math.hypot(i, j) * cell));
    }
  for (let j = j0; j < j1; j++)
    for (let i = 0; i < w; i++) {
      const y = h[j * w + i] + .0012;
      let sum = 0, k = 0;
      for (let a = 0; a < ways; a++) {
        let t = 0;
        for (let f = 0; f < far.length; f++, k += 3) {
          let x = i + step[k], z = j + step[k + 1];
          x = x < 0 ? 0 : x >= w ? w - 1 : x;
          z = z < 0 ? 0 : z >= d ? d - 1 : z;
          const s = (h[z * w + x] - y) * step[k + 2];
          if (s > t) t = s;
        }
        sum += 1 / (1 + t * t);
      }
      out[(j - j0) * w + i] = 255 * sum / ways + .5;
    }
  return out;
}

class Crew {
  constructor(most = 8) {
    this.hands = [];
    this.waiting = [];
    this.id = 0;
    this.store = new Map();
    this.keep = new Set();
    const n = Math.min(most, Math.max(1, (globalThis.navigator?.hardwareConcurrency || 4) - 1));
    try {
      this.url = URL.createObjectURL(new Blob([Crew.source()], {type: 'text/javascript'}));
      for (let i = 0; i < n; i++) {
        const w = new Worker(this.url), h = {w, job: null};
        w.onmessage = e => this.done(h, e.data[1]);
        w.onerror = e => {
          e.preventDefault?.();
          this.done(h, null);
        };
        this.hands.push(h);
      }
    } catch {
      this.hands = [];
    }
  }

  /**
   * The script the hands run: every function they need, by name. tests/trail.mjs runs it alone, which shows
   * at once if one is missing.
   */
  static source() {
    const text = v =>
        (typeof v === 'function' ? String(v) :
             Array.isArray(v) || typeof v !== 'object' ?
                                   JSON.stringify(v) :
                                   `{ ${Object.entries(v).map(([k, f]) => `${k}: ${text(f)}`).join(', ')} }`);
    const F = {
      clamp,
      lerp,
      smooth,
      rng,
      hash2,
      noise2,
      fbm,
      noiseTile,
      tileAt,
      bump,
      TRAIL,
      PLOT,
      PARTS,
      WATERS,
      BAG,
      LEVEL,
      STAIRS,
      KINDS,
      SUN,
      LEAFTONES,
      course,
      middle,
      hills,
      plotOf,
      partOf,
      part,
      profile,
      banks,
      landHeight,
      groundAt,
      props,
      trees,
      sunlit,
      layPlot,
      hollows,
      layFar,
      freshLine,
      hyp2,
      slant,
      curve,
      lineAt,
      camber,
      CAMBER,
      WOOD,
      aside,
      inBed,
      wild_,
      bagOf,
      waterOf,
      walk,
      toWater,
      toStream,
      hillside,
      bedAt,
      strew,
      skyRows
    };
    const src =
        `'use strict'; const TAU = Math.PI * 2, LINE = freshLine(), TILE = { n: 512, data: null, soft: {} }, tile = () => TILE.data;\n` +
        Object.entries(F)
            .map(([k, f]) => (/^function/.test(text(f)) ? text(f) : `const ${k} = ${text(f)};`))
            .join('\n') +
        `\nconst F = { noiseTile, layPlot, layFar, learn: d => { TILE.data = d; return true; } }; onmessage = e => { const [id, name, args] = e.data, r = F[name](...args), give = name === 'learn' ? [] : Object.values(r.buffer ? { r } : r).flat().filter(v => v && v.buffer).map(v => v.buffer); postMessage([id, r], [...new Set(give)]); };`;
    return src;
  }

  /**
   * Runs one function with these arguments on the next hand that is free, the pressing ones first. If a hand
   * fails, or there is none, the work is done here.
   */
  run(name, args, pressing = false) {
    return new Promise((yes, no) => {
      const j = {name, args, yes, no};
      if (!this.hands.length) {
        this.here(j);
        return;
      }
      if (pressing)
        this.waiting.unshift(j);
      else
        this.waiting.push(j);
      this.next();
    });
  }

  here(j) {
    setTimeout(() => {
      try {
        const now = LINE.seed, r = ({noiseTile, layPlot, layFar})[j.name](...j.args);
        if (now !== null) course(now);
        j.yes(r);
      } catch (e) {
        j.no(e);
      }
    });
  }

  next() {
    for (const h of this.hands) {
      if (h.job || !this.waiting.length) continue;
      h.job = this.waiting.shift();
      h.w.postMessage([0, h.job.name, h.job.args]);
    }
  }

  done(h, r) {
    const j = h.job;
    h.job = null;
    if (!j) return;
    if (r)
      j.yes(r);
    else
      this.here(j);
    this.next();
  }

  /** Shows every hand the noise picture, before anything else is asked of them. */
  learn(d) {
    return Promise.all(this.hands.map(h => new Promise(yes => {
                                        h.job = {name: 'learn', args: [d], yes, no: yes};
                                        h.w.postMessage([0, 'learn', [d]]);
                                      })));
  }

  /** A plot, or how it looks from afar, if it is there already; if not, null, and it is made meanwhile. */
  ask(name, seed, c, pressing) {
    const k = name + seed + ':' + c, got = this.store.get(k);
    if (got) return got.done || null;
    const e = {seed, c, name, done: null};
    this.store.set(k, e);
    e.ready = this.run(name, [seed, c], pressing).then(r => (e.done = r));
    return null;
  }

  async get(name, seed, c) {
    const k = name + seed + ':' + c;
    this.ask(name, seed, c, true);
    return this.store.get(k).ready;
  }

  /** Forgets what `keep` does not want any more. */
  forget(keep) {
    for (const [k, e] of this.store)
      if (!keep(e)) {
        this.store.delete(k);
        this.waiting =
            this.waiting.filter(j => !(j.name === e.name && j.args[0] === e.seed && j.args[1] === e.c));
      }
  }
}

/** What a trail needs before anyone can stand on it: three plots, and the look of the land round them. */
async function prepare(crew, seed, c = 0) {
  const plots = await Promise.all([0, 1, 2].map(k => crew.get('layPlot', seed, c + k)));
  await Promise.all([-1, 0, 1, 2, 3].map(k => crew.get('layFar', seed, c + k)));
  return plots;
}
