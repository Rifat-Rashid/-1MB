#include "gfx.h"
#include <emscripten/console.h>
#include <cstdlib>

static std::string sourceOf(int part) {
  static const auto lines = [] {
    std::vector<std::string_view> o;
    const char* a = SHADER_LINES;
    for (const char* p = a;; p++)
      if (!*p || *p == '\n') {
        o.emplace_back(a, p - a);
        if (!*p) return o;
        a = p + 1;
      }
  }();
  const uint16_t* p = SHADER_PARTS;
  while (part--) p += *p + 1;
  std::string s;
  for (int i = 1; i <= *p; i++) {
    s += lines[p[i]];
    s += '\n';
  }
  return s;
}

bool has(const char* e) {
  int n = 0;
  glGetIntegerv(GL_NUM_EXTENSIONS, &n);
  for (int i = 0; i < n; i++)
    if (!strcmp((const char*)glGetStringi(GL_EXTENSIONS, i), e)) return true;
  return false;
}

void Program::start(int shader, const char* defines) {
  p = glCreateProgram();
  int k = 0;
  for (GLenum type : {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER}) {
    const std::string s = std::string(
                              "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision "
                              "highp sampler2D;\nprecision highp sampler2DShadow;\n") +
                          defines + sourceOf(shader * 2 + k++);
    const char* c = s.c_str();
    GLuint o = glCreateShader(type);
    glShaderSource(o, 1, &c, nullptr);
    glCompileShader(o);
    glAttachShader(p, o);
    glDeleteShader(o);
  }
  int i = 0;
  for (const char* n : {"aPos", "aNrm", "aCol", "aMat", "iA", "iB", "iC"}) glBindAttribLocation(p, i++, n);
  glLinkProgram(p);
}

bool Program::built() const {
  static const bool can = has("GL_KHR_parallel_shader_compile");
  GLint ok = 1;
  if (can) glGetProgramiv(p, 0x91B1 /* GL_COMPLETION_STATUS_KHR */, &ok);
  return ok;
}

void Program::finish(const char* name) {
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[2000] = "";
    GLuint s[2];
    GLsizei n = 0;
    glGetAttachedShaders(p, 2, &n, s);
    for (int i = 0; i < n; i++) {
      glGetShaderInfoLog(s[i], sizeof log, nullptr, log);
      if (*log) emscripten_console_errorf("shader %s: %s", name, log);
    }
    glGetProgramInfoLog(p, sizeof log, nullptr, log);
    emscripten_console_errorf("link %s: %s", name, log);
    std::abort();
  }
  std::fill(where, where + UNIFORMS, -1);
  all.clear();
  GLint n = 0;
  glGetProgramiv(p, GL_ACTIVE_UNIFORMS, &n);
  for (int i = 0; i < n; i++) {
    char s[64];
    GLint size;
    GLenum type;
    glGetActiveUniform(p, i, sizeof s, nullptr, &size, &type, s);
    const GLint at = glGetUniformLocation(p, s);
    if (char* b = strchr(s, '[')) *b = 0;
    for (int k = 0; k < UNIFORMS; k++)
      if (!strcmp(s, UNIFORM_NAMES[k])) {
        where[k] = (int8_t)all.size();
        U u;
        u.at = at;
        u.type = type;
        u.id = k;
        all.push_back(u);
      }
  }
}

void Program::set(Uniform id, const float* v, int n) {
  const int w = where[id];
  if (w < 0) return;
  U& u = all[w];
  if (u.n == n && !memcmp(u.was, v, n * 4)) return;
  u.n = n;
  memcpy(u.was, v, n * 4);
  switch (u.type) {
    case GL_FLOAT:
      glUniform1fv(u.at, n, v);
      break;
    case GL_FLOAT_VEC2:
      glUniform2fv(u.at, n / 2, v);
      break;
    case GL_FLOAT_VEC3:
      glUniform3fv(u.at, n / 3, v);
      break;
    case GL_FLOAT_VEC4:
      glUniform4fv(u.at, n / 4, v);
      break;
    case GL_FLOAT_MAT4:
      glUniformMatrix4fv(u.at, 1, GL_FALSE, v);
      break;
    default:
      glUniform1i(u.at, (int)*v);
  }
}

GLuint texture(int w, int h, const Format& f, const void* data) {
  GLuint t;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, f.internal, w, h, 0, f.format, f.type, data);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f.mips ? GL_LINEAR_MIPMAP_LINEAR : f.filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f.filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, f.wrap);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, f.wrap);
  if (f.mips) glGenerateMipmap(GL_TEXTURE_2D);
  return t;
}

Target target(int w, int h, const Format& f) {
  Target t{texture(w, h, f), 0, w, h};
  glGenFramebuffers(1, &t.fb);
  glBindFramebuffer(GL_FRAMEBUFFER, t.fb);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
  return t;
}

void sharpen() {
  static const bool can = has("GL_EXT_texture_filter_anisotropic");
  if (!can) return;
  float most = 1;
  glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &most);
  glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(8.f, most));
}

