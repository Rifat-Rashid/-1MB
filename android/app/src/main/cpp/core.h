#pragma once
// Shared maths. Axes everywhere: x along the trail, y up, z to the right. Metres, kilograms, seconds.
//
// The sums are done in double and kept in float, exactly as the first version of the game did them, so that a
// trail with a given seed is the same trail. Many lines draw several random numbers in one call. Their order
// matters, and clang works arguments out from left to right.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

constexpr double PI = 3.14159265358979323846, TAU = PI * 2;

inline double clamp(double v, double a = 0, double b = 1) {
  return v < a ? a : v > b ? b : v;
}

inline int clampi(int v, int a, int b) {
  return v < a ? a : v > b ? b : v;
}

inline double lerp(double a, double b, double t) {
  return a + (b - a) * t;
}

inline double smooth(double a, double b, double v) {
  double t = clamp((v - a) / (b - a));
  return t * t * (3 - 2 * t);
}

inline double approach(double v, double target, double step) {
  return v < target ? std::min(target, v + step) : std::max(target, v - step);
}

inline double sign(double v) {
  return v > 0 ? 1 : v < 0 ? -1 : 0;
}

inline double sq(double v) {
  return v * v;
}

inline double hyp2(double a, double b) {
  return std::sqrt(a * a + b * b);
}

inline double hyp(double x, double y, double z = 0) {
  return std::sqrt(x * x + y * y + z * z);
}

inline int ifloor(double v) {
  return (int)std::floor(v);
}

inline int iceil(double v) {
  return (int)std::ceil(v);
}

inline int iround(double v) {
  return (int)std::floor(v + .5);
}  // halves go up, also below nothing

struct Rng {
  uint32_t a;

  explicit Rng(double seed) : a((uint32_t)(int64_t)seed) {}

  double operator()() {
    a += 0x6d2b79f5u;
    uint32_t t = a;
    t = (t ^ (t >> 15)) * (t | 1);
    t ^= t + (t ^ (t >> 7)) * (t | 61);
    return (t ^ (t >> 14)) / 4294967296.0;
  }
};

/** Chance that nobody needs to repeat: spray, wind, birds. One for each thread. */
double chance();

inline double hash2(int x, int y) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return (h ^ (h >> 16)) / 4294967296.0;
}

/** Smooth value noise, 0 to 1. */
inline double noise2(double x, double y) {
  double fx0 = std::floor(x), fy0 = std::floor(y), fx = x - fx0, fy = y - fy0;
  int ix = (int)fx0, iy = (int)fy0;
  fx = fx * fx * fx * (fx * (fx * 6 - 15) + 10);
  fy = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
  double a = hash2(ix, iy), b = hash2(ix + 1, iy), c = hash2(ix, iy + 1), d = hash2(ix + 1, iy + 1);
  return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

inline double fbm(double x, double y, int octaves = 4) {
  double sum = 0, amp = .5, norm = 0;
  for (int i = 0; i < octaves; i++) {
    sum += amp * noise2(x, y);
    norm += amp;
    amp *= .5;
    double t = x * 1.6 - y * 1.2 + 17.3;
    y = x * 1.2 + y * 1.6 - 9.1;
    x = t;
  }
  return sum / norm;
}

struct V3 {
  double x = 0, y = 0, z = 0;

  double& operator[](int i) {
    return i == 0 ? x : i == 1 ? y : z;
  }

  double operator[](int i) const {
    return i == 0 ? x : i == 1 ? y : z;
  }
};

inline V3 operator+(V3 a, V3 b) {
  return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline V3 operator-(V3 a, V3 b) {
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline V3 operator*(V3 a, double s) {
  return {a.x * s, a.y * s, a.z * s};
}

inline V3 mad(V3 a, V3 b, double s) {
  return a + b * s;
}

inline double dot(V3 a, V3 b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline V3 cross(V3 a, V3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline double len(V3 a) {
  return std::sqrt(dot(a, a));
}

inline V3 norm(V3 a) {
  double l = len(a);
  if (l == 0) l = 1;
  return {a.x / l, a.y / l, a.z / l};
}

inline V3 mix(V3 a, V3 b, double t) {
  return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t)};
}

struct V2 {
  double x = 0, y = 0;

  double& operator[](int i) {
    return i ? y : x;
  }

  double operator[](int i) const {
    return i ? y : x;
  }
};

using Quat = std::array<double, 4>;

inline Quat qaxis(double x, double y, double z, double angle) {
  double l = hyp(x, y, z);
  if (l == 0) l = 1;
  double s = std::sin(angle / 2) / l;
  return {x * s, y * s, z * s, std::cos(angle / 2)};
}

inline Quat qmul(const Quat& a, const Quat& b) {
  return {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
          a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
          a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
          a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
}

/** Column after column, as the card wants them. */
struct Mat {
  float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

  float& operator[](int i) {
    return m[i];
  }

  float operator[](int i) const {
    return m[i];
  }
};

Mat operator*(const Mat& a, const Mat& b);
Mat perspective(double fovy, double aspect, double near, double far);
Mat ortho(double w, double h, double near, double far);
Mat lookAt(V3 eye, V3 at, V3 up = {0, 1, 0});

/** From three axes and an origin. */
inline Mat basis(V3 x, V3 y, V3 z, V3 p) {
  Mat o;
  for (int i = 0; i < 3; i++) {
    o[i] = (float)x[i];
    o[4 + i] = (float)y[i];
    o[8 + i] = (float)z[i];
    o[12 + i] = (float)p[i];
  }
  return o;
}

Mat invert(const Mat& a);

inline V3 apply(const Mat& m, V3 v) {
  return {m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12], m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13],
          m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14]};
}

// A picture of four fields that repeat without a seam: soft clouds, other clouds, distance to scattered
// points, a number for each point. Shaders read it for sun patches, moss and grain. The ground reads it too,
// so that snow goes first exactly where the sun falls.
constexpr int TILE_N = 512;
const std::vector<uint8_t>& tile();
/** Makes it, on several cores. Call it once before anything else. */
void makeTile();
/** One channel of it at (u, v), as a shader sees it when softened over 2^lod points. */
double tileAt(int c, double u, double v, int lod);
/** Runs f(0) .. f(n - 1) on as many cores as there are, and waits. */
void together(int n, const std::function<void(int)>& f);
double now();  // seconds
