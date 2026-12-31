'use strict';
// The trail: it has no end. A height grid travels with the truck, made of three plots in a row; before the
// last one is reached the next is ready (crew.js has other cores make it), and the first is let go.
// Everything about a place follows from the seed of the trail and from where it is, so plots fit together.
//
// The grid has separate layers, so that wheels can dig into mud and press snow flat.
//   soil   hard ground plus mud, metres          mud    how much of that is soft and can still be pressed
//   away pack   snow rolled flat, as loose metres     track  0 untouched ground, 1 driven on solid  top of
//   rocks, roots and logs (-9 where there is none); they never give way
//
// Snow and wet are not kept for each cell. Every cell is of a kind: how much sun reaches it, and how low and
// soggy it lies. The weather (weather.js) works out snow, wet and warmth once for each kind, so the whole
// wood changes smoothly for a few hundred sums a step.

const TRAIL = {
  start: 0,
  back: -3.2,
  left: -1.6,
  part: 3.2
};  // every 3.2 m something else: a part. Two parts make a plot
const PLOT = {
  w: 512,
  d: 256,
  cell: .0125,
  long: 6.4,
  most: 84
};  // most: puddles in one
const PARTS = ['ruts', 'climb', 'rocks', 'logs', 'fork', 'waves', 'lean', 'hole', 'calm'],
      WATERS = ['ford', 'brook', 'creek'];
const PLACES = {
  ruts: 'in the ruts',
  climb: 'on the root climb',
  rocks: 'in the rock garden',
  ford: 'at the ford',
  brook: 'in the brook',
  creek: 'in the creek bed',
  logs: 'on the log stairs',
  fork: 'at the fork',
  waves: 'on the washboard',
  lean: 'on the side slope',
  hole: 'in the mud hole',
  calm: 'on an easy stretch'
};

// Prints: a second, eight times finer sheet of heights that lies on the grid, for what single blocks of
// rubber do to mud and snow. It goes round with the truck, page by page: 6.4 m of trail in all.
const PRINT = {
  w: 4096,
  d: 2048,
  page: 128,
  step: PLOT.cell / 8,
  unit: 1e-6,
  reach: 2.9
};  // step: metres from point to point. unit: metres a count

const bump = (x, a, b, soft) => smooth(a, a + soft, x) * (1 - smooth(b - soft, b, x));
const hyp2 = (a, b) => Math.sqrt(a * a + b * b);
const KINDS = 16;                        // steps of sunlight, and as many of sogginess
const SUN = vec.norm([.60, .66, -.46]);  // where the sun stands

/** What is known about a trail. Each core keeps its own (crew.js). */
function freshLine() {
  return {
    seed: null,
    bend: [0, 0, 0, 0],
    hill: [0, 0, 0, 0],
    x: NaN,
    m: 0,
    c: 1,
    y: 0,
    tilt: 0,
    shelf: 0,
    high: 1,
    parts: new Map(),
    bags: new Map(),
    trees: new Map()
  };
}

const LINE = freshLine();  // the trail that is asked about

/** From now on middle(), landHeight() and the rest speak of the trail with this seed. */
function course(seed) {
  if (LINE.seed === seed) return;
  const r = rng(seed * 7919 + 13);
  LINE.seed = seed;
  {
    const s = r() < .5 ? -1 : 1;
    LINE.bend = [r() * TAU, s * Math.PI / 2 - 2.6 + (r() - .5) * .8, r() * TAU, r() * TAU];
  }
  LINE.x = NaN;
  LINE.trees.clear();
  LINE.hill = [r() * TAU, r() * TAU, r() * TAU, r() * TAU];
  LINE.parts.clear();
  LINE.bags.clear();
}

/**
 * Where the middle of the way runs: as a footpath does, in wide swings with tighter bends upon them, some
 * gentle and some like the turns of a path up a hill (down to a good metre of radius, ten in the world the
 * truck is a model of). Nobody can look along it: trees always stand across the view. Never the same twice.
 * The shaders do the same sum (middle).
 */
const middle = x => smooth(.2, 6, Math.abs(x)) *
    (1.15 * Math.sin(x * .30 + LINE.bend[0] + .6 * Math.sin(x * .11 + LINE.bend[3])) +
     (.52 + .33 * Math.sin(x * .21 + LINE.bend[3] * 1.7)) *
         Math.sin(x * .74 + LINE.bend[1] + .8 * Math.sin(x * .17 + LINE.bend[2])) +
     .06 * Math.sin(x * 1.7 + LINE.bend[2]));
/** How far the way goes sideways for each metre along x, and how sharply it bends there. */
const slant = x => (middle(x + .05) - middle(x - .05)) / .1,
      curve = x => (middle(x + .3) - 2 * middle(x) + middle(x - .3)) / .09;
/**
 * Middle, narrowing and height of the way at x are asked for a whole column of cells in a row: worked out
 * once. c turns a distance along z into one straight across the way.
 */
const lineAt = x => {
  if (x !== LINE.x) {
    LINE.x = x;
    LINE.m = middle(x);
    LINE.c = 1 / Math.sqrt(1 + slant(x) ** 2);
    LINE.y = profile(x);
    LINE.tilt = camber(x);
    LINE.shelf = hillside(x);
    LINE.high = lerp(.42, 1, smooth(1.0, 3.4, toStream(x)));
  }
  return LINE;
};
/**
 * Up and down like a path in the hills: long climbs and descents (a rise of a metre and more, at this scale
 * ten), short pitches upon them. It follows `walk`, which stands still at water: so water lies level and
 * nothing gets steeper for it.
 */
const hills = x => {
  const w = walk(x);
  return smooth(2, 8, w) *
      (.95 * Math.sin(w * .165 + LINE.hill[0]) + .30 * Math.sin(w * .42 + LINE.hill[1]) +
       .085 * Math.sin(w * 1.05 + LINE.hill[2]) + .02 * Math.sin(w * 2.4 + LINE.hill[3]));
};
const plotOf = x => Math.floor((x - TRAIL.back) / PLOT.long),
      partOf = x => Math.floor((x - TRAIL.back) / TRAIL.part);

/**
 * The order of the next twelve parts: all kinds come by before one comes again. Every fourth or so is water,
 * and only in the second half of a plot, so that no plot has two.
 */
function bagOf(b) {
  let bag = LINE.bags.get(b);
  if (bag) return bag;
  const q = rng(hash2(b + 999, LINE.seed) * 4294967296), mix = a => {
    a = [...a];
    for (let i = a.length - 1; i > 0; i--) {
      const j = q() * (i + 1) | 0;
      [a[i], a[j]] = [a[j], a[i]];
    }
    return a;
  };
  bag = mix(PARTS);
  mix(WATERS).forEach((w, i) => bag.splice(i * 4 + (q() < .5 ? 1 : 3), 0, w));
  LINE.bags.set(b, bag);
  return bag;
}

const BAG = PARTS.length + WATERS.length, LEVEL = {
  flat: 1.25,
  soft: .35
};  // so far to each side of a water's middle the way lies level, and then so far until it climbs as it likes

/** What the trail has at part k. */
function part(k) {
  let p = LINE.parts.get(k);
  if (p) return p;
  const r = rng(hash2(k, LINE.seed) * 4294967296), i = k - 2,
        bag = i >= 0 ? bagOf(Math.floor(i / BAG)) : null, type = bag ? bag[i % BAG] : 'calm';
  const x = TRAIL.back + TRAIL.part * (k + .5), side = r() < .5 ? -1 : 1;
  p = {
    k,
    type,
    x,
    side,
    rough: Math.min(1.95, 1.16 + .028 * Math.max(0, k)),
    beat: .27 + r() * .17,
    seed: r() * 4294967296,
    water: null
  };
  p.lost = bag ?
      (Math.floor(i / BAG) * WATERS.length + bag.slice(0, i % BAG).filter(t => WATERS.includes(t)).length) *
          (2 * LEVEL.flat + LEVEL.soft) :
      0;  // metres that `walk` has stood still before this part
  // shallow hollows on the way, where rain will stand: along, off the middle, half width, depth
  p.dips = [-.8, .7].map(a => [x + a + (r() - .5) * .9, (r() - .5) * .7, .16 + r() * .05, .013 + r() * .003]);
  LINE.parts.set(k, p);
  if (WATERS.includes(type)) {
    p.dips = [];
    p.water = waterOf(p, r);
  }
  return p;
}

/**
 * The kinds of water. still: a broad ford, a deep one, or a marsh with tussocks. running: a brook across the
 * way, or a creek that has the way for its bed for a while. half, wide: how far it may reach along and
 * across. dish, dig: how deep the way goes down to it, and its floor. murk: how soon one cannot see the
 * bottom. rises: what rain adds. bed, of running water: it comes along a line [a, o, w, speed]: from the side
 * to a before the middle of the part, there from o across the way to the same behind it, and off to the other
 * side; w is half its width.
 */
function waterOf(p, r) {
  const at = hills(p.x), s = p.side, t = r();
  if (p.type === 'brook') {
    const w = .34 + r() * .16;
    return {
      kind: 'brook',
      half: 1.0,
      wide: 1.55,
      level: at - .070,
      deep: .034 + r() * .016,
      murk: 11,
      rises: .012,
      bed: [(.10 + r() * .22) * (r() < .5 ? -1 : 1), 1.15 * s, w, .30 + r() * .22]
    };
  }
  if (p.type === 'creek')
    return {
      kind: 'creek',
      half: 1.36,
      wide: 1.55,
      level: at - .050,
      deep: .028 + r() * .008,
      murk: 13,
      rises: .010,
      bed: [(r() < .5 ? -1 : 1) * .80, .15 * s, .33, .26 + r() * .12]
    };
  if (t < .34)
    return {
      kind: 'marsh',
      half: 1.26,
      wide: .98,
      level: at - .056,
      dish: .046,
      dig: .006,
      murk: 75,
      rises: .008,
      bed: null
    };
  if (t < .67)
    return {
      kind: 'deep',
      half: 1.05,
      wide: .98,
      level: at - .088,
      dish: .112,
      dig: .042,
      murk: 36,
      rises: .010,
      bed: null
    };
  return {
    kind: 'pool',
    half: 1.05,
    wide: .98,
    level: at - .108,
    dish: .10,
    dig: .030,
    murk: 42,
    rises: .012,
    bed: null
  };
}

/** x, less every stretch that lies level for the sake of water. */
function walk(x) {
  const p = part(partOf(x));
  if (!p.water && WATERS.indexOf(p.type) < 0) return x - p.lost;
  const u = x - p.x, a = Math.abs(u), f = LEVEL.flat, t = Math.max(0, a - f) / LEVEL.soft;
  return p.x - p.lost - f - LEVEL.soft / 2 +
      Math.sign(u) *
      (Math.min(t, 1) ** 3 * (1 - Math.min(t, 1) / 2) * LEVEL.soft + Math.max(0, t - 1) * LEVEL.soft);
}

/**
 * How far the nearest water's middle is, along the trail; 9 if none is near. toStream: only running water,
 * which has flat land beside it.
 */
function toWater(x, runs) {
  const k = partOf(x);
  let d = 9;
  for (let j = k - 1; j < k + 2; j++) {
    const q = part(j);
    if (q.water && (!runs || q.water.bed)) d = Math.min(d, Math.abs(x - q.x));
  }
  return d;
}

