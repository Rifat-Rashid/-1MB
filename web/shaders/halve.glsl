//! corners
#include "common/whole.glsl"

//! colours
uniform highp sampler2D uZ;
void main() {
  gl_FragDepth = texelFetch(uZ, ivec2(gl_FragCoord.xy) * 2, 0).r;
}
