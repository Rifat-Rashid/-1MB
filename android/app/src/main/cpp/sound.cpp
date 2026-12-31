#include "sound.h"
#include <aaudio/AAudio.h>
#include <complex>

/** A smooth filter with two poles, for two ears. Lowpass and highpass take their sharpness in decibels,
 * bandpass as a plain number: so do browsers, where these sounds were tuned. */
struct Filter {
  int type = 1;
  float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1[2] = {}, x2[2] = {}, y1[2] = {}, y2[2] = {};

  void tune(double f, double q, double rate) {
    const double w = TAU * clamp(f, 10, rate * .49) / rate, c = std::cos(w),
                 a = std::sin(w) / (2 * (type == 1 ? q : std::pow(10, q / 20))), n = 1 / (1 + a);
    if (type == 1) {
      b0 = a * n;
      b1 = 0;
      b2 = -b0;
    } else {
      const double k = type ? 1 + c : 1 - c;
      b0 = b2 = k / 2 * n;
      b1 = (type ? -k : k) * n;
    }
    a1 = -2 * c * n;
    a2 = (1 - a) * n;
  }

  float run(int e, float x) {
    const float y = b0 * x + b1 * x1[e] + b2 * x2[e] - a1 * y1[e] - a2 * y2[e];
    x2[e] = x1[e];
    x1[e] = x;
    y2[e] = y1[e];
    y1[e] = y;
    return y;
  }
};

/** What the game turns, and how fast it follows: the value goes a share 1/e nearer in `ease` seconds. */
struct Dial {
  std::atomic<float> to{0}, ease{.05f};
  float v = 0;

  void step(float dt) {
    v +=
        (to.load(std::memory_order_relaxed) - v) * (1 - std::exp(-dt / ease.load(std::memory_order_relaxed)));
  }
};

/** Something short. noise: through a filter; else a note through up to three pitches. */
struct Voice {
  bool noise = false, triangle = false;
  int n = 1;
  float f[3] = {}, q = 1, vol = 0, len = 0, delay = 0, rise = .012f, pan = 0, far = 0, slide = 1;
  Filter filter;
  int at = 0;
  uint32_t from = 0;
  double phase = 0;
  float env = 0, pitch = 0;
};

enum {
  RAIN,
  PATTER,
  WIND,
  CROWNS,
  SLOSH,
  STREAM,
  RUSTLE,
  ROLL,
  HISSES,
  MOTOR = HISSES,
  TWIN,
  CUT,
  PULL,
  GEAR,
  GEARS,
  SONG,
  TREADS,
  CRICKETS,
  WIND_F,
  SLOSH_F,
  ROLL_F,
  LOUD,
  DIALS
};

constexpr int CHUNK = 32, PART = 512;
using C = std::complex<float>;

static void fft(std::vector<C>& a, bool back) {
  static const std::vector<C> turns = [] {
    std::vector<C> w(PART);
    for (int i = 0; i < PART; i++) w[i] = std::polar(1.f, float(-PI * i / PART));
    return w;
  }();
  const int n = a.size();
  for (int i = 1, j = 0; i < n; i++) {
    int b = n >> 1;
    for (; j & b; b >>= 1) j ^= b;
    j ^= b;
    if (i < j) std::swap(a[i], a[j]);
  }
  for (int L = 2; L <= n; L <<= 1)
    for (int i = 0; i < n; i += L)
      for (int k = 0, s = n / L; k < L / 2; k++) {
        C w = turns[k * s];
        if (back) w = std::conj(w);
        const C u = a[i + k], t = a[i + k + L / 2],
                v{t.real() * w.real() - t.imag() * w.imag(), t.real() * w.imag() + t.imag() * w.real()};
        a[i + k] = u + v;
        a[i + k + L / 2] = u - v;
      }
}

