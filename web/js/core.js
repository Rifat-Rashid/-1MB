'use strict';
// Shared maths. Axes everywhere: x along the trail, y up, z to the right. Metres, kilograms, seconds.

const TAU = Math.PI * 2;
const clamp = (v, a = 0, b = 1) => (v < a ? a : v > b ? b : v);
const lerp = (a, b, t) => a + (b - a) * t;
const smooth = (a, b, v) => {
  const t = clamp((v - a) / (b - a));
  return t * t * (3 - 2 * t);
};
const approach = (v, target, step) => (v < target ? Math.min(target, v + step) : Math.max(target, v - step));

function rng(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

function hash2(x, y) {
  let h = Math.imul(x | 0, 374761393) + Math.imul(y | 0, 668265263) | 0;
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967296;
}

/** Smooth value noise, 0 to 1. */
function noise2(x, y) {
  const ix = Math.floor(x), iy = Math.floor(y);
  let fx = x - ix, fy = y - iy;
  fx = fx * fx * fx * (fx * (fx * 6 - 15) + 10);
  fy = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
  const a = hash2(ix, iy), b = hash2(ix + 1, iy), c = hash2(ix, iy + 1), d = hash2(ix + 1, iy + 1);
  return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

function fbm(x, y, octaves = 4) {
  let sum = 0, amp = 0.5, norm = 0;
  for (let i = 0; i < octaves; i++) {
    sum += amp * noise2(x, y);
    norm += amp;
    amp *= 0.5;
    const t = x * 1.6 - y * 1.2 + 17.3;
    y = x * 1.2 + y * 1.6 - 9.1;
    x = t;
  }
  return sum / norm;
}

const vec = {
  add: (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]],
  sub: (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]],
  mul: (a, s) => [a[0] * s, a[1] * s, a[2] * s],
  mad: (a, b, s) => [a[0] + b[0] * s, a[1] + b[1] * s, a[2] + b[2] * s],
  dot: (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2],
  cross: (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]],
  len: a => Math.hypot(a[0], a[1], a[2]),
  norm: a => {
    const l = Math.hypot(a[0], a[1], a[2]) || 1;
    return [a[0] / l, a[1] / l, a[2] / l];
  },
  mix: (a, b, t) => [lerp(a[0], b[0], t), lerp(a[1], b[1], t), lerp(a[2], b[2], t)],
};

const quat = {
  axis(x, y, z, angle) {
    const l = Math.hypot(x, y, z) || 1, s = Math.sin(angle / 2) / l;
    return [x * s, y * s, z * s, Math.cos(angle / 2)];
  },
  mul: (a, b) =>
      [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
       a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
       a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
       a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
],
};

// Matrices are column-major Float32Array(16), as WebGL wants them.
const mat = {
  identity: () => new Float32Array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]),
  mul(a, b) {
    const o = new Float32Array(16);
    for (let c = 0; c < 4; c++)
      for (let r = 0; r < 4; r++) {
        o[c * 4 + r] =
            a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
      }
    return o;
  },
  perspective(fovy, aspect, near, far) {
    const f = 1 / Math.tan(fovy / 2), o = new Float32Array(16);
    o[0] = f / aspect;
    o[5] = f;
    o[10] = (far + near) / (near - far);
    o[11] = -1;
    o[14] = 2 * far * near / (near - far);
    return o;
  },
  ortho(w, h, near, far) {
    const o = new Float32Array(16);
    o[0] = 1 / w;
    o[5] = 1 / h;
    o[10] = -2 / (far - near);
    o[14] = -(far + near) / (far - near);
    o[15] = 1;
    return o;
  },
  look(eye, at, up = [0, 1, 0]) {
    const f = vec.norm(vec.sub(at, eye)), s = vec.norm(vec.cross(f, up)), u = vec.cross(s, f);
    return new Float32Array([
      s[0],
      u[0],
      -f[0],
      0,
      s[1],
      u[1],
      -f[1],
      0,
      s[2],
      u[2],
      -f[2],
      0,
      -vec.dot(s, eye),
      -vec.dot(u, eye),
      vec.dot(f, eye),
      1,
    ]);
  },
  /** From three axes and an origin. */
  basis: (x, y, z, p) =>
      new Float32Array([x[0], x[1], x[2], 0, y[0], y[1], y[2], 0, z[0], z[1], z[2], 0, p[0], p[1], p[2], 1]),
  invert(m) {
    const o = new Float32Array(16), a = m;
    const b00 = a[0] * a[5] - a[1] * a[4], b01 = a[0] * a[6] - a[2] * a[4], b02 = a[0] * a[7] - a[3] * a[4];
    const b03 = a[1] * a[6] - a[2] * a[5], b04 = a[1] * a[7] - a[3] * a[5], b05 = a[2] * a[7] - a[3] * a[6];
    const b06 = a[8] * a[13] - a[9] * a[12], b07 = a[8] * a[14] - a[10] * a[12],
          b08 = a[8] * a[15] - a[11] * a[12];
    const b09 = a[9] * a[14] - a[10] * a[13], b10 = a[9] * a[15] - a[11] * a[13],
          b11 = a[10] * a[15] - a[11] * a[14];
    const d = 1 / (b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06);
    o[0] = (a[5] * b11 - a[6] * b10 + a[7] * b09) * d;
    o[1] = (a[2] * b10 - a[1] * b11 - a[3] * b09) * d;
    o[2] = (a[13] * b05 - a[14] * b04 + a[15] * b03) * d;
    o[3] = (a[10] * b04 - a[9] * b05 - a[11] * b03) * d;
    o[4] = (a[6] * b08 - a[4] * b11 - a[7] * b07) * d;
    o[5] = (a[0] * b11 - a[2] * b08 + a[3] * b07) * d;
    o[6] = (a[14] * b02 - a[12] * b05 - a[15] * b01) * d;
    o[7] = (a[8] * b05 - a[10] * b02 + a[11] * b01) * d;
    o[8] = (a[4] * b10 - a[5] * b08 + a[7] * b06) * d;
    o[9] = (a[1] * b08 - a[0] * b10 - a[3] * b06) * d;
    o[10] = (a[12] * b04 - a[13] * b02 + a[15] * b00) * d;
    o[11] = (a[9] * b02 - a[8] * b04 - a[11] * b00) * d;
    o[12] = (a[5] * b07 - a[4] * b09 - a[6] * b06) * d;
    o[13] = (a[0] * b09 - a[1] * b07 + a[2] * b06) * d;
    o[14] = (a[13] * b01 - a[12] * b03 - a[14] * b00) * d;
    o[15] = (a[8] * b03 - a[9] * b01 + a[10] * b00) * d;
    return o;
  },
  apply: (m, v) =>
      [m[0] * v[0] + m[4] * v[1] + m[8] * v[2] + m[12],
       m[1] * v[0] + m[5] * v[1] + m[9] * v[2] + m[13],
       m[2] * v[0] + m[6] * v[1] + m[10] * v[2] + m[14],
],
};

