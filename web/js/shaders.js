'use strict';
// All GLSL. Light is linear; the last pass (POST) turns it into what a screen shows.

const G_SKY = `
  uniform vec3 uEye;
  uniform float uTime;
  uniform vec3 uSun, uSunCol, uSkyTop, uSkyLow, uWood, uFloor, uFogCol;
  uniform float uFog;
  uniform float uRain, uSlush, uIce, uSkim, uIceSnow, uWind, uFlash;
  uniform sampler2D uNoise;
  // the wood all round, as a mirror or a wall would see it. rough 0 sharp .. 1 even light
  vec3 env(vec3 d, float rough, float along) {  // along: moves the trees round, for things that pass them by
    float y = d.y, b = mix(.06, .55, rough), az = atan(d.z, d.x) * .15915, lod = 1. + rough * 6.;
    float n = textureLod(uNoise, vec2(az * 5. + along, y * .9 + .2), lod).r, t =
        textureLod(uNoise, vec2(az * 14. + along * 2.8, .31), lod).g;
    vec3 sky = mix(uSkyLow, uSkyTop, clamp(y * 1.2, 0., 1.)) * (1. + uFlash * 2.5);
    vec3 wood = uWood * (.55 + .9 * t + .5 * n);
    float gap = smoothstep(.50 - b * .3, .60 + b * .3, n + y * .55 - .12);
    vec3 c = mix(wood, sky, gap * smoothstep(-.02, .22 + b, y));
    c = mix(c, uFloor * (.8 + .4 * n), 1. - smoothstep(-.10 - b * .6, .06 + b * .4, y));
    float s = max(dot(d, uSun), 0.);
    c += uSunCol * (pow(s, mix(900., 6., sqrt(rough))) * mix(5., .10, sqrt(rough)));
    return c;
  }
  vec3 env(vec3 d, float rough) {
    return env(d, rough, 0.);
  }
  vec3 haze(vec3 c, vec3 P) {
    vec3 v = P - uEye;
    float d = length(v);
    vec3 dir = v / d;
    float f = 1. - exp(-d * uFog * (1. + .5 * exp(-max(P.y, 0.) * 3.)));
    return mix(c, uFogCol * (1. + uFlash) + uSunCol * .10 * pow(max(dot(dir, uSun), 0.), 5.), f);
  }  // light that comes through the crowns
  float dapple(vec3 p) {
    vec2 q = p.xz - uSun.xz / uSun.y * p.y;
    vec2 w = vec2(sin(uTime * .5), cos(uTime * .37)) * .006 * uWind;
    float n = textureLod(uNoise, q * .10 + .13, 1.5).r * .6 + textureLod(uNoise, q * .33 + w, 1.).g * .4;
    return .05 + .95 * smoothstep(.43, .55, n);
  }
  float ign(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715))));
  }
  float h1(float n) {
    return fract(sin(n * 12.9898) * 43758.5453);
  }
  vec2 h2(vec2 p) {
    return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
  }
`;

const G_LIT = `
  uniform sampler2DShadow uShadow;
  uniform mat4 uShadowM;
  uniform vec3 uLampA, uLampB, uLampD;
  uniform float uLamp;
  uniform vec4 uLantern;
  uniform vec3 uTailA, uTailB, uTailD;
  uniform vec2 uTail;  // the lamps behind: red ones, white ones for going back
  uniform sampler2D uSpan;
  // the nearest and the farthest depth of the shadow map all round a spot, 16 bits each: it settles most
  // pixels in one look
  float shade(vec3 P, vec3 N) {
    if (uSunCol.r < .03) return 1.;  // no sun to speak of, no shadows
    vec4 s = uShadowM * vec4(P + N * .0022, 1.);
    vec3 q = s.xyz;
    if (any(lessThan(q, vec3(0))) || any(greaterThan(q, vec3(1)))) return 1.;
    {
      vec4 m = floor(texelFetch(uSpan, ivec2(min(q.xy * 256., 255.)), 0) * 255. + .5);
      float z = (q.z - .0004) * 65535.;
      if (z <= m.r * 256. + m.g) return 1.;
      if (z > m.b * 256. + m.a) return 0.;
    }
    float a = ign(gl_FragCoord.xy) * 6.2832, r = 0.;
    for (int i = 0; i < 10; i++) {
      float k = (float(i) + .5) / 10., t = a + float(i) * 2.39996;
      r += textureLod(uShadow, vec3(q.xy + vec2(cos(t), sin(t)) * sqrt(k) * .0016, q.z - .0004), 0.);
    }
    return r * .1;
  }
  float ggx(float nh, float r) {
    float a = r * r, a2 = a * a, d = nh * nh * (a2 - 1.) + 1.;
    return a2 / (d * d + 1e-6);
  }
  vec3 glare(vec3 N, vec3 V, vec3 L, float rough, vec3 F0) {  // specular of one lamp, already times n.l
    vec3 H = normalize(V + L);
    float nl = max(dot(N, L), 0.), nv = max(dot(N, V), .05), k = (rough + 1.) * (rough + 1.) * .125;
    vec3 F = F0 + (1. - F0) * pow(1. - max(dot(V, H), 0.), 5.);
    return F * ggx(max(dot(N, H), 0.), rough) * .25 / ((nl * (1. - k) + k) * (nv * (1. - k) + k)) * nl;
  }
  vec3 lamps(vec3 P, vec3 N, vec3 V, vec3 alb, float rough, vec3 F0) {
    vec3 o = vec3(0);
    if (uLamp > .01) for (int i = 0; i < 2; i++) {
      vec3 l = (i == 0 ? uLampA : uLampB) - P;
      float d2 = dot(l, l), d = sqrt(d2);
      l /= d;
      float c = dot(-l, uLampD), k = smoothstep(.80, .97, c) * uLamp / (.10 + d2 * 2.2);
      if (k > .001) o += k * vec3(1., .82, .55) * (alb * max(dot(N, l), 0.) + glare(N, V, l, max(rough, .15),
          F0));
    }
    if (uTail.x + uTail.y > .004) for (int i = 0; i < 2; i++) {
      vec3 l = (i == 0 ? uTailA : uTailB) - P;
      float d2 = dot(l, l);
      if (d2 > 4.) continue;
      l /= sqrt(d2) + 1e-5;
      float c = dot(-l, uTailD);
      vec3 k = (vec3(1., .045, .02) * uTail.x * smoothstep(-.05, .75, c) + vec3(1., .93, .80) * uTail.y *
          smoothstep(.25, .90, c)) / (.022 + d2 * 3.4) * smoothstep(4., 2., d2);
      if (k.r > .001) o += k * (alb * max(dot(N, l), 0.) + glare(N, V, l, max(rough, .15), F0));
    }
    {
      vec3 l = uLantern.xyz - P;
      float d2 = dot(l, l);
      l /= sqrt(d2) + 1e-5;
      float k = uLantern.w / (.002 + d2 * 6.);
      if (k > .002) o += k * vec3(1., .58, .22) * alb * (max(dot(N, l), 0.) * .8 + .2);
    }
    return o;
  }
  vec3 light(vec3 P, vec3 N, vec3 V, vec3 alb, float rough, float metal, float ao, float coat, float sh) {
    // sh: how much of the sun gets here
    float nl = max(dot(N, uSun), 0.), nv = max(dot(N, V), .02);
    vec3 F0 = mix(vec3(.04), alb, metal), dif = alb * (1. - metal), R = reflect(-V, N);
    vec3 up = mix(uSkyLow, uSkyTop, .55), side = uWood * 1.4 + uSkyLow * .22, irr =
        mix(mix(uFloor * .8, side, smoothstep(-1., .1, N.y)), up, smoothstep(-.1, 1., N.y)) *
        (1. + uFlash * 2.5);
    vec3 c = dif * (uSunCol * nl * sh + irr * ao) + uSunCol * sh * glare(N, V, uSun, max(rough, .09), F0);
    vec4 r = rough * vec4(-1., -.0275, -.572, .022) + vec4(1., .0425, 1.04, -.04);
    float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
    vec2 ab = vec2(-1.04, 1.04) * a + r.zw;
    float so = clamp(pow(nv + ao, rough * 8. + 1.) - 1. + ao, 0., 1.);
    c += env(R, rough) * (F0 * ab.x + ab.y) * so;
    if (coat > 0.) {
      float F = (.04 + .96 * pow(1. - nv, 5.)) * coat;
      c = c * (1. - F) + (env(R, .06) * F * so + uSunCol * sh * glare(N, V, uSun, .10, vec3(.04)) * coat);
    }
    return c + lamps(P, N, V, alb, rough, F0);
  }
  vec3 light(vec3 P, vec3 N, vec3 V, vec3 alb, float rough, float metal, float ao, float coat) {
    return light(P, N, V, alb, rough, metal, ao, coat, dot(N, uSun) > 0. ? shade(P, N) * dapple(P) : 0.);
  }
  vec3 bump(vec3 N, vec3 P, float h) {
    vec3 a = dFdx(P), b = dFdy(P), r1 = cross(b, N), r2 = cross(N, a);
    float d = dot(a, r1);
    vec3 g = sign(d) * (dFdx(h) * r1 + dFdy(h) * r2);
    return normalize(abs(d) * N - g + 1e-12);
  }
  // rings that raindrops leave on still water: slope in x and z. Worked out once a picture on a small tile
  // (see drops), and read from there
  uniform sampler2D uRings;
  vec2 rings(vec2 p, float t) {
    return uRain > .001 ? texture(uRings, p * 1.625).rg + texture(uRings, p * 2.3125 + .37).ba : vec2(0);
  }
`;

const G_GRID = `
  uniform vec4 uBend;
  float middle(float x) {
    return smoothstep(.2, 6., abs(x)) * (1.15 * sin(x * .30 + uBend.x + .6 * sin(x * .11 + uBend.w)) +
        (.52 + .33 * sin(x * .21 + uBend.w * 1.7)) * sin(x * .74 + uBend.y + .8 * sin(x * .17 + uBend.z)) +
        .06 * sin(x * 1.7 + uBend.z));
  }  // where the middle of the way runs (World: middle)
  uniform sampler2D uGround, uSolid, uSkin, uKinds;
  uniform vec4 uGrid;
  uniform float uCell, uRing;
  // uGrid: x0, z0, wide, deep (points). The grid moves along the trail, but what is in the pictures stays:
  // they go round, and uRing tells at which column the grid starts now
#ifdef ONE_LANE
  vec3 lane_;
  float way_(float x) {
    return lane_.y + lane_.z * (x - lane_.x);
  }  // for one dot of ground: all it asks lies within a hand's breadth, where the way is straight enough
#else
#define way_ middle
#endif
  vec2 cells(vec2 xz) {
    return vec2(xz.x - uGrid.x, xz.y - uGrid.y - way_(xz.x)) / uCell;
  }  // the grid is laid along the way, each column shifted by middle()
  vec4 fetch(sampler2D t, vec2 xz) {
    vec2 uv = cells(xz);
#ifdef FLOAT_LINEAR
    return textureLod(t, (clamp(uv, vec2(0), uGrid.zw - 1.) + vec2(uRing + .5, .5)) / uGrid.zw, 0.);
#else
    uv = clamp(uv, vec2(0), uGrid.zw - 1.001);
    ivec2 i = ivec2(uv);
    vec2 f = uv - vec2(i);
    ivec2 w = ivec2(uGrid.z, 1e6), a = i + ivec2(uRing, 0), b = (a + ivec2(1, 0)) % w;
    a = a % w;
    ivec2 up = ivec2(0, 1);
    return mix(mix(texelFetch(t, a, 0), texelFetch(t, b, 0), f.x), mix(texelFetch(t, a + up, 0),
        texelFetch(t, b + up, 0), f.x), f.y);
#endif
  }
  vec4 ground(vec2 xz) {
    return fetch(uGround, xz);
  }  // soil height, mud, snow rolled flat, driven on
  vec4 skin(vec2 xz) {
    return textureLod(uSkin, (clamp(cells(xz), vec2(0), uGrid.zw - 1.) + vec2(uRing + .5, .5)) / uGrid.zw,
        0.);
  }  // what lies on the soil: how high, how wet, how rolled, and how deep the water stands (below 0: dry)
  vec4 kind(float soggy, float sunny) {
    return textureLod(uKinds, (clamp(vec2(soggy, sunny), 0., 1.) * 15. + .5) / 16., 0.);
  }  // what the weather has done to one kind of place: snow, wet, slush, room
  bool onGrid(vec2 xz) {
    vec2 q = cells(xz);
    return q.x > 1. && q.y > 1. && q.x < uGrid.z - 2. && q.y < uGrid.w - 2.;
  }
  float solid(vec2 xz) {
    ivec2 i = clamp(ivec2(cells(xz) + .5), ivec2(0), ivec2(uGrid.zw) - 1);
    i.x = (i.x + int(uRing)) % int(uGrid.z);
    return texelFetch(uSolid, i, 0).r;
  }
`;