struct Synth {
  AAudioStream* stream = nullptr;
  std::atomic<bool> lost{false};
  double rate = 0;
  Dial dial[DIALS];
  Voice post[128];
  std::atomic<uint32_t> in{0}, out{0};
  std::vector<Voice> live;
  Rng r{77};  // post: from the game to the sound, one writer and one reader
  std::vector<float> noise[2], crickets[2], motor, triangle;
  int loop = 900;

  struct {
    Filter f;
    double q, pitch;
    uint32_t at;
  } hiss[HISSES];

  Filter motorF, gearF;
  double pMotor = 0, pTwin = 0, pGear = 0, pSong = 0, pTread = 0;
  uint32_t cricket = 0;
  std::vector<std::vector<C>> room, heard;
  std::vector<C> block;
  std::vector<C> given, answer;
  int part = 0, fill = 0;
  float knee = 1, make = 1, seen = 1, gain = 1, thr = .158489f, k = 5;

  static float wave(const std::vector<float>& t, double& p, double f, double rate) {
    const double x = p * 2048;
    const int i = (int)x;
    const float v = t[i] + (t[i + 1] - t[i]) * float(x - i);
    p += f / rate;
    p -= std::floor(p);
    return v;
  }

  void build(double R) {
    if (R == rate) return;
    rate = R;
    auto w = [&] { return r() * 2 - 1; };
    {
      const int n = R * .95, M = (n + PART - 1) / PART;
      std::vector<float> d[2];
      double sum = 0;
      for (auto& e : d) {
        e.assign(M * PART + PART, 0);
        double low = 0;
        for (int i = 0; i < n; i++) {
          const double t = (double)i / n;
          low += (w() - low) * (.55 - .45 * t);
          e[i] = t < .012 ? 0 : low * std::pow(1 - t, 3.2);
          sum += e[i] * e[i];
        }
      }  // the wood answers: a second of thinning, darkening noise, different for each ear
      const double scale = .00125 * 44100 / R / std::max(std::sqrt(sum / (2.0 * n)), .000125);
      room.clear();
      for (int p = 0; p + 1 <= M; p++) {
        std::vector<C> a(PART * 2), b(PART * 2);
        for (int i = 0; i < PART; i++) {
          const int o = (p + 1) * PART + i;
          a[i] = float(d[0][o] * scale);
          b[i] = float(d[1][o] * scale);
        }
        fft(a, false);
        fft(b, false);
        a.insert(a.end(), b.begin(), b.end());
        room.push_back(a);
      }  // it begins one part late, which is just how long the working out takes
      heard.assign(room.size(), std::vector<C>(PART * 2));
      block.assign(PART * 2, 0);
      given.assign(PART * 2, 0);
      answer.assign(PART, 0);
      part = fill = 0;
    }
    {
      const int n = R * 4;
      for (auto& d : noise) {
        d.resize(n);
        double p = 0, q = 0, s = 0;
        for (int i = 0; i < n; i++) {
          const double x = w();
          p = .99765 * p + x * .099;
          q = .963 * q + x * .2965;
          s = .57 * s + x * 1.0526;
          d[i] = (p + q + s + x * .1848) * .30;
        }
        for (int i = 0; i < loop; i++) d[i] = lerp(d[n - loop + i], d[i], (double)i / loop);
      }
    }  // noise with as much in every octave, as wind and water have it; two ears
    {
      static const struct {
        int type;
        double f, q;
      } H[HISSES] = {{2, 2600, .3}, {1, 1150, .5}, {1, 230, .6},  {1, 2400, .35},
                     {1, 700, .8},  {1, 1500, .9}, {2, 3600, .5}, {1, 620, .7}};

      for (int i = 0; i < HISSES; i++) {
        hiss[i].f = {};
        hiss[i].f.type = H[i].type;
        hiss[i].q = H[i].q;
        hiss[i].pitch = H[i].f;
        hiss[i].f.tune(H[i].f, H[i].q, R);
        hiss[i].at = r() * 3 * R;
      }
    }
    motorF.type = gearF.type = 0;
    gearF.tune(3200, 1, R);
    auto table = [](std::vector<float>& t, auto part, int N) {
      t.assign(2049, 0);
      double most = 0;
      for (int i = 0; i < 2048; i++) {
        double v = 0;
        for (int k = 1; k < N; k++) v += part(k) * std::sin(TAU * k * i / 2048);
        t[i] = v;
        most = std::max(most, std::abs(v));
      }
      for (float& v : t) v /= most;
      t[2048] = t[0];
    };
    table(motor, [](int i) { return (i % 3 ? .55 : 1.3) / std::pow(i, 1.05); }, 25);
    table(
        triangle, [](int i) { return i % 2 ? (i % 4 == 1 ? 1. : -1.) / (i * i) : 0; },
        14);  // motor: three poles and brushes, so every third overtone sticks out
    {
      const int m = R * 3;
      for (auto& d : crickets) d.assign(m, 0);
      auto chirp = [&](double every, double off, double f, double l, double q) {
        const int e = .021 * R;
        for (double s = off; s < 3; s += every)
          for (int p = 0; p < 3; p++) {
            const int a = (s + p * .034) * R;
            for (int i = 0; i < e; i++) {
              const double v = std::sin(TAU * f * i / R) * sq(std::sin(PI * i / e));
              crickets[0][(a + i) % m] += v * l;
              crickets[1][(a + i) % m] += v * q;
            }
          }
      };
      chirp(.5, .05, 4460, .9, .2);
      chirp(.75, .22, 4810, .15, .7);
      chirp(.6, .41, 4180, .22, .26);  // three seconds that fit end to end, one to the left, one to the
                                       // right, and a soft trill behind
      for (int i = 0; i < m; i++) {
        const double v = std::sin(TAU * 3300 * i / R) * (.5 + .5 * std::sin(TAU * 38 * i / R)) * .07;
        crickets[0][i] += v;
        crickets[1][i] += v;
      }
    }
    {
      double lo = .1, hi = 10000;
      k = 5;
      const double at = std::pow(10, 14 / 20.);
      auto db = [&](double x) { return 20 * std::log10(squeeze(x)); };
      for (int i = 0; i < 15; i++) {
        const double slope = (db(at * 1.001) - db(at)) / (20 * std::log10(1.001));
        (slope < 1 / 3.5 ? hi : lo) = k;
        k = std::sqrt(lo * hi);
      }
      make = std::pow(1 / squeeze(1), .6);
    }
    live.reserve(256);
  }