const toStream = x => toWater(x, true);

/**
 * The path runs along a hill: how steeply the land goes up on one side and down on the other. Level where
 * water crosses, as in the bottom of a valley.
 */
function hillside(x) {
  const p = part(partOf(x));
  return .34 * Math.sin(x * .125 + LINE.hill[1] + .8 * Math.sin(x * .05 + LINE.hill[2])) * smooth(2, 8, x) *
      smooth(1.3, 4.7, toWater(x)) * (p.type === 'lean' ? 1 - .7 * bump(x - p.x, -1.6, 1.6, .6) : 1);
}

/**
 * Running water: how far (u, off) is from the middle of its bed. u: along the trail from the middle of the
 * part, off: across from the middle of the way. The shaders do the same (bed_).
 */
function bedAt(b, u, off) {
  const s = Math.sign(b[1]), o = Math.abs(b[1]);
  off *= s;
  const t = clamp((u * b[0] + off * o) / (b[0] * b[0] + o * o), -1, 1), mid = hyp2(u - t * b[0], off - t * o);
  if (off < 0) {
    off = -off;
    u = -u;
  }
  return Math.min(mid, hyp2(u - b[0], Math.min(off - o, 0)));
}

/** Height of the way itself, along the trail. */
function profile(x) {
  const p = part(partOf(x)), u = x - p.x, steep = Math.abs(hills(x + .2) - hills(x - .2)) / .4,
        much = 1 - .75 * clamp(steep / .40);
  let y = hills(x);  // where the hill is steep already, less is put upon it
  if (p.water)
    y -= (p.water.dish || 0) * bump(u, -1.35, 1.35, .85);
  else if (p.type === 'climb')
    y += .15 * much * bump(u, -1.55, 1.55, 1.2);
  else if (p.type === 'hole')
    y -= .06 * bump(u, -1.2, 1.2, .7);
  else if (p.type === 'logs') {
    let up = 0;
    for (const a of STAIRS) up += smooth(a - .035, a + .035, u) / STAIRS.length;
    y += p.side * .15 * much * ((up - .5) * bump(u, -1.55, 1.55, .9));
  }  // four logs hold four steps, up or down
  else if (p.type === 'waves')
    y += .034 * p.beat * p.rough * Math.sin(u * TAU / p.beat) *
        bump(u, -1.35, 1.35, .4);  // beat: so far from hump to hump, near what makes the springs swing
  return y;
}

const STAIRS = [-.48, -.16, .16, .48];

/**
 * Bends hang outward, so that the load leans the same way as it is flung. Not at a ford, whose water wants
 * level banks, nor on the side slope, which leans enough.
 */
function camber(x) {
  const p = part(partOf(x));
  return clamp(curve(x) * CAMBER.much, -CAMBER.most, CAMBER.most) * smooth(2, 7, x) *
      smooth(1.2, 2.3, toWater(x)) *
      (1 - .65 * smooth(.12, .36, Math.abs(hills(x + .2) - hills(x - .2)) / .4)) *
      (p.type === 'lean'     ? smooth(1.1, 1.6, Math.abs(x - p.x)) :
           p.type === 'ruts' ? lerp(.35, 1, smooth(.9, 1.6, Math.abs(x - p.x))) :
                               1);
}

const CAMBER = {
  much: .36,
  most: .20
};

/**
 * Water keeps within its banks: they stand higher than it all round, whatever else the ground does there.
 * Running water has its bed cut into the land. off: across from the middle of the way
 */
function banks(p, u, off, y) {
  const w = p.water, low = w.level + .026;
  if (w.bed) {
    const d = bedAt(w.bed, u, off), h = w.bed[2], o = Math.max(0, d - h);
    if (o < .28)
      y = lerp(d < h ? w.level - w.deep * (1 - (d / h) ** 2) : w.level + o * .24, y, smooth(.02, .28, o));
    return d > h ? lerp(y, Math.max(y, w.level + .026 * smooth(0, .10, o)), smooth(1.58, 1.36, Math.abs(u))) :
                   y;
  }
  const e = Math.min(w.half - Math.abs(u), w.wide - Math.abs(off));
  if (e < -.3 || e > .22) return y;
  const up = low - y;
  return up > 0 ? y + up * (e > 0 ? smooth(.22, .04, e) : smooth(-.3, 0, e)) : y;
}

/** Undisturbed ground anywhere, also outside the grid. */
function landHeight(x, z) {
  const L = lineAt(x), d = (z - L.m) * L.c, a = Math.abs(d), p = part(partOf(x)), u = x - p.x,
        still = p.water ? bump(u, -1.5, 1.5, .5) * (1 - smooth(.6, 1.2, a)) : 0,
        wide = .44 + (p.type === 'fork' ? .22 * bump(u, -1.6, 1.6, .8) : 0);
  const S = L.shelf * Math.sign(d), t = Math.max(0, a - wide - .06), fall = t * t / (t + .35);
  let y = L.y - L.tilt * clamp(d, -.7, .7) +
      S * 9 * (1 - Math.exp(-fall / 9));  // the hill goes up on one side of the path and down on the other,
                                          // where only a low edge is left
  y += ((S < 0 ? lerp(.20, .075, clamp(-S / .25)) : .20) * smooth(wide, wide + .75, a) +
        .10 * smooth(1.5, 5, a)) *
      L.high;
  y += (fbm(x * .8 + 3, z * .8, 3) - .5) * .18 * smooth(.45, 1.4, a);
  y += (fbm(x * 2.6, z * 2.6 + 9, 3) - .5) * .045 * (1 - .7 * still);
  y += (fbm(x * 9, z * 9, 2) - .5) * .010;
  if (p.type === 'lean')
    y += p.side * .19 * Math.min(1.3, p.rough) * clamp(d, -.6, .6) * bump(u, -1.5, 1.5, .8);
  else if (p.type === 'fork') {
    y += .06 * bump(u, -1.0, 1.0, .6) * smooth(.2, -.75, d * p.side);
    y += .052 * bump(u, -.45, .55, .16) * smooth(.08, .24, d * p.side);
  }  // one way leans, the other has a step
  else if (p.water) {
    if (p.water.kind === 'marsh') y += (fbm(x * 3.4 + 20, z * 3.4, 2) - .47) * .13 * still;
    y = banks(p, u, z - L.m, y);
  }  // a marsh: tussocks, and water between them
  return y;
}

/**
 * Soil, mud and catch (how much snow a spot collects) at one place: undisturbed land, and what years of
 * driving did to it.
 */
function groundAt(x, z, out) {
  const m = (z - lineAt(x).m) * LINE.c, a = Math.abs(m), k = partOf(x), p = part(k), u = x - p.x, T = p.type;
  let y = landHeight(x, z),
      mud = .003 +
      (k > 0 ? .020 : 0) * smooth(.56, .68, fbm(x * 1.7 + 11, z * 1.7 + 5, 3)) * (1 - smooth(.3, .62, a));
  // wheel ruts all along, deep where it is wet
  const apart = T === 'fork' ? bump(u, -1.5, 1.5, .5) : 0,
        deep = .010 +
      (T === 'ruts'     ? .030 * bump(u, -1.3, 1.3, .4) :
           T === 'hole' ? .012 * bump(u, -1.1, 1.1, .4) :
                          0),
        rut = Math.exp(-(((a - .097) / .036) ** 2)) * (1 - .8 * apart);
  y -= rut * deep * (.75 + .5 * noise2(x * 5, z * 5));
  for (let j = k - 1; j < k + 2; j++)
    for (const q of part(j).dips) {
      const b = m - q[1], c = x - q[0];
      if (Math.abs(b) < q[2] * 1.4 && Math.abs(c) < q[2] * 1.4)
        y -= q[3] *
            smooth(
                 1, .35, Math.sqrt(c * c + 1.44 * b * b) / (q[2] * (.72 + .6 * noise2(x * 8 + q[0], z * 8))));
    }
  if (p.water) {
    const w = p.water, off = z - LINE.m;
    if (w.bed) {
      const d = bedAt(w.bed, u, off);
      if (d < w.bed[2] + .12) {
        y += rut * deep * (.75 + .5 * noise2(x * 5, z * 5));
        mud = lerp(.0012, mud, smooth(w.bed[2] - .02, w.bed[2] + .12, d));
      }
      y = banks(p, u, off, y);
      if (d < w.bed[2]) y += (noise2(x * 26, z * 26) - .5) * .010 * (1 - (d / w.bed[2]) ** 4);
    } else {
      y -= w.dig * bump(u, -.95, .95, .5) * (1 - smooth(.35, .75, a));
      mud += (w.kind === 'marsh' ? .030 : .012) * bump(u, -1.3, 1.3, .4) * (1 - smooth(.4, .8, a));
      y = banks(p, u, off, y);
    }
  } else if (T === 'ruts')
    mud += .028 * bump(u, -1.4, 1.4, .5) * (1 - smooth(.26, .5, a));
  else if (T === 'hole')
    mud += .044 * bump(u, -1.25, 1.25, .4) * (1 - smooth(.35, .62, a));
  out[0] = y;
  out[1] = mud * clamp(.6 + .8 * (fbm(x * 3.1 + 40, z * 3.1, 3) - .2), .3, 1.3);
  // someone has driven here before: less lies in the ruts, so the way shows through the snow
  out[2] = (.72 + .56 * fbm(x * 4.5, z * 4.5 + 70, 3)) *
      (1 - .62 * Math.min(1, Math.exp(-(((a - .097) / .030) ** 2)) * (1 - .9 * apart)));
  return out;
}

