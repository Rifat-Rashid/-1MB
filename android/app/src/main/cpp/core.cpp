#include "core.h"
#include <atomic>
#include <ctime>
#include <thread>

double now() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec * 1e-9;
}

double chance() {
  thread_local Rng r(std::fmod(now() * 1e6, 4e9) + (double)((uintptr_t)&r % 65521));
  return r();
}

void together(int n, const std::function<void(int)>& f) {
  std::atomic<int> next{0};
  auto work = [&] {
    for (int i; (i = next++) < n;) f(i);
  };
  int k = std::min(n, std::max(1, (int)std::thread::hardware_concurrency()));
  std::vector<std::thread> t;
  for (int i = 1; i < k; i++) t.emplace_back(work);
  work();
  for (auto& x : t) x.join();
}

Mat operator*(const Mat& a, const Mat& b) {
  Mat o;
  for (int c = 0; c < 4; c++)
    for (int r = 0; r < 4; r++)
      o[c * 4 + r] =
          a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
  return o;
}

Mat perspective(double fovy, double aspect, double near, double far) {
  double f = 1 / std::tan(fovy / 2);
  Mat o;
  std::memset(o.m, 0, sizeof o.m);
  o[0] = f / aspect;
  o[5] = f;
  o[10] = (far + near) / (near - far);
  o[11] = -1;
  o[14] = 2 * far * near / (near - far);
  return o;
}

Mat ortho(double w, double h, double near, double far) {
  Mat o;
  o[0] = 1 / w;
  o[5] = 1 / h;
  o[10] = -2 / (far - near);
  o[14] = -(far + near) / (far - near);
  return o;
}

Mat lookAt(V3 eye, V3 at, V3 up) {
  V3 f = norm(at - eye), s = norm(cross(f, up)), u = cross(s, f);
  Mat o;
  const V3 a[3] = {s, u, f * -1};
  for (int r = 0; r < 3; r++) {
    for (int c = 0; c < 3; c++) o[c * 4 + r] = a[r][c];
    o[12 + r] = -dot(a[r], eye);
  }
  return o;
}

Mat invert(const Mat& M) {
  double a[16];
  for (int i = 0; i < 16; i++) a[i] = M[i];
  Mat o;
  double b00 = a[0] * a[5] - a[1] * a[4], b01 = a[0] * a[6] - a[2] * a[4], b02 = a[0] * a[7] - a[3] * a[4],
         b03 = a[1] * a[6] - a[2] * a[5], b04 = a[1] * a[7] - a[3] * a[5], b05 = a[2] * a[7] - a[3] * a[6];
  double b06 = a[8] * a[13] - a[9] * a[12], b07 = a[8] * a[14] - a[10] * a[12],
         b08 = a[8] * a[15] - a[11] * a[12], b09 = a[9] * a[14] - a[10] * a[13],
         b10 = a[9] * a[15] - a[11] * a[13], b11 = a[10] * a[15] - a[11] * a[14];
  double d = 1 / (b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06);
  o[0] = (a[5] * b11 - a[6] * b10 + a[7] * b09) * d;
  o[1] = (a[2] * b10 - a[1] * b11 - a[3] * b09) * d;
  o[2] = (a[13] * b05 - a[14] * b04 + a[15] * b03) * d;
  o[3] = (a[10] * b04 - a[9] * b05 - a[11] * b03) * d;
  o[4] = (a[6] * b08 - a[4] * b11 - a[7] * b07) * d;
  o[5] = (a[0] * b11 - a[2] * b08 + a[3] * b07) * d;
  o[6] = (a[14] * b02 - a[12] * b05 - a[15] * b01) * d;
  o[7] = (a[8] * b05 - a[10] * b02 + a[11] * b01) * d;
  o[8] = (a[4] * b10 - a[5] * b08 + a[7] * b06) * d;
  o[9] = (a[1] * b08 - a[0] * b10 - a[3] * b06) * d;
  o[10] = (a[12] * b04 - a[13] * b02 + a[15] * b00) * d;
  o[11] = (a[9] * b02 - a[8] * b04 - a[11] * b00) * d;
  o[12] = (a[5] * b07 - a[4] * b09 - a[6] * b06) * d;
  o[13] = (a[0] * b09 - a[1] * b07 + a[2] * b06) * d;
  o[14] = (a[13] * b01 - a[12] * b03 - a[14] * b00) * d;
  o[15] = (a[8] * b03 - a[9] * b01 + a[10] * b00) * d;
  return o;
}

