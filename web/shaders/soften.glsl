//! corners
#include "common/whole.glsl"

//! colours
in vec2 vT;
uniform sampler2D uA;
uniform vec2 uSize;
out vec4 o;
void main() {
  vec4 s = vec4(0);
  for (int i = -2; i < 2; i++) for (int j = -2; j < 2; j++) s += texture(uA, vT + (vec2(i, j) + .5) /
      uSize);
  o = s / 16.;
}