/** Stones, roots and logs of one part. */
function props(k) {
  const p = part(k);
  if (p.rocks) return p;
  const r = rng(p.seed), o = [0, 0, 0], ground = (x, z) => groundAt(x, z, o)[0];
  p.rocks = [];
  p.roots = [];
  p.logs = [];
  const rock = (x, off, rx, ry, rz, sunk = .5, yaw = r() * TAU) => {
    const z = lineAt(x).m + off / LINE.c, y = ground(x, z) + ry * (1 - 2 * sunk);
    p.rocks.push({x, y, z, rx, ry, rz, yaw, kind: Math.floor(r() * 3), tone: r()});
  };
  const root = (at, lean, thick, from = -.75, to = .75) => {  // a bent line with a thickness
    const pts = [], phase = r() * 9;
    for (let i = 0; i <= 16; i++) {
      const t = i / 16, z = lerp(from, to, t),
            xx = p.x + at + lean * z + .035 * Math.sin(z * 9 + phase) + .02 * Math.sin(z * 21 + phase * 2),
            Z = z / lineAt(xx).c + LINE.m;
      pts.push([
        xx,
        ground(xx, Z) + thick * (.05 + .5 * noise2(z * 4 + phase, xx)) -
            thick * 2.4 * smooth(.42, .5, Math.abs(t - .5)),
        Z
      ]);
    }
    p.roots.push({pts, r: thick});
  };
  const T = p.type, s = p.side, j = a => a + (r() - .5) * .05;
  if (T === 'rocks')
    for (const [x, z, a, b, c] of [
             [-.7, -.10, .075, .036, .06], [-.53, .11, .06, .034, .07], [-.3, -.02, .055, .026, .05],
             [-.17, -.17, .07, .042, .06], [-.05, .13, .09, .040, .07], [.2, -.09, .06, .036, .075],
             [.37, .07, .065, .032, .05], [.55, -.14, .08, .038, .06], [.67, .16, .07, .044, .06],
             [.05, .29, .11, .075, .09], [-.4, -.33, .12, .08, .09], [.45, -.34, .10, .07, .1]])
      rock(
          p.x + j(x), s * j(z), a, b * Math.min(1.45, p.rough * 1.05), c,
          .62);  // a readable line runs through it
  else if (T === 'fork') {
    rock(p.x - .55, .02 * s, .13, .10, .09, .45);
    rock(p.x, -.03 * s, .16, .13, .10, .45);
    rock(p.x + .55, .02 * s, .10, .08, .08, .5);
    for (const [x, l, t] of [[-.2, -.2, .011], [.25, .25, .012], [.7, .1, .011]])
      if (s > 0)
        root(x, l, t, -.85, -.12);
      else
        root(x, l, t, .12, .85);
  } else if (p.water) {
    const w = p.water, b = w.bed,
          stone = (u, off, q, sunk) => rock(
              p.x + u, off * lineAt(p.x + u).c, q * (1 + r() * .4), q * (.50 + r() * .3), q * (.8 + r() * .4),
              sunk);
    if (b) {  // cobbles all along the bed, larger ones at its edges, and none too large in the wheels' way
      for (let i = 0; i < 46; i++) {
        const t = r() * 2 - 1, leg = r() < .45, e = (r() - .5) * 2, q = .020 + r() ** 2 * .035,
              n = b[0] / hyp2(b[0], b[1]), m = Math.sign(b[1]) * Math.sign(t);
        if (leg)
          stone(b[0] * Math.sign(t) + e * b[2] * .95, m * (Math.abs(b[1]) + r() ** 1.6 * 6), q * 1.7, .45);
        else
          stone(
              b[0] * t + e * b[2] * b[1] / hyp2(b[0], b[1]), b[1] * t - e * b[2] * n, Math.min(q, .036), .58);
      }
      for (let i = 0; i < 9; i++) {
        const m = i % 2 ? 1 : -1;
        stone(
            b[0] * m + (r() < .5 ? -1 : 1) * b[2] * (1 + r() * .25),
            m * Math.sign(b[1]) * (Math.max(.62, Math.abs(b[1])) + r() * 2.5), .07 + r() * .07, .42);
      }
    } else if (w.kind === 'marsh') {
      root(-1.0, .3 * s, .013);
      root(.9, -.2 * s, .012);
      for (let i = 0; i < 4; i++)
        stone((r() - .5) * 2, (r() < .5 ? -1 : 1) * (.5 + r() * .4), .05 + r() * .04, .5);
    } else {
      for (const [x, z, a, b, c] of [
               [-.6, .42, .10, .06, .08], [.4, -.45, .13, .08, .1], [.75, .40, .09, .06, .07],
               [-1.05, -.46, .08, .05, .07]])
        rock(p.x + j(x), s * j(z), a, b, c);
      root(-1.3, .4 * s, .012);
    }
  } else if (T === 'climb')
    for (let i = 0; i < 6; i++)
      root(-.65 + i * .25 + (r() - .5) * .06, (r() - .5) * .8, (.013 + r() * .005) * Math.min(1.35, p.rough));
  else if (T === 'logs')
    for (const at of STAIRS) {
      const x = p.x + at, m = middle(x), y = ground(x, m) - .004, c = lineAt(x).c * .46, s = slant(x) * c,
            h = LINE.tilt * .46;
      p.logs.push({
        a: [x + s, y + .002 + h, m - c],
        b: [x - s, y - .002 - h, m + c],
        r: (.0195 + r() * .004) * Math.min(1.3, p.rough)
      });
    }
  else if (k > 1 && r() < .7)
    root(j(1.1), (r() - .5) * .8, .012);
  if (k > 1 && !p.water)
    for (let i = 0, n = 3 + 4.5 * p.rough + r() * 2; i < n; i++) {
      const q = .8 + r() * .5, h = (.0130 + r() * .0090) * p.rough * (T === 'lean' ? .6 : 1);
      rock(p.x + (r() - .5) * 3, (r() < .5 ? -1 : 1) * (.05 + r() * .13), h * 2.1 * q, h, h * 2.1 / q, .30);
    }                             // and single ones in the wheel tracks: a knock now left, now right
  for (let i = 0; i < 20; i++) {  // strewn along both banks, never in the way
    const x = p.x + (r() - .5) * TRAIL.part,
          off = (r() < .5 ? -1 : 1) * ((T === 'fork' ? .82 : .54) + r() ** 1.5 * .85),
          q = .018 + r() ** 3 * .10;
    rock(x, off, q * (1 + r() * .5), q * (.55 + r() * .4), q * (.9 + r() * .4), .5);
  }
  return p;
}

/** How far (x, z) is from the middle of the way, metres; more than `enough` is not looked at closely. */
function inBed(x, z, room) {
  const p = part(partOf(x)), w = p.water;
  return !!w && !!w.bed && bedAt(w.bed, x - p.x, z - middle(x)) < w.bed[2] + room;
}

function aside(x, z, enough = 1.6) {
  let d = 9;
  for (let s = x - enough; s <= x + enough; s += .08) d = Math.min(d, hyp2(x - s, z - middle(s)));
  return d;
}

/**
 * Trees of plot c by chance alone: [x, z, radius, how light, birch]. Close ones along the way wherever it
 * turns, and behind them more, to close the view.
 */
function wild_(c) {
  const r = rng(hash2(c + 5000, LINE.seed) * 4294967296), x0 = TRAIL.back + PLOT.long * c, o = [];
  for (let i = 0; i < 56; i++) {
    const back = i > 41, side = r() < .5 ? -1 : 1, x = x0 + r() * PLOT.long,
          off = back ? 8 + r() * 10 : 1.3 + r() ** 1.35 * 7.5, R = .07 + r() * .13;
    let z = middle(x) + side * off;
    if (off < 4)
      while (aside(x, z) < WOOD.clear + R) z += side * .1;
    if (!inBed(x, z, R * 2 + .05)) o.push([x, z, R, .7 + r() * .6, r() < .22]);
  }
  return o;
}

const WOOD = {
  clear: 1.02,
  near: 5,
  far: 12
};  // no trunk closer to the middle of the way than `clear`; nobody on it sees farther along it than about
    // `far`

/**
 * Trees of plot c. Where one could still look along the way, one more stands in the gap: beside the way,
 * where the line of sight leaves it. Every plot finds its own without asking the others, so any core can do
 * it.
 */
function trees(c) {
  course(LINE.seed);
  let o = LINE.trees.get(c);
  if (o) return o;
  const about = q => LINE.trees.get('w' + q) || (LINE.trees.set('w' + q, wild_(q)), LINE.trees.get('w' + q)),
        stand = [-2, -1, 0, 1, 2].flatMap(k => about(c + k)),
        r = rng(hash2(c + 7000, LINE.seed) * 4294967296), x0 = TRAIL.back + PLOT.long * c;
  o = [...about(c)];
  for (const way of [1, -1])
    for (const a of [0, -4, 4, -2, 2, -6, 6, -1, 1, -3, 3, -5, 5])
      for (let x = x0 - 13; x < x0 + PLOT.long + 13; x += Math.abs(a) < 5 ? .5 : .8) {
        const t = Math.atan(slant(x)) + a * Math.PI / 180, dx = Math.cos(t) * way, dz = Math.sin(t) * way,
              ex = x - 1.7 * dx, ez = middle(x) - 1.7 * dz;
        if ((x0 - ex) * way > WOOD.far + 6 && way > 0) continue;
        let far = null;
        for (let s = WOOD.near; s < WOOD.far + 6; s += .25) {
          const X = ex + dx * s, Z = ez + dz * s;
          if (Math.abs(Z - middle(X)) > .9 && aside(X, Z) > WOOD.clear + .16) {
            far = s + .1;
            break;
          }
        }  // here the line has left the way
        if (far === null) continue;
        const X = ex + dx * far, Z = ez + dz * far;
        if (plotOf(X) !== c) continue;
        let open = true;
        for (const [tx, tz, R] of stand) {
          const u = (tx - ex) * dx + (tz - ez) * dz;
          if (u > .3 && u < WOOD.far && Math.abs((tx - ex) * dz - (tz - ez) * dx) < R) {
            open = false;
            break;
          }
        }
        if (!open) continue;
        const q = far + r() ** 2 * Math.max(0, WOOD.far - far) * .7, R = .13 + r() * .08;
        let tx = ex + dx * q, tz = ez + dz * q;
        if (plotOf(tx) !== c || aside(tx, tz) < WOOD.clear + R || inBed(tx, tz, R * 2)) {
          tx = X;
          tz = Z;
        }
        for (let i = 0; i < 12 && inBed(tx, tz, R); i++) {
          tx += dx * .15;
          tz += dz * .15;
        }
        if (plotOf(tx) !== c || inBed(tx, tz, R) || aside(tx, tz) < WOOD.clear + R) continue;
        const T = [tx, tz, R, .7 + r() * .6, r() < .22];
        o.push(T);
        stand.push(T);
      }
  LINE.trees.set(c, o);
  return o;
}

/**
 * How much sun comes through the crowns at a place, 0 to 1. The shaders ask the same picture in the same way
 * (dapple, sunny).
 */
function sunlit(x, y, z) {
  const u = x - SUN[0] / SUN[1] * y, v = z - SUN[2] / SUN[1] * y, a = u * .10 + .13, b = v * .10 + .13;
  return smooth(
      .38, .60, (tileAt(0, a, b, 1) + tileAt(0, a, b, 2)) * .3 + tileAt(1, u * .33, v * .33, 1) * .4);
}