  /** Loudness in, loudness out: untouched up to -16 dB, then bent. */
  double squeeze(double x) const {
    return x < thr ? x : thr + (1 - std::exp(-k * (x - thr))) / k;
  }

  void echo() {  // the last 512 samples, with everything the wood still has of the seconds before
    fft(block, false);
    auto& h = heard[part];
    const int N = PART * 2;
    h = block;
    std::vector<C>& y = given;
    std::fill(y.begin(), y.end(), C());
    const int M = room.size();
    static thread_local std::vector<C> l, q;
    l.assign(N, 0);
    q.assign(N, 0);
    for (int p = 0; p < M; p++) {
      const auto& X = heard[(part - p + M) % M];
      const C *A = room[p].data(), *B = A + N;
      for (int i = 0; i <= PART; i++) {
        const C z = X[i], c = std::conj(X[(N - i) & (N - 1)]);
        const float ar = (z.real() + c.real()) * .5f, ai = (z.imag() + c.imag()) * .5f,
                    br = (z.imag() - c.imag()) * .5f, bi = (c.real() - z.real()) * .5f;
        l[i] += C(ar * A[i].real() - ai * A[i].imag(), ar * A[i].imag() + ai * A[i].real());
        q[i] += C(br * B[i].real() - bi * B[i].imag(), br * B[i].imag() + bi * B[i].real());
      }
    }
    for (int i = 0; i < N; i++) {
      const C a = i <= PART ? l[i] : std::conj(l[N - i]), b = i <= PART ? q[i] : std::conj(q[N - i]);
      y[i] = {a.real() - b.imag(), a.imag() + b.real()};
    }
    fft(y, true);
    for (int i = 0; i < PART; i++) {
      answer[i] = y[i + PART] / (float)N;
    }
    part = (part + 1) % M;
  }

