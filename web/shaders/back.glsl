//! corners
out vec2 vN;
void main() {
  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2. - 1.;
  vN = p;
  gl_Position = vec4(p, .99999, 1.);
}

//! colours
#include "common/sky.glsl"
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
