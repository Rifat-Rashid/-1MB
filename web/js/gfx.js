'use strict';
// Small helpers over WebGL2, and a builder for meshes made in code. Vertex: place 3, normal 3, colour 3,
// matter 4. matter = roughness, metalness, kind (see KIND), shade (0 dark corner .. 1 open)

const KIND = {
  plain: 0,
  paint: 1,
  glass: 2,
  rubber: 3,
  lamp: 4,
  tail: 5,
  wood: 6,
  cloth: 7,
  rock: 8,
  bark: 9,
  glow: 10,
  back: 11,
  dial: 12
};
const lin = hex => [16, 8, 0].map(s => {
  const v = ((hex >> s) & 255) / 255;
  return v <= .04045 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4;
});

/** Starts a program. The driver builds it on its own threads; `whole` then waits for it. */
function begin(gl, name, vs, fs) {
  const make = (type, src) => {
    const s = gl.createShader(type);
    gl.shaderSource(
        s,
        '#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler2DShadow;\n' +
            src);
    gl.compileShader(s);
    return [s, src];
  };
  const p = gl.createProgram(), parts = [make(gl.VERTEX_SHADER, vs), make(gl.FRAGMENT_SHADER, fs)];
  for (const [s] of parts) gl.attachShader(p, s);
  ['aPos', 'aNrm', 'aCol', 'aMat', 'iA', 'iB', 'iC'].forEach((n, i) => gl.bindAttribLocation(p, i, n));
  gl.linkProgram(p);
  return {p, parts, name};
}

function whole(gl, {p, parts, name}) {
  if (!gl.getProgramParameter(p, gl.LINK_STATUS) && !gl.isContextLost()) {
    for (const [s, src] of parts)
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) {
        const log = gl.getShaderInfoLog(s), at = +(/0:(\d+)/.exec(log) || [])[1] - 5, lines = src.split('\n');
        throw Error(`shader ${name}: ${log}\n${lines.slice(Math.max(0, at - 1), at + 2).join('\n')}`);
      }
    throw Error(`link ${name}: ${gl.getProgramInfoLog(p)}`);
  }
  const u = {}, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
  for (let i = 0; i < n; i++) {
    const a = gl.getActiveUniform(p, i);
    u[a.name.replace('[0]', '')] = {at: gl.getUniformLocation(p, a.name), type: a.type};
  }
  for (const [s] of parts) gl.deleteShader(s);
  return {p, u, name};
}

const program = (gl, name, vs, fs) => whole(gl, begin(gl, name, vs, fs));

/** Sets whatever of `values` the program knows. */
function setAll(gl, prog, values) {
  for (const k in values) {
    const u = prog.u[k];
    if (!u) continue;
    const v = values[k];
    if (typeof v !== 'object') {
      if (u.was === v) continue;
      u.was = v;
    }
    switch (u.type) {
      case gl.FLOAT:
        if (v.length)
          gl.uniform1fv(u.at, v);
        else
          gl.uniform1f(u.at, v);
        break;
      case gl.FLOAT_VEC2:
        gl.uniform2fv(u.at, v);
        break;
      case gl.FLOAT_VEC3:
        gl.uniform3fv(u.at, v);
        break;
      case gl.FLOAT_VEC4:
        gl.uniform4fv(u.at, v);
        break;
      case gl.FLOAT_MAT4:
        gl.uniformMatrix4fv(u.at, false, v);
        break;
      default:
        gl.uniform1i(u.at, v);
    }
  }
}

function texture(
    gl, w, h,
    {internal, format, type, data = null, filter = gl.LINEAR, wrap = gl.CLAMP_TO_EDGE, mips = false}) {
  const t = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, t);
  gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
  gl.texImage2D(gl.TEXTURE_2D, 0, internal, w, h, 0, format, type, data);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, mips ? gl.LINEAR_MIPMAP_LINEAR : filter);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wrap);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wrap);
  if (mips) gl.generateMipmap(gl.TEXTURE_2D);
  return t;
}

class Mesh {
  constructor() {
    this.v = [];
    this.i = [];
    this.c = [.5, .5, .5];
    this.m = [.6, 0, 0, 1];
    this.n = 0;
  }

  ink(hex, rough = .6, metal = 0, kind = 0, shade = 1) {
    this.c = Array.isArray(hex) ? hex : lin(hex);
    this.m = [rough, metal, kind, shade];
    return this;
  }