/** Plot c of the trail with this seed: every layer of its cells, its puddles, its ford and its leaves. */
function layPlot(seed, c) {
  course(seed);
  const {w, d, cell} = PLOT, M = 48, W = w + 2 * M, x0 = TRAIL.back + PLOT.long * c, X0 = x0 - M * cell,
               z0 = TRAIL.left, n = W * d, soil = new Float32Array(n), mud = new Float32Array(n),
               take = new Float32Array(n), solid = new Float32Array(n).fill(-9),
               sway = Float64Array.from({length: W}, (_, i) => middle(X0 + i * cell)),
               g = [0, 0, 0];  // with a little of its neighbours, for what looks round about
  for (let i = 0; i < W; i++)
    for (let j = 0; j < d; j++) {
      const o = j * W + i;
      groundAt(X0 + i * cell, z0 + j * cell + sway[i], g);
      soil[o] = g[0];
      mud[o] = g[1];
      take[o] = g[2];
    }
  const stamp = (xa, xb, za, zb, top) => {
    for (let i = Math.max(0, Math.floor((xa - X0) / cell)), I = Math.min(W - 1, Math.ceil((xb - X0) / cell));
         i <= I; i++)
      for (let s = z0 + sway[i], j = Math.max(0, Math.floor((za - s) / cell)),
               J = Math.min(d - 1, Math.ceil((zb - s) / cell));
           j <= J; j++) {
        const y = top(X0 + i * cell, s + j * cell), o = j * W + i;
        if (y > soil[o] - .004 && y > solid[o]) solid[o] = y;
      }
  };
  const capsule = (a, b, rad) => {
    const dx = b[0] - a[0], dz = b[2] - a[2], l2 = dx * dx + dz * dz || 1e-9;
    stamp(
        Math.min(a[0], b[0]) - rad, Math.max(a[0], b[0]) + rad, Math.min(a[2], b[2]) - rad,
        Math.max(a[2], b[2]) + rad, (x, z) => {
          const t = clamp(((x - a[0]) * dx + (z - a[2]) * dz) / l2),
                q = rad * rad - (x - a[0] - dx * t) ** 2 - (z - a[2] - dz * t) ** 2;
          return q > 0 ? lerp(a[1], b[1], t) + Math.sqrt(q) : -9;
        });
  };
  let ford = null;
  for (let k = c * 2 - 1; k < c * 2 + 3; k++) {
    const p = props(k), q_ = p.water;
    if (q_ && k >= c * 2 && k < c * 2 + 2) {
      const zs = Array.from({length: 65}, (_, i) => middle(p.x + (i / 32 - 1) * q_.half));
      ford = {
        name: p.type,
        kind: q_.kind,
        at: p.x,
        x: [p.x - q_.half, p.x + q_.half],
        z: [Math.min(...zs) - q_.wide, Math.max(...zs) + q_.wide],
        across: [-q_.wide, q_.wide],
        level: q_.level,
        rises: q_.rises,
        murk: q_.murk,
        deep: q_.deep || .05,
        bed: q_.bed || [0, 1, 0, 0]
      };
    }  // across: from the middle of the way. x and z: a box round it all
    for (const q of p.rocks) {
      const R = Math.max(q.rx, q.rz) * 1.02, C = Math.cos(q.yaw), S = Math.sin(q.yaw);
      stamp(q.x - R, q.x + R, q.z - R, q.z + R, (x, z) => {
        const dx = x - q.x, dz = z - q.z, a = (dx * C - dz * S) / q.rx, b = (dx * S + dz * C) / q.rz,
              e = 1 - a * a - b * b;
        return e > 0 ? q.y + q.ry * Math.sqrt(e) * .97 : -9;
      });
    }
    for (const q of p.roots)
      for (let i = 1; i < q.pts.length; i++) capsule(q.pts[i - 1], q.pts[i], q.r);
    for (const q of p.logs) capsule(q.a, q.b, q.r);
  }
  // how much sky each spot sees, and what the weather will meet there
  const high = new Float32Array(n), hard = new Float32Array(n);
  for (let o = 0; o < n; o++) {
    high[o] = Math.max(soil[o], solid[o]);
    hard[o] = solid[o] > soil[o] ? 1 : 0;
  }
  const seen = skyRows(high, W, d, cell, 0, d);
  const soften = (a, r) => {  // a square average, no slower for a wide one
    const t = new Float32Array(n), o = new Float32Array(n), k = 1 / (2 * r + 1);
    for (let j = 0; j < d; j++) {
      let sum = 0;
      const R = j * W;
      for (let i = -r; i <= r; i++) sum += a[R + clamp(i, 0, W - 1)];
      for (let i = 0; i < W; i++) {
        t[R + i] = sum * k;
        sum += a[R + Math.min(W - 1, i + r + 1)] - a[R + Math.max(0, i - r)];
      }
    }
    for (let i = 0; i < W; i++) {
      let sum = 0;
      for (let j = -r; j <= r; j++) sum += t[clamp(j, 0, d - 1) * W + i];
      for (let j = 0; j < d; j++) {
        o[j * W + i] = sum * k;
        sum += t[Math.min(d - 1, j + r + 1) * W + i] - t[Math.max(0, j - r) * W + i];
      }
    }
    return o;
  };
  const round = soften(soil, 7), warm = soften(hard, 3), N = w * d, P = {
    seed,
    c,
    x0,
    ford,
    soil: new Float32Array(N),
    mud: new Float32Array(N),
    solid: new Float32Array(N),
    catch_: new Float32Array(N),
    sunny: new Float32Array(N),
    soggy: new Float32Array(N),
    kind: new Uint8Array(N),
    pond: new Uint8Array(N),
    sky: new Uint8Array(N),
    place: new Uint8Array(N * 4)
  };
  for (let i = 0; i < w; i++) {
    const x = x0 + i * cell, mid = middle(x);
    for (let j = 0; j < d; j++) {
      const side = z0 + j * cell, z = side + mid, q = j * W + i + M, o = j * w + i, off = Math.abs(side);
      P.soil[o] = soil[q];
      P.mud[o] = mud[q];
      P.solid[o] = solid[q];
      P.sky[o] = seen[q];
      let k = take[q];
      // bare trodden earth is damper than leaves, mud damper still; hollows stay wet, humps dry first
      const way = 1 - smooth(.16, .50, off + (tileAt(0, x * .55, z * .55, 1) - .5) * .6),
            mire = smooth(.0045, .014, mud[q]), low = clamp((round[q] - soil[q]) / .008, -1, 1);
      P.soggy[o] =
          clamp(.12 + .34 * way + .36 * mire + .16 * low + .30 * (tileAt(1, x * .9, z * .9, 1) - .5));
      // snow goes first where the sun falls, where it lies thin, and round stone and wood that hold the
      // warmth
      P.sunny[o] =
          clamp(sunlit(x, soil[q], z) * .85 + .25 * (1 - k) + .30 * Math.min(1, warm[q] * 3) * (1 - hard[q]));
      if (ford && x > ford.x[0] && x < ford.x[1] && off < ford.across[1]) {
        const up = soil[q] - ford.level;
        k *= up < -.006 ? 0 :
                          lerp(
                              1, lerp(.14, 1, smooth(.001, .036, up)),
                              smooth(0, .2, Math.min(x - ford.x[0], ford.x[1] - x, ford.across[1] - off)));
      }
      P.catch_[o] = k;  // open water keeps none, its banks little
    }
  }
  // trees throw long shadows over the trail, and snow lasts in them
  {
    const l = Math.hypot(SUN[0], SUN[2]), ux = -SUN[0] / l, uz = -SUN[2] / l, far = 4 * l / SUN[1];
    for (let t = c - 1; t < c + 2; t++)
      for (const [tx, tz, r] of trees(t))
        if (Math.abs(tz - middle(tx)) < 9)
          for (let i = 0; i < w; i++) {
            const dx = x0 + i * cell - tx, s = z0 + sway[i + M], mid = tz + dx * uz / ux - s,
                  half = (r + .06) / Math.abs(ux);  // the strip crosses this column round mid
            for (let j = Math.max(0, Math.ceil((mid - half) / cell)),
                     e = Math.min(d - 1, Math.floor((mid + half) / cell));
                 j <= e; j++) {
              const dz = s + j * cell - tz, along = dx * ux + dz * uz;
              if (along < 0 || along > far) continue;
              const across = Math.abs(dx * uz - dz * ux), soft = .008 + .010 * along;
              P.sunny[j * w + i] *=
                  1 - .9 * smooth(r + soft, r - soft, across) * smooth(far, far * .6, along);
            }
          }
  }
  P.ponds = hollows(P);
  for (let o = 0; o < N; o++) {
    P.kind[o] = Math.round(P.sunny[o] * (KINDS - 1)) * KINDS + Math.round(P.soggy[o] * (KINDS - 1));
    P.place[o * 4] = P.sunny[o] * 255 + .5;
    P.place[o * 4 + 1] = P.soggy[o] * 255 + .5;
    P.place[o * 4 + 2] = Math.min(255, P.catch_[o] / 1.4 * 255 + .5);
    P.place[o * 4 + 3] = P.pond[o] ? P.pond[o] + (c % 3 + 3) % 3 * PLOT.most : 0;
  }
  P.leaves = strew(P);
  P.trunks = [c - 1, c, c + 1]
                 .flatMap(t => trees(t))
                 .filter(([x, z]) => plotOf(x) === c && Math.abs(z - middle(x)) < 3.2)
                 .map(([x, z, r]) => [x, z, r * 1.45]);
  return P;  // trunks: with their feet, for whoever runs into them
}

/**
 * Finds the hollows that rain cannot run out of: let water in from outside, lowest place first, and see how
 * high it must stand to get in.
 */
function hollows(P) {
  const {w, cell} = PLOT, W = w >> 1, D = PLOT.d >> 1, n = W * D, h = new Float32Array(n),
            fill = new Float32Array(n), seen = new Uint8Array(n), next = new Int32Array(n),
            head = new Int32Array(16384).fill(-1), q_ = P.ford, inFord = c => {
              const x = P.x0 + (c % W) * 2 * cell, z = TRAIL.left + (c / W | 0) * 2 * cell;
              return q_ && x > q_.x[0] && x < q_.x[1] && Math.abs(z) < q_.across[1];
            };  // z: from the middle of the way
  let base = 9;
  for (let j = 0; j < D; j++)
    for (let i = 0; i < W; i++) {
      const o = j * 2 * w + i * 2;
      let l = 9;
      for (const q of [o, o + 1, o + w, o + w + 1]) l = Math.min(l, Math.max(P.soil[q], P.solid[q]));
      h[j * W + i] = l;
      base = Math.min(base, l);
    }
  const put = (c, l) => {
    fill[c] = l;
    seen[c] = 1;
    const b = clamp(Math.round((l - base) * 1e4), 0, 16383);
    next[c] = head[b];
    head[b] = c;
  };
  for (let j = 0; j < D; j++)
    for (let i = 0; i < W; i++) {
      const c = j * W + i;
      if (!i || !j || i === W - 1 || j === D - 1)
        put(c, h[c]);
      else if (inFord(c) && h[c] < q_.level + q_.rises)
        put(c, q_.level + q_.rises);
    }
  for (let b = 0; b < 16384; b++)
    while (head[b] >= 0) {
      const c = head[b];
      head[b] = next[c];
      const i = c % W;
      for (const q of [i ? c - 1 : -1, i < W - 1 ? c + 1 : -1, c - W, c + W])
        if (q >= 0 && q < n && !seen[q]) put(q, Math.max(h[q], fill[c]));
    }
  // each hollow once: its floor, how deep it can get, and how wide it is when it is that deep
  const found = [], mark = new Uint8Array(n);
  for (let c = 0; c < n; c++) {
    if (mark[c] || fill[c] - h[c] < .0004) continue;
    const cells = [c];
    mark[c] = 1;
    for (let k = 0; k < cells.length; k++) {
      const a = cells[k], i = a % W;
      for (const q of [i ? a - 1 : -1, i < W - 1 ? a + 1 : -1, a - W, a + W])
        if (q >= 0 && q < n && !mark[q] && fill[q] - h[q] >= .0004 && Math.abs(fill[q] - fill[a]) < 2e-4) {
          mark[q] = 1;
          cells.push(q);
        }
    }
    let floor = 9;
    for (const a of cells) floor = Math.min(floor, h[a]);
    const spill = fill[c], max = Math.min(spill - floor - .0008, .015),
          under = cells.filter(a => h[a] < floor + max && fill[a] < 8);
    if (max < .0026 || under.length < 14 || (inFord(c) && spill <= q_.level + q_.rises + .0005)) continue;
    const wide = new Float32Array(9);
    for (const a of under)
      for (let k = 0; k < 9; k++)
        if (h[a] <= floor + max * k / 8) wide[k] += 1 / under.length;
    let sun = 0;
    for (const a of under) sun += P.sunny[(a / W | 0) * 2 * w + (a % W) * 2] / under.length;
    found.push({
      cells,
      floor,
      spill,
      max,
      wide,
      sun,
      size: under.length * 4,
      depth: 0,
      gain: .75 + .6 * hash2(c, 3)
    });
  }
  found.sort((a, b) => b.size * b.max - a.size * a.max);
  const ponds = found.slice(0, PLOT.most), id = new Uint8Array(n);
  ponds.forEach((p, k) => {
    for (const a of p.cells) id[a] = k + 1;
    for (let step = 0, edge = p.cells; step < 2; step++) {
      const more = [];
      for (const a of edge) {
        const i = a % W;
        for (const q of [i ? a - 1 : -1, i < W - 1 ? a + 1 : -1, a - W, a + W])
          if (q >= 0 && q < n && !id[q] && h[q] >= p.spill - .0002) {
            id[q] = k + 1;
            more.push(q);
          }
      }
      edge = more;
    }  // and its shore
    p.id = k + 1;
    p.x = P.x0 + (p.cells.reduce((t, a) => t + a % W, 0) / p.cells.length) * 2 * cell;
    p.z =
        TRAIL.left + (p.cells.reduce((t, a) => t + (a / W | 0), 0) / p.cells.length) * 2 * cell + middle(p.x);
    delete p.cells;
  });
  for (let j = 0; j < PLOT.d; j++)
    for (let i = 0; i < w; i++) P.pond[j * w + i] = id[(j >> 1) * W + (i >> 1)];
  return ponds;
}