  void chunk(float* o, int n) {
    const float dt = n / rate;
    for (Dial& d : dial)
      if (&d != &dial[LOUD]) d.step(dt);
    float dry[2][CHUNK] = {}, far[2][CHUNK] = {};
    const float loudTo = dial[LOUD].to, ease = 1 - std::exp(-1 / (rate * .05));
    hiss[WIND].f.tune(dial[WIND_F].v, hiss[WIND].q, rate);
    hiss[SLOSH].f.tune(dial[SLOSH_F].v, hiss[SLOSH].q, rate);
    hiss[ROLL].f.tune(dial[ROLL_F].v, hiss[ROLL].q, rate);
    motorF.tune(dial[CUT].v, 1.4, rate);
    const uint32_t N = noise[0].size(), M = crickets[0].size();
    for (int h = 0; h < HISSES; h++) {
      auto& s = hiss[h];
      const float g = dial[h].v;
      if (g < 1e-5f && dial[h].to < 1e-5f) continue;
      for (int i = 0; i < n; i++) {
        float a = g;
        if (h == ROLL)
          a *= .65f + .35f * (float)std::sin(TAU * pTread), pTread += dial[TREADS].v / rate,
              pTread -= std::floor(pTread);
        for (int e = 0; e < 2; e++) dry[e][i] += s.f.run(e, noise[e][s.at]) * a;
        if (++s.at >= N) s.at = loop;
      }
    }  // tyres: noise that swells and fades with every row of blocks that comes round
    if (dial[PULL].v > 1e-6f || dial[PULL].to > 0)
      for (int i = 0; i < n; i++) {
        const float v = motorF.run(0, wave(motor, pMotor, dial[MOTOR].v, rate) +
                                          wave(motor, pTwin, dial[TWIN].v, rate)) *
                        dial[PULL].v,
                    g = gearF.run(0, wave(triangle, pGear, dial[GEAR].v, rate)) * dial[GEARS].v,
                    t = std::sin(TAU * pSong) * dial[SONG].v;
        pSong += 1960 / rate;
        pSong -= std::floor(pSong);
        for (int e = 0; e < 2; e++) {
          dry[e][i] += v + g + t;
          far[e][i] += v * .10f;
        }
      }  // two voices a hair apart, gears above, and the thin song of the speed control
    if (const float g = dial[CRICKETS].v; g > 1e-6f)
      for (int i = 0; i < n; i++) {
        for (int e = 0; e < 2; e++) {
          const float v = crickets[e][cricket] * g;
          dry[e][i] += v;
          far[e][i] += v * .5f;
        }
        if (++cricket >= M) cricket = 0;
      }
    for (uint32_t a = out.load(std::memory_order_relaxed), b = in.load(std::memory_order_acquire); a != b;
         out.store(++a, std::memory_order_release)) {
      if (live.size() < 200) {
        live.push_back(post[a & 127]);
        Voice& v = live.back();
        v.at = -int(v.delay * rate);
        v.from = r() * 3 * rate;
      }
    }
    for (size_t j = 0; j < live.size();) {
      if (one(live[j], dry, far, n))
        j++;
      else {
        live[j] = live.back();
        live.pop_back();
      }
    }
    for (int i = 0; i < n; i++) {
      Dial& L = dial[LOUD];
      L.v += (loudTo - L.v) * ease;
      block[PART + fill] = {far[0][i], far[1][i]};
      float x[2] = {(dry[0][i] + answer[fill].real() * .9f) * L.v,
                    (dry[1][i] + answer[fill].imag() * .9f) * L.v};
      if (++fill == PART) {
        fill = 0;
        std::vector<C>& keep = kept;
        keep.assign(block.begin() + PART, block.end());
        echo();
        std::copy(keep.begin(), keep.end(), block.begin());
      }
      const float a = std::max(std::abs(x[0]), std::abs(x[1])), want = a < 1e-4f ? 1 : squeeze(a) / a;
      gain += (want - gain) * (want < gain ? fall : rise);
      for (int e = 0; e < 2; e++) o[i * 2 + e] = clamp(x[e] * gain * make, -1, 1);
    }
  }