  put(p, n) {
    this.v.push(p[0], p[1], p[2], n[0], n[1], n[2], ...this.c, ...this.m);
    return this.n++;
  }

  tri(a, b, c) {
    this.i.push(a, b, c);
  }

  quad(a, b, c, d) {
    this.i.push(a, b, c, a, c, d);
  }

  /** A box with rounded edges. */
  box(cx, cy, cz, hx, hy, hz, r = .001) {
    const h = [hx, hy, hz];
    r = Math.min(r, hx, hy, hz);
    const c = [cx, cy, cz];
    for (let a = 0; a < 3; a++)
      for (const s of [-1, 1]) {
        const b = (a + 1) % 3, d = (a + 2) % 3,
              row = k => [-h[k], -h[k] + r * .42, -h[k] + r, h[k] - r, h[k] - r * .42, h[k]], U = row(b),
              V = row(d), id = [];
        for (const u of U)
          for (const v of V) {
            const p = [];
            p[a] = s * h[a];
            p[b] = u;
            p[d] = v;
            const q = p.map((x, k) => clamp(x, -h[k] + r, h[k] - r)), n = vec.norm(vec.sub(p, q));
            id.push(this.put(p.map((x, k) => c[k] + q[k] + n[k] * r), n));
          }
        for (let i = 0; i < 5; i++)
          for (let j = 0; j < 5; j++) {
            const o = i * 6 + j;
            if (s > 0)
              this.quad(id[o], id[o + 6], id[o + 7], id[o + 1]);
            else
              this.quad(id[o], id[o + 1], id[o + 7], id[o + 6]);
          }
      }
    return this;
  }

  /** A pipe along points. r: a number or t => radius. */
  tube(pts, r, seg = 8, caps = true) {
    const R = typeof r === 'function' ? r : () => r, n = pts.length;
    let up = null, before = null;
    const rings = [];
    for (let i = 0; i < n; i++) {
      const t = vec.norm(vec.sub(pts[Math.min(n - 1, i + 1)], pts[Math.max(0, i - 1)]));
      up = up ? vec.norm(vec.sub(up, vec.mul(t, vec.dot(up, t)))) :
                vec.norm(vec.cross(t, Math.abs(t[1]) < .9 ? [0, 1, 0] : [1, 0, 0]));
      const side = vec.cross(t, up), rad = R(i / (n - 1)), ring = [];
      for (let k = 0; k <= seg; k++) {
        const a = k / seg * TAU, d = vec.add(vec.mul(up, Math.cos(a)), vec.mul(side, Math.sin(a)));
        ring.push(this.put(vec.mad(pts[i], d, rad), d));
      }
      if (before)
        for (let k = 0; k < seg; k++) this.quad(before[k], ring[k], ring[k + 1], before[k + 1]);
      before = ring;
      rings.push([pts[i], t, ring]);
    }
    if (caps)
      for (const [e, s] of [[0, -1], [n - 1, 1]]) {
        const [p, t, ring] = rings[e], d = vec.mul(t, s), m = this.put(p, d),
                     o = ring.map(k => this.put(this.v.slice(k * 13, k * 13 + 3), d));
        for (let k = 0; k < seg; k++)
          if (s > 0)
            this.tri(m, o[k], o[k + 1]);
          else
            this.tri(m, o[k + 1], o[k]);
      }
    return this;
  }

  rod(a, b, r, seg = 10) {
    return this.tube([a, b], r, seg);
  }

  /** Turned round z: profile of [radius, z], from one end to the other. */
  lathe(profile, seg = 24, at = [0, 0, 0], crease = .72) {
    const n = profile.length, edge = i => {
      const a = profile[i], b = profile[i + 1], d = [b[1] - a[1], -(b[0] - a[0])], l = Math.hypot(...d) || 1;
      return [d[0] / l, d[1] / l];
    };
    for (let i = 0; i < n - 1; i++) {
      const e = edge(i), p = i ? edge(i - 1) : e, q = i < n - 2 ? edge(i + 1) : e,
            mix = o => (o[0] * e[0] + o[1] * e[1] > crease ? [(o[0] + e[0]) / 2, (o[1] + e[1]) / 2] : e),
            A = mix(p), B = mix(q), id = [];
      for (let k = 0; k <= seg; k++) {
        const a = k / seg * TAU, c = Math.cos(a), s = Math.sin(a);
        for (const [pt, nn] of [[profile[i], A], [profile[i + 1], B]])
          id.push(this.put(
              [at[0] + pt[0] * c, at[1] + pt[0] * s, at[2] + pt[1]],
              vec.norm([nn[0] * c, nn[0] * s, nn[1]])));
      }
      for (let k = 0; k < seg; k++) this.quad(id[k * 2], id[k * 2 + 2], id[k * 2 + 3], id[k * 2 + 1]);
    }
    return this;
  }

