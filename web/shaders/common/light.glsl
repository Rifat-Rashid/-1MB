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