// what has no cell of its own: far land, stones, trees, plants
const G_SCAN = `
  uniform sampler2D uLitter, uLitterB, uEarth, uEarthB, uSky;
  const mat2 TURN = mat2(.81, .59, -.59, .81);
  // one of the surfaces from scans.js, laid twice at different angles so that it never seems to repeat. a:
  // colour, height. b: slope in x and z, open sky, leaf
  // The first picture tells which of the two layings shows; the second is then read only where it counts
  float lay(sampler2D A, vec2 q, vec4 dq, float k, out vec4 a) {
    vec2 u = q * 1.3889;
    vec4 d = dq * 1.3889;
    a = textureGrad(A, u, d.xy, d.zw);
    vec4 a2 = textureGrad(A, TURN * u * .87 + .37, TURN * d.xy * .87, TURN * d.zw * .87);
    k = smoothstep(.35, .65, k + (a2.a - a.a) * .8);
    a = mix(a, a2, k);
    a.rgb *= a.rgb;
    return k;
  }
  vec4 relief(sampler2D B, vec2 q, vec4 dq, float k) {
    vec2 u = q * 1.3889;
    vec4 d = dq * 1.3889, b = vec4(0), b2 = b;
    if (k < 1.) {
      b = textureGrad(B, u, d.xy, d.zw);
      b.xy = (b.xy - .5) * 4.;
    }
    if (k > 0.) {
      b2 = textureGrad(B, TURN * u * .87 + .37, TURN * d.xy * .87, TURN * d.zw * .87);
      b2.xy = ((b2.xy - .5) * 4.) * TURN;
    }
    return mix(b, b2, k);
  }
  float open_(vec2 q) {
    vec2 u = (cells(q) + .5) / uGrid.zw, e = smoothstep(vec2(0), vec2(.01, .05), min(u, 1. - u));
    return mix(.92, textureLod(uSky, vec2(u.x + uRing / uGrid.z, u.y), 0.).r, e.x * e.y);
  }  // how much sky this spot sees, worked out at the start
`;

const G_WILD = `
  float sunlit(vec3 p) {
    vec2 q = p.xz - uSun.xz / uSun.y * p.y;
    return smoothstep(.38, .60, textureLod(uNoise, q * .10 + .13, 1.5).r * .6 + textureLod(uNoise, q * .33,
        1.).g * .4);
  }
  vec4 wild(vec3 p) {
    return kind(.12 + .30 * (textureLod(uNoise, p.xz * .9, 1.).g - .5), sunlit(p) * .85);
  }
  // snow on a thing: much 0..1 of all there can be, lie: how level it is there, n: grain. Level places take
  // the first flakes, steep ones the last
  float whiten(float much, float lie, float n) {
    float need = mix(1.35, .02, smoothstep(.25, .92, lie)) + n * .30;
    return smoothstep(need - .05, need + .07, much * 1.35);
  }
`;

const G_MIRROR = `
  uniform sampler2D uMirror;
  uniform vec2 uSize, uPlane;
  uniform vec3 uTruckAt;
  // uPlane: height of the water the mirror was drawn for (-9: none), and pictures per metre at the truck
  // what still water shows. What is near stays sharp; the far trees go soft, as they do in the air above it
  vec3 mirrored(vec3 P, vec3 N, float ice, vec3 mir) {
    mir = mix(mir, uFogCol * (1. + uFlash), 1. - exp(-uFog * 9.));
    // the wood it mirrors stands in the same haze
    float gap = abs(P.y - uPlane.x);
    if (gap > .16) return mir;
    vec2 m = gl_FragCoord.xy / uSize + N.xz * vec2(.10, .16) * (1. - ice * .8);
    m.y += (uPlane.x - P.y) * uPlane.y;
    vec3 I = normalize(P - uEye);
    I.y = -I.y;
    vec3 T = uTruckAt - P;
    float far = smoothstep(.36, .66, length(T - I * max(dot(T, I), 0.))), l = max(mix(.3, 4., far), ice * 3.);
    vec2 e = exp2(l) * 1.1 / uSize;
    m = clamp(m, .002, .998);
    vec4 r = (textureLod(uMirror, m + e, l) + textureLod(uMirror, m - e, l) +
        textureLod(uMirror, m + vec2(e.x, -e.y), l) + textureLod(uMirror, m + vec2(-e.x, e.y), l)) * .25;
    return mix(mir, r.rgb, r.a * (1. - .82 * far) * smoothstep(.16, .10, gap));
  }
`;

const G_AO = `
  uniform mat4 uTruckInv;
  uniform vec4 uThings[8];
  float under(vec3 P) {  // dark below the truck and beside what lies on the ground
    vec3 p = (uTruckInv * vec4(P, 1.)).xyz;
    float o = 1.;
    if (p.y < .11 && p.y > -.09) {
      vec2 e = max(abs(p.xz) - vec2(.185, .055), 0.) / .055;
      o -= .74 * exp(-dot(e, e));
      for (int i = 0; i < 4; i++) {
        vec2 c = vec2(i < 2 ? .15 : -.15, (i & 1) == 0 ? .095 : -.095), q = (p.xz - c) / vec2(.050, .034);
        o *= 1. - .62 * exp(-dot(q, q));
      }
    }
    for (int i = 0; i < 8; i++) {
      vec3 d = P - uThings[i].xyz;
      float r = uThings[i].w;
      if (r > 0.) o *= 1. - .6 * exp(-dot(d.xz, d.xz) / (r * r)) * smoothstep(r * 1.6, r * .5, abs(d.y));
    }
    return o;
  }
`;