static std::vector<uint8_t> TILE;
static std::vector<float> SOFT[2][3];  // channel, lod

const std::vector<uint8_t>& tile() {
  return TILE;
}

static std::vector<float> field(int oct, int base, int seed) {
  const int n = TILE_N;
  std::vector<float> f(n * n, 0.f);
  double amp = 1, sum = 0;
  for (int o = 0; o < oct; o++) {
    const int c = base << o;
    std::vector<float> g(c * c);
    for (int i = 0; i < c * c; i++) g[i] = (float)hash2(i + seed * 991, o * 77 + seed);
    for (int y = 0; y < n; y++) {
      double v = (double)y / n * c;
      int j = (int)v, j1 = (j + 1) % c;
      double b = v - j, t = b * b * (3 - 2 * b);
      for (int x = 0; x < n; x++) {
        double u = (double)x / n * c;
        int i = (int)u, i1 = (i + 1) % c;
        double a = u - i, s = a * a * (3 - 2 * a);
        f[y * n + x] +=
            amp * lerp(lerp(g[j * c + i], g[j * c + i1], s), lerp(g[j1 * c + i], g[j1 * c + i1], s), t);
      }
    }
    sum += amp;
    amp *= .52;
  }
  (void)sum;
  double lo = 9, hi = -9;
  for (float v : f) {
    lo = std::min(lo, (double)v);
    hi = std::max(hi, (double)v);
  }
  for (float& v : f) v = (float)((v - lo) / (hi - lo));
  return f;
}

void makeTile() {
  if (!TILE.empty()) return;
  const int n = TILE_N, c = 24, rows = 16;
  std::vector<uint8_t> out(n * n * 4);
  std::vector<float> F[2];
  std::vector<std::array<double, 3>> P(c * c);
  for (int i = 0; i < c * c; i++) P[i] = {hash2(i, 5), hash2(i, 6), hash2(i, 7)};
  together(2 + rows, [&](int job) {
    if (job < 2) {
      F[job] = field(6, job ? 5 : 4, job ? 2 : 1);
      return;
    }
    const int r = job - 2;
    for (int y = r * n / rows; y < (r + 1) * n / rows; y++)
      for (int x = 0; x < n; x++) {
        double u = (double)x / n * c, v = (double)y / n * c, d = 9, id = 0;
        int i = (int)u, j = (int)v;
        for (int b = -1; b <= 1; b++)
          for (int a = -1; a <= 1; a++) {
            const auto& p = P[(j + b + c) % c * c + (i + a + c) % c];
            double q = sq(i + a + p[0] - u) + sq(j + b + p[1] - v);
            if (q < d) {
              d = q;
              id = p[2];
            }
          }
        int o = (y * n + x) * 4;
        out[o + 2] = (uint8_t)(std::min(1.0, std::sqrt(d) * .8) * 255);
        out[o + 3] = (uint8_t)(id * 255);
      }
  });
  for (int i = 0; i < n * n; i++) {
    out[i * 4] = (uint8_t)((double)F[0][i] * 255);
    out[i * 4 + 1] = (uint8_t)((double)F[1][i] * 255);
  }
  for (int k = 0; k < 2; k++) {
    auto& s = SOFT[k];
    s[0].resize(n * n);
    for (int i = 0; i < n * n; i++) s[0][i] = (float)(out[i * 4 + k] / 255.0);
    for (int l = 1; l < 3; l++) {
      const int m = n >> l;
      const auto& a = s[l - 1];
      s[l].resize(m * m);
      for (int y = 0; y < m; y++)
        for (int x = 0; x < m; x++)
          s[l][y * m + x] = (float)(((double)a[y * 4 * m + x * 2] + a[y * 4 * m + x * 2 + 1] +
                                     a[(y * 2 + 1) * 2 * m + x * 2] + a[(y * 2 + 1) * 2 * m + x * 2 + 1]) /
                                    4);
    }
  }
  TILE = std::move(out);
}

double tileAt(int c, double u, double v, int lod) {
  const float* f = SOFT[c][lod].data();
  const int n = TILE_N >> lod, m = n - 1;
  double x = u * n - .5, y = v * n - .5;
  int i = ifloor(x), j = ifloor(y);
  double a = x - i, b = y - j;
  int p = (j & m) * n, q = ((j + 1) & m) * n;
  return (f[p + (i & m)] * (1 - a) + f[p + ((i + 1) & m)] * a) * (1 - b) +
         (f[q + (i & m)] * (1 - a) + f[q + ((i + 1) & m)] * a) * b;
}
