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