/**
 * What is seen of plot c from afar, the grid not needed: the lie of the land as a mesh, trees, stones and
 * plants. Twelve numbers a copy, as the card wants them.
 */
function layFar(seed, c) {
  course(seed);
  const x0 = TRAIL.back + PLOT.long * c, nx = 56, dx = PLOT.long / nx, zs = [0],
        r = rng(hash2(c + 9000, seed) * 4294967296);
  for (let z = 0, s = .11; z < 26;) {
    z += s;
    zs.push(z);
    zs.unshift(-z);
    if (z > 2.4) s *= 1.06;
  }  // fine by the trail, wider to the sides
  const nz = zs.length, Y = new Float32Array((nx + 3) * nz), v = new Float32Array((nx + 1) * nz * 6),
        fine = [], plain = [], at = Math.round(1.3 / .11), mid = nz >> 1;
  for (let i = 0; i < nx + 3; i++)
    for (let j = 0; j < nz; j++)
      Y[i * nz + j] = landHeight(x0 + (i - 1) * dx, zs[j] + lineAt(x0 + (i - 1) * dx).m);
  const mids =
      Array.from({length: nx + 3}, (_, i) => middle(x0 + (i - 1) * dx));  // the mesh follows the way, too
  for (let i = 0, k = 0; i <= nx; i++)
    for (let j = 0; j < nz; j++) {
      const o = (i + 1) * nz + j, a = Math.max(0, j - 1), b = Math.min(nz - 1, j + 1),
            Z = (Y[(i + 1) * nz + a] - Y[(i + 1) * nz + b]) / (zs[b] - zs[a]),
            X = (Y[o - nz] - Y[o + nz] - (mids[i + 2] - mids[i]) * Z) / (2 * dx),
            l = 1 / Math.sqrt(X * X + 1 + Z * Z);
      v[k++] = x0 + i * dx;
      v[k++] = Y[o];
      v[k++] = zs[j] + mids[i + 1];
      v[k++] = X * l;
      v[k++] = l;
      v[k++] = Z * l;
    }
  const quads = (to, p, q) => {
    for (let i = 0; i < nx; i += p)
      for (let j = 0; j < nz - 1; j += q) {
        const o = i * nz + j;
        to.push(o, o + q, o + p * nz + q, o, o + p * nz + q, o + p * nz);
      }
  };
  quads(fine, 1, 1);
  quads(plain, 4, 2);
  const rocks = [[], [], []], trunk = [[], []], tall = [], wood = trees(c), stones = [];
  for (const k of [c * 2, c * 2 + 1])
    for (const q of props(k).rocks) {
      const t = .8 + q.tone * .4;
      stones.push(q);
      rocks[q.kind].push(q.x, q.y, q.z, q.yaw, q.rx * 1.02, q.ry * 1.02, q.rz * 1.02, q.tone, t, t, t, 0);
    }
  wood.forEach(
      ([x, z, s, t, birch], k) => trunk[k % 2].push(
          x, landHeight(x, z), z, r() * TAU, s, Math.abs(z - middle(x)) > 9 ? 1.8 : 1, s, r(),
          ...(birch ? [.42 * t, .40 * t, .36 * t] : [.105 * t, .078 * t, .056 * t]), 0));
  const dry = (x, y, m, z) => {
    const p = part(partOf(x));
    return !p.water || Math.abs(x - p.x) > p.water.half ||
        (p.water.bed && bedAt(p.water.bed, x - p.x, z - middle(x)) > p.water.bed[2] + .2) ||
        y > p.water.level + m;
  }, forked = x => (part(partOf(x)).type === 'fork' ? .25 : 0);
  const tuft = (x, z, n, kind, s, m) => {
    const y = landHeight(x, z);
    if (!dry(x, y, m, z) || stones.some(q => (q.x - x) ** 2 + (q.z - z) ** 2 < q.rx * q.rx)) return;
    for (let i = 0; i < n; i++) {
      const g = kind < 1.5 ? (q => q < .75 ? [.062 + r() * .04, .125 + r() * .05, .024] :
                                             [.20 + r() * .05, .120 + r() * .03, .040])(r()) :
                             (q => q < .62 ? [.085 + r() * .05, .130 + r() * .05, .030] :
                                  q < .9   ? [.17 + r() * .06, .150 + r() * .03, .055] :
                                             [.21, .150, .075])(r());
      tall.push(
          x + (r() - .5) * .012, y - .004, z + (r() - .5) * .012, s * (.7 + r() * .5), i / n * TAU + r(),
          kind < 1.5 ? .85 + r() * .4 : 1.15 + r() * .35, kind < 1.5 ? 1.0 + r() * .5 : .5 + r() * .7,
          kind < 1.5 ? 2 : 3, ...g, kind);
    }
  };
  for (let k = 0; k < 44; k++) {
    const x = x0 + r() * PLOT.long;
    tuft(
        x, middle(x) + (r() < .5 ? -1 : 1) * (.78 + r() ** 1.4 * 2.6), 6 + r() * 4 | 0, 1, .16 + r() * .14,
        .03);
  }
  for (let k = 0; k < 262; k++) {
    const x = x0 + r() * PLOT.long;
    tuft(
        x, middle(x) + (r() < .5 ? -1 : 1) * (.52 + r() ** 1.7 * 2.6 + forked(x)), 3, 2, .05 + r() * .08,
        .012);
  }
  for (const k of [c * 2, c * 2 + 1]) {
    const p = part(k), w = p.water;
    if (w && w.kind !== 'deep')
      for (let i = 0, n = w.kind === 'marsh' ? 90 : 34; i < n; i++) {
        const u = (r() * 2 - 1) * w.half,
              off = (r() < .5 ? -1 : 1) * (w.bed ? .5 + r() ** 1.5 * 4 : .42 + r() * .62), x = p.x + u,
              z = middle(x) + off, up = landHeight(x, z) - w.level;
        if (up > -.018 && up < .05)
          tuft(x, z, 4 + r() * 4 | 0, 1, .16 + r() * (w.kind === 'marsh' ? .26 : .14), -.02);
      }
  }  // rushes at the water's edge
  // young trees: a thin stem, and sprays of leaves up along it. Kind 1 and a bit: that bit, times 2.5, is how
  // high above the ground a spray grows
  const stem = (x, z, s, high) => {
    const y = landHeight(x, z);
    if (!dry(x, y, .05, z) || stones.some(q => (q.x - x) ** 2 + (q.z - z) ** 2 < q.rx * q.rx)) return null;
    trunk[0].push(x, y, z, r() * TAU, s, high / 9, s, r(), .070, .055, .042, 0);
    return y - .004;
  };
  for (let k = 0; k < 9; k++) {
    const x = x0 + r() * PLOT.long,
          z = middle(x) + (r() < .5 ? -1 : 1) * (.98 + r() ** 1.3 * 2.4 + forked(x)), fir = r() < .5,
          H = fir ? .40 + r() * .45 : .55 + r() * .50, y = stem(x, z, fir ? .0065 : .0048, H * .96);
    if (y === null) continue;
    const gold = r() < .6;
    if (fir)
      for (let j = 0; j < 9; j++) {
        const t = j / 8, n = 6 - (t * 2.4 | 0), a = r() * TAU;
        for (let i = 0; i < n; i++) {
          const g = .85 + r() * .35;
          tall.push(
              x, y, z, H * lerp(.46, .10, t ** .85) * (.85 + r() * .3), a + i / n * TAU,
              lerp(-.10, .75, t * t), .30 - t * .2, 5, .046 * g, .078 * g, .040 * g,
              1.002 + H * lerp(.10, .95, t) / 2.5);
        }
      }
    else
      for (let j = 0; j < 19; j++) {
        const t = j / 18, g = .8 + r() * .4;
        tall.push(
            x, y, z, H * lerp(.34, .17, t), j * 2.4 + r() * .6, .22 + r() * .45, .20 + r() * .3, 4,
            ...(gold ? [.30 * g, .165 * g, .040 * g] : [.115 * g, .155 * g, .034 * g]),
            1.002 + H * lerp(.24, .97, t) / 2.5);
      }
  }
  return {
    seed,
    c,
    x0,
    v,
    i: new Uint16Array([...fine, ...plain]),
    fine: fine.length,
    plain: plain.length,
    rocks: rocks.map(a => new Float32Array(a)),
    trunk: trunk.map(a => new Float32Array(a)),
    tall: new Float32Array(tall)
  };
}

const LAID = new Map();  // plots made here, for whoever has no other cores: the tests
const plotHere = (seed, c) => {
  const k = seed + ':' + c;
  let p = LAID.get(k);
  if (!p) {
    const now = LINE.seed;
    LAID.set(k, p = layPlot(seed, c));
    if (now !== null) course(now);
  }
  return p;
};