  std::vector<C> kept;
  float fall = 0, rise = 0;

  bool one(Voice& v, float dry[2][CHUNK], float far[2][CHUNK], int n) {
    int i = 0;
    if (v.at < 0) {
      const int k = std::min(n, -v.at);
      v.at += k;
      i = k;
      if (i >= n) return true;
    }
    const int end = v.len * rate, up = std::max(1, int(v.rise * rate)),
              hold = v.noise ? up : std::max(up, int(v.len * .45 * rate));
    const float drop = std::pow(1e-4f / v.vol, 1.f / std::max(1, end - hold));
    if (v.noise) {
      if (!v.at || v.slide != 1)
        v.filter.tune(v.f[0] * std::pow(v.slide, std::min(1.f, (float)v.at / end)), v.q, rate);
    }
    const double p = v.pan, xs = p <= 0 ? p + 1 : p, xm = (p + 1) / 2;
    const float c = std::cos(xs * PI / 2), s = std::sin(xs * PI / 2), ml = std::cos(xm * PI / 2),
                mr = std::sin(xm * PI / 2);
    const uint32_t N = noise[0].size();
    float bend = 1;
    if (!v.noise) {
      const float t = std::min(.99999f, (float)v.at / end) * std::max(1, v.n - 1);
      const int a = (int)t;
      const float to = v.f[std::min(a + 1, v.n - 1)];
      v.pitch = v.f[a] * std::pow(to / v.f[a], t - a);
      bend = std::pow(to / v.f[a], (float)std::max(1, v.n - 1) / end);
    }
    for (; i < n; i++, v.at++) {
      if (v.at >= end) return false;
      if (v.at < up)
        v.env = v.vol * v.at / up;
      else if (v.at <= hold)
        v.env = v.vol;
      else
        v.env *= drop;
      float L, R;
      if (v.noise) {
        const uint32_t o = (v.from + v.at) % N;
        const float a = v.filter.run(0, noise[0][o]) * v.env, b = v.filter.run(1, noise[1][o]) * v.env;
        if (p <= 0) {
          L = a + b * c;
          R = b * s;
        } else {
          L = a * c;
          R = b + a * s;
        }
      } else {
        const float a = (v.triangle ? wave(triangle, v.phase, v.pitch, rate)
                                    : (v.phase += v.pitch / rate, (float)std::sin(TAU * v.phase))) *
                        v.env;
        v.pitch *= bend;
        L = a * ml;
        R = a * mr;
      }
      dry[0][i] += L;
      dry[1][i] += R;
      far[0][i] += L * v.far;
      far[1][i] += R * v.far;
    }
    return true;
  }

