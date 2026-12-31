'use strict';
// Surfaces as rich as photographs, but made here when the page opens, so that nothing has to be sent:
// thousands of single leaves, needles and twigs are dropped on a square of soil and seen from above, and so
// are pebbles in trodden earth. Then the card works out slopes and how deep each nook lies. Every picture
// repeats without a seam. Two of each: colour with height, and slope (x, z), open sky, leaf or not.

const SCAN = {
  wide: .72,
  kinds: {litter: 0, earth: 1, rock: 2, bark: 3},
  size: {litter: 2048, earth: 2048, rock: 1024, bark: 1024},
  low: {litter: -5, earth: -5, rock: -8, bark: -9},
  high: {litter: 22, earth: 9, rock: 8, bark: 9}
};  // heights in millimetres

const BAKES = {
  base: [
    `
  out vec2 vT;
  void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vT = p;
    gl_Position = vec4(p * 2. - 1., 0, 1);
  }
`,
    `
  in vec2 vT;
  uniform sampler2D uNoise;
  uniform int uKind;
  layout(location = 0) out vec4 oC;
  layout(location = 1) out vec4 oH;
  vec4 n(vec2 u) {
    return texture(uNoise, u);
  }
  vec2 h2(vec2 c, float m) {
    c = mod(c, m);
    return fract(sin(vec2(dot(c, vec2(127.1, 311.7)), dot(c, vec2(269.5, 183.3)))) * 43758.5453);
  }  // stones that lie about: how high, a number for each, and how near its rim
  vec3 stones(vec2 u, float m, float many) {
    vec2 p = u * m, c = floor(p);
    vec3 best = vec3(0);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
      vec2 e = c + vec2(i, j), r = h2(e, m), s = h2(e + 17.3, m);
      if (s.x > many) continue;
      vec2 d = p - e - .5 - (r - .5) * .7;
      float a = r.x * 6.28, R = .20 + .30 * s.y * s.y;
      d = mat2(cos(a), sin(a), -sin(a), cos(a)) * d;
      d.x *= 1. + .7 * r.y;
      a = atan(d.y, d.x);
      R *= 1. + .10 * sin(a * 2. + r.y * 9.) + .07 * sin(a * 3. + s.y * 40.) + .04 * sin(a * 7. + r.x * 30.);
      float q = length(d) / R;
      if (q > 1.) continue;
      float h = (1. - pow(q, 2.6)) * (.55 + .45 * s.y);
      if (h > best.x) best = vec3(h, fract(r.x * 5.7 + s.y * 3.1), 1. - q);
    }
    return best;
  }
  void main() {
    vec2 u = vT;
    float h, leaf = 0.;
    vec3 c;
    vec4 a = n(u * 2.), b = n(u * 5. + .3), d = n(u * 13.), e = n(u * 31. + .7), f = n(u * 67.);
    if (uKind == 0) {
      h = (a.r - .5) * 6. + (b.g - .5) * 4. + (d.r - .5) * 2.;
      c = mix(vec3(.020, .013, .008), vec3(.075, .048, .029), d.g * .5 + e.r * .5);
    } else if (uKind == 1) {  // trodden earth: lumps, crumbs, and stones of four sizes pressed into it
      float lump = (a.r - .5) * 4.5 + (b.g - .5) * 3.2 + (d.r - .5) * 1.5 + (e.g - .5) * .9 + (f.r - .5) *
          .55;
      h = lump;
      float t = clamp(.5 + lump * .10, 0., 1.);
      c = mix(vec3(.052, .034, .021), vec3(.200, .142, .092), t * .45 + b.r * .30 + e.r * .25);
      c *= .80 + .40 * f.g;
      for (int k = 0; k < 4; k++) {
        float m = k == 0 ? 11. : k == 1 ? 27. : k == 2 ? 61. : 139.;
        vec3 s = stones(u + float(k) * .137, m, k == 0 ? .22 : k == 1 ? .30 : k == 2 ? .36 : .46);
        float y = lump * .55 + s.x * (k == 0 ? 11. : k == 1 ? 6.0 : k == 2 ? 3.0 : 1.5) -
            (k == 0 ? 4.6 : k == 1 ? 2.0 : .8) + (e.r - .5) * .7 * s.x;
        if (s.x > 0. && y > h) {
          float w = smoothstep(0., .9, y - h);
          h = y;
          vec3 g = mix(vec3(.165, .148, .128), vec3(.105, .100, .096), s.y);
          g = mix(g, vec3(.225, .160, .105), step(.72, s.y));
          g = mix(g, vec3(.30, .28, .25), step(.93, s.y));
          g *= .72 + .34 * d.g + .30 * f.g;
          c = mix(c, mix(c * .8, g, .72 + .28 * smoothstep(.1, .5, s.z)), w);
        }
      }
    } else if (uKind == 2) {  // weathered stone: broad planes, pits, seams, spots of lichen
      float seam = abs(a.r - .5) + (d.r - .5) * .05, s2 = abs(b.g - .52) + (e.r - .5) * .05;
      h = (a.g - .5) * 7. + (b.r - .5) * 5. + (d.g - .5) * 2.4 + (e.r - .5) * 1.4 + (f.r - .5) * .8 - 3.2 *
          smoothstep(.035, 0., seam) - 1.6 * smoothstep(.022, 0., s2) - 1.4 * smoothstep(.62, .75, e.g);
      c = mix(vec3(.090, .086, .080), vec3(.235, .222, .205), b.r * .4 + d.r * .35 + f.g * .25);
      c = mix(c, vec3(.17, .125, .085), smoothstep(.55, .8, a.g) * .5);
      c *= 1. - .55 * smoothstep(.05, 0., seam);
      float l = smoothstep(.63, .69, n(u * 3. + .1).g * .6 + d.g * .4);
      c = mix(c, mix(vec3(.30, .31, .24), vec3(.36, .29, .11), step(.6, a.r)), l * (.45 + .4 * e.r));
      h += l * .6;
    } else {  // bark: long plates between furrows, split across
      vec2 v = vec2(u.x * 9. + (n(vec2(u.x * 2., u.y * 2.)).r - .5) * 1.3, u.y * 2. + b.r * .15);
      float k = n(vec2(v.x, v.y) / vec2(1., 1.) * vec2(1., 1.)).r, r =
          abs(fract(v.x * .5 + (n(vec2(u.x * 3., u.y * 1. + .4)).g - .5) * 1.4) - .5) * 2.;
      float furrow = smoothstep(.10, .55, r + (d.r - .5) * .45), split =
          smoothstep(.02, .10, abs(n(vec2(u.x * 4., u.y * 7.)).g - .5) + (1. - furrow) * .2);
      h = -7. + 11. * furrow * (.75 + .25 * split) + (k - .5) * 3. + (n(vec2(u.x * 38., u.y * 6.)).r - .5) *
          2.6 + (e.r - .5) * 1.2;
      float t = clamp((h + 7.) / 14., 0., 1.);
      c = mix(vec3(.030, .022, .016), vec3(.190, .160, .130), t * .75 + d.g * .25);
      c = mix(c, vec3(.16, .175, .125), smoothstep(.60, .74, a.g * .6 + e.g * .4) * .5 * t);
    }
    oC = vec4(sqrt(c), leaf);
    oH = vec4(h, 0, 0, 1);
    gl_FragDepth = .5 - h / 80.;
  }
`
  ],
  piece: [
    `
  in vec3 aPos;
  in vec4 iA, iB, iC;
  uniform vec2 uOff;
  uniform float uWide;
  out vec2 vT, vQ;
  out float vH;
  flat out vec4 vC;
  void main() {
    // iA: place 0..1, height in mm, length in m   iB: yaw, tilt, tilt, sheet   iC: colour, 0 leaf 1 needle 2
    // twig
    float c = cos(iB.x), s = sin(iB.x), L = iA.w;
    vec3 p = aPos;
    vT = vec2((iB.w + clamp(p.x + .5, .01, .99)) * .25, clamp(p.z + .5, .01, .99));
    vQ = p.xz * 2.;
    if (iC.w < .5) {
      float bend = .25 + .5 * fract(iB.x * 7.1);
      p.y = bend * (p.x * p.x * 1.3 + p.z * p.z * 1.9 - .2) + iB.y * p.x + iB.z * p.z;
    } else {
      p.z *= iC.w < 1.5 ? .040 : .055;
      p.z += iB.y * (.25 - p.x * p.x) * .5;
      p.y = iB.z * p.x * .25;
    }
    p *= L;
    vec2 q = vec2(p.x * c + p.z * s, -p.x * s + p.z * c) / uWide + iA.xy + uOff;
    vH = iA.z + p.y * 1000.;
    vC = iC;
    gl_Position = vec4(q * 2. - 1., -vH / 40., 1.);
  }
`,
    `
  in vec2 vT, vQ;
  in float vH;
  flat in vec4 vC;
  uniform sampler2D uLeaf, uNoise;
  layout(location = 0) out vec4 oC;
  layout(location = 1) out vec4 oH;
  void main() {
    float h = vH;
    vec3 c = vC.rgb;
    if (vC.w < .5) {
      vec4 t = texture(uLeaf, vT);
      if (t.a < .5) discard;
      float l = dot(t.rgb, vec3(.4));
      c *= t.rgb * (.80 + .35 * texture(uNoise, vT * vec2(12., 3.)).r);
      h += (l - .8) * 1.1;
    } else {
      float r = 1. - vQ.y * vQ.y;
      h += sqrt(max(r, 0.)) * (vC.w < 1.5 ? .35 : 2.6);
      c *= (.55 + .45 * r) * (vC.w < 1.5 ? 1. : .6 + .8 * texture(uNoise, vec2(vQ.x * .7, vQ.y * .1 + vC.r *
          9.)).r);
    }
    oC = vec4(sqrt(c), vC.w < .5 ? 1. : .4);
    oH = vec4(h, 0, 0, 1);
  }
`
  ],
  finish: [
    null,
    `
  uniform sampler2D uC, uH;
  uniform float uStep, uLow, uHigh;
  uniform int uKind;
  layout(location = 0) out vec4 oA;
  layout(location = 1) out vec4 oB;
  int S;
  float at(ivec2 i) {
    return texelFetch(uH, (i + S) % S, 0).r;
  }
  void main() {
    S = textureSize(uH, 0).x;
    ivec2 p = ivec2(gl_FragCoord.xy);
    float h = at(p), a = at(p + ivec2(1, 0)) - h, b = h - at(p - ivec2(1, 0)), c = at(p + ivec2(0, 1)) - h,
        d = h - at(p - ivec2(0, 1));
    vec2 s = mix(vec2(a + b, c + d) * .5, vec2(abs(a) < abs(b) ? a : b, abs(c) < abs(d) ? c : d), .65) /
        uStep;
    float o = 0.;
    for (int i = 0; i < 40; i++) {
      float r = 1.5 + 30. * pow(float(i) / 40., 1.4), t = float(i) * 2.39996;
      float q = (at(p + ivec2(round(vec2(cos(t), sin(t)) * r))) - h) / (r * uStep);
      o += q > .10 ? q / sqrt(1. + q * q) - .08 : 0.;
    }
    o = clamp(1. - o / 40. * 1.55, 0., 1.);
    vec4 k = texelFetch(uC, p, 0);
    oA = vec4(k.rgb, clamp((h - uLow) / (uHigh - uLow), 0., 1.));
    oB = vec4(clamp(s * .25, -.5, .5) + .5, o, k.a);
  }
`
  ],
};
BAKES.finish[0] = BAKES.base[0];

