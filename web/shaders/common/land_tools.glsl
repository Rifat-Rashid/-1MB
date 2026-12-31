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
