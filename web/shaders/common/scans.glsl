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