/**
 * What lies on the soil in the picture of the forest floor (thick) or of the trodden way (a few old leaves,
 * half sunk).
 */
function scatter(thick) {
  const r = rng(thick ? 31 : 32), o = [], old = [
    0x8d6640, 0x7a563a, 0xa27a48, 0x634a38, 0x8a5838, 0x746644, 0x544436, 0x9c6c40, 0xb08c52, 0x6a503c,
    0x937648, 0x7c4c36
  ].map(lit);
  const put = (n, f) => {
    for (let k = 0; k < n; k++) f(k / n);
  }, needle = [.17, .105, .058];
  put(thick ? 5200 : 900, t => {
    const k = .35 + r() * 1.1;
    o.push(
        r(), r(), thick ? -3 + 14 * t + r() * 3 : -2.2 + r() * 3.4, .008 + r() * .020, r() * TAU,
        (r() - .5) * .9, (r() - .5) * .3, 0, needle[0] * k, needle[1] * k, needle[2] * k * (.7 + .6 * r()),
        1);
  });
  put(thick ? 5600 : 130, t => {
    const c = old[r() * old.length | 0], k = (thick ? .42 + .75 * t : .5) * (.7 + r() * .6),
          y = thick ? -2 + 15 * t + r() * 2.5 : -1.2 + r() * 2.2;
    o.push(
        r(), r(), y, .015 + r() * .024, r() * TAU, (r() - .5) * (thick ? .50 : .16),
        (r() - .5) * (thick ? .50 : .16), r() < .6 ? 0 : 1, c[0] * k, c[1] * k, c[2] * k, 0);
  });
  put(thick ? 110 : 26, t => {
    const k = .6 + r() * .8;
    o.push(
        r(), r(), thick ? 4 + 9 * t : -1.4, .03 + r() * .09, r() * TAU, (r() - .5) * .3, (r() - .5) * .08, 0,
        .115 * k, .082 * k, .058 * k, 2);
  });
  put(thick ? 1400 : 0, () => {
    const k = .5 + r();
    o.push(
        r(), r(), 8 + r() * 7, .010 + r() * .020, r() * TAU, (r() - .5) * .9, (r() - .5) * .3, 0, .22 * k,
        .14 * k, .075 * k, 1);
  });
  return new Float32Array(o);
}