  /** A flat outline (x, y; counter-clockwise seen from +z) given thickness from z0 to z1, with a bevel. */
  slab(poly, z0, z1, bevel = .001) {
    const n = poly.length, E = poly.map((p, i) => {
      const q = poly[(i + 1) % n], l = Math.hypot(q[0] - p[0], q[1] - p[1]) || 1;
      return [(q[1] - p[1]) / l, -(q[0] - p[0]) / l];
    });
    const inner = poly.map((p, i) => {
      const a = E[(i + n - 1) % n], b = E[i], k = bevel / Math.max(.35, 1 + a[0] * b[0] + a[1] * b[1]);
      return [p[0] - (a[0] + b[0]) * k, p[1] - (a[1] + b[1]) * k];
    });
    for (let i = 0; i < n; i++) {
      const j = (i + 1) % n, e = E[i],
            soft = o =>
                (o[0] * e[0] + o[1] * e[1] > .8 ? vec.norm([o[0] + e[0], o[1] + e[1], 0]) : [e[0], e[1], 0]),
            A = soft(E[(i + n - 1) % n]), B = soft(E[j]);
      const strip = (pa, pb, za, qa, qb, zb, na, nb) => {
        const a = this.put([...pa, za], na[0]), b = this.put([...pb, za], nb[0]),
              c = this.put([...qb, zb], nb[1]), d = this.put([...qa, zb], na[1]);
        this.quad(a, b, c, d);
      };
      const t = (N, s) => vec.norm([N[0], N[1], s]);
      strip(poly[i], poly[j], z0 + bevel, poly[i], poly[j], z1 - bevel, [A, A], [B, B]);
      strip(poly[i], poly[j], z1 - bevel, inner[i], inner[j], z1, [A, t(A, 1.4)], [B, t(B, 1.4)]);
      strip(inner[i], inner[j], z0, poly[i], poly[j], z0 + bevel, [t(A, -1.4), A], [t(B, -1.4), B]);
    }
    const tris = earcut_(inner);
    for (const [z, s] of [[z1, 1], [z0, -1]]) {
      const id = inner.map(p => this.put([p[0], p[1], z], [0, 0, s]));
      for (const [a, b, c] of tris)
        if (s > 0)
          this.tri(id[a], id[b], id[c]);
        else
          this.tri(id[a], id[c], id[b]);
    }
    return this;
  }

  /** A ball, or an egg. */
  ball(c, rx, ry = rx, rz = rx, seg = 14) {
    const id = [];
    for (let j = 0; j <= seg / 2; j++)
      for (let i = 0; i <= seg; i++) {
        const a = j / (seg / 2) * Math.PI, b = i / seg * TAU,
              d = [Math.sin(a) * Math.cos(b), Math.cos(a), Math.sin(a) * Math.sin(b)];
        id.push(this.put(
            [c[0] + d[0] * rx, c[1] + d[1] * ry, c[2] + d[2] * rz],
            vec.norm([d[0] / rx, d[1] / ry, d[2] / rz])));
      }
    for (let j = 0; j < seg / 2; j++)
      for (let i = 0; i < seg; i++) {
        const o = j * (seg + 1) + i;
        this.quad(id[o], id[o + 1], id[o + seg + 2], id[o + seg + 1]);
      }
    return this;
  }

  /** Bends everything added since vertex `from`. */
  bend(from, f) {
    for (let k = from; k < this.n; k++) {
      const o = k * 13, p = f([this.v[o], this.v[o + 1], this.v[o + 2]]);
      this.v[o] = p[0];
      this.v[o + 1] = p[1];
      this.v[o + 2] = p[2];
    }
    return this;
  }