// The law of a thin lens: how wide a point is smeared, in dots of the half picture; below 0 it lies nearer
// than the focus, above 0 farther. uLens: the focus in metres, the smear of something endlessly far away, the
// widest smear there is, and how far before and behind the focus the truck reaches, which is held sharper
// than the law would have it
const G_LENS =
    `
  uniform vec4 uLens;
  uniform float uDeep;
  float smear(float d) {
    float s = d - uLens.x;
    s = abs(s) < uLens.w ? s * .33 : s - sign(s) * uLens.w * .67;
    return clamp((s > 0. ? uDeep : 1.) * uLens.y * s / d, -uLens.z, uLens.z);
  }
`;
const SHADERS = {
  // ---- background: trunks upon trunks, each row paler
  back: [
    `
  out vec2 vN;
  void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2. - 1.;
    vN = p;
    gl_Position = vec4(p, .99999, 1.);
  }
`,
    G_SKY +
        `
  in vec2 vN;
  uniform mat4 uInvVP;
  uniform float uBeyond;
  out vec4 o;  // uBeyond: how much farther off than at the least view distance all this stands
  void main() {
    vec4 a = uInvVP * vec4(vN, 1., 1.);
    vec3 d = normalize(a.xyz / a.w - uEye);
    float az = atan(d.z, d.x) * .15915, y = d.y;
    vec3 c = env(d, .22);
    c = mix(c, uFogCol, .35 * exp(-max(y, 0.) * 5.));
    for (int k = 0; k < 4; k++) {
      float n = 34. - float(k) * 7., id = floor(az * n + float(k) * .37), f = fract(az * n + float(k) * .37),
          r = h1(id + float(k) * 31.7), w = .06 + .14 * r + .03 * float(k), x = (f - .5 - (r - .5) * .5) -
          y * (h1(id * 3.1) - .5) * .25;
      float t = smoothstep(w, w * .72, abs(x)) * step(.25, h1(id * 7.7 + float(k))) *
          smoothstep(-.12, -.05, y);
      float near = float(k + 1) / 4.;
      vec3 bark = mix(uFogCol * .85, uWood * (.35 + .5 * smoothstep(-w, w, x * sign(uSun.z + .01))), near *
          exp(-uFog * 5.));
      c = mix(c, bark, t * .9);
    }
    float g = texture(uNoise, vec2(az * 9., y * 3.)).r;
    c = mix(c, mix(uFogCol, uWood * 1.5, .7) * (.6 + g), smoothstep(.10, -.02, y - g * .10) * .8);
    if (uBeyond > .1) c = mix(c, haze(c, uEye + d * uBeyond), smoothstep(1., .35, y));
    o = vec4(min(c, 24.), 1.);
  }
`
  ],

  // ---- what lies on the soil, worked out for each cell of the grid whenever weather or wheels change it.
  // World.snowAt does the same sum
  skin: [
    null,
    `
  uniform sampler2D uGround, uPlace, uKinds, uLevels;
  uniform vec4 uPool[3], uGrid;
  uniform float uLevel[3], uCell, uSkim, uIce, uRing;
  out vec4 o;
  void main() {
    ivec2 i = ivec2(gl_FragCoord.xy);
    vec4 g = texelFetch(uGround, i, 0), p = texelFetch(uPlace, i, 0), k =
        textureLod(uKinds, (p.gr * 15. + .5) / 16., 0.);
    vec2 q = uGrid.xy + vec2(mod(float(i.x) - uRing, uGrid.z), i.y) * uCell;  // y: from the middle of the way
    float m = k.r * p.b * 1.4, hard = min(m, g.b), s = (m - .62 * hard) * k.a, wet = k.g, deep = -.02, lies =
        0.;
    int id = int(p.a * 255. + .5);
    if (id > 0) {
      float l = texelFetch(uLevels, ivec2(id, 0), 0).r;
      if (l > -8.) deep = max(l - g.r, -.02);
    }
    for (int n = 0; n < 3; n++) {
      vec4 b = uPool[n];
      if (q.x > b.x && q.x < b.y && q.y > b.z && q.y < b.w) {
        float d = uLevel[n] - g.r;
        s *= max(smoothstep(.001, -.002, d), smoothstep(.4, .9, uIce));
        wet = max(wet, smoothstep(-.022, -.002, d));
        lies = max(lies, smoothstep(0., .004, d));
      }
    }  // snow drowns in a puddle until it stands above it; on a frozen one it lies
    float d = max(deep, 0.), r = mix(max(d, s), d + max(0., s - .003 * smoothstep(0., .002, d)),
        smoothstep(.3, 1., uSkim));
    o = vec4(r, max(wet, smoothstep(-.006, 0., deep)) + lies * (1. - smoothstep(.4, .9, uIce)),
        clamp(hard * .38 * k.a / .0015, 0., 1.) * (1. - smoothstep(.001, .013, m - hard)), deep);
  }
`
  ],

  // ---- the ground
  land: [
    G_SKY + G_GRID + G_WILD +
        `
  in vec3 aPos, aNrm;
  uniform mat4 uVP;
  uniform vec2 uShift;
  uniform float uFar;
  out vec3 vP, vN;
  void main() {
    vec3 p = aPos;
    if (uFar < .5) {
      p.xz += uShift;
      p.z += middle(p.x);
      p.y = ground(p.xz).r + skin(p.xz).r;
    } else {
      vec4 w = wild(p);
      p.y += w.r * w.a;
      vec2 q = p.xz - uGrid.xy - vec2(0, middle(p.x));
      float e = min(min(q.x, uGrid.z * uCell - q.x), min(q.y, uGrid.w * uCell - q.y));
      if (e > .05) p.y -= min(.02 + max(e - .2, 0.) * 1.5, .3);
    }
    vP = p;
    vN = aNrm;
    gl_Position = uVP * vec4(p, 1.);
  }
`,
    G_SKY + G_LIT + G_GRID + G_SCAN + G_WILD + G_AO + G_MIRROR +
        `
  in vec3 vP, vN;
  uniform float uFar;
  uniform vec2 uHole;
  uniform vec4 uFeet[4], uPrintAt;
  uniform sampler2D uPrint;
  out vec4 o;
  float dent_(vec2 q) {
    return textureLod(uPrint, ((q - uPrintAt.xy - vec2(0, way_(q.x))) / .0015625 + .5) / vec2(4096., 2048.),
        0.).r;
  }  // what the blocks of the tyres have left here
  float print_(vec2 q, float track) {
    float lat = q.y - middle(q.x);
    vec2 b = vec2(q.x * 82.5, lat * 112.);
    b.x += mod(floor(b.y), 2.) * .5;
    vec2 e = abs(fract(b) - .5) * 2., w = fwidth(q) * vec2(82.5, 112.);
    float in_ = (1. - smoothstep(.62, .86, e.x)) * (1. - smoothstep(.66, .90, e.y));
    return mix(1. - in_, .45, smoothstep(.35, .9, max(w.x, w.y))) * smoothstep(.15, .7, track);
  }  // one dent for each block of rubber
  float drift(vec2 q, float rolled) {
    return texture(uNoise, q * 2.3 + .4).r * .0034 + texture(uNoise, q * 8.).g * .0011 * (1. - rolled);
  }
  void main() {
    vec2 q = vP.xz;
    vec4 g, k;
    vec3 N;
#ifdef ONE_LANE
    lane_ = vec3(q.x, middle(q.x), (middle(q.x + .02) - middle(q.x - .02)) * 25.);
#endif
    if (uFar < .5) {
      if (q.x > uHole.x && q.x < uHole.y) discard;
      g = ground(q);
      k = skin(q);
      vec2 a = vec2(uCell, 0), b = a.yx;
      N = normalize(vec3(ground(q - a).r + skin(q - a).r - ground(q + a).r - skin(q + a).r, 2. * uCell,
          ground(q - b).r + skin(q - b).r - ground(q + b).r - skin(q + b).r));
    } else {
      vec4 w = wild(vP);
      k = vec4(w.r * w.a, w.g, 0., -.02);
      g = vec4(vP.y - k.r, .002, 0., 0.);
      N = normalize(vN);
    }  // prints: how deep, which way they slope, and how much of the sun their rims keep out
    float near = uFar < .5 ? 1. - smoothstep(uPrintAt.w - .15, uPrintAt.w, abs(q.x - uPrintAt.z)) : 0., fw =
        length(fwidth(q)), lost = 1. - near, pr = 0., rim = 1.;
    vec2 ps = vec2(0);
    near *= 1. - smoothstep(.0045, .0100, fw);
    if (near > 0. && max(g.a, k.b) > .01) {
      float pe = max(.0016, fw * .5);
      vec2 a = vec2(pe, 0);
      vec4 h = vec4(dent_(q - a), dent_(q + a), dent_(q - a.yx), dent_(q + a.yx));
      pr = (dent_(q) * 2. + dot(h, vec4(1))) / 6. * near;
      ps = vec2(h.y - h.x, h.w - h.z) / (2. * pe) * near;
      if (uSun.y > .05) {
        vec2 d = uSun.xz / uSun.y;
        float over = 0.;
        for (int i = 1; i < 6; i++) {
          float up = float(i) * .0009;
          over = max(over, dent_(q + d * up) - pr - up);
        }
        rim = 1. - smoothstep(.0001, .0009, over) * near * .85;
      }
    }
    float pressed = smoothstep(.0004, .0024, -pr);
    vec4 n1 = texture(uNoise, q * .55), n2 = texture(uNoise, q * 2.3 + .4), n3 = texture(uNoise, q * 8.);
    float off = abs(q.y - way_(q.x)), track = g.a;
    float way = (1. - smoothstep(.16, .50, off + (n1.r - .5) * .6)) * .92, mud =
        smoothstep(.0045, .014, g.g + (n2.r - .5) * .006);
    float turn = smoothstep(.44, .56, n1.g * .7 + n2.g * .3), bare = (1. - way) * 1.25 - mud * .9 - track *
        .30;
    vec4 li = vec4(.03, .02, .012, .5), lb = vec4(0, 0, 1, 1), ea = li, eb = lb, dq = vec4(dFdx(q), dFdy(q));
    bool seen = k.r - max(k.a, 0.) < .0075;
    float kl = 0., ke = 0.;
    if (seen && bare > -.25) kl = lay(uLitter, q, dq, turn, li);
    if (seen && bare < 1.2) ke = lay(uEarth, q, dq, turn, ea);
    float cover = smoothstep(.34, .52, clamp(bare + (li.a - .5) * .75 - (ea.a - .5) * .45, 0., 1.));
    if (seen && bare > -.25 && cover > 0.) lb = relief(uLitterB, q, dq, kl);
    if (seen && bare < 1.2 && cover < 1.) eb = relief(uEarthB, q, dq, ke);
    vec3 soil = ea.rgb * mix(vec3(.78, .76, .74), vec3(1.30, 1.24, 1.16), n2.r * .6 + n1.g * .4);
    vec3 mudc = mix(vec3(.060, .040, .026), vec3(.118, .083, .054), n2.g) * (.62 + .76 * ea.a);
    soil = mix(soil, mudc, mud * .82);
    vec3 alb = mix(soil, li.rgb * (.82 + .40 * n2.r), cover);
    vec2 slope = mix(eb.xy * mix(1., .55, mud), lb.xy, cover);
    float nook = mix(eb.b, lb.b, cover);
    float moss = smoothstep(.54, .66, n1.b * .3 + n1.g * .8 + n2.g * .18 + (nook - .6) * .06) *
        smoothstep(.40, .75, off) * .9;
    {
      vec4 f = texture(uNoise, TURN * q * 5.3), g2 = texture(uNoise, q * 8.9 + .2);
      float up = smoothstep(.25, .75, f.r * .45 + g2.g * .55);
      alb = mix(alb, mix(vec3(.022, .034, .008), vec3(.125, .150, .038), up * up * 1.7), moss);
      slope = mix(slope, (vec2(f.g, g2.r) - .5) * 2.2, moss * .8);
      nook = mix(nook, .45 + .75 * up, moss * .8);
    }
    float rough = mix(mix(.90, .74, cover), .60, mud * (1. - cover)), e = max(.0010, length(fwidth(q)) * .5);
    nook = clamp(nook, 0., 1.);
    alb *= mix(1., .55 + .45 * nook, .8);
    // wet: single drops that grow together while it rains, dry patches that open and join up once it is over
    vec4 dots = texture(uNoise, q * 9. + .21);
    float wet = smoothstep(0., .30, k.g * 1.30 - .10 - (n1.g * .45 + n2.g * .35 + n3.r * .20) * .75);
    wet = max(wet, smoothstep(dots.a - .05, dots.a + .05, k.g * 1.5) * smoothstep(.44, .30, dots.b) *
        smoothstep(0., .2, uRain) * .9);
    wet = max(wet, mud * mix(.55, .92, pressed));
    alb *= mix(vec3(1), vec3(.50, .47, .45), wet * .9);
    rough = mix(rough, mix(.34, .56, cover), wet * .75);
    float drowned = max(smoothstep(0., .003, k.a), clamp(k.g - 1., 0., 1.));
    rough = mix(rough, .95, drowned);
    nook *= 1. - .50 * pressed;
    if (mud > .01) rough = mix(rough, .30, pressed * mud * (1. - cover) * (1. - drowned));
    float dent = track > .1 && lost > .01 ? print_(q, track) * -.0016 * (mud * (1. - cover) + .22) * lost :
        0., h0 = mix(ea.a, li.a, cover) * .0052 + dent;
    if (track > .1 && lost > .01) slope +=
        (vec2(print_(q + vec2(e, 0), track), print_(q + vec2(0, e), track)) * -.0016 *
        (mud * (1. - cover) + .22) * lost - dent) / e;
    slope += ps * 1.25;
    h0 += pr;
    vec3 M = normalize(N / N.y - vec3(slope.x, 0., slope.y) * (.85 - .60 * drowned));
    float film = smoothstep(.52, .40, n1.r * .55 + n2.r * .45 + (1. - N.y) * 5. + cover * .08) *
        smoothstep(.88, 1., k.g) * clamp(uRain * 1.5, 0., 1.) * step(k.r, .0006);
    film = max(film, smoothstep(.0009, .0016, -pr) * smoothstep(.55, .95, k.g) * step(k.r, .0006));
    // soaked earth shines while it still rains
    if (film > .01) {
      vec2 r = rings(q, uTime) * uRain * .22;
      M = normalize(mix(M, normalize(vec3(-r.x, 1., -r.y)), film));
      rough = mix(rough, .035, film);
      alb *= 1. - .35 * film;
    }
    float sky_ = uFar < .5 ? open_(q) : .9, shadow_ = under(vP), ao = shadow_ * mix(1., nook, .85) * sky_ *
        sky_;
    vec3 V = normalize(uEye - vP), c, more = vec3(0);
    float dap = dapple(vP), sh = shade(vP, N) * dap * rim, dim = 1.;
    // snow: flakes lie apart at first, then in patches, then over all but the tallest leaves. It leaves the
    // other way round, grey and shining
    float t = k.r - max(k.a, 0.), rolled = k.b, lo = (.0004 + (n3.g * .55 + n2.r * .45) * .0034 +
        (1. - li.a) * .0010 * cover) * (1. - .5 * rolled), sn = smoothstep(lo - .0007, lo + .0011, t);
    {
      vec4 f = texture(uNoise, q * 13. + .5);
      sn = max(sn, smoothstep(f.a - .04, f.a + .04, t / .0016) * smoothstep(.42, .26, f.b) * .92) *
          step(.00002, t);
    }
    sn *= 1. - .40 * uSlush * smoothstep(.007, .001, t);
    if (sn > .003) {
      float grain = texture(uNoise, q * 31.).a, d0 = drift(q, rolled);
      vec3 S = normalize(N / N.y - vec3(drift(q + vec2(e, 0), rolled) - d0, 0.,
          drift(q + vec2(0, e), rolled) - d0) / e * min(1., t / .008) - vec3(ps.x, 0., ps.y) * 1.1);
      vec3 sa = mix(mix(vec3(.80, .84, .90), vec3(.58, .62, .66), uSlush * .8), vec3(.50, .49, .49),
          clamp(rolled * .62 + (1. - smoothstep(.002, .012, t)) * mix(.40, .60, uSlush), 0., 1.));
      alb = mix(alb, sa, sn);
      rough = mix(rough, mix(.72, .40, max(rolled, uSlush * .9)), sn);
      M = normalize(mix(M, S, sn));
      ao = mix(ao, shadow_ * .97 * sky_ * (1. - .35 * pressed), sn);
      dim = mix(1., .62 + .38 * smoothstep(.72, 1., M.y), sn);
      more = sn * vec3(.02, .045, .09) * uSkyTop * (1. - .6 * M.y);
      vec3 sp = normalize(vec3(grain - .5, .55, texture(uNoise, q * 37. + .5).a - .5));
      more += sn * (1. - uSlush) * uSunCol * dap * smoothstep(.9975, 1., dot(sp, normalize(V + uSun))) * 5.;
    }
    c = light(vP, M, V, alb, rough, 0., ao, 0., sh) * dim + more;
    // water that stands in the hollows, and its ice, which grows from the edge. Needles and crumbs break the
    // surface where it is shallow
    float open = smoothstep(-.0002, .0009, k.a - (h0 - .0011) * 1.15) * step(-.0015, k.a) * (1. - sn);
    if (open > .003) {
      vec2 s = rings(q, uTime) * uRain * .24 +
          (vec2(texture(uNoise, q * 1.6 + uTime * .013).r, texture(uNoise, q * 1.6 - uTime * .011 + .4).r) -
          .5) * .03 * (.3 + uWind);
      for (int i = 0; i < 4; i++) {
        vec2 d = q - uFeet[i].xy;
        float l = length(d) + .001;
        s += d / l * sin(l * 130. - uTime * 16.) * exp(-l * 13.) * uFeet[i].z;
      }
      float ice = smoothstep(0., .22, uSkim * 1.25 - clamp(k.a / .009, 0., 1.) * .62 - n2.g * .38), rw =
          mix(.03, .20, ice);
      vec3 W = normalize(vec3(-s.x * (1. - ice), 1., -s.y * (1. - ice))), R = reflect(-V, W);
      R.y = abs(R.y) + mix(.07, .15, uRain);
      R = normalize(R);
      // small ripples lean this way and that, and between them show more of the sky than a flat mirror would
      float F = .04 + .96 * pow(1. - max(dot(W, V), .02), 3.6);
      vec3 w = mix(c, mix(vec3(.105, .074, .045), vec3(.040, .027, .015), cover) * (uSkyLow * .55 + uSunCol *
          .5 * sh) * shadow_, (1. - exp(-max(k.a, 0.) * mix(150., 70., cover))) * .88);
      w = mix(w, mix(vec3(.30, .38, .42), vec3(.62, .70, .76), n3.r * .5 + smoothstep(.3, .7, n2.r) * .5) *
          (uSkyLow * .7 + uSkyTop * .3 + uSunCol * .5 * sh), ice * .75);
      w = w * (1. - F) + mirrored(vP, W, ice, env(R, rw)) * F + uSunCol * sh *
          glare(W, V, uSun, max(rw, .07), vec3(.02)) + lamps(vP, W, V, vec3(0), max(rw, .16), vec3(.03));
      c = mix(c, w, open);
    }
    o = vec4(haze(c, vP), 1.);
  }
`
  ],

  // ---- everything solid
  thing: [
    G_SKY + G_GRID + G_WILD + `
  in vec3 aPos, aNrm, aCol;
  in vec4 aMat;
#ifdef COPIES
  in vec4 iA, iB, iC;
#endif
  uniform mat4 uVP, uModel;
  uniform float uSoft, uIceY, uWild, uTyre;
  uniform vec3 uOut, uFwd, uAxle;
  uniform highp sampler2D uBlocks;
  out vec3 vP, vN, vC, vL;
  out vec4 vM;
  flat out float vTone;
  float lies(vec3 p) {
    if (!onGrid(p.xz)) {
      vec4 w = wild(p);
      return w.r * w.a * .55;
    }
    vec4 k = skin(p.xz);
    return max(k.r - max(k.a, 0.), 0.) * .55;
  }  // hard things carry a thinner layer, here and in World.top
  void main() {
    vec3 p = aPos, n = aNrm;
    vC = aCol;
    vTone = 0.;
#ifdef COPIES
    float c = cos(iA.w), s = sin(iA.w);
    p *= iB.xyz;
    n /= iB.xyz;
    p = vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c) + iA.xyz;
    n = normalize(vec3(n.x * c + n.z * s, n.y, -n.x * s + n.z * c));
    vC = iC.rgb;
    vTone = iB.w;
    vL = aPos * iB.xyz + iB.w * 9.;
    if (aMat.z < 8.5) p.y += lies(p) * smoothstep(.15, .75, n.y);
#else
    p = (uModel * vec4(p, 1.)).xyz;
    n = normalize(mat3(uModel) * n);
    vL = aPos;
    if (aCol.g > 1.5) {
      vC = aCol.rrr;
      if (uSoft > .5) {
        vec4 b = texelFetch(uBlocks, ivec2(int(aCol.g - 1.5), int(uTyre + .5)), 0);
        p -= (uFwd * b.g + uAxle * b.b) * aCol.b + (mat3(uModel) * vec3(normalize(aPos.xy), 0)) * b.r * .30 *
            aCol.b;
        vTone = b.a;
      }
    }  // each block of rubber as the physics has it
    if (uSoft > .5) {  // rubber gives way where the ground is, and swells beside it
      vec4 k = skin(p.xz);
      float s = max(k.r - max(k.a, 0.), 0.), h = max(max(ground(p.xz).r + s, solid(p.xz) + s * .55), uIceY) +
          .0004, in_ = h - p.y;
      if (in_ > 0.) {
        p.y += min(in_, .03);
        float r = length(aPos.xy);
        p += uOut * sign(aPos.z) * min(in_, .012) * .42 * smoothstep(.0545, .044, r);
      } else {
        float near = smoothstep(.02, 0., -in_);
        p += uOut * sign(aPos.z) * near * .0016 * smoothstep(.055, .045, length(aPos.xy));
      }
    } else if (uWild > .5 && aMat.z > 8.5 && aMat.z < 9.5) p.y += lies(p) * smoothstep(.15, .75, n.y);
#endif
    vP = p;
    vN = n;
    vM = aMat;
    gl_Position = uVP * vec4(p, 1.);
  }
`,
    G_SKY + G_LIT + G_GRID + G_WILD + G_AO +
        `
  in vec3 vP, vN, vC, vL;
  in vec4 vM;
  flat in float vTone;
  uniform vec4 uDirt, uBody;
  uniform float uShell, uBrake, uBack, uBeam, uGlowI, uWild;
  uniform sampler2D uRock, uRockB, uBark, uBarkB;
  out vec4 o;  // beads of water: normal is pushed, x: how much of the place they take
  vec3 beads(vec3 l, vec3 N, float much, out float on) {
    vec2 q = abs(N.y) > .6 ? l.xz : abs(N.z) > .5 ? l.xy : l.zy;
    on = 0.;
    vec2 s = vec2(0);
    for (int k = 0; k < 2; k++) {
      vec2 u = q * (k == 0 ? 190. : 340.);
      u.y += k == 0 ? 0. : 3.3;
      vec2 c = floor(u), r = h2(c + float(k) * 19.), d = fract(u) - .25 - r * .5;
      float R = .10 + .22 * r.x, m = length(d);
      if (r.y < much * .8 && m < R) {
        s += d / R * .9;
        on = 1.;
      }
    }
    return vec3(s, 0.);
  }
  void main() {
    int k = int(vM.z + .5);
    vec3 N = normalize(vN), V = normalize(uEye - vP), alb = vC;
    if (dot(N, V) < 0. && k == 7) N = -N;
    float rough = vM.x, metal = vM.y, ao = vM.w, coat = 0., turn = min(length(fwidth(vN)) * 6., 1.);
    vec3 a = abs(N);
    vec2 uv = a.y > a.x && a.y > a.z ? vL.xz : a.x > a.z ? vL.zy : vL.xy;
    float own = k == 3 ? 0. : vTone;
    vec4 n1 = texture(uNoise, uv * 3.1 + own), n2 = texture(uNoise, uv * 11. + own);
    vec3 glow = vec3(0);
    if (k == 1) {
      coat = 1.;
      float w = smoothstep(.70, .78, n2.r * .6 + n1.g * .5);
      alb = mix(alb * (.93 + .14 * n1.r), vec3(.10, .085, .075), w * .55);
      coat *= 1. - w;
      if (uShell > .5) {
        vec3 fw = fwidth(vL) + 1e-5;
        float l = 0.;
        for (int i = 0; i < 3; i++) {
          float x = i == 0 ? .0665 : i == 1 ? -.0285 : -.1150;
          l = max(l, (1. - smoothstep(.0004, .0004 + fw.x * 1.2, abs(vL.x - x))) * min(1., .0008 / fw.x) *
              step(.094, vL.y) * step(vL.y, .2015) * step(.5, a.z));
        }
        l = max(l, (1. - smoothstep(.0004, .0004 + fw.y * 1.2, abs(vL.y - .1035))) * min(1., .0008 / fw.y) *
            step(vL.x, .0665) * step(-.115, vL.x) * step(.5, a.z));
        l = max(l, (1. - smoothstep(.0004, .0004 + fw.z * 1.2, abs(abs(vL.z) - .0625))) *
            min(1., .0008 / fw.z) * step(.074, vL.x) * step(.154, vL.y));
        l = 1. - l;
        float well = step(abs(vL.z), .0785) * step(vL.y, .146) * smoothstep(.0705, .0690,
            length(vec2(abs(vL.x) - .15, vL.y - .072)));
        well = max(well, step(.1040, vL.y) * step(vL.y, .2085) * step(abs(vL.z), vL.y < .1545 ? .0740 :
            .0700 - max(vL.y - .155, 0.) * .2) * step(vL.y < .1545 ? -.2130 : -.2170, vL.x) *
            step(vL.x, .0664));
        alb = mix(alb, vec3(.014), well);
        coat *= 1. - well;
        rough = mix(rough, .9, well);
        alb *= mix(.16, 1., l);
        ao *= mix(.4, 1., l);
      }
    } else if (k == 6) {
      float g = texture(uNoise, vL.xz * vec2(3., 26.) + vL.y * 20.).r;
      alb *= .62 + .75 * g;
    } else if (k == 7) {
      alb *= .80 + .32 * n2.r;
      float w = sin(uv.x * 2600.) * sin(uv.y * 2600.);
      alb *= 1. + .10 * w;
    } else if (k == 8) {  // stone: the made surface from three sides
      vec3 t = pow(a, vec3(5.));
      t /= t.x + t.y + t.z;
      vec3 q = vP * 2.1 + vTone * 3.;
      vec4 c0 = texture(uRock, q.zy) * t.x + texture(uRock, q.xz) * t.y + texture(uRock, q.xy) * t.z, sx =
          texture(uRockB, q.zy), sy = texture(uRockB, q.xz), sz = texture(uRockB, q.xy);
      vec4 r1 = texture(uNoise, vP.xz * 1.9 + vP.y), r2 = texture(uNoise, vP.zy * 6.5 + vTone);
      alb = c0.rgb * c0.rgb * (.70 + .60 * vTone) * mix(vec3(1), vec3(1.10, .98, .84), r1.g);
      float nook = sx.b * t.x + sy.b * t.y + sz.b * t.z;
      sx = (sx - .5) * 4.;
      sy = (sy - .5) * 4.;
      sz = (sz - .5) * 4.;
      vec3 g = vec3(0, sx.y, sx.x) * t.x + vec3(sy.x, 0, sy.y) * t.y + vec3(sz.xy, 0) * t.z;
      g -= N * dot(g, N);
      vec3 N0 = N;
      N = normalize(N - g * .75);
      rough = .80;
      float m = smoothstep(.62, .98, N0.y * .80 + r1.g * .55 + (r2.r - .5) * .5 + (nook - .7) * -.25) * .92;
      vec4 f = texture(uNoise, vP.xz * 8.7 + vP.y * 3.);
      alb = mix(alb, mix(vec3(.022, .034, .008), vec3(.120, .150, .036), f.r * f.r * 1.6), m);
      N = normalize(mix(N, normalize(N0 + vec3(f.g - .5, 0., f.b - .5) * .9), m));
      ao *= (.50 + .50 * smoothstep(-.35, .5, vN.y)) * mix(nook, 1., m * .5);
    } else if (k == 9) {  // bark: runs up a trunk, or along a root or log
#ifdef COPIES
      vec3 b = vL - vTone * 9.;
      float u = atan(b.z, b.x) * .15915, u2 = fract(u);
      u = fwidth(u) <= fwidth(u2) + 1e-4 ? u : u2;
      vec2 q = vec2(u * 2., b.y * 1.15 + vTone * 5.);
      vec3 side = normalize(vec3(-b.z, 0, b.x) + 1e-5), along = vec3(0, 1, 0);
#else
      vec2 q = vec2((vP.y + vP.x) * 1.6, vP.z * 1.3);
      vec3 side = normalize(vec3(.7, .7, 0)), along = vec3(0, 0, 1);
#endif
      vec4 c0 = texture(uBark, q), s0 = texture(uBarkB, q);
      alb = vC * c0.rgb * c0.rgb * 9.5;
      s0.xy = (s0.xy - .5) * 4.;
      vec3 N0 = N;
      N = normalize(N - (side * s0.x + along * s0.y) * .6);
      ao *= s0.b;
      rough = .88;
      vec4 f = texture(uNoise, vec2(q.x * 9., q.y * 11.));
      float m = smoothstep(.50, .74, n1.g + .30 * N0.y + (c0.a - .5) * .3 - smoothstep(.1, 1.4, vP.y) *
          .22) * .85;
      alb = mix(alb, mix(vec3(.022, .032, .008), vec3(.095, .120, .032), f.r * f.g * 2.4), m);
    } else if (k == 3) {
      alb *= .8 + .5 * n2.r;
    } else if (k == 4) {
      glow = vec3(1., .86, .62) * uBeam * 9.;
    } else if (k == 5) {
      glow = vec3(1., .03, .015) * (.10 + uBrake * 2.6);
    } else if (k == 10) {
      glow = vec3(1., .55, .18) * uGlowI;
    } else if (k == 11) {
      glow = vec3(1., .95, .84) * uBack * 7.;
    } else if (k == 12) {
      glow = vC * (.12 + uGlowI * .16);
    }  // what the drive leaves on it
    float mudy = 0.;
    if (uShell > .5) {
      float y = vL.y + (n1.r - .5) * .05 + (n2.r - .5) * .018, w = min(abs(abs(vL.x) - .15), .12);
      mudy = smoothstep(.150 - w * .30, .090 - w * .22, y) * uDirt.x;
      vec4 n3 = texture(uNoise, uv * 27.), n4 = texture(uNoise, uv * 61. + .3);
      float low = smoothstep(.185, .085, y) * (.35 + .65 * smoothstep(.16, .02, abs(abs(vL.x) - .165))) *
          uDirt.x;
      mudy = max(mudy, max(smoothstep(.07, .0, n3.b - low * .40) * .9, smoothstep(.07, .0, n4.b - low *
          .46) * .75) * step(.02, low));
      mudy = max(mudy, low * .35 * smoothstep(.3, .8, n1.r * .5 + n3.r * .5));
    } else if (k == 3) mudy = uDirt.x * smoothstep(.95 - uDirt.x * .7, .30, vM.w - (n1.r - .5) * .7) +
        uDirt.x * .35, mudy = max(mudy, smoothstep(.10, .62, vTone * 1.05 - n2.r * .62 - n1.g * .18));
    vec3 mc = mix(vec3(.165, .110, .067), vec3(.085, .054, .032), uDirt.y * .7) * (.75 + .5 * n2.g);
    mudy = clamp(mudy, 0., 1.);
    alb = mix(alb, mc, mudy * .93);
    rough = mix(rough, mix(.9, .38, uDirt.y), mudy);
    metal *= 1. - mudy;
    coat *= 1. - mudy;
    glow *= 1. - mudy * .6;
    vec2 sky = uDirt.zy;
    if (uWild > .5) {
      vec4 a = wild(vP);
      sky = vec2(a.r / .024, smoothstep(0., .30, a.g * 1.3 - .10 - (n1.g * .5 + n2.g * .5) * .75));
    }  // how much snow, how wet
    float w = sky.y;
    if (k != 8 && k != 9) w *= .8;
    float open = smoothstep(-.2, .5, N.y) * .5 + .5;
    alb *= mix(1., .62, w * open * (1. - metal) * (k == 1 ? .15 : 1.));
    rough = mix(rough, k == 1 ? rough : max(.22, rough * .5), w * open);
    if ((k == 1 || k == 0) && w > .3 && uShell > -.5) {
      float on;
      vec3 s = beads(vL, N, smoothstep(.3, 1., w), on);
      if (on > .5) {
        N = normalize(N + (a.y > .6 ? vec3(s.x, 0, s.y) : a.z > .5 ? vec3(s.xy, 0) : vec3(0, s.y, s.x)) *
            .55);
        rough = .06;
        coat = 1.;
      }
    }  // snow lies where it can
    float sn = whiten(sky.x, vN.y + (n1.r - .5) * .5 + (n2.r - .5) * .22, n2.g) *
        step(float(k == 4 || k == 10), .5);
    if (k == 3) sn = uDirt.w * smoothstep(.35, .75, n1.r * .6 + (1. - vM.w) * .9 + n2.g * .3 - .15) * .85;
    alb = mix(alb, mix(vec3(.86, .89, .94), vec3(.64, .68, .72), uSlush * .8), sn);
    rough = mix(rough, mix(.75, .42, uSlush), sn);
    metal *= 1. - sn;
    coat *= 1. - sn;
    if (sn > .01) N = normalize(mix(N, normalize(vN + vec3(0, .4, 0)), sn));
    if (uShell < .5) ao *= mix(1., under(vP), k == 3 ? .35 : k == 8 || k == 9 ? 1. : 0.);
    else ao *= mix(.42, 1., smoothstep(.070, .135, vL.y));
    vec3 c = light(vP, N, V, alb, clamp(rough, .05, 1.), metal, ao, coat) + glow;
    if (k == 1 && uShell > .5) {
      // metallic paint: sky, trees and ground run over the panels, which bulge a little, and slide along them
      // as the truck drives by
      vec3 B = normalize(N + vec3(uBody.z * vL.x * 1.8, clamp((vL.y - .128) * 7., -.3, .4), uBody.w * vL.x *
          1.8)), R = reflect(-V, B);
      float F = (.20 + .60 * pow(1. - max(dot(N, V), 0.), 4.)) * coat * mix(.4, 1., ao), go = vP.x * .55,
          az = atan(R.z, R.x) * .15915;
      float t = textureLod(uNoise, vec2(az * 9. + go * 1.8, .63), 1.5 + turn * 4.).r, up =
          smoothstep(-.06, .10, R.y), bars = mix(.55, mix(.35, 2.3, smoothstep(.44, .58, t + R.y * .12)), up);
      bars = mix(bars, 1., turn);  // trunks stand dark before the light between them
      c = c * (1. - F * .55) + env(R, .08 + turn * .5, go) * bars *
          mix(vec3(1), alb / max(max(alb.r, alb.g), max(alb.b, .05)), .55) * F;
    }
    if (k == 7) c += alb * uSunCol * .25 * max(dot(-N, uSun), 0.) * dapple(vP);
    o = vec4(haze(c, vP), 1.);
  }
`
  ],

  // ---- shadows: the same places, no colour
  cast: [
    `
  in vec3 aPos;
#ifdef COPIES
  in vec4 iA, iB;
#endif
  uniform mat4 uVP, uModel;
  void main() {
    vec3 p = aPos;
#ifdef COPIES
    float c = cos(iA.w), s = sin(iA.w);
    p *= iB.xyz;
    p = vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c) + iA.xyz;
#else
    p = (uModel * vec4(p, 1.)).xyz;
#endif
    gl_Position = uVP * vec4(p, 1.);
  }
`,
    `void main() {}`
  ],

  // ---- panes
  glass: [
    `
  in vec3 aPos, aNrm;
  uniform mat4 uVP, uModel;
  out vec3 vP, vN, vL;
  void main() {
    vec4 p = uModel * vec4(aPos, 1.);
    vP = p.xyz;
    vN = mat3(uModel) * aNrm;
    vL = aPos;
    gl_Position = uVP * p;
  }
`,
    G_SKY + G_LIT + `
  in vec3 vP, vN, vL;
  uniform vec4 uDirt;
  out vec4 o;
  void main() {
    vec3 N = normalize(vN), V = normalize(uEye - vP);
    if (dot(N, V) < 0.) N = -N;
    vec2 q = abs(N.x) > .6 ? vL.zy : vL.xy;
    vec4 n = texture(uNoise, q * 7.);
    float drop = 0.;
    if (uDirt.y > .3) for (int k = 0; k < 2; k++) {
      vec2 u = q * (k == 0 ? 150. : 290.);
      float col = floor(u.x), run = k == 0 ? uTime * (.2 + h1(col) * .9) * uRain : 0.;
      u.y += run;
      vec2 c = floor(u), r = h2(c + float(k) * 7.), d = fract(u) - .25 - r * .5;
      d.y *= k == 0 ? .6 : 1.;
      float R = .12 + .2 * r.x, m = length(d);
      if (r.y < uDirt.y * .75 && m < R) {
        N = normalize(N + (abs(N.x) > .6 ? vec3(0, d.y, d.x) : vec3(d, 0)) / R * .6);
        drop = 1.;
      }
    }
    float nv = max(dot(N, V), 0.), F = .05 + .95 * pow(1. - nv, 5.);
    vec3 R = reflect(-V, N);
    float sh = shade(vP, N) * dapple(vP);
    vec3 c = env(R, .04) * F + uSunCol * sh * glare(N, V, uSun, .09, vec3(.05));
    float a = mix(.40, .55, drop);
    float dust = smoothstep(.55, .9, n.r + uDirt.x * .35) * .18 + smoothstep(.172, .158, vL.y) * uDirt.x *
        .35, frost = uDirt.z * smoothstep(.55, .95, n.g * .5 + smoothstep(.178, .160, vL.y) + .2);
    vec3 film = mix(vec3(.20, .16, .12), vec3(.8, .85, .92), step(.02, uDirt.z)) * (uSkyLow * .6 + uSunCol *
        .25 * sh);
    float f = max(dust, frost * .8);
    c = c * (1. - f) + film * f;
    a = max(max(a, F), f);
    o = vec4(haze(c / a + .004, vP) * a, a);
  }
`
  ],

  // ---- leaves, ferns, grass: sheets cut out by a picture
  leaf: [
    G_SKY + G_GRID + G_WILD +
        `
  in vec3 aPos;
  in vec4 iA, iB, iC;
  uniform mat4 uVP;
  uniform vec4 uBody;
  out vec3 vP, vN;
  out vec2 vT;
  out vec4 vC;
  flat out vec3 vK;
  void main() {
    float k = iC.w, c = cos(iB.x), s = sin(iB.x), size = iA.w;
    vec3 p = aPos, n = vec3(0, 1, 0);
    vT = vec2((iB.w + clamp(aPos.x + .5, .01, .99)) / 6., clamp(aPos.z + .5, .01, .99));
    bool on = onGrid(iA.xz) && k < 2.5;
    vec4 g = on ? ground(iA.xz) : vec4(iA.y, 0, 0, 0), a = k > 2.5 ? vec4(0, uRain, 0, 1) : wild(iA.xyz);
    if (on) {
      vec4 b = skin(iA.xz);
      a.g = b.g;
      if (k < .5) {
        a.r = max(b.r - max(b.a, 0.), 0.) * 1.6;
        a.a = 1.;
      }
    }  // a: snow and wet right here
    if (k > 3.5) {
      p.y = .45 * (p.x * p.x * 1.6 + p.z * p.z * 2.2 - .15);
      n = normalize(vec3(-1.44 * p.x, 1., -1.98 * p.z));
      p *= size;
      float a = cos(iB.z), b = sin(iB.z), d = cos(iB.y), e = sin(iB.y);
      p.yz = vec2(p.y * a - p.z * b, p.y * b + p.z * a);
      n.yz = vec2(n.y * a - n.z * b, n.y * b + n.z * a);
      p.xy = vec2(p.x * d - p.y * e, p.x * e + p.y * d);
      n.xy = vec2(n.x * d - n.y * e, n.x * e + n.y * d);
    } else if (k < .5 || k > 2.5) {
      float curl = iB.z * (1. - .8 * g.a);
      p.y = curl * (p.x * p.x * 1.6 + p.z * p.z * 2.2 - .15) + iB.y * p.x * (1. - g.a);
      n = normalize(vec3(-curl * p.x * 3.2 - iB.y, 1., -curl * p.z * 4.4));
      p *= size;
    } else {
      float t = aPos.x + .5, sway = sin(uTime * (1.4 + iB.y) + iA.x * 5. + iA.z * 3.) * uWind * .10 +
          sin(uTime * 3.7 + iA.x * 11.) * uWind * .03, droop = iB.z + a.r * 14. + uRain * .10;
      droop += g.a * 1.2;
      float ang = iB.y * (1. - .92 * g.a) - droop * t * (1. - .8 * g.a);
      p = vec3(cos(ang) * t, sin(ang) * t + .02 * abs(aPos.z), aPos.z * (k > 1.5 ? .8 : k > 1.001 ? .62 :
          .42));
      p.z += sway * t * t;
      n = normalize(vec3(-sin(ang), cos(ang), aPos.z * .5));
      p *= size;
      if (k < 1.5 && k > 1.001) {
        float a = (fract(iA.x * 37. + iB.x * 5.3) - .5) * (iB.w < 4.5 ? 1.7 : .5), u = cos(a), v = sin(a);
        p.yz = vec2(p.y * u - p.z * v, p.y * v + p.z * u);
        n.yz = vec2(n.y * u - n.z * v, n.y * v + n.z * u);
      }
    }
    p = vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c);
    n = vec3(n.x * c + n.z * s, n.y, -n.x * s + n.z * c);
    vec3 w = p + vec3(iA.x, 0, iA.z);
    float y = k > 2.5 ? iA.y : g.r;
    if (k < .5 && onGrid(w.xz)) y = max(ground(w.xz).r, g.r - .004) + max(skin(w.xz).a, 0.) + .0012;
    w.y = p.y + y;
    if (k > .5 && k < 2.5) {
      if (k < 1.5 && k > 1.001) w.y += (k - 1.) * 2.5;  // sprays grow from a stem: the fraction says how high
      vec2 d = w.xz - uBody.xy, f = normalize(uBody.zw), u = vec2(dot(d, f), dot(d, vec2(-f.y, f.x)));
      float t = min(1., length(p) / max(size, .001) + (k > 1.001 && k < 1.5 ? .5 : 0.)), in_ =
          max(0., .175 - abs(u.y)) * smoothstep(.40, .24, abs(u.x)) * smoothstep(.34, .20, w.y - y) * t;
      // the truck shoves them aside
      w.xz += vec2(-f.y, f.x) * (u.y < 0. ? -1. : 1.) * in_;
      w.y -= in_ * .55 * min(1., p.y / .06);
    }
    vP = w;
    vN = n;
    vC = vec4(iC.rgb * (1. - .45 * g.a * step(k, 2.5)), 0.);
    vK = vec3(k, a.r / .024, a.g);
    gl_Position = uVP * vec4(w, 1.);
  }
`,
    G_SKY + G_LIT + G_GRID + G_SCAN + G_WILD + G_AO +
        `
  in vec3 vP, vN;
  in vec2 vT;
  in vec4 vC;
  flat in vec3 vK;
  uniform sampler2D uLeaf;
  out vec4 o;  // vK: kind, snow, wet
  void main() {
    vec4 t = texture(uLeaf, vT), n = texture(uNoise, vP.xz * 9.);
    float a = clamp((t.a - .42) / max(fwidth(t.a), .05) + .5, 0., 1.);
    if (a < .15) discard;
    vec3 N = normalize(vN), V = normalize(uEye - vP);
    if (dot(N, V) < 0.) N = -N;
    vec3 alb = t.rgb * vC.rgb;
    if (vK.x < .5 || vK.x > 2.5) {
      N = bump(N, vP, t.g * .0011);
      alb *= .72 + .50 * n.r;
    }
    float w = smoothstep(0., .30, vK.z * 1.3 - .10 - n.g * .75);
    alb *= mix(1., .62, w);
    float sn = whiten(vK.y, N.y * .8 + t.g * .35 - (vK.x > .5 ? .12 : 0.), n.r);
    alb = mix(alb, mix(vec3(.86, .89, .94), vec3(.64, .68, .72), uSlush * .8), sn * .88);
    float nl = dot(N, uSun), sh = shade(vP, nl > 0. ? N : -N) * dapple(vP);
    vec3 c = light(vP, N, V, alb, mix(vK.x > .5 && vK.x < 2.5 ? .88 : .62, .36, w * (1. - sn)), 0.,
        under(vP) * (vK.x > .5 ? .85 : .92) * (onGrid(vP.xz) ? open_(vP.xz) : .9), 0., sh);
    c += alb * t.rgb * 1.2 * uSunCol * max(.2 - nl * .8, 0.) * (1. - sn) * .6 * sh;
    o = vec4(haze(min(c, 2.2), vP), a);
  }
`
  ],  // no leaf glints so hard that the lens makes a star of it

  // ---- pools
  water: [
    `
  uniform mat4 uVP;
  uniform vec4 uRect;
  uniform float uY;
  out vec3 vP;
  void main() {
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    vP = vec3(mix(uRect.x, uRect.y, q.x), uY, mix(uRect.z, uRect.w, q.y));
    gl_Position = uVP * vec4(vP, 1.);
  }
`,
    G_SKY + G_LIT + G_GRID + G_AO + G_MIRROR +
        `
  in vec3 vP;
  uniform sampler2D uWave;
  uniform vec4 uWaveAt, uBed;
  uniform vec4 uKind_;
  out vec4 o;
  // uBed: as World.flow has it. uKind_: the middle of the part, how murky, how deep a bed is cut, how far
  // across the grid's own water reaches
  vec2 bed_(vec2 q) {
    vec2 b = vec2(uBed.x, abs(uBed.y));
    q.y *= sign(uBed.y);
    float t = clamp(dot(q, b) / dot(b, b), -1., 1.);
    if (q.y < 0.) return vec2(distance(q, b * t), length(vec2(-q.x - b.x, min(-q.y - b.y, 0.))));
    return vec2(distance(q, b * t), length(vec2(q.x - b.x, min(q.y - b.y, 0.))));
  }  // how far from its middle: where it crosses, and where it comes and goes
  void main() {
    vec2 q = vP.xz;
    vec4 g = ground(q);
    float deep = vP.y - g.r, off = q.y - middle(q.x), runs = step(.01, uBed.z), away = abs(off);
    vec2 on = vec2(9), run = vec2(0);
    float mid = 9.;
    if (runs > .5) {
      on = bed_(vec2(q.x - uKind_.x, off));
      mid = min(on.x, on.y);
      if (away > 1.5) {
        deep = uKind_.z * (1. - mid * mid / (uBed.z * uBed.z));
        if (away > 9.) discard;
      }
    }
    if (deep < 0. || (runs < .5 && away > uKind_.w)) discard;
    vec2 s = vec2(0);
    vec2 u = (q - uWaveAt.xy) / uWaveAt.zw;
    vec4 n1 = texture(uNoise, q * 1.3), n2 = texture(uNoise, q * 5.);
    if (all(greaterThan(u, vec2(.01))) && all(lessThan(u, vec2(.99)))) {
      vec2 e = vec2(1. / 128., 0);
      s = vec2(texture(uWave, u + e.xy).r - texture(uWave, u - e.xy).r, texture(uWave, u + e.yx).r -
          texture(uWave, u - e.yx).r) / (2. / 128. * uWaveAt.zw);
    }
    float white = 0.;
    if (runs > .5) {
      // it runs: ripples are carried along and made anew twice in turn, and behind every stone that stands
      // out of it there is foam
      vec2 f = normalize(mix(normalize(-uBed.xy), vec2(0, -sign(uBed.y)), smoothstep(-.12, .12, on.x -
          on.y)));
      float v = smoothstep(uBed.z * 1.05, uBed.z * .35, mid) * (1. - smoothstep(.3, .8, uIce)), t = uTime *
          1.1, p = fract(t), p2 = fract(t + .5), m = abs(1. - 2. * p);
      vec2 w = f * uBed.w * 1.1;
      run = f;
      vec4 a = mix(texture(uNoise, (q - w * p) * 3.1), texture(uNoise, (q - w * p2) * 3.1 + .37), m), b =
          mix(texture(uNoise, (q - w * p) * 8.3 + .2), texture(uNoise, (q - w * p2) * 8.3 + .61), m);
      s += ((a.rg - .5) * .20 + (b.rg - .5) * .11) * (.25 + .75 * v);
      float wake = 0.;
      if (away < 1.5) for (int i = 0; i < 5; i++) {
        float l = float(i) * .022;
        wake = max(wake, smoothstep(-.010, .003, solid(q - f * l + vec2(-f.y, f.x) * (b.b - .5) * .02) -
            vP.y) * (1. - l * 8.));
      }
      white = v * clamp(wake * smoothstep(.36, .70, b.r * .5 + a.g * .6) * 1.1 +
          smoothstep(.012, .003, deep) * smoothstep(.50, .80, a.r * .9 + b.g * .15) * .3, 0., 1.);
    }
    float ice = smoothstep(0., .25, uIce * 1.35 - clamp(deep / .05, 0., 1.) * .62 - n1.g * .40);
    // from the bank outward, and back again
    vec2 w = vec2(texture(uNoise, q * 1.1 + uTime * .010).r - texture(uNoise, q * 1.1 + uTime * .010 +
        .01).r, texture(uNoise, q * 1.1 - uTime * .008 + .4).r - texture(uNoise, q * 1.1 - uTime * .008 +
        .41).r) * (.15 + uWind) * .5;
    s = (s + rings(q, uTime) * uRain * .26 + w) * (1. - ice);
    vec3 N = normalize(vec3(-s.x, 1., -s.y)), V = normalize(uEye - vP);
    float nv = max(dot(N, V), .02), F = .04 + .96 * pow(1. - nv, 3.6);
    vec3 R = reflect(-V, N);
    R.y = abs(R.y);
    float fine = min(.45, length(fwidth(s)) * 1.6), rough = max(mix(.02, .22, ice), fine);
    vec3 mir = mirrored(vP, N, ice, env(R, rough));
    float murk = 1. - exp(-deep * uKind_.y), sh = shade(vP, vec3(0, 1, 0)) * dapple(vP);
    vec3 body = mix(vec3(.075, .080, .058), mix(vec3(.105, .074, .045), vec3(.060, .040, .022),
        smoothstep(45., 70., uKind_.y)), smoothstep(12., 34., uKind_.y)) * (uSkyLow * .55 + uSunCol * .5 *
        sh) * mix(1., .75, under(vP));
    float a = clamp(murk * .93 + .05, 0., 1.);
    vec3 c = body;
    float foam = smoothstep(.10, .30, length(s)) * .25;
    c += foam * uSkyLow * .3;
    {
      vec3 w_ = vec3(.62, .64, .62) * (uSkyLow * .5 + uSunCol * .4 * sh) + lamps(vP, vec3(0, 1, 0), V,
          vec3(.5), .8, vec3(0));
      c = mix(c, w_, white * .8);
      a = mix(a, .85, white * .8);
      F *= 1. - white * .7;
    }
    if (ice > .01) {
      float crack = smoothstep(.53, .50, abs(n1.r - .5) + .5) * .5;
      vec3 ic = mix(vec3(.30, .38, .42), vec3(.62, .70, .76), n2.r * .5 + crack * .6) *
          (uSkyLow * .7 + uSkyTop * .3 + uSunCol * .5 * sh);
      c = mix(c, ic, ice * .72);
      a = mix(a, .93, ice);
      float lo = .0004 + (n2.g * .5 + n1.r * .5) * .0050, sn = smoothstep(lo - .0007, lo + .0012, uIceSnow);
      {
        vec4 f = texture(uNoise, q * 13. + .5);
        sn = max(sn, smoothstep(f.a - .04, f.a + .04, uIceSnow / .0016) * smoothstep(.42, .26, f.b) * .92) *
            step(.00002, uIceSnow);
      }
      sn *= ice;
      if (sn > .003) {
        vec3 sc = light(vP, vec3(0, 1, 0), V, mix(vec3(.82, .86, .92), vec3(.58, .62, .66), uSlush * .8),
            mix(.7, .4, uSlush), 0., under(vP), 0.);
        c = mix(c, sc, sn);
        a = mix(a, 1., sn);
        F *= 1. - sn;
      }
    }
    c = c * a * (1. - F) + mir * F + uSunCol * sh * glare(N, V, uSun, max(rough, .09), vec3(.02)) +
        lamps(vP, N, V, vec3(0), max(rough, .16), vec3(.03));
    a = a * (1. - F) + F;
    c = c / max(a, .001);
    c = haze(c, vP) * a;
    float shore = smoothstep(0., .0025, deep) * smoothstep(9., 7., away);
    o = vec4(c, a) * shore;
  }
`
  ],

  // ---- loose bits: clods, drops, powder, smoke, sparks
  bits: [
    `
  in vec3 aPos;
  in vec4 iA, iB, iC;
  uniform mat4 uVP;
  uniform vec3 uRight, uUp, uEye;
  out vec2 vT;
  out vec4 vC;
  flat out float vK;
  out vec3 vP;
  void main() {
    vec2 q = aPos.xz * 2.;
    vec3 v = iC.xyz, d = normalize(iA.xyz - uEye), r = uRight, u = uUp;
    float s = length(v);
    if (s > .001) {
      u = v / s;
      r = normalize(cross(u, d));
      u *= 1. + s;
    }
    vec3 p = iA.xyz + (r * q.x + u * q.y) * iA.w;
    vT = q;
    vC = iB;
    vK = iC.w;
    vP = p;
    gl_Position = uVP * vec4(p, 1.);
  }
`, G_SKY + `
  in vec2 vT;
  in vec4 vC;
  flat in float vK;
  in vec3 vP;
  out vec4 o;
  void main() {
    float r = length(vT);
    if (r > 1.) discard;
    vec3 c = vC.rgb, L = uSkyLow * .7 + uSunCol * .55 * dapple(vP);
    float a = vC.a;
    if (vK < .5) {
      vec4 n = texture(uNoise, vT * .035 + vC.rg * 9.);
      r += (n.r - .5) * .9;
      a *= smoothstep(1., .82, r);
      vec3 m = normalize(vec3(vT.x + n.g - .5, vT.y * .8 + .35 + n.r - .5, .55));
      c *= (uSkyLow * (.35 + .35 * m.y) + uSunCol * .30 * max(m.y, 0.) * dapple(vP)) * .8;
      c += uSkyTop * .035 * pow(max(m.y, 0.), 6.);
    } else if (vK < 1.5) {
      a *= smoothstep(1., .5, r);
      c = env(normalize(vec3(vT.x, .4 + vT.y, .3)), .2) * .7 + uSunCol * .5 *
          smoothstep(.5, .2, length(vT - vec2(-.2, .35)));
    } else if (vK < 2.5) {
      a *= exp(-r * r * 3.) - .05;
      c *= L;
    } else {
      a *= smoothstep(1., .1, r);
    }
    a = clamp(a, 0., 1.);
    o = vK > 2.5 ? vec4(c * a, 0.) : vec4(haze(c, vP) * a, a);
  }
`
  ],

  // ---- rain and snow in the air. No data at all: each drop finds its place from its number
  fall: [
    G_SKY +
        `
  uniform mat4 uVP;
  uniform vec3 uRight, uUp, uBox, uAhead;
  uniform float uKind, uPixel;
  uniform vec2 uIris;
  out vec2 vT;
  out float vA;
  flat out vec3 vC;
  vec3 seed(float i) {
    return fract(sin(vec3(i * 12.9898, i * 78.233, i * 39.425)) * 43758.5453);
  }
  void main() {
    float i = float(gl_InstanceID);
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.;
    vec3 r = seed(i + 1.), r2 = seed(i + 5000.), B = uBox, C = uEye + uAhead;
    vec3 v = uKind < .5 ? vec3(-.9 * uWind, -4.6 - r2.x * 1.4, .5 * uWind) : uKind < 1.5 ?
        vec3(-.22 * uWind, -.26 - .22 * r2.x, .16 * uWind) : vec3(-.05, .012 - .02 * r2.x, .02);
    vec3 p = r * B + v * uTime;
    if (uKind > .5) p += vec3(sin(uTime * (.8 + r2.y) + i), .3 * sin(uTime * .9 + i * 2.),
        cos(uTime * (.7 + r2.z) + i * 1.7)) * (uKind < 1.5 ? .035 : .06);
    p = mod(p - C + B * .5, B) + C - B * .5;
    float d = distance(p, uEye), px = uPixel * d;
    vec3 dir = (p - uEye) / d, at = p;
    float edge = smoothstep(.5, .4, max(abs(p.x - C.x) / B.x, abs(p.z - C.z) / B.z)) *
        (uKind < .5 ? smoothstep(.25, .8, d) : smoothstep(.12, .3, d));
    if (uKind < .5) {
      vec3 u = normalize(v), s = normalize(cross(u, dir));
      float w = max(.00055, px * .7);
      p += s * q.x * w + u * q.y * .042 * (.6 + r2.y * .8);
      vA = edge * min(1., .00055 / w) * .30;
    } else {
      float blur = abs(d - uIris.x) / uIris.x * uIris.y, z = (uKind < 1.5 ? .0022 + .0034 * r2.y * r2.y :
          uKind > 2.5 ? .0034 : .0006 + .0006 * r2.y) , w = max(z + blur, px) + (uKind > 2.5 ? .006 * d : 0.);
      p += (uRight * q.x + uUp * q.y) * w;
      vA = edge * clamp(z * z / (w * w) * 3.2, .0, 1.);
      if (uKind > 1.5) vA *= uKind > 2.5 ? pow(max(sin(uTime * (.5 + r2.x * .5) + i * 3.), 0.), 3.) * 3. :
          .5 + .5 * sin(uTime * 1.5 + i * 3.);
    }
    vT = q;
    vC = haze(uKind < .5 ? uSkyLow * 1.25 + uWood * .5 + uSunCol * .3 : uKind < 1.5 ? uSkyLow * 1.15 +
        uSkyTop * .45 + uSunCol * .6 * dapple(at) : uSunCol * (uKind > 2.5 ? 1. : dapple(at)) * 1.6, at);
    gl_Position = uVP * vec4(p, 1.);
  }
`,  // each is so small that it has one colour
    `
  in vec2 vT;
  in float vA;
  flat in vec3 vC;
  uniform float uKind, uMuch;
  out vec4 o;
  void main() {
    float a = vA * uMuch, r = length(vT);
    vec3 c = vC;
    if (uKind < .5) a *= (1. - vT.x * vT.x) * (1. - vT.y * vT.y);
    else if (uKind < 1.5) a *= smoothstep(1., .55, r);
    else a *= uKind > 2.5 ? exp(-r * r * 5.) * (1. - r * r) * 1.6 : smoothstep(1., .5, r) * .8;
    o = uKind > 1.5 ? vec4(c * a, 0.) : vec4(c * a, a);
  }
`
  ],

  // ---- where drops land: rings on water, spatter everywhere
  splash: [
    G_GRID +
        `
  uniform mat4 uVP;
  uniform float uTime;
  uniform vec3 uAt, uRight, uUp;
  uniform vec4 uPool[3];
  uniform float uLevel[3];
  out vec2 vT;
  out float vA;
  flat out float vK;
  vec2 h2(vec2 p) {
    return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
  }
  void main() {
    float i = float(gl_InstanceID);
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.;
    float t = uTime * 3.2 + h2(vec2(i, 3.)).x * 7., n = floor(t), f = t - n;
    vec2 r = h2(vec2(i, n)), at = uAt.xz + (r - .5) * vec2(3.4, 2.4);
    vec4 on = skin(at);
    float y = max(ground(at).r + on.r, solid(at)), water = smoothstep(0., .001, on.a);
    for (int k = 0; k < 3; k++) {
      vec4 p = uPool[k];
      if (at.x > p.x && at.x < p.y && abs(at.y - middle(at.x)) < p.w && uLevel[k] > y) {
        y = uLevel[k];
        water = 1.;
      }
    }
    vec3 p = vec3(at.x, y + .0015, at.y);
    vK = mod(i, 3.);
    if (vK < .5) {
      float R = .003 + .012 * f;
      p.xz += q * R;
      vA = (1. - f) * .42 * water;
    } else {
      vec2 a = h2(vec2(i, n + 9.)) - .5;
      float s = .0011;
      p += vec3(a.x * .03, .030, a.y * .03) * f * 1.3;
      p.y -= .045 * f * f;
      p += (uRight * q.x + uUp * q.y) * s;
      vA = (1. - f) * .7;
    }
    vT = q;
    gl_Position = onGrid(at) ? uVP * vec4(p, 1.) : vec4(2, 2, 2, 1);
  }
`,
    `
  in vec2 vT;
  in float vA;
  flat in float vK;
  uniform float uMuch;
  uniform vec3 uSkyLow;
  out vec4 o;
  void main() {
    float r = length(vT), a = vA * uMuch * (vK < .5 ? smoothstep(1., .85, r) * smoothstep(.55, .85, r) :
        smoothstep(1., .4, r));
    o = vec4(uSkyLow * 1.3 * a, a);
  }
`
  ],


  // ---- rings of drops, 16 by 16 places for one to fall, in two layers
  drops: [
    null,
    `
  in vec2 vT;
  uniform float uTime;
  out vec4 o;
  vec2 h2(vec2 p) {
    return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
  }
  void main() {
    vec2 s[2];
    for (int k = 0; k < 2; k++) {
      s[k] = vec2(0);
      vec2 q = vT * 16., c = floor(q);
      for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
        vec2 e = c + vec2(i, j), n = mod(e, 16.) + float(k) * 41.;
        vec2 r = h2(n);
        float a = uTime * 1.5 + r.x * 9.1, l = floor(a), f = a - l;
        vec2 o = h2(n + l * 3.1), d = q - e - .2 - o * .6;
        float m = length(d), w = m - f * 1.1;
        s[k] += step(.42, fract((o.x + o.y) * 7.3)) * d / (m + .02) * sin(w * 26.) * exp(-w * w * 60.) *
            (1. - f) * (1. - f);
      }
    }
    o = vec4(s[0], s[1]);
  }
`
  ],

  // ---- how near and how far the shadow map reaches: first for each 8 by 8 points, then with the neighbours,
  // rounded outward
  span: [
    null, `
  uniform highp sampler2D uA;
  uniform float uWiden;
  out vec4 o;
  void main() {
    ivec2 c = ivec2(gl_FragCoord.xy);
    float a = 65535., b = 0.;
    if (uWiden < .5) for (int i = 0; i < 64; i++) {
      float z = texelFetch(uA, c * 8 + ivec2(i & 7, i >> 3), 0).r * 65535.;
      a = min(a, floor(z));
      b = max(b, ceil(z));
    } else for (int i = 0; i < 9; i++) {
      vec4 m = floor(texelFetch(uA, clamp(c + ivec2(i % 3, i / 3) - 1, ivec2(0), ivec2(255)), 0) * 255. + .5);
      a = min(a, m.r * 256. + m.g);
      b = max(b, m.b * 256. + m.a);
    }
    b = min(b, 65535.);
    o = vec4(floor(a / 256.), mod(a, 256.), floor(b / 256.), mod(b, 256.)) / 255.;
  }
`
  ],

  // ---- picture ----
  aux: [
    `
  out vec2 vT;
  void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vT = p;
    gl_Position = vec4(p * 2. - 1., 0, 1);
  }
`,
    G_SKY + G_LIT +
        `
  in vec2 vT;
  uniform sampler2D uZ;
  uniform mat4 uInvVP, uVP;
  uniform vec2 uSize;
  uniform float uBeams;
  out vec4 o;
  uniform vec2 uClip;
  uniform vec3 uRay[3];
  // uZ is half as fine as the picture: what lies near one dot also lies near it in memory
  vec3 at(vec2 t) {
    return uEye + (uRay[0] + uRay[1] * t.x + uRay[2] * t.y) *
        (uClip.x * uClip.y / (uClip.y - textureLod(uZ, t, 0.).r * (uClip.y - uClip.x)));
  }
  void main() {
    vec3 P = at(vT);
    float d = distance(P, uEye), j = ign(gl_FragCoord.xy), ao = 0.;
    if (d < 6.) {
      vec2 e = 1. / uSize;
      vec3 a = at(vT + vec2(e.x, 0)) - P, a2 = P - at(vT - vec2(e.x, 0)), b = at(vT + vec2(0, e.y)) - P, b2 =
          P - at(vT - vec2(0, e.y));
      a = dot(a, a) < dot(a2, a2) ? a : a2;
      b = dot(b, b) < dot(b2, b2) ? b : b2;
      vec3 N = normalize(cross(a, b));
      float R = .045, asp = uSize.x / uSize.y;
      for (int i = 0; i < 8; i++) {
        float k = (float(i) + j) / 8., t = float(i) * 2.39996 + j * 6.2832, r = sqrt(k) * R / d * 1.9;
        vec3 v = at(vT + vec2(cos(t) / asp, sin(t)) * r) - P;
        float l = length(v);
        ao += max(dot(v / (l + 1e-5), N) - .12, 0.) * smoothstep(R * 1.6, R * .3, l);
      }
      ao = clamp(1. - ao / 8. * 1.9, 0., 1.);
    } else ao = 1.;
    float s = 0.;
    vec3 dir = (P - uEye) / d;
    float l = min(d, 5.) / 10.;
    if (dot(uSunCol, vec3(1)) > .15) for (int i = 0; i < 10; i++) {
      vec3 p = uEye + dir * l * (float(i) + j);
      vec4 q = uShadowM * vec4(p, 1.);
      float v = dapple(p);
      if (all(greaterThan(q.xyz, vec3(0))) && all(lessThan(q.xyz, vec3(1)))) v *=
          textureLod(uShadow, vec3(q.xy, q.z - .001), 0.);
      s += v * l;
    }
    float f = 0.;
    if (uBeams > .01) {
      vec3 m = uEye - (uLampA + uLampB) * .5 - uLampD * 1.25;
      float b = dot(m, dir), h = b * b - dot(m, m) + 1.69;
      if (h > 0.) {
        h = sqrt(h);
        float t0 = max(-b - h, 0.), t1 = min(-b + h, d), dt = (t1 - t0) / 18.;
        if (dt > 0.) for (int i = 0; i < 18; i++) {
          vec3 p = uEye + dir * (t0 + dt * (float(i) + j));
          float n = .35 + 1.3 * textureLod(uNoise, p.xz * .55 + p.y * .4 + uTime * vec2(.011, .007), 1.).r *
              textureLod(uNoise, p.xy * .8 - uTime * .013, 1.).g * 2.;
          for (int k = 0; k < 2; k++) {
            vec3 l = p - (k == 0 ? uLampA : uLampB);
            float d2 = dot(l, l), c = dot(l, uLampD) / sqrt(d2 + 1e-6);
            f += n * dt * smoothstep(.93, .995, c) / (.16 + d2 * 1.5) * exp(-d2 * .28);
          }
        }
      }
    }
    o = vec4(ao, s * (.35 + 1.9 * pow(max(dot(dir, uSun), 0.), 3.)), f * uBeams, 1);
  }
`
  ],
  // the depth at half size. Drawn, since not every driver shrinks a depth buffer when it copies one: some
  // take a corner of it
  halve: [
    null,
    `
  uniform highp sampler2D uZ;
  void main() {
    gl_FragDepth = texelFetch(uZ, ivec2(gl_FragCoord.xy) * 2, 0).r;
  }
`
  ],
  soften: [
    null,
    `
  in vec2 vT;
  uniform sampler2D uA;
  uniform vec2 uSize;
  out vec4 o;
  void main() {
    vec4 s = vec4(0);
    for (int i = -2; i < 2; i++) for (int j = -2; j < 2; j++) s += texture(uA, vT + (vec2(i, j) + .5) /
        uSize);
    o = s / 16.;
  }
`
  ],
  // the lens. coc: how wide a point is smeared, in dots of the half picture; below 0 it lies before the
  // truck, above 0 behind it
  pre: [
    null,
    `
  in vec2 vT;
  uniform sampler2D uA, uZ, uB;
  uniform vec2 uClip;
  uniform vec3 uShaft, uHalo;
  out vec4 o;
` +
        G_LENS + `
  void main() {
    ivec2 p = ivec2(gl_FragCoord.xy) * 2, z = textureSize(uZ, 0) - 1;
    vec4 v[4];
    float most = 0.;
    for (int i = 0; i < 4; i++) {
      ivec2 q = min(p + ivec2(i & 1, i >> 1), z);
      float d = uClip.x * uClip.y / (uClip.y - texelFetch(uZ, q, 0).r * (uClip.y - uClip.x));
      v[i] = vec4(texelFetch(uA, q, 0).rgb, smear(d));
      if (abs(v[i].a) >= abs(most)) most = v[i].a;
    }
    vec4 m = vec4(0);
    for (int i = 0; i < 4; i++) {
      float w = .03 + smoothstep(.4, .9, abs(v[i].a) / max(abs(most), .01));
      w /= 1. + max(v[i].r, max(v[i].g, v[i].b)) * .06;
      m += vec4(v[i].rgb, 1.) * w;
    }
    vec4 x = textureLod(uB, vT, 0.);
    o = vec4(min(m.rgb / m.a * mix(1., x.r, .85) + uShaft * x.g + uHalo * x.b, vec3(18)), most);
  }
`
  ],
  tile: [
    null,
    `
  uniform sampler2D uA;
  out vec4 o;
  void main() {
    ivec2 p = ivec2(gl_FragCoord.xy) * 8, z = textureSize(uA, 0) - 1;
    float n = 0.;
    for (int j = 0; j < 8; j += 2) for (int i = 0; i < 8; i += 2) n =
        max(n, -texelFetch(uA, min(p + ivec2(i + (j >> 1 & 1), j), z), 0).a);
    o = vec4(n, 0, 0, 1);
  }
`
  ],
  wide: [
    null,
    `
  uniform sampler2D uA;
  out vec4 o;
  void main() {
    ivec2 p = ivec2(gl_FragCoord.xy), z = textureSize(uA, 0) - 1;
    float n = 0.;
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) n =
        max(n, texelFetch(uA, clamp(p + ivec2(i, j), ivec2(0), z), 0).r);
    o = vec4(n, 0, 0, 1);
  }
`
  ],
  lens: [
    null,
    G_SKY.slice(G_SKY.indexOf('float ign'), G_SKY.indexOf('float h1')) +
        `
  in vec2 vT;
  uniform sampler2D uA, uB;
  uniform vec2 uSize;
  out vec4 o;  // colour, and how much of it is smeared over from things before the truck
  void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 v = texelFetch(uA, p, 0);
    float c = abs(v.a), R = max(c, texelFetch(uB, p / 8, 0).r);
    if (R < .4) {
      o = vec4(v.rgb, 0.);
      return;
    }
    R += .4;
    float n = R < 5. ? 14. : 30., turn = ign(gl_FragCoord.xy) * 6.2832;
    vec2 e = 1. / uSize;
    vec4 back = vec4(v.rgb, 1.) * (v.a < -.5 ? .0002 : .6 / max(c * c, 1.)), front = vec4(0);
    for (float i = 0.; i < n; i++) {
      float r = sqrt((i + .5) / n) * R, a = i * 2.39996 + turn;
      vec4 s = textureLod(uA, vT + vec2(cos(a), sin(a)) * r * e, 0.);
      float q = abs(s.a), on;
      if (s.a < -.5) {
        on = smoothstep(r - .8, r + .8, q) / max(q * q, 1.);
        front += vec4(s.rgb, 1.) * on;
        if (v.a < -.5) continue;
        q = 0.;
      } else {
        if (s.a > v.a) q = min(q, max(c * 1.4, .2));
        on = smoothstep(r - .8, r + .8, q) / max(q * q, 1.);
        back += vec4(s.rgb, 1.) * on;
      }
    }
    front *= R * R / n;
    float k = clamp(front.a, 0., 1.);
    vec3 b = back.rgb / back.a;
    o = vec4(front.a > .001 ? mix(b, front.rgb / front.a, k) : b, k);
  }
`
  ],
  fill: [
    null,
    `
  uniform sampler2D uA, uB, uC;
  out vec4 o;
  void main() {
    ivec2 p = ivec2(gl_FragCoord.xy), z = textureSize(uA, 0) - 1;
    vec4 v = texelFetch(uA, p, 0);
    float c = texelFetch(uB, p, 0).a, R = max(abs(c), texelFetch(uC, p / 8, 0).r);
    if (R < .4) {
      o = v;
      return;
    }
    vec4 s = v * 1.4;
    float w = 1.4;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
      if (i == 0 && j == 0) continue;
      ivec2 q = clamp(p + ivec2(i, j), ivec2(0), z);
      float d = texelFetch(uB, q, 0).a, k = (abs(i) + abs(j) == 1 ? 1. : .7) /
          (1. + 4. * max(0., abs(d - c) - .8));
      s += texelFetch(uA, q, 0) * k;
      w += k;
    }
    o = s / w;
  }
`
  ],
  down: [
    null,
    `
  in vec2 vT;
  uniform sampler2D uA;
  uniform vec2 uSize;
  uniform float uFirst;
  out vec4 o;
  void main() {
    vec2 e = .5 / uSize;
    vec3 c = texture(uA, vT + e * vec2(1, 1)).rgb + texture(uA, vT + e * vec2(-1, 1)).rgb +
        texture(uA, vT + e * vec2(1, -1)).rgb + texture(uA, vT - e).rgb;
    c *= .25;
    if (uFirst > .5) {
      float l = max(c.r, max(c.g, c.b));
      c *= smoothstep(.9, 2.6, l);
    }
    o = vec4(c, 1);
  }
`
  ],
  up: [
    null,
    `
  in vec2 vT;
  uniform sampler2D uA;
  uniform vec2 uSize;
  out vec4 o;
  void main() {
    vec2 e = 1. / uSize;
    vec3 c = vec3(0);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) c += texture(uA, vT + vec2(i, j) * e).rgb *
        float((2 - abs(i)) * (2 - abs(j)));
    o = vec4(c / 16., 1);
  }
`
  ],
  post: [
    null,
    `
  in vec2 vT;
  uniform sampler2D uA, uB, uZ, uSoft_, uBloom, uPre;
  uniform vec2 uSize, uClip;
  uniform float uTime, uExposure, uRain, uDrops, uSat, uFade, uDim;
  uniform vec3 uTint, uShaft, uHalo;
  out vec4 o;
` +
        G_LENS + `
  vec2 h2(vec2 p) {
    return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
  }
  float far(float z) {
    return uClip.x * uClip.y / (uClip.y - z * (uClip.y - uClip.x));
  }
  void main() {
    vec2 t = vT;
    float wet = 0.;
    if (uDrops > .02) {
      float asp = uSize.x / uSize.y;
      for (int k = 0; k < 2; k++) {
        vec2 g = vec2(asp, 1.) * (k == 0 ? 5. : 9.), u = vT * g;
        vec2 c = floor(u), r = h2(c + float(k) * 5.);
        float life = fract(uTime * (.05 + .06 * r.x) + r.y), l = floor(uTime * (.05 + .06 * r.x) + r.y);
        vec2 p = h2(c + l * 1.7);
        vec2 d = fract(u) - .2 - p * .6;
        float R = (.05 + .10 * p.x * p.x) * smoothstep(0., .04, life) * smoothstep(1., .6, life);
        d.x *= 1. + .3 * p.y;
        if (p.y < .24 * uDrops && length(d) < R) {
          vec2 n = d / R;
          t -= n * (.4 + dot(n, n)) * .055;
          wet = smoothstep(1., .75, length(n));
        }
      }
    }
    float d = far(texture(uZ, t).r), c0 = smear(d), c = abs(c0);
    vec4 x = texture(uB, t);
    vec3 sharp = texture(uA, t).rgb;
    {
      vec2 e = 1. / uSize;
      vec3 m = (texture(uA, t + vec2(e.x, 0)).rgb + texture(uA, t - vec2(e.x, 0)).rgb +
          texture(uA, t + vec2(0, e.y)).rgb + texture(uA, t - vec2(0, e.y)).rgb) * .25;
      sharp = max(sharp + clamp(sharp - m, -.25, .25) * .45, 0.);
    }
    sharp = sharp * mix(1., x.r, .85) + uShaft * x.g + uHalo * x.b;
    vec4 b = vec4(0);
    {
      vec2 g = t * vec2(textureSize(uSoft_, 0)) - .5, f = fract(g);
      ivec2 i0 = ivec2(floor(g)), z = textureSize(uSoft_, 0) - 1;
      float sum = 0.;
      for (int k = 0; k < 4; k++) {
        ivec2 q = clamp(i0 + ivec2(k & 1, k >> 1), ivec2(0), z);
        vec2 m = mix(1. - f, f, vec2(k & 1, k >> 1));
        float w = (m.x * m.y + .001) / (.25 + abs(texelFetch(uPre, q, 0).a - c0));
        b += texelFetch(uSoft_, q, 0) * w;
        sum += w;
      }
      b /= sum;
    }  // of the four dots of the small picture, those that lie as far away as this one count most
    vec3 col = mix(sharp, b.rgb, max(max(smoothstep(.40, 1.3, c), b.a), wet * .6));
    col += texture(uBloom, t).rgb * .16;
    vec2 v = vT - .5;
    col *= (1. - dot(v, v) * .75) * uExposure * uTint;
    float l = dot(col, vec3(.2126, .7152, .0722));
    col = max(mix(vec3(l), col, uSat), 0.);
    col = (col * (2.51 * col + .03)) / (col * (2.43 * col + .59) + .14);
    col = pow(clamp(col, 0., 1.), vec3(1. / 2.2));
    col = mix(col, col * col * (3. - 2. * col), .22);
    float n = fract(sin(dot(gl_FragCoord.xy + fract(uTime) * 91., vec2(12.9898, 78.233))) * 43758.5453) - .5;
    col += n * .018;
    col *= 1. - uDim * (.35 + .65 * smoothstep(.2, .9, vT.x)) * .55;
    o = vec4(col * uFade, 1);
  }
`
  ],
};
// The ground by the trail is made of small triangles, and a card shades every dot that two of them share
// twice or more. So it is drawn in three steps: `sod` finds only its shape, once a dot for `soil` to read and
// once a sample as a stencil; then `soil` shades each dot that shows just once. `land`, the coarse country
// beyond, is shaded as it is drawn.
SHADERS.sod = [SHADERS.land[0].replace('uniform float uFar;', 'const float uFar = 0.;'), `void main() {}`];
SHADERS.soil = [
  `
  uniform mat4 uInvVP;
  uniform vec3 uEye;
  uniform vec2 uClip;
  out vec2 vT;
  out vec3 vRay;
  void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2. - 1.;
    vT = p * .5 + .5;
    vec4 a = uInvVP * vec4(p, 1., 1.);
    vRay = (a.xyz / a.w - uEye) / uClip.y;
    gl_Position = vec4(p, 0., 1.);
  }
`,
  '#define ONE_LANE\n' +
      SHADERS.land[1]
          .replace(
              /in vec3 vP, vN;\s+uniform float uFar;\s+uniform vec2 uHole;/,
              `in vec2 vT;
  in vec3 vRay;
  vec3 vP;
  const float uFar = 0.;
  const vec3 vN = vec3(0, 1, 0);
  const vec2 uHole = vec2(9e3);
  uniform highp sampler2D uZ;
  uniform vec2 uClip;`)
          .replace('void main() {', `
  void main() {
    ivec2 at = ivec2(gl_FragCoord.xy);
    float z = texelFetch(uZ, at, 0).r;
    if (z >= 1.) {
      ivec2 m = textureSize(uZ, 0) - 1;
      for (int i = 0; i < 4; i++) z =
          min(z, texelFetch(uZ, clamp(at + ivec2(i < 2 ? i * 2 - 1 : 0, i < 2 ? 0 : i * 2 - 5), ivec2(0), m),
          0).r);
    }
    vP = uEye + vRay * (uClip.x * uClip.y / (uClip.y - z * (uClip.y - uClip.x)));
`)
];
SHADERS.land = SHADERS.land.map(s => s.replace('uniform float uFar;', 'const float uFar = 1.;'));
for (const k
         of ['span', 'drops', 'halve', 'skin', 'soften', 'pre', 'tile', 'wide', 'lens', 'fill', 'down', 'up',
             'post'])
  SHADERS[k][0] = SHADERS.aux[0];