/** Makes all of them. Gives { litter: [a, b], earth: [a, b], rock: [a, b], bark: [a, b] }. */
function makeScans(gl, noise, leaves, none, small) {
  const P = {}, out = {};
  for (const k in BAKES) P[k] = program(gl, 'bake ' + k, ...BAKES[k]);
  gl.disable(gl.BLEND);
  gl.disable(gl.CULL_FACE);
  gl.disable(gl.SAMPLE_ALPHA_TO_COVERAGE);
  gl.disable(gl.SCISSOR_TEST);
  const bind = (i, t) => {
    gl.activeTexture(gl.TEXTURE0 + i);
    gl.bindTexture(gl.TEXTURE_2D, t);
  }, join = (a, b) => {
    const f = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, f);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, a, 0);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT1, gl.TEXTURE_2D, b, 0);
    gl.drawBuffers([gl.COLOR_ATTACHMENT0, gl.COLOR_ATTACHMENT1]);
    return f;
  };
  const aniso = gl.getExtension('EXT_texture_filter_anisotropic');
  for (const name in SCAN.kinds) {
    const S = SCAN.size[name] >> (small ? 1 : 0),
          U8 = {internal: gl.RGBA8, format: gl.RGBA, type: gl.UNSIGNED_BYTE, wrap: gl.REPEAT};
    gl.activeTexture(gl.TEXTURE15);
    const col = texture(gl, S, S, {...U8, filter: gl.NEAREST}), high = texture(gl, S, S, {
                                                                  internal: gl.RGBA16F,
                                                                  format: gl.RGBA,
                                                                  type: gl.HALF_FLOAT,
                                                                  filter: gl.NEAREST,
                                                                  wrap: gl.REPEAT
                                                                });
    const fb = join(col, high), z = gl.createRenderbuffer();
    gl.bindRenderbuffer(gl.RENDERBUFFER, z);
    gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, S, S);
    gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, z);
    gl.viewport(0, 0, S, S);
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.depthFunc(gl.LEQUAL);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    bind(0, noise);
    bind(5, leaves);
    gl.useProgram(P.base.p);
    setAll(gl, P.base, {uNoise: 0, uKind: SCAN.kinds[name]});
    gl.bindVertexArray(none);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    if (name === 'litter' || name === 'earth') {
      const g = sheetModel(5, 4).upload(gl, scatter(name === 'litter'));
      gl.useProgram(P.piece.p);
      setAll(gl, P.piece, {uNoise: 0, uLeaf: 5, uWide: SCAN.wide});
      for (const x of [-1, 0, 1])
        for (const y of [-1, 0, 1]) {
          setAll(gl, P.piece, {uOff: [x, y]});
          draw(gl, g);
        }
      gl.deleteBuffer(g.vb);
      gl.deleteBuffer(g.ib);
      gl.deleteBuffer(g.inst);
      gl.deleteVertexArray(g.vao);
    }
    gl.activeTexture(gl.TEXTURE15);
    const a = texture(gl, S, S, {...U8, mips: true}), b = texture(gl, S, S, {...U8, mips: true}),
          to = join(a, b);
    gl.disable(gl.DEPTH_TEST);
    bind(8, col);
    bind(9, high);
    gl.useProgram(P.finish.p);
    setAll(gl, P.finish, {
      uC: 8,
      uH: 9,
      uStep: SCAN.wide * 1000 / S,
      uLow: SCAN.low[name],
      uHigh: SCAN.high[name],
      uKind: SCAN.kinds[name]
    });
    gl.bindVertexArray(none);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.bindVertexArray(null);
    gl.activeTexture(gl.TEXTURE15);
    for (const t of [a, b]) {
      gl.bindTexture(gl.TEXTURE_2D, t);
      gl.generateMipmap(gl.TEXTURE_2D);
      if (aniso)
        gl.texParameterf(
            gl.TEXTURE_2D, aniso.TEXTURE_MAX_ANISOTROPY_EXT,
            Math.min(8, gl.getParameter(aniso.MAX_TEXTURE_MAX_ANISOTROPY_EXT)));
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    for (const f of [fb, to]) gl.deleteFramebuffer(f);
    gl.deleteRenderbuffer(z);
    gl.deleteTexture(col);
    gl.deleteTexture(high);
    out[name] = [a, b];
  }
  for (const k in P) gl.deleteProgram(P[k].p);
  gl.enable(gl.DEPTH_TEST);
  gl.depthFunc(gl.LESS);
  return out;
}
