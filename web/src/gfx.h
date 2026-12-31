#pragma once
// Small helpers over OpenGL ES 3.0.
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include "mesh.h"
#include "shaders.h"

struct Program {
  struct U {
    GLint at;
    GLenum type;
    uint8_t id;
    int8_t n = 0;
    float was[32];
  };

  GLuint p = 0;
  std::vector<U> all;
  int8_t where[UNIFORMS];
  void start(int shader, const char* defines);
  bool built() const;             // or is the driver still busy with it?
  void finish(const char* name);  // the driver may build many side by side between the two
  /** Sets it if the program knows it and it is not what it was. The program must be in use. */
  void set(Uniform id, const float* v, int n);

  void set(Uniform id, double v) {
    float f = (float)v;
    set(id, &f, 1);
  }

  void set(Uniform id, V3 v) {
    float f[3] = {(float)v.x, (float)v.y, (float)v.z};
    set(id, f, 3);
  }

  void set(Uniform id, const Mat& m) {
    set(id, m.m, 16);
  }

  void set(Uniform id, std::initializer_list<double> v) {
    float f[32];
    int n = 0;
    for (double d : v) f[n++] = (float)d;
    set(id, f, n);
  }

  template <size_t N>
  void set(Uniform id, const float (&v)[N]) {
    set(id, v, (int)N);
  }
};

/** What most programs want to know, for one picture. */
struct Common {
  struct E {
    float v[32];
    int n = 0;
  } e[UNIFORMS];

  float* room(Uniform id, int n) {
    e[id].n = n;
    return e[id].v;
  }

  void set(Uniform id, double v) {
    *room(id, 1) = (float)v;
  }

  void set(Uniform id, V3 v) {
    float* f = room(id, 3);
    f[0] = v.x;
    f[1] = v.y;
    f[2] = v.z;
  }

  void set(Uniform id, const Mat& m) {
    std::copy(m.m, m.m + 16, room(id, 16));
  }

  void set(Uniform id, std::initializer_list<double> v) {
    float* f = room(id, (int)v.size());
    for (double d : v) *f++ = (float)d;
  }
};

struct Format {
  GLenum internal = GL_RGBA8, format = GL_RGBA, type = GL_UNSIGNED_BYTE, filter = GL_LINEAR,
         wrap = GL_CLAMP_TO_EDGE;
  bool mips = false;
};

GLuint texture(int w, int h, const Format& f, const void* data = nullptr);

struct Target {
  GLuint tex = 0, fb = 0;
  int w = 0, h = 0;
};

Target target(int w, int h, const Format& f = {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT});
void sharpen();  // the texture that is bound: read it well at a slant
void show(int unit, GLuint tex);
bool has(const char* extension);

struct Geo {
  GLuint vao = 0, vb = 0, ib = 0, inst = 0;
  int count = 0, many = 0;
  std::vector<double> xs;
  std::vector<int> at;
  std::vector<float> x;
};  // xs, at: a sheet's columns. x: where copies stand, in order

Geo upload(const Mesh& m, bool copies = false);
void vertexLayout();  // of the buffer that is bound
/** Twelve numbers a copy. */
void attach(Geo& g, const float* d, int copies);
void draw(const Geo& g);
void drawSome(const Geo& g, int from, int many);
void drawColumns(const Geo& g, double x0, double x1);
void scrap(Geo& g);

/** Many copies of one thing in up to four degrees of detail. `pick` finds those an eye can see and sorts them
 * by how large they look, so the card is only given what shows. */
struct Herd {
  struct See {
    double x = 0, z = 0, fx = 0, fz = 0, t = 0, k = -1;
  };

  std::vector<Geo> levels;
  std::vector<std::vector<float>> out;
  std::vector<float> d, size;
  std::vector<double> steps;
  bool leaves = false;
  int n = 0;
  void make(std::vector<Mesh> meshes, std::vector<double> steps, bool leaves = false);
  void set(std::vector<float> d);
  void pick(const See& s, double reach);
  void draw(size_t most = 9) const;
};
