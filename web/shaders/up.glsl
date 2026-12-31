//! corners
#include "common/whole.glsl"

//! colours
in vec2 vT;
uniform sampler2D uA;
uniform vec2 uSize;
out vec4 o;
void main() {
  vec2 e = 1. / uSize;
  vec3 c = vec3(0);
  for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) c += texture(uA, vT + vec2(i, j) * e).rgb *
      float((2 - abs(i)) * (2 - abs(j)));
  o = vec4(c / 16., 1);
}