class World {
  constructor(seed = 7, plots = null) {
    this.cell = PLOT.cell;
    this.w = PLOT.w * 3;
    this.d = PLOT.d;
    this.x0 = TRAIL.back;
    this.z0 = TRAIL.left;
    this.c = 0;  // c: the first of its three plots
    const n = this.w * this.d, F = () => new Float32Array(n);
    this.soil0 = F();
    this.mud0 = F();
    this.soil = F();
    this.mud = F();
    this.pack = F();
    this.track = F();
    this.solid = F();
    this.leaf = F();
    this.slopeX = this.slopeZ = this.cellAt = 0;  // how thick leaves lie there (leaves.js)
    this.catch_ = F();                            // how much snow a spot collects
    this.kind = new Uint8Array(n);                // what the weather meets there: how sunny, how soggy
    this.pond = new Uint8Array(n);
    this.ponds = [];
    this.levels = new Float32Array(256).fill(-9);  // which puddle a cell belongs to, and how high each stands
    const N = KINDS * KINDS;
    this.fell = new Float32Array(N);
    this.loft = new Float32Array(N).fill(1);
    this.damp = new Float32Array(N);  // the weather's, by kind
    this.dry = {
      name: '',
      kind: '',
      at: -1e6,
      x: [-1e6, -1e6],
      z: [0, 0],
      across: [0, 0],
      level: -99,
      rises: 0,
      murk: 42,
      deep: .05,
      bed: [0, 1, 0, 0]
    };
    this.pool = null;
    this.stream = [0, 0];
    this.pools = [this.dry, this.dry, this.dry];
    this.trunks = [];  // the ford of each plot. level: water height once it is as full as in dry weather;
                       // rain lifts it by `rises`
    this.ice = 0;
    this.skim = 0;
    this.rise = 0;  // how hard the pools and the puddles are frozen, and how full the pools
    this.print = new Int16Array(PRINT.w * PRINT.d);
    this.pages = Array.from({length: PRINT.w / PRINT.page}, () => ({at: -1e9, j0: PRINT.d, j1: 0}));
    this.inked = [];
    this.wash = 0;  // pages: which stretch of trail each holds, and between which rows anything is printed
    this.dirty = [];
    this.slice = 0;
    this.sifted = 0;
    this.seen = new Float64Array(24);
    this.stirred = true;
    this.sway = new Float64Array(this.w + 2);
    this.slants = new Float64Array(this.w + 2);  // where the middle of the way is at each column: the grid is
                                                 // laid along it, every column shifted by so much
    this.supply = c => plotHere(this.seed, c);
    this.open(seed, plots || [0, 1, 2].map(c => plotHere(seed, c)));
  }

  /** Three plots in a row, untouched: the start of a trail, or any other place on it. */
  open(seed, plots) {
    this.brim =
        this.ponds.length ? this.ponds.reduce((a, q) => a + q.depth / q.max, 0) / this.ponds.length : 0;
    this.seed = seed;
    course(seed);
    this.plots = plots;
    this.c = plots[0].c;
    this.x0 = plots[0].x0;
    this.trace();
    this.ponds = [];
    this.levels.fill(-9);
    plots.forEach((p, k) => this.lay(p, k));
    this.trunks = plots.flatMap(p => p.trunks);
    this.leaf.fill(0);
    this.reset();
  }

  /** Copies plot p into the k-th third of the grid. */
  lay(p, k) {
    const w = PLOT.w, W = this.w, at = k * w;
    for (const [to, from] of [
             ['soil0', 'soil'], ['mud0', 'mud'], ['soil', 'soil'], ['mud', 'mud'], ['solid', 'solid'],
             ['catch_', 'catch_'], ['kind', 'kind']])
      for (let j = 0, A = this[to], B = p[from]; j < this.d; j++)
        A.set(B.subarray(j * w, j * w + w), j * W + at);
    const base = this.slot(p.c) * PLOT.most,
          full = this.ponds.length ? this.ponds.reduce((a, q) => a + q.depth / q.max, 0) / this.ponds.length :
                                     this.brim;
    for (let j = 0; j < this.d; j++)
      for (let i = 0; i < w; i++) {
        const id = p.pond[j * w + i];
        this.pond[j * W + at + i] = id && id + base;
      }
    for (let i = 1; i <= PLOT.most; i++) this.levels[base + i] = -9;
    this.ponds = this.ponds.filter(q => q.id <= base || q.id > base + PLOT.most);
    for (const q of p.ponds)
      this.ponds.push({...q, id: q.id + base, depth: q.max * full});  // as full as the others are by now
    for (const A of [this.pack, this.track, this.leaf])
      for (let j = 0; j < this.d; j++) A.fill(0, j * W + at, j * W + at + w);
    this.pools[k] = p.ford || this.dry;
    this.touch(at, 0, at + w, this.d);
    this.stirred = true;
  }

  trace() {
    for (let i = 0; i < this.w + 2; i++) {
      const x = this.x0 + i * this.cell;
      this.sway[i] = middle(x);
      this.slants[i] = slant(x);
    }
  }

  /** middle() and slant() on the grid, without the sums. */
  mid(x) {
    const u = (x - this.x0) / this.cell, i = Math.floor(u);
    return i < 0 || i > this.w ? middle(x) : this.sway[i] + (this.sway[i + 1] - this.sway[i]) * (u - i);
  }

  lean(x) {
    return this.slants[clamp(Math.round((x - this.x0) / this.cell), 0, this.w + 1)];
  }

  slot(c) {
    return (c % 3 + 3) % 3;
  }

  /** Moves the grid on by a plot once the truck is well into the second. Says which plot came, or null. */
  follow(x) {
    if (x < this.x0 + PLOT.long * 1.5) return null;
    const p = this.supply(this.c + 3);
    if (!p) return null;
    const w = PLOT.w;
    for (const A
             of [this.soil0, this.mud0, this.soil, this.mud, this.pack, this.track, this.solid, this.leaf,
                 this.catch_, this.kind, this.pond])
      A.copyWithin(
          0, w);  // each row takes the next plot's place; what is wrong at the end of it is laid anew
    this.pools = [this.pools[1], this.pools[2], this.dry];
    this.plots = [this.plots[1], this.plots[2], p];
    this.dirty = this.dirty.map(([i, j, a, b]) => [Math.max(0, i - w), j, a + Math.min(0, i - w), b])
                     .filter(q => q[2] > 0);
    this.seen.copyWithin(0, 8);
    this.seen.fill(this.sifted, 16);
    this.c++;
    this.x0 = this.plots[0].x0;
    this.trace();
    this.lay(p, 2);
    this.trunks = this.plots.flatMap(q => q.trunks);
    return p;
  }

  /** How far the truck may go. The end is only met if the next plot is late. */
  get back() {
    return this.x0 + 1.4;
  }

  get front() {
    return this.x0 + this.w * this.cell - .9;
  }

  /**
   * Everything as it was before the first wheel. The weather stays as it is, or starts as settled as `sky`
   * is.
   */
  reset(sky) {
    this.soil.set(this.soil0);
    this.mud.set(this.mud0);
    this.track.fill(0);
    this.pack.fill(0);
    if (sky) {
      for (const p of this.ponds) p.depth = 0;
      for (let k = 0; k < 400; k++) this.fill(.5, sky);
      this.weather(0, sky);
    }
    this.seen.fill(this.sifted);
    this.dirty = [[0, 0, this.w, this.d]];
    this.stirred = true;
    this.pages.forEach((p, k) => this.blank(k, -1e9));
  }

  /** Snow on a cell now, metres. What wheels have rolled flat takes a third of the room. */
  snowAt(o) {
    const k = this.kind[o], m = this.fell[k] * this.catch_[o], p = this.pack[o];
    return (m - .62 * (m < p ? m : p)) * this.loft[k];
  }

  sample(g, x, z) {
    const {w, d} = this;
    let u = (x - this.x0) / this.cell, v = (z - this.z0 - this.mid(x)) / this.cell;
    u = u < 0 ? 0 : u > w - 1.001 ? w - 1.001 : u;
    v = v < 0 ? 0 : v > d - 1.001 ? d - 1.001 : v;
    const i = u | 0, j = v | 0, a = u - i, b = v - j, o = j * w + i;
    return (g[o] * (1 - a) + g[o + 1] * a) * (1 - b) + (g[o + w] * (1 - a) + g[o + w + 1] * a) * b;
  }

  top(o) {
    const s = this.snowAt(o), soft = this.soil[o] + s, hard = this.solid[o] + s * .55;
    return soft > hard ? soft : hard;
  }

  /**
   * While the truck is reckoned forward by one picture (Truck.go) the ground stays as it is, so each cell is
   * worked out once and then remembered, until free().
   */
  hold() {
    this.still = true;
    this.era = (this.era || 0) + 1;
    if (!this.tops) {
      const n = this.w * this.d;
      this.tops = new Float64Array(n);
      this.topEra = new Int32Array(n);
      this.grips = new Float64Array(n);
      this.gripEra = new Int32Array(n);
    }
  }

  free() {
    this.still = false;
  }

  held(o) {
    if (!this.still) return this.top(o);
    if (this.topEra[o] !== this.era) {
      this.topEra[o] = this.era;
      this.tops[o] = this.top(o);
    }
    return this.tops[o];
  }

  gripHeld(o) {
    if (!this.still) return this.grip(o);
    if (this.gripEra[o] !== this.era) {
      this.gripEra[o] = this.era;
      this.grips[o] = this.grip(o);
    }
    return this.grips[o];
  }

  /** Height of whatever a wheel would touch at (x, z), ice included. */
  height(x, z) {
    const {w, d} = this;
    let u = (x - this.x0) / this.cell, v = (z - this.z0 - this.mid(x)) / this.cell;
    u = u < 0 ? 0 : u > w - 1.001 ? w - 1.001 : u;
    v = v < 0 ? 0 : v > d - 1.001 ? d - 1.001 : v;
    const i = u | 0, j = v | 0, a = u - i, b = v - j, o = j * w + i;
    let y = (this.top(o) * (1 - a) + this.top(o + 1) * a) * (1 - b) +
        (this.top(o + w) * (1 - a) + this.top(o + w + 1) * a) * b;
    if (this.ice > .3 || this.skim > .3) {
      const l = this.waterAt(x, z);
      if (l > y) y = lerp(y, l, smooth(.3, 1, this.frozen));
    }
    return y;
  }

  /**
   * Which way the water runs at (x, z) and how fast, metres a second. Only right after waterAt() for the
   * same place.
   */
  flow(x, z) {
    const o = this.stream, p = this.pool, b = p && p.bed;
    o[0] = o[1] = 0;
    if (!b || !b[3] || this.ice > .5) return o;
    const off = (z - this.mid(x)) * Math.sign(b[1]), u = x - p.at, w = Math.abs(b[1]), l = hyp2(b[0], w),
          t = clamp((u * b[0] + off * w) / (l * l), -1, 1), mid = hyp2(u - t * b[0], off - t * w),
          leg = hyp2(Math.abs(u - Math.sign(off) * b[0]), Math.min(Math.abs(off) - w, 0)),
          k = smooth(-.12, .12, mid - leg), v = b[3] * smooth(b[2] + .05, b[2] * .4, Math.min(mid, leg));
    o[0] = -v * (1 - k) * b[0] / l;
    o[1] = -v * Math.sign(b[1]) * ((1 - k) * w / l + k) + o[0] * this.lean(x);
    return o;
  }

  /** Water level over (x, z), or -9. Leaves in this.frozen how hard that water is, 0 to 1. */
  waterAt(x, z) {
    const id = this.pond[this.at(x, z)];
    this.frozen = this.skim;
    this.pool = null;
    if (id && this.levels[id] > -8) return this.levels[id];
    for (const p of this.pools)
      if (x > p.x[0] && x < p.x[1] && Math.abs(z - this.mid(x)) < p.across[1]) {
        this.frozen = this.ice;
        this.pool = p;
        return p.level + this.rise * p.rises;
      }
    return -9;
  }

  at(x, z) {
    const i = clamp(Math.round((x - this.x0) / this.cell), 0, this.w - 1),
          j = clamp(Math.round((z - this.z0 - this.mid(x)) / this.cell), 0, this.d - 1);
    return j * this.w + i;
  }

