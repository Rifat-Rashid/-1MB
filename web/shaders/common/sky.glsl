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
