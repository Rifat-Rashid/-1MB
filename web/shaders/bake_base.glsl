//! corners
#include "common/whole.glsl"

//! colours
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