  /**
   * A tyre over (x, z) rolls snow flat and leaves the ground marked. `lowest(a, b)` is the height of its
   * rubber there. Returns {snow}: how much gave way. What it does to mud, see knead.
   */
  press(x, z, fx, fz, long, wide, lowest, dt) {
    const {w, d, cell} = this, R = Math.hypot(long, wide), out = {snow: 0};
    const i0 = clamp(Math.floor((x - R - this.x0) / cell), 2, w - 3),
          i1 = clamp(Math.ceil((x + R - this.x0) / cell), 2, w - 3);
    let j0 = d, j1 = 0;
    for (let i = i0; i <= i1; i++)
      for (let s = this.z0 + this.sway[i] - z, a0 = clamp(Math.floor((-R - s) / cell), 2, d - 3),
               a1 = clamp(Math.ceil((R - s) / cell), 2, d - 3),
               j = (j0 = Math.min(j0, a0), j1 = Math.max(j1, a1), a0);
           j <= a1; j++) {
        const px = this.x0 + i * cell - x, pz = s + j * cell, a = px * fx + pz * fz, b = -px * fz + pz * fx;
        if (Math.abs(a) > long || Math.abs(b) > wide) continue;
        const o = j * w + i, bottom = lowest(a, b), snow = this.snowAt(o),
              over = this.soil[o] + snow - bottom;
        if (over <= 0) continue;
        if (snow < .008) this.track[o] = Math.min(1, this.track[o] + dt * 14);  // deep snow spares the leaves
        if (snow > .0005) {  // snow packs to a third and stays, but no flatter than the tyre reaches
          const k = this.kind[o], m = this.fell[k] * this.catch_[o], was = Math.min(m, this.pack[o]);
          this.pack[o] = was + Math.min((m - was) * (1 - Math.exp(-22 * dt)), over / (.62 * this.loft[k]));
          out.snow += snow - this.snowAt(o);
        }
      }
    this.touch(i0 - 1, j0 - 1, i1 + 2, j1 + 2);
    return out;
  }

  /** Empties page k of the prints. It holds stretch `at` of the trail from now on. */
  blank(k, at) {
    const p = this.pages[k], w = PRINT.page, W = PRINT.w;
    if (p.j1 > p.j0) {
      for (let j = p.j0; j < p.j1; j++) this.print.fill(0, j * W + k * w, j * W + k * w + w);
      this.inked.push([k * w, p.j0, w, p.j1 - p.j0]);
    }
    p.at = at;
    p.j0 = PRINT.d;
    p.j1 = 0;
  }

  /**
   * Has clean pages ready round x. Rain, thaw and falling snow wear prints away; one page a picture is
   * enough.
   */
  turnPages(x, dt = 0, sky = null) {
    const wide = PRINT.page * PRINT.step, n = this.pages.length,
          a = Math.floor((x - PRINT.reach - .1 - TRAIL.back) / wide),
          b = Math.floor((x + PRINT.reach + .1 - TRAIL.back) / wide);
    for (let c = a; c <= b; c++) {
      const k = ((c % n) + n) % n;
      if (this.pages[k].at !== c) this.blank(k, c);
    }
    this.printed = x;
    if (!sky) return;
    const wear = sky.now.rain * .045 + sky.falls * 90 + sky.melt * 40;
    this.worn = (this.worn || 0) + wear * dt;
    if (this.worn < .02) return;
    const k = this.wash = (this.wash + 1) % n, p = this.pages[k],
          keep = Math.exp(-(this.worn - (p.worn || 0)));
    p.worn = this.worn;
    if (p.j1 <= p.j0 || keep > .995) return;
    const w = PRINT.page, f = Math.round(keep * 4096);
    for (let j = p.j0; j < p.j1; j++)
      for (let o = j * PRINT.w + k * w, e = o + w; o < e; o++) {
        const v = this.print[o];
        if (v) this.print[o] = v * f / 4096 | 0;
      }
    this.inked.push([k * w, p.j0, w, p.j1 - p.j0]);
  }

  /**
   * What a wheel's 150 blocks do to mud. Each that touched the ground since the last picture presses what is
   * under it, for itself: the mud gives way until the rubber bears the rest, and goes where this block pushes
   * it, away from the middle of the tyre, ahead of it, or along with it if the block slides. Nothing is lost:
   * all that is taken in one place is put down in another. Besides, the block leaves its print. Returns how
   * much mud was moved.
   */
  knead(wheel, dt) {
    const t = wheel.tyre, {w, d, cell, soil, mud, solid} = this, C = wheel.c,
          lf = hyp2(wheel.f[0], wheel.f[2]), la = hyp2(wheel.a[0], wheel.a[2]), Fx = wheel.f[0] / lf,
          Fz = wheel.f[2] / lf, Ax = wheel.a[0] / la, Az = wheel.a[2] / la;
    let moved = 0, i0 = w, i1 = 0, j0 = d, j1 = 0;
    const ink = [PRINT.d, 0, 1e9, -1e9];
    for (let b = 0; b < BLOCKS; b++) {
      const low = t.low[b];
      if (low > 8) continue;
      t.low[b] = 9;
      const r = b % 5, x = t.lx[b], z = t.lz[b], u = (x - this.x0) / cell,
            v = (z - this.z0 - this.mid(x)) / cell, i = Math.floor(u), j = Math.floor(v);
      if (i < 3 || j < 3 || i > w - 5 || j > d - 5) continue;
      const o = j * w + i, near = this.at(x, z),
            wet = Math.max(this.damp[this.kind[near]], .75 * smooth(.006, .020, mud[near])),
            snow = this.snowAt(near), sx = x - t.fx[b], sz = z - t.fz[b], slid = hyp2(sx, sz), a = u - i,
            c = v - j,
            hold = lerp(.0036, .0012, wet) /
          (1 +
           260 * Math.min(slid, .01));  // hold: how far the rubber is squeezed by what the mud can bear, the
                                        // wetter the less, and less again where a sliding block shears it
      // where to: outward from the middle of the tyre, ahead of the hub forward and behind it back, and with
      // a block that slides
      const side = wheel.side * TREAD.across[r] / .0176,
            ahead = clamp(((x - C[0]) * Fx + (z - C[2]) * Fz) / .036, -1, 1) * .55,
            drag = Math.min(1, slid / .004) / (slid + 1e-9) * 1.3;
      let dx = Ax * side + Fx * ahead + sx * drag, dz = Az * side + Fz * ahead + sz * drag;
      const l = hyp2(dx, dz);
      if (snow < .004 && solid[near] < soil[near]) {
        const rate = 1 - Math.exp(-dt * (14 + 900 * slid)),
              W4 = [(1 - a) * (1 - c), a * (1 - c), (1 - a) * c, a * c], at = [o, o + 1, o + w, o + w + 1];
        let sum = 0;
        for (let k = 0; k < 4; k++) {
          const q = at[k], sunk = soil[q] + snow - low - hold;
          if (sunk <= 0 || mud[q] < .0006 || solid[q] > soil[q]) continue;
          const m = Math.min(mud[q] - .0005, sunk) * rate * W4[k];
          soil[q] -= m;
          mud[q] -= m;
          sum += m;
        }
        if (sum > 0) {
          moved += sum;
          if (l > .35)
            this.heap(x + dx / l * .0205, z + dz / l * .0205, sum, near);
          else {
            this.heap(x + Ax * .0205, z + Az * .0205, sum / 2, near);
            this.heap(x - Ax * .0205, z - Az * .0205, sum / 2, near);
          }
          i0 = Math.min(i0, i);
          i1 = Math.max(i1, i);
          j0 = Math.min(j0, j);
          j1 = Math.max(j1, j);
        }
      }
      // the print: as deep as the ground is soft, no deeper than the tread
      const soft = solid[near] > soil[near] ? 0 :
          snow > .001                       ? Math.min(.0030, snow * .5) :
                                              Math.min(.0030, mud[near] * lerp(.34, .62, wet)),
            deep = Math.min(soft, .0008 + (this.top(near) - low) * .55);
      if (deep > .00025 && (deep > t.done[b] + .0004 || slid > .0010)) {
        const over = this.imprint(
            x, z, slid > .0010 ? sx : 0, slid > .0010 ? sz : 0, Fx, Fz, Ax, Az, TREAD.half[r],
            Math.sign(TREAD.across[r]) * .3, deep, l > .01 ? dx / l : 0, l > .01 ? dz / l : 0, ink);
        if (over > 0 && snow < .001) this.heap(x, z, over, near);
        t.done[b] = Math.max(deep, t.done[b]);
      }
      if (snow < .002 && mud[near] > .005) t.clay[b] = Math.min(1, t.clay[b] + dt * (3 + 6 * wet));
    }
    if (ink[3] > ink[2]) this.blot(ink);
    if (moved > 1e-7 || mud[this.at(C[0], C[2])] > .004) {
      const n = this.at(C[0], C[2]), I = n % w, J = n / w | 0;
      i0 = Math.min(i0, I) - 6;
      i1 = Math.max(i1, I) + 6;
      j0 = Math.min(j0, J) - 6;
      j1 = Math.max(j1, J) + 6;
      this.slump(i0, j0, i1, j1, dt);
      this.touch(i0 - 1, j0 - 1, i1 + 2, j1 + 2);
    }
    return moved;
  }

  /**
   * Puts so much mud down at (x, z), shared by the four cells there. Not onto stone or wood: then it stays
   * at cell `from`.
   */
  heap(x, z, much, from) {
    const {w, d, soil, mud, solid} = this, u = clamp((x - this.x0) / this.cell, 1, w - 3),
                            v = clamp((z - this.z0 - this.mid(x)) / this.cell, 1, d - 3), i = u | 0,
                            j = v | 0, a = u - i, b = v - j, o = j * w + i;
    let sum = 0;
    const q = this.four ||= [0, 0, 0, 0];
    q[0] = (1 - a) * (1 - b);
    q[1] = a * (1 - b);
    q[2] = (1 - a) * b;
    q[3] = a * b;
    for (let k = 0; k < 4; k++) {
      const c = o + (k & 1) + (k >> 1) * w;
      if (solid[c] > soil[c]) q[k] = 0;
      sum += q[k];
    }
    if (sum < .05) {
      soil[from] += much;
      mud[from] += much;
      return;
    }
    for (let k = 0; k < 4; k++)
      if (q[k]) {
        const c = o + (k & 1) + (k >> 1) * w, m = much * q[k] / sum;
        soil[c] += m;
        mud[c] += m;
      }
  }