function noiseTile(n = 512) {
  // a picture of four fields that repeat without a seam: soft clouds, other clouds, distance to scattered
  // points, a number for each point
  const out = new Uint8Array(n * n * 4), wrap = (x, m) => ((x % m) + m) % m;
  const field = (oct, base, seed) => {
    const f = new Float32Array(n * n);
    let amp = 1, sum = 0;
    for (let o = 0; o < oct; o++) {
      const c = base << o, g = new Float32Array(c * c);
      for (let i = 0; i < c * c; i++) g[i] = hash2(i + seed * 991, o * 77 + seed);
      for (let y = 0; y < n; y++) {
        const v = y / n * c, j = v | 0, b = v - j, t = b * b * (3 - 2 * b), j1 = (j + 1) % c;
        for (let x = 0; x < n; x++) {
          const u = x / n * c, i = u | 0, a = u - i, s = a * a * (3 - 2 * a), i1 = (i + 1) % c;
          f[y * n + x] +=
              amp * lerp(lerp(g[j * c + i], g[j * c + i1], s), lerp(g[j1 * c + i], g[j1 * c + i1], s), t);
        }
      }
      sum += amp;
      amp *= .52;
    }
    let lo = 9, hi = -9;
    for (const v of f) {
      lo = Math.min(lo, v);
      hi = Math.max(hi, v);
    }
    return f.map(v => (v - lo) / (hi - lo));
  };
  const A = field(6, 4, 1), B = field(6, 5, 2), c = 24, P = [];
  for (let i = 0; i < c * c; i++) P.push([hash2(i, 5), hash2(i, 6), hash2(i, 7)]);
  for (let y = 0; y < n; y++)
    for (let x = 0; x < n; x++) {
      const u = x / n * c, v = y / n * c, i = u | 0, j = v | 0;
      let d = 9, id = 0;
      for (let b = -1; b <= 1; b++)
        for (let a = -1; a <= 1; a++) {
          const p = P[wrap(j + b, c) * c + wrap(i + a, c)],
                q = (i + a + p[0] - u) ** 2 + (j + b + p[1] - v) ** 2;
          if (q < d) {
            d = q;
            id = p[2];
          }
        }
      const o = (y * n + x) * 4;
      out[o] = A[y * n + x] * 255;
      out[o + 1] = B[y * n + x] * 255;
      out[o + 2] = Math.min(1, Math.sqrt(d) * .8) * 255;
      out[o + 3] = id * 255;
    }
  return out;
}

// Shaders read this picture for sun patches, moss and grain. The ground reads it too, so that snow goes first
// exactly where the sun falls.
const TILE = {
  n: 512,
  data: null,
  soft: {}
};
const tile = () => TILE.data ||= noiseTile(TILE.n);

/** One channel of it at (u, v), as a shader sees it when softened over 2^lod points (whole numbers). */
function tileAt(c, u, v, lod = 0) {
  const T = TILE, f = T.soft[c * 8 + lod] ||= (() => {
                    if (!lod) {
                      const d = tile(), o = new Float32Array(T.n * T.n);
                      for (let i = 0; i < o.length; i++) o[i] = d[i * 4 + c] / 255;
                      return o;
                    }
                    tileAt(c, 0, 0, lod - 1);
                    const a = T.soft[c * 8 + lod - 1], n = T.n >> lod, o = new Float32Array(n * n);
                    for (let y = 0; y < n; y++)
                      for (let x = 0; x < n; x++)
                        o[y * n + x] = (a[y * 4 * n + x * 2] + a[y * 4 * n + x * 2 + 1] +
                                        a[(y * 2 + 1) * 2 * n + x * 2] + a[(y * 2 + 1) * 2 * n + x * 2 + 1]) /
                            4;
                    return o;
                  })();
  const n = T.n >> lod, m = n - 1, x = u * n - .5, y = v * n - .5, i = Math.floor(x), j = Math.floor(y),
        a = x - i, b = y - j, p = (j & m) * n, q = (j + 1 & m) * n;
  return (f[p + (i & m)] * (1 - a) + f[p + (i + 1 & m)] * a) * (1 - b) +
      (f[q + (i & m)] * (1 - a) + f[q + (i + 1 & m)] * a) * b;
}
