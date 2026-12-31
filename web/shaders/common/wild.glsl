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
