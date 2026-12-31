uniform mat4 uTruckInv;
uniform vec4 uThings[8];
float under(vec3 P) {  // dark below the truck and beside what lies on the ground
  vec3 p = (uTruckInv * vec4(P, 1.)).xyz;
  float o = 1.;
  if (p.y < .11 && p.y > -.09) {
    vec2 e = max(abs(p.xz) - vec2(.185, .055), 0.) / .055;
    o -= .74 * exp(-dot(e, e));
    for (int i = 0; i < 4; i++) {
      vec2 c = vec2(i < 2 ? .15 : -.15, (i & 1) == 0 ? .095 : -.095), q = (p.xz - c) / vec2(.050, .034);
      o *= 1. - .62 * exp(-dot(q, q));
    }
  }
  for (int i = 0; i < 8; i++) {
    vec3 d = P - uThings[i].xyz;
    float r = uThings[i].w;
    if (r > 0.) o *= 1. - .6 * exp(-dot(d.xz, d.xz) / (r * r)) * smoothstep(r * 1.6, r * .5, abs(d.y));
  }
  return o;
}