  /** Moves everything since `from` by a matrix. */
  place(from, m) {
    for (let k = from; k < this.n; k++) {
      const o = k * 13, p = mat.apply(m, this.v.slice(o, o + 3)), z = mat.apply(m, [0, 0, 0]),
            n = vec.norm(vec.sub(mat.apply(m, this.v.slice(o + 3, o + 6)), z));
      for (let a = 0; a < 3; a++) {
        this.v[o + a] = p[a];
        this.v[o + 3 + a] = n[a];
      }
    }
    return this;
  }

  /** Smooth normals from the faces, for shapes that were pushed about. Same places share one. */
  round() {
    const N = new Map(), key = k => [0, 1, 2].map(a => Math.round(this.v[k * 13 + a] * 2e5)).join();
    const at = k => [this.v[k * 13], this.v[k * 13 + 1], this.v[k * 13 + 2]];
    for (let t = 0; t < this.i.length; t += 3) {
      const [a, b, c] = [0, 1, 2].map(k => this.i[t + k]),
                   n = vec.cross(vec.sub(at(b), at(a)), vec.sub(at(c), at(a)));
      for (const k of [a, b, c]) {
        const s = key(k), o = N.get(s) || [0, 0, 0];
        N.set(s, vec.add(o, n));
      }
    }
    let sum = 0;
    const mid = [0, 1, 2].map(a => {
      let t = 0;
      for (let k = 0; k < this.n; k++) t += this.v[k * 13 + a];
      return t / this.n;
    }),
          all = [];
    for (let k = 0; k < this.n; k++) {
      const n = vec.norm(N.get(key(k)) || [0, 1, 0]);
      all.push(n);
      sum += vec.dot(n, vec.sub(at(k), mid));
    }
    const s = sum < 0 ? -1 : 1;  // outward, whichever way the faces were wound
    all.forEach((n, k) => {
      for (let a = 0; a < 3; a++) this.v[k * 13 + 3 + a] = n[a] * s;
    });
    return this;
  }

  upload(gl, instances = null) {
    const vao = gl.createVertexArray(), vb = gl.createBuffer(), ib = gl.createBuffer();
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, vb);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(this.v), gl.STATIC_DRAW);
    [[3, 0], [3, 12], [3, 24], [4, 36]].forEach(([n, o], i) => {
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i, n, gl.FLOAT, false, 52, o);
    });
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint32Array(this.i), gl.STATIC_DRAW);
    const g = {vao, vb, ib, count: this.i.length, many: 0};
    if (instances) attachInstances(gl, g, instances);
    gl.bindVertexArray(null);
    this.v = this.i = null;
    return g;
  }
}

/** Twelve numbers a copy: iA, iB, iC. */
function attachInstances(gl, g, data) {
  gl.bindVertexArray(g.vao);
  g.inst = g.inst || gl.createBuffer();
  gl.bindBuffer(gl.ARRAY_BUFFER, g.inst);
  gl.bufferData(
      gl.ARRAY_BUFFER, data instanceof Float32Array ? data : new Float32Array(data), gl.DYNAMIC_DRAW);
  for (let i = 0; i < 3; i++) {
    gl.enableVertexAttribArray(4 + i);
    gl.vertexAttribPointer(4 + i, 4, gl.FLOAT, false, 48, i * 16);
    gl.vertexAttribDivisor(4 + i, 1);
  }
  g.many = data.length / 12;
  gl.bindVertexArray(null);
}

function draw(gl, g, mode = gl.TRIANGLES) {
  gl.bindVertexArray(g.vao);
  if (g.many)
    gl.drawElementsInstanced(mode, g.count, gl.UNSIGNED_INT, 0, g.many);
  else
    gl.drawElements(mode, g.count, gl.UNSIGNED_INT, 0);
}

/** Copies `from` to `from + many` only: the instance numbers are read from further on. */
function drawSome(gl, g, from, many) {
  if (many <= 0) return;
  gl.bindVertexArray(g.vao);
  gl.bindBuffer(gl.ARRAY_BUFFER, g.inst);
  for (let i = 0; i < 3; i++) gl.vertexAttribPointer(4 + i, 4, gl.FLOAT, false, 48, from * 48 + i * 16);
  gl.drawElementsInstanced(gl.TRIANGLES, g.count, gl.UNSIGNED_INT, 0, many);
}

