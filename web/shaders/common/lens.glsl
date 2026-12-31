uniform vec4 uLens;
uniform float uDeep;
float smear(float d) {
  float s = d - uLens.x;
  s = abs(s) < uLens.w ? s * .33 : s - sign(s) * uLens.w * .67;
  return clamp((s > 0. ? uDeep : 1.) * uLens.y * s / d, -uLens.z, uLens.z);
}
