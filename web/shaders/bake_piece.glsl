//! corners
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

//! colours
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
