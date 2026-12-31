uniform sampler2D uMirror;
uniform vec2 uSize, uPlane;
uniform vec3 uTruckAt;
// uPlane: height of the water the mirror was drawn for (-9: none), and pictures per metre at the truck
// what still water shows. What is near stays sharp; the far trees go soft, as they do in the air above it
vec3 mirrored(vec3 P, vec3 N, float ice, vec3 mir) {
  mir = mix(mir, uFogCol * (1. + uFlash), 1. - exp(-uFog * 9.));
  // the wood it mirrors stands in the same haze
  float gap = abs(P.y - uPlane.x);
  if (gap > .16) return mir;
  vec2 m = gl_FragCoord.xy / uSize + N.xz * vec2(.10, .16) * (1. - ice * .8);
  m.y += (uPlane.x - P.y) * uPlane.y;
  vec3 I = normalize(P - uEye);
  I.y = -I.y;
  vec3 T = uTruckAt - P;
  float far = smoothstep(.36, .66, length(T - I * max(dot(T, I), 0.))), l = max(mix(.3, 4., far), ice * 3.);
  vec2 e = exp2(l) * 1.1 / uSize;
  m = clamp(m, .002, .998);
  vec4 r = (textureLod(uMirror, m + e, l) + textureLod(uMirror, m - e, l) +
      textureLod(uMirror, m + vec2(e.x, -e.y), l) + textureLod(uMirror, m + vec2(-e.x, e.y), l)) * .25;
  return mix(mir, r.rgb, r.a * (1. - .82 * far) * smoothstep(.16, .10, gap));
}