/** Several lists of numbers as one. */
function join(lists) {
  let n = 0;
  for (const l of lists) n += l.length;
  const o = new Float32Array(n);
  n = 0;
  for (const l of lists) {
    o.set(l, n);
    n += l.length;
  }
  return o;
}

/**
 * Draws the columns of a sheet of ground that lie between two places along the trail. xs: where each column
 * starts, at: how many indices come before it.
 */
function drawColumns(gl, g, x0, x1) {
  const {xs, at} = g, n = at.length - 1;
  let a = 0, b = n;
  while (a < n && xs[a + 1] < x0) a++;
  while (b > a && xs[b - 1] > x1) b--;
  if (at[b] > at[a]) {
    gl.bindVertexArray(g.vao);
    gl.drawElements(gl.TRIANGLES, at[b] - at[a], gl.UNSIGNED_INT, at[a] * 4);
  }
}

/**
 * Many copies of one thing in up to three degrees of detail. `pick` finds those an eye can see and sorts
 * them by how large they look, so the card is only given what shows.
 */
class Herd {
  /**
   * d: twelve numbers a copy. size: copy => how large it is, metres. steps: size over distance above which
   * the next finer mesh is taken. thin: leave out every other of the farthest.
   */
  constructor(gl, meshes, d, size, steps, thin = false) {
    this.gl = gl;
    this.steps = steps;
    this.thin = thin;
    this.how = size;
    this.size = new Float32Array(0);
    this.levels = meshes.map(m => {
      const g = m.upload(gl, new Float32Array(12));
      g.many = 0;
      return g;
    });
    this.out = [];
    this.set(d);
  }

  /** Other copies from now on. */
  set(d) {
    this.d = d instanceof Float32Array ? d : Float32Array.from(d);
    const n = this.n = d.length / 12;
    if (this.size.length < n) {
      this.size = new Float32Array(n * 1.3 | 0);
      this.out = this.levels.map(() => new Float32Array(this.size.length * 12));
    }
    for (let i = 0; i < n; i++) this.size[i] = this.how(this.d, i * 12);
  }

  pick(see, reach, edge) {
    const {d, size, steps, out, thin} = this, L = out.length, n = new Int32Array(L), {x, z, fx, fz, t} = see,
                                slope = Math.sqrt(1 + t * t);
    for (let i = 0; i < this.n; i++) {
      const o = i * 12, X = d[o];
      if (X < edge[0] || X > edge[1]) continue;
      const a = X - x, b = d[o + 2] - z, s = size[i], ahead = a * fx + b * fz, r = s * 1.6 + .3;
      if (ahead < -r || Math.abs(b * fx - a * fz) > ahead * t + r * slope) continue;
      const far = Math.hypot(a, b);
      if (far > reach) continue;
      const k = s / Math.max(far, .05);
      let l = 0;
      while (l < L - 1 && k < steps[l]) l++;
      if (thin && l === 2 && i & 1) continue;
      out[l].set(d.subarray(o, o + 12), n[l]++ * 12);
    }
    this.levels.forEach((g, l) => { attachInstances(this.gl, g, out[l].subarray(0, n[l] * 12)); });
  }

  draw(most = 9) {
    for (const g of this.levels.slice(0, most))
      if (g.many) draw(this.gl, g);
  }
}

function earcut_(p) {
  const id = p.map((_, i) => i), out = [],
        area = (a, b, c) =>
            (p[b][0] - p[a][0]) * (p[c][1] - p[a][1]) - (p[b][1] - p[a][1]) * (p[c][0] - p[a][0]);
  let guard = 9999;
  while (id.length > 3 && guard--) {
    let cut = false;
    for (let i = 0; i < id.length; i++) {
      const a = id[(i + id.length - 1) % id.length], b = id[i], c = id[(i + 1) % id.length];
      if (area(a, b, c) <= 1e-12) continue;
      if (id.some(
              k => k !== a && k !== b && k !== c && area(a, b, k) >= 0 && area(b, c, k) >= 0 &&
                  area(c, a, k) >= 0))
        continue;
      out.push([a, b, c]);
      id.splice(i, 1);
      cut = true;
      break;
    }
    if (!cut) id.splice(0, 1);
  }
  if (id.length === 3) out.push([id[0], id[1], id[2]]);
  return out;
}
