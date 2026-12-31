//! corners
#include "common/whole.glsl"

//! colours
in vec2 vT;
uniform sampler2D uA;
uniform vec2 uSize;
uniform float uFirst;
out vec4 o;
void main() {
  vec2 e = .5 / uSize;
  vec3 c = texture(uA, vT + e * vec2(1, 1)).rgb + texture(uA, vT + e * vec2(-1, 1)).rgb +
      texture(uA, vT + e * vec2(1, -1)).rgb + texture(uA, vT - e).rgb;
  c *= .25;
  if (uFirst > .5) {
    float l = max(c.r, max(c.g, c.b));
    c *= smoothstep(.9, 2.6, l);
  }
  o = vec4(c, 1);
}