  static aaudio_data_callback_result_t feed(AAudioStream*, void* me, void* o, int32_t n) {
    Synth& s = *(Synth*)me;
    float* f = (float*)o;
    while (n > 0) {
      const int k = std::min<int>(n, CHUNK);
      s.chunk(f, k);
      f += k * 2;
      n -= k;
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
  }

  bool start() {
    AAudioStreamBuilder* b;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setDataCallback(b, feed, this);
    AAudioStreamBuilder_setErrorCallback(
        b, [](AAudioStream*, void* me, aaudio_result_t) { ((Synth*)me)->lost = true; }, this);
    const bool ok = AAudioStreamBuilder_openStream(b, &stream) == AAUDIO_OK;
    AAudioStreamBuilder_delete(b);
    if (!ok) {
      stream = nullptr;
      return false;
    }
    build(AAudioStream_getSampleRate(stream));
    fall = 1 - std::exp(-1 / (rate * .004));
    rise = 1 - std::exp(-1 / (rate * .18));
    AAudioStream_setBufferSizeInFrames(stream,
                                       std::max(AAudioStream_getFramesPerBurst(stream) * 3, int(rate * .02)));
    return AAudioStream_requestStart(stream) == AAUDIO_OK;
  }

  void end() {
    if (stream) {
      AAudioStream_close(stream);
      stream = nullptr;
    }
    lost = false;
  }
};

Sound::Sound() : s(std::make_unique<Synth>()) {
  static const std::pair<int, float> FIRST[] = {{MOTOR, 40},  {TWIN, 40.4f}, {CUT, 500},     {GEAR, 120},
                                                {TREADS, 20}, {WIND_F, 230}, {SLOSH_F, 700}, {ROLL_F, 620}};
  for (auto [d, v] : FIRST) {
    s->dial[d].to = v;
    s->dial[d].v = v;
    set[d] = v;
  }
}

Sound::~Sound() {
  close();
}

void Sound::open() {
  if (s->stream) return;
  s->dial[LOUD].to = on ? .85f : 0;
  if (!s->start()) s->end();
}

void Sound::close() {
  s->end();
}

void Sound::toggle() {
  on = !on;
  s->dial[LOUD].to = on ? .85f : 0;
}

void Sound::step(double dt, const Truck& T, const Weather& sky) {
  time += dt;
  if (s->lost) {
    close();
    open();
  }
  if (s->stream && (on || wait > 0)) play(dt, T, sky);
}

void Sound::to(int d, double v, double ease) {
  if (std::abs(v - set[d]) < std::max(1e-4, std::abs(set[d]) * .008)) return;
  set[d] = v;
  s->dial[d].ease = ease;
  s->dial[d].to = v;
}

void Sound::play(double dt, const Truck& T, const Weather& sky) {
  const Now& n = sky.now;
  auto r = chance;
  hush -= dt;
  if (hush < 0)
    for (const Knock& k : T.knocks)
      if (k.hard > .22) {
        bang(k.shell, clamp(k.hard));
        hush = .07;
        break;
      }
  if (sky.bolt) thunder();
  if ((wait -= dt) > 0) return;
  const double d = 1 / 30. - wait;
  wait = 1 / 30.;
  double spin = 0, slip = 0, wet = 0, down = 0, leafy = 0;
  for (const Wheel& w : T.wheels) {
    down += w.load > .2 ? .25 : 0;
    spin += std::abs(w.spin) / 4;
    slip += w.slip / 4;
    wet += w.wet / 4;
    leafy += w.leafy / 4;
  }
  const double v = len(T.body.v), x = T.body.p.x, work = clamp(T.drive * .4), turns = spin > .3 ? 1 : 0,
               buzz = 38 + spin * 15;
  const Wheel& W = T.wheels[2];
  const Ground kind = W.ground;
  to(MOTOR, buzz, .035);
  to(TWIN, buzz * 1.007 + .3, .035);
  to(CUT, 380 + spin * 34 + work * 2300, .04);
  to(PULL, turns * (.020 + work * .050), .04);
  to(GEAR, 90 + spin * 41, .035);
  to(GEARS, turns * (.006 + std::min(spin, 30.) * .0006 + work * .006));
  to(SONG, work * std::exp(-spin / 7) * .012, .03);
  to(TREADS, clamp(spin / TAU * TREAD::ring, 8, 160));
  to(ROLL_F, kind == SNOW ? 1700 : kind == MUD ? 320 : kind == ICE ? 3000 : kind == STONE ? 900 : 560);
  to(ROLL, down * clamp(v * .20 + slip * .30, 0, .34) * (kind == ICE ? .35 : 1));
  to(RUSTLE, clamp(leafy * 3) * clamp(v * 1.2 + slip) * .10 * (1 - .7 * W.damp), .03);
  to(SLOSH, wet * clamp(v * 1.4) * .55);
  to(SLOSH_F, 520 + 420 * clamp(v / 1.7));
  auto gust = [](double t) { return .55 + .45 * std::sin(t * .31) * std::sin(t * .13 + 1); };
  const double g = gust(time), late = gust(time - .9);
  double ford = 0;
  for (const Pool& p : T.world.pools)
    ford = std::max(ford, clamp(1 - std::max({p.x[0] - x, x - p.x[1], 0.}) / 3) * (p.bed[2] ? 1 : .35));
  if (sky.ice > .5) ford = 0;  // a gust reaches the ground first, then the crowns answer
  to(RAIN, n.rain * .10, .5);
  to(PATTER, n.rain * .12, .5);
  to(WIND_F, 170 + 190 * g, .5);
  to(WIND, (.02 + n.wind * .13) * g, .5);
  to(CROWNS, (.003 + n.wind * .030) * late, .6);
  to(STREAM, ford * .042, .3);
  to(CRICKETS, n.night * (1 - .6 * clamp(v)) * .020, .6);  // crickets grow quiet when something drives by
  // grit under the tyres, one stone or leaf or lump at a time, as far apart as the way has them
  if ((gone -= (v + slip * .7) * d * down) < 0) {
    gone = .035 + r() * .07;
    const double hard = clamp(.25 + v * .4 + slip), side = r() < .5 ? -.35 : .35;
    if (kind == MUD)
      puff(230 + r() * 260, 2.5, .16 * hard, .07, 0, BAND, side, 1.7);
    else if (kind == SNOW)
      puff(950 + r() * 900, 3, .09 * hard, .05, 0, BAND, side);
    else if (kind != ICE)
      puff((kind == STONE ? 1500 : 2300) + r() * 2400, 4, (.05 + .06 * r()) * hard, .022, 0, BAND, side);
  }
  if (wet > .08 && v > .1 && r() < v * .5)
    bubble(.05 * clamp(wet * 2), 330 + r() * 500);
  else if (ford > .2 && r() < .06)
    bubble(.010 * ford, 600 + r() * 900);
  if (r() < std::max(n.rain, clamp(sky.drip) * .35) * .55) {
    const bool tin = r() < .35;
    puff(tin ? 1500 + r() * 900 : 3200 + r() * 2600, tin ? 11 : 5, tin ? .10 : .055, tin ? .045 : .018, 0,
         BAND, r() * 1.6 - .8);
  }  // drops one can tell apart: most on leaves, some on the tin roof; under wet crowns they go on for a
     // while
  if ((next -= d) < 0) {
    next = 1.2 + r() * 5;
    if (n.night > .5) {
      if (ford > .1 && r() < .5) frog(ford);
    } else if (n.sun > .5 && n.rain < .1)
      bird(n.sun);
    else if (sky.kind == MISTY && r() < .5)
      bird(.35);
  }
  if (n.night > .8 && (call -= d) < 0) {
    call = 13 + r() * 22;
    owl();
  }
}

static void send(Synth& s, const Voice& v) {
  const uint32_t b = s.in.load(std::memory_order_relaxed);
  if (!s.stream || b - s.out.load(std::memory_order_acquire) >= 128) return;
  s.post[b & 127] = v;
  s.in.store(b + 1, std::memory_order_release);
}

void Sound::puff(double f, double q, double vol, double len, double delay, Pass type, double pan,
                 double slide, double far) {
  Voice v;
  v.noise = true;
  v.f[0] = f;
  v.q = q;
  v.filter.type = type;
  v.vol = vol * std::sqrt(q + 1);
  v.len = len;
  v.delay = delay;
  v.rise = std::min(.004, len * .2);
  v.pan = pan;
  v.slide = slide;
  v.far = far;
  send(*s, v);
}

/** A note that slides through `fs` in `len` seconds. */
void Sound::note(std::initializer_list<double> fs, double vol, double len, double delay, Place p,
                 bool triangle, double rise) {
  Voice v;
  v.triangle = triangle;
  v.n = 0;
  for (double f : fs) v.f[v.n++] = f;
  v.vol = vol;
  v.len = len;
  v.delay = delay;
  v.rise = rise;
  v.pan = p.pan;
  v.far = p.far;
  send(*s, v);
}

void Sound::bubble(double vol, double f) {
  note({f, f * 1.9}, vol, .055, 0, {chance() - .5, .1}, false, .006);
}

void Sound::bang(bool shell, double hard) {
  const double p = chance() * .8 - .4;
  if (shell) {
    puff(150, 1.2, hard * .75, .18, 0, LOW, p, .7, .2);
    puff(820, 5, hard * .16, .08, 0, BAND, p);
    puff(2600, 7, hard * .05, .05, .008, BAND, p);
  } else {
    puff(1200 + chance() * 1500, 7, hard * .20, .06, 0, BAND, p);
    puff(380, 2, hard * .20, .07, 0, BAND, p);
  }
}

void Sound::bird(double loud) {
  auto r = chance;
  const Place at{r() * 1.7 - .85, .5 + r() * .7};
  const double f = 2500 + r() * 1700, v = .016 * loud;
  const int kind = r() * 3;
  double t = 0;
  if (kind == 0)
    for (int i = 0, n = 2 + r() * 5; i < n; i++, t += .10 + r() * .05)
      note({f * (1 + i % 2 * .15), f * (.8 + r() * .5)}, v, .085, t, at);
  else if (kind == 1)
    for (int i = 0, n = 2 + r() * 3; i < n; i++) {
      note({f * 1.25, f * 1.2}, v, .15, i * .42, at);
      note({f, f * .97}, v, .20, i * .42 + .18, at);
    }  // two notes, over and over, as a tit does
  else
    for (int i = 0, n = 7 + r() * 8; i < n; i++) {
      const double g = f * (.8 + r() * .55), l = .05 + r() * .09;
      note({g, g * (1.1 + r() * .3), g * (.8 + r() * .2)}, v * (.6 + r() * .5), l, t, at);
      t += l + .02;
    }
}

void Sound::owl() {
  const Place at{chance() * 1.6 - .8, 1.6};
  const double f = 318 + chance() * 40, v = .030;
  for (auto [t, l, k] : {V3{0, .42, 1}, V3{.95, .16, .96}, V3{1.18, .16, 1}, V3{1.42, .75, 1.02}}) {
    note({f * k * .94, f * k, f * k * .93}, v, l, t, at, false, .05);
    note({f * k * 1.88, f * k * 2, f * k * 1.86}, v * .16, l, t, at, false, .05);
  }
}

void Sound::frog(double near) {
  const Place at{chance() - .5, .4};
  const int n = 2 + chance() * 3;
  const double f = 520 + chance() * 160;
  for (int i = 0; i < n; i++)
    for (int k = 0; k < 6; k++) note({f, f * 1.12}, .012 * near, .018, i * .34 + k * .022, at, true, .003);
}

void Sound::thunder() {
  const double d = .5 + chance() * 1.6, p = chance() - .5;
  puff(900, .4, .16, .5, d, LOW, p, .2, .8);
  for (int i = 0; i < 5; i++)
    puff(62 + chance() * 80, .5, .85 - i * .13, 1.6 + chance() * 1.8, d + i * .30 + chance() * .25, LOW,
         p * (1 - i * .2), .6, .4);
}

void Sound::drop() {
  puff(360, 2, .45, .15, 0, BAND, 0, .7, .2);
  puff(1500, 6, .16, .08, .09);
  puff(700, 3, .14, .09, .17);
}

void Sound::arrive() {
  int i = 0;
  for (double f : {392., 493.9, 587.3, 784.}) {
    note({f, f}, .075, 1.2, i * .11, {0, .5}, true, .02);
    note({f * 2, f * 2}, .016, .7, i++ * .11, {0, .5}, false, .01);
  }
}
