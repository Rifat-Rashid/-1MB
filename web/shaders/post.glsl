//! corners
#include "common/whole.glsl"

//! colours
in vec2 vT;
uniform sampler2D uA, uB, uZ, uSoft_, uBloom, uPre;
uniform vec2 uSize, uClip;
uniform float uTime, uExposure, uRain, uDrops, uSat, uFade, uDim;
uniform vec3 uTint, uShaft, uHalo;
out vec4 o;
#include "common/lens.glsl"
vec2 h2(vec2 p) {
  return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}
float far(float z) {
  return uClip.x * uClip.y / (uClip.y - z * (uClip.y - uClip.x));
}
void main() {
  vec2 t = vT;
  float wet = 0.;
  if (uDrops > .02) {
    float asp = uSize.x / uSize.y;
    for (int k = 0; k < 2; k++) {
      vec2 g = vec2(asp, 1.) * (k == 0 ? 5. : 9.), u = vT * g;
      vec2 c = floor(u), r = h2(c + float(k) * 5.);
      float life = fract(uTime * (.05 + .06 * r.x) + r.y), l = floor(uTime * (.05 + .06 * r.x) + r.y);
      vec2 p = h2(c + l * 1.7);
      vec2 d = fract(u) - .2 - p * .6;
      float R = (.05 + .10 * p.x * p.x) * smoothstep(0., .04, life) * smoothstep(1., .6, life);
      d.x *= 1. + .3 * p.y;
      if (p.y < .24 * uDrops && length(d) < R) {
        vec2 n = d / R;
        t -= n * (.4 + dot(n, n)) * .055;
        wet = smoothstep(1., .75, length(n));
      }
    }
  }
  float d = far(texture(uZ, t).r), c0 = smear(d), c = abs(c0);
  vec4 x = texture(uB, t);
  vec3 sharp = texture(uA, t).rgb;
  {
    vec2 e = 1. / uSize;
    vec3 m = (texture(uA, t + vec2(e.x, 0)).rgb + texture(uA, t - vec2(e.x, 0)).rgb +
        texture(uA, t + vec2(0, e.y)).rgb + texture(uA, t - vec2(0, e.y)).rgb) * .25;
    sharp = max(sharp + clamp(sharp - m, -.25, .25) * .45, 0.);
  }
  sharp = sharp * mix(1., x.r, .85) + uShaft * x.g + uHalo * x.b;
  vec4 b = vec4(0);
  {
    vec2 g = t * vec2(textureSize(uSoft_, 0)) - .5, f = fract(g);
    ivec2 i0 = ivec2(floor(g)), z = textureSize(uSoft_, 0) - 1;
    float sum = 0.;
    for (int k = 0; k < 4; k++) {
      ivec2 q = clamp(i0 + ivec2(k & 1, k >> 1), ivec2(0), z);
      vec2 m = mix(1. - f, f, vec2(k & 1, k >> 1));
      float w = (m.x * m.y + .001) / (.25 + abs(texelFetch(uPre, q, 0).a - c0));
      b += texelFetch(uSoft_, q, 0) * w;
      sum += w;
    }
    b /= sum;
  }  // of the four dots of the small picture, those that lie as far away as this one count most
  vec3 col = mix(sharp, b.rgb, max(max(smoothstep(.40, 1.3, c), b.a), wet * .6));
  col += texture(uBloom, t).rgb * .16;
  vec2 v = vT - .5;
  col *= (1. - dot(v, v) * .75) * uExposure * uTint;
  float l = dot(col, vec3(.2126, .7152, .0722));
  col = max(mix(vec3(l), col, uSat), 0.);
  col = (col * (2.51 * col + .03)) / (col * (2.43 * col + .59) + .14);
  col = pow(clamp(col, 0., 1.), vec3(1. / 2.2));
  col = mix(col, col * col * (3. - 2. * col), .22);
  float n = fract(sin(dot(gl_FragCoord.xy + fract(uTime) * 91., vec2(12.9898, 78.233))) * 43758.5453) - .5;
  col += n * .018;
  col *= 1. - uDim * (.35 + .65 * smoothstep(.2, .9, vT.x)) * .55;
  o = vec4(col * uFade, 1);
}