void show(int unit, GLuint tex) {
  glActiveTexture(GL_TEXTURE0 + unit);
  glBindTexture(GL_TEXTURE_2D, tex);
}

void vertexLayout() {
  int o = 0, i = 0;
  for (int n : {3, 3, 3, 4}) {
    glEnableVertexAttribArray(i);
    glVertexAttribPointer(i++, n, GL_FLOAT, GL_FALSE, 52, (void*)(intptr_t)o);
    o += n * 4;
  }
}

static void copyLayout(int from) {
  for (int i = 0; i < 3; i++) {
    glEnableVertexAttribArray(4 + i);
    glVertexAttribPointer(4 + i, 4, GL_FLOAT, GL_FALSE, 48, (void*)(intptr_t)(from * 48 + i * 16));
    glVertexAttribDivisor(4 + i, 1);
  }
}

Geo upload(const Mesh& m, bool copies) {
  Geo g;
  glGenVertexArrays(1, &g.vao);
  glGenBuffers(1, &g.vb);
  glGenBuffers(1, &g.ib);
  glBindVertexArray(g.vao);
  glBindBuffer(GL_ARRAY_BUFFER, g.vb);
  glBufferData(GL_ARRAY_BUFFER, m.v.size() * 4, m.v.data(), GL_STATIC_DRAW);
  vertexLayout();
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ib);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.i.size() * 4, m.i.data(), GL_STATIC_DRAW);
  g.count = m.i.size();
  if (copies) {
    const float none[12] = {};
    attach(g, none, 1);
    g.many = 0;
  }
  glBindVertexArray(0);
  return g;
}

void attach(Geo& g, const float* d, int copies) {
  glBindVertexArray(g.vao);
  if (!g.inst) glGenBuffers(1, &g.inst);
  glBindBuffer(GL_ARRAY_BUFFER, g.inst);
  glBufferData(GL_ARRAY_BUFFER, copies * 48, d, GL_DYNAMIC_DRAW);
  copyLayout(0);
  g.many = copies;
  glBindVertexArray(0);
}

void draw(const Geo& g) {
  glBindVertexArray(g.vao);
  if (g.inst) {
    if (g.many) glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, g.many);
  } else
    glDrawElements(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr);
}

/** Copies `from` to `from + many` only: their numbers are read from further on. */
void drawSome(const Geo& g, int from, int many) {
  if (many <= 0) return;
  glBindVertexArray(g.vao);
  glBindBuffer(GL_ARRAY_BUFFER, g.inst);
  copyLayout(from);
  glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr, many);
}

/** The columns of a sheet of ground that lie between two places along the trail. */
void drawColumns(const Geo& g, double x0, double x1) {
  const int n = g.at.size() - 1;
  int a = 0, b = n;
  while (a < n && g.xs[a + 1] < x0) a++;
  while (b > a && g.xs[b - 1] > x1) b--;
  if (g.at[b] > g.at[a]) {
    glBindVertexArray(g.vao);
    glDrawElements(GL_TRIANGLES, g.at[b] - g.at[a], GL_UNSIGNED_INT, (void*)(intptr_t)(g.at[a] * 4));
  }
}

void scrap(Geo& g) {
  glDeleteVertexArrays(1, &g.vao);
  for (GLuint b : {g.vb, g.ib, g.inst})
    if (b) glDeleteBuffers(1, &b);
  g = {};
}

/** steps: size over distance above which the next finer mesh is taken. leaves: copies are as large as their
 * fourth number says, and every other of the farthest is left out. */
void Herd::make(std::vector<Mesh> meshes, std::vector<double> s, bool l) {
  steps = std::move(s);
  leaves = l;
  for (const Mesh& m : meshes) levels.push_back(upload(m, true));
  out.resize(levels.size());
}

void Herd::set(std::vector<float> all) {
  d = std::move(all);
  n = d.size() / 12;
  size.resize(n);
  for (int i = 0; i < n; i++) {
    const float* q = &d[i * 12];
    size[i] = leaves ? q[3] : std::max(q[4], q[6]);
  }
}

void Herd::pick(const See& s, double reach) {
  const double slope = std::sqrt(1 + s.t * s.t);
  const size_t L = out.size();
  for (auto& o : out) o.clear();
  for (int i = 0; i < n; i++) {
    const float* q = &d[i * 12];
    const double a = q[0] - s.x, b = q[2] - s.z, w = size[i], ahead = a * s.fx + b * s.fz, r = w * 1.6 + .3;
    if (ahead < -r || std::abs(b * s.fx - a * s.fz) > ahead * s.t + r * slope) continue;
    const double far = hyp2(a, b);
    if (far > reach) continue;
    const double k = w / std::max(far, .05);
    size_t l = 0;
    while (l < L - 1 && k < steps[l]) l++;
    if (leaves && l == 2 && (i & 1)) continue;
    out[l].insert(out[l].end(), q, q + 12);
  }
  for (size_t l = 0; l < L; l++) attach(levels[l], out[l].data(), out[l].size() / 12);
}

void Herd::draw(size_t most) const {
  for (size_t l = 0; l < std::min(most, levels.size()); l++)
    if (levels[l].many) ::draw(levels[l]);
}
