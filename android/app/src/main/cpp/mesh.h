#pragma once
// A builder for shapes made in code, and every shape in the game. Vertex: place 3, normal 3, colour 3, matter
// 4 (roughness, metalness, kind, shade: 0 dark corner .. 1 open).
#include "world.h"

namespace KIND {
enum { plain, paint, glass, rubber, lamp, tail, wood, cloth, rock, bark, glow, back, dial };
}

using Poly = std::vector<V2>;
using Path = std::vector<V3>;
using Nums = std::initializer_list<double>;
using Twos = std::initializer_list<V2>;
using Threes = std::initializer_list<V3>;
V3 lin(uint32_t hex);

struct Radius {
  std::function<double(double)> f;

  Radius(double r) : f([r](double) { return r; }) {}

  template <class F, class = std::enable_if_t<!std::is_arithmetic_v<F>>>
  Radius(F g) : f(g) {}
};

struct Mesh {
  std::vector<float> v;
  std::vector<uint32_t> i;
  double c[3] = {.5, .5, .5}, m[4] = {.6, 0, 0, 1};
  int n = 0;

  Mesh& ink(V3 rgb, double rough = .6, double metal = 0, int kind = 0, double shade = 1) {
    c[0] = rgb.x;
    c[1] = rgb.y;
    c[2] = rgb.z;
    m[0] = rough;
    m[1] = metal;
    m[2] = kind;
    m[3] = shade;
    return *this;
  }

  Mesh& ink(uint32_t hex, double rough = .6, double metal = 0, int kind = 0, double shade = 1) {
    return ink(lin(hex), rough, metal, kind, shade);
  }

  int put(V3 p, V3 nn) {
    for (double d : {p.x, p.y, p.z, nn.x, nn.y, nn.z, c[0], c[1], c[2], m[0], m[1], m[2], m[3]})
      v.push_back((float)d);
    return n++;
  }

  void tri(int a, int b, int d) {
    for (int k : {a, b, d}) i.push_back(k);
  }

  void quad(int a, int b, int d, int e) {
    for (int k : {a, b, d, a, d, e}) i.push_back(k);
  }

  V3 at(int k) const {
    return {v[k * 13], v[k * 13 + 1], v[k * 13 + 2]};
  }

  V3 nrm(int k) const {
    return {v[k * 13 + 3], v[k * 13 + 4], v[k * 13 + 5]};
  }

  void at(int k, V3 p) {
    for (int a = 0; a < 3; a++) v[k * 13 + a] = p[a];
  }

  void nrm(int k, V3 p) {
    for (int a = 0; a < 3; a++) v[k * 13 + 3 + a] = p[a];
  }

  Mesh& box(double cx, double cy, double cz, double hx, double hy, double hz, double r = .001);
  Mesh& tube(const Path& pts, const Radius& r, int seg = 8, bool caps = true);

  Mesh& rod(V3 a, V3 b, const Radius& r, int seg = 10) {
    return tube({a, b}, r, seg);
  }

  Mesh& lathe(const Poly& profile, int seg = 24, double crease = .72);
  Mesh& slab(const Poly& poly, double z0, double z1, double bevel = .001);
  Mesh& ball(V3 c, double rx, double ry, double rz, int seg = 14);

  template <class F>
  Mesh& bend(int from, F f) {
    for (int k = from; k < n; k++) at(k, f(at(k)));
    return *this;
  }

  Mesh& place(int from, const Mat& m);
  Mesh& round();
};

Mesh bodyModel(Mesh& glass);
Mesh cabinModel();
Mesh helmModel();
Mesh tyreModel();
Mesh rimModel();
Mesh axleModel();
Mesh unitRod(uint32_t hex, double r, double metal = .7);
Mesh shockModel();
Mesh coilModel();
Mesh cargoModel(int which);
Mesh rockModel(int seed, int n = 30);
Mesh trunkModel(int seed, int S = 48, int H = 26, double high = 4.2);
Mesh fixedModel(int c);
Mesh sheetModel(int nx, int nz);
