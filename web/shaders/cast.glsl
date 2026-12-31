//! corners
in vec3 aPos;
#ifdef COPIES
in vec4 iA, iB;
#endif
uniform mat4 uVP, uModel;
void main() {
  vec3 p = aPos;
#ifdef COPIES
  float c = cos(iA.w), s = sin(iA.w);
  p *= iB.xyz;
  p = vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c) + iA.xyz;
#else
  p = (uModel * vec4(p, 1.)).xyz;
#endif
  gl_Position = uVP * vec4(p, 1.);
}

//! colours
void main() {}