  /**
   * The print of one block that came down at (x - sx, z - sz) and is at (x, z) now: a dent of its own shape,
   * and what it squeezes out stands round it, most of it on the side it pushes to (dx, dz). Returns what
   * found no room there, as metres on a cell of the grid.
   */
  imprint(x, z, sx, sz, Fx, Fz, Ax, Az, half, lean, deep, dx, dz, ink) {
    const f = PRINT.step, W = PRINT.w, P = this.print, long = .0043, far = 5,
          n = Math.min(6, 1 + Math.ceil(hyp2(sx, sz) / .0024)), D = -deep / PRINT.unit, brim = -D * .55,
          cov = this.cov ||= new Float32Array(400), skew = this.lean(x),
          deepJ = far + Math.ceil(Math.abs(skew) * 4);
    let lost = 0;  // what finds no room there goes to the grid
    for (let s = 1; s <= n; s++) {
      const xs = x - sx * (1 - s / n), X = (xs - TRAIL.back) / f,
            Z = (z - sz * (1 - s / n) - TRAIL.left - this.mid(xs)) / f, I = Math.round(X), J = Math.round(Z);
      if (J < deepJ || J > PRINT.d - deepJ - 1) continue;
      let out = 0, room = 0;
      const la = long / f + .5, lb = half / f + .5, x0 = I - X, z0 = J - Z, gz = Az, gx = Ax + skew * gz,
            ez = Fz - Az * lean,
            ex = Fx - Ax * lean +
          skew *
              ez;  // the sheet is laid along the way like the grid. all in points of the sheet from here on
      for (let j = -deepJ, k = 0; j <= deepJ; j++) {
        const pz = z0 + j, row = (J + j) * W;
        let g = (x0 - far) * gx + pz * gz, e = (x0 - far) * ex + pz * ez;
        for (let i = -far; i <= far; i++, k++, g += gx, e += ex) {
          const a = la - (e < 0 ? -e : e), b = lb - (g < 0 ? -g : g), low = a < b ? a : b;
          if (low <= -2.1) {
            cov[k] = 0;
            continue;
          }  // too far out
          const in_ = low <= 0 ? 0 : (a < 1 ? a : 1) * (b < 1 ? b : 1);
          let q = 0;
          if (in_ > 0) {
            const o = row + ((I + i) & (W - 1)), v = P[o];
            if (v > D) {
              const m = (v - D) * in_;
              P[o] = v - m;
              out += m;
            }
          }
          if (in_ < 1) {
            const m = low > .5 ? 0 : .5 - low, px = x0 + i, qz = pz + skew * px;
            q = (1 - in_) * (1 - m / 2.6) *
                (1 + .75 * (px * dx + qz * dz) / (Math.sqrt(px * px + qz * qz) + 1e-6));
            room += q;
          }
          cov[k] = q;
        }
      }
      if (out > 0 && room > 0)
        for (let j = -deepJ, k = 0, m = out / room; j <= deepJ; j++)
          for (let i = -far; i <= far; i++, k++)
            if (cov[k] > 0) {
              const o = (J + j) * W + ((I + i) & (W - 1)), v = P[o],
                    to = Math.min(v + m * cov[k], Math.max(v, brim));
              P[o] = to;
              lost += v + m * cov[k] - to;
            }
      ink[0] = Math.min(ink[0], J - deepJ);
      ink[1] = Math.max(ink[1], J + deepJ + 1);
      ink[2] = Math.min(ink[2], I - far);
      ink[3] = Math.max(ink[3], I + far + 1);
    }
    return lost * PRINT.unit / 64;
  }

  /** Notes where fresh print is, for the pages and for the card. */
  blot([j0, j1, i0, i1]) {
    const w = PRINT.page, n = this.pages.length;
    for (let c = Math.floor(i0 / w); c <= Math.floor((i1 - 1) / w); c++) {
      const p = this.pages[((c % n) + n) % n];
      p.j0 = Math.min(p.j0, j0);
      p.j1 = Math.max(p.j1, j1);
    }
    for (let a = i0; a < i1;) {
      const x = a & (PRINT.w - 1), k = Math.min(i1 - a, PRINT.w - x);
      this.inked.push([x, j0, k, j1 - j0]);
      a += k;
    }
  }

  /** How far a print lies below (or its rim above) the ground at (x, z), metres. */
  printAt(x, z) {
    const i = Math.round((x - TRAIL.back) / PRINT.step),
          j = clamp(Math.round((z - TRAIL.left - this.mid(x)) / PRINT.step), 0, PRINT.d - 1);
    return this.print[j * PRINT.w + (i & (PRINT.w - 1))] * PRINT.unit;
  }

  /** Mud that stands too steep runs down, the wetter the sooner. What one cell gives, its neighbour gets. */
  slump(i0, j0, i1, j1, dt) {
    const {w, soil, mud, solid} = this, k = Math.min(.24, dt * 9);
    i0 = Math.max(1, i0);
    j0 = Math.max(1, j0);
    i1 = Math.min(w - 2, i1);
    j1 = Math.min(this.d - 2, j1);
    for (let j = j0; j <= j1; j++)
      for (let i = i0; i <= i1; i++) {
        const o = j * w + i, stand = this.cell * lerp(.95, .50, this.damp[this.kind[o]]);
        for (const q of [o + 1, o + w]) {
          const diff = soil[o] - soil[q], over = Math.abs(diff) - stand;
          if (over <= 0) continue;
          const hi = diff > 0 ? o : q, lo = diff > 0 ? q : o;
          if (mud[hi] < .0035 || solid[lo] > soil[lo] || solid[hi] > soil[hi]) continue;
          const m = Math.min(mud[hi] - .003, over * k);
          soil[hi] -= m;
          mud[hi] -= m;
          soil[lo] += m;
          mud[lo] += m;
        }
      }
  }

  /**
   * Height at (x, z) like height(), and from the same four cells its slope (slopeX, slopeZ) and which cell
   * is nearest (cellAt).
   */
  probe(x, z) {
    const {w, d} = this;
    let u = (x - this.x0) / this.cell, v = (z - this.z0 - this.mid(x)) / this.cell;
    u = u < 0 ? 0 : u > w - 1.001 ? w - 1.001 : u;
    v = v < 0 ? 0 : v > d - 1.001 ? d - 1.001 : v;
    const i = u | 0, j = v | 0, a = u - i, b = v - j, o = j * w + i, p = this.held(o), q = this.held(o + 1),
          r = this.held(o + w), s = this.held(o + w + 1);
    this.cellAt = o + (a > .5 ? 1 : 0) + (b > .5 ? w : 0);
    let y = (p * (1 - a) + q * a) * (1 - b) + (r * (1 - a) + s * a) * b, k = 1;
    if (this.ice > .3 || this.skim > .3) {
      const l = this.waterAt(x, z);
      if (l > y) {
        const f = smooth(.3, 1, this.frozen);
        y = lerp(y, l, f);
        k = 1 - f;
      }
    }
    this.slopeZ = k * ((r - p) * (1 - a) + (s - q) * a) / this.cell;
    this.slopeX = k * ((q - p) * (1 - b) + (s - r) * b) / this.cell - this.slopeZ * this.slants[i];
    return y;  // a step along a row is one sideways, too
  }

  /**
   * How well rubber holds on one cell: earth, stone, mud, snow, ice, and leaves, which slide on one another.
   */
  grip(o) {
    const kind = this.kind[o], id = this.pond[o];
    if ((this.skim > .55 && id && this.levels[id] > this.soil[o] + .004) ||
        (this.ice > .55 &&
         this.waterAt(
             this.x0 + (o % this.w) * this.cell,
             this.z0 + (o / this.w | 0) * this.cell + this.sway[o % this.w]) > this.soil[o] + .004))
      return .17;
    const fell = this.fell[kind] * this.catch_[o], rolled = Math.min(fell, this.pack[o]),
          loose = clamp((fell - rolled) / .012), packed = clamp(rolled / .008) * (1 - loose),
          muddy = this.solid[o] > this.soil[o] ? 0 : clamp((this.mud[o] - .003) / .012),
          wet = this.damp[kind];
    let mu = lerp(1.08, .86, wet);
    const leaf = this.leaf[o];
    if (leaf > 0 && fell < .002) mu *= lerp(1, lerp(.82, .62, wet), Math.min(1, leaf));
    mu = lerp(mu, lerp(.66, .54, wet), muddy);
    mu = lerp(mu, .56, loose);
    return lerp(mu, .47, packed);
  }

  touch(i0, j0, i1, j1) {
    i0 = clamp(i0, 0, this.w);
    i1 = clamp(i1, 0, this.w);
    j0 = clamp(j0, 0, this.d);
    j1 = clamp(j1, 0, this.d);
    if (i1 <= i0 || j1 <= j0) return;
    for (const r of this.dirty)
      if (i0 < r[0] + r[2] && i1 > r[0] && j0 < r[1] + r[3] && j1 > r[1]) {
        const a = Math.min(r[0], i0), b = Math.min(r[1], j0);
        r[2] = Math.max(r[0] + r[2], i1) - a;
        r[3] = Math.max(r[1] + r[3], j1) - b;
        r[0] = a;
        r[1] = b;
        return;
      }  // one card transfer for what overlaps
    this.dirty.push([i0, j0, i1 - i0, j1 - j0]);
  }

  /** Takes over what the weather has done to the ground, and lets the puddles rise and fall. */
  weather(dt, sky) {
    if (sky.stirred || this.skim !== sky.skim || this.ice !== sky.ice || this.rise !== sky.pools)
      this.stirred = true;
    this.fell = sky.snow;
    this.loft = sky.loft;
    this.damp = sky.damp;
    this.ice = sky.ice;
    this.skim = sky.skim;
    this.rise = sky.pools;
    this.fill(dt, sky);
    this.ponds.forEach(p => {
      const l = p.depth > .0002 ? p.floor + p.depth : -9;
      if (this.levels[p.id] !== l) {
        this.levels[p.id] = l;
        this.stirred = true;
      }
    });
    // tracks fill in while it snows, and in a thaw they go with the snow, so that old ones do not come back
    // with the next fall. A few columns at a time
    this.sifted += sky.falls * dt;
    if (sky.melt > 1e-6 || sky.falls > 1e-6) {
      const s = this.slice, wide = Math.ceil(this.w / 24), i0 = s * wide, i1 = Math.min(this.w, i0 + wide),
            fresh = (this.sifted - this.seen[s]) * .28;
      this.seen[s] = this.sifted;
      this.slice = (s + 1) % 24;
      let changed = false;
      for (let j = 0; j < this.d; j++)
        for (let i = i0; i < i1; i++) {
          const o = j * this.w + i, p = this.pack[o];
          if (p > 0) {
            const q = Math.max(0, Math.min(p - fresh, this.fell[this.kind[o]] * this.catch_[o]));
            if (q !== p) {
              this.pack[o] = q;
              changed = true;
            }
          }
        }
      if (changed) this.touch(i0, 0, i1, this.d);
    }
  }

  /** Rain and melting snow run into the hollows once the ground is soaked. The deeper ones last longest. */
  fill(dt, sky) {
    if (sky.skim > .5) return;
    const n = sky.now, runs = (n.rain * .00050 + sky.melt * .40) * smooth(.62, .92, sky.wet);
    for (const p of this.ponds) {
      const q = p.depth / p.max * 8, i = Math.min(7, q | 0), wide = lerp(p.wide[i], p.wide[i + 1], q - i);
      p.depth = clamp(
          p.depth + (runs * p.gain / (.14 + wide) - .00008 - .00022 * n.sun * (.35 + p.sun)) * dt, 0, p.max);
    }
  }

  /** Where a careful driver would be, across the trail. way: -1 left round the stump, 1 right. */
  lane(x, way = -1) {
    const p = part(partOf(x));
    return middle(x) +
        (p.type === 'fork' ?
             bump(x - p.x, -1.45, 1.55, .75) * (way < 0 ? -.37 : .36) * Math.sqrt(1 + slant(x) ** 2) :
             0);
  }
}
