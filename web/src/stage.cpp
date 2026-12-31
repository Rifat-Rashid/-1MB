#include "stage.h"
#include <set>

// light for each weather, linear. The stage eases from one to the next.
static const Look LOOKS[5] = {{{5.1, 4.15, 3.05},
                               {.50, .66, .95},
                               {1.12, 1.04, .86},
                               {.135, .135, .078},
                               {.135, .102, .065},
                               {.60, .56, .45},
                               .019,
                               .74,
                               {1.01, 1.0, .985},
                               .98,
                               0},
                              {{.02, .02, .02},
                               {.44, .52, .60},
                               {.50, .57, .62},
                               {.055, .074, .062},
                               {.055, .050, .040},
                               {.27, .32, .34},
                               .070,
                               1.32,
                               {.95, 1.0, 1.05},
                               .90,
                               1},
                              {{.85, .76, .68},
                               {.50, .60, .78},
                               {.62, .70, .82},
                               {.105, .125, .150},
                               {.085, .085, .080},
                               {.56, .63, .72},
                               .080,
                               .80,
                               {.97, 1.0, 1.05},
                               .96,
                               .75},
                              {{.62, .54, .40},
                               {.62, .66, .64},
                               {.78, .79, .72},
                               {.150, .165, .140},
                               {.100, .090, .060},
                               {.60, .61, .54},
                               .20,
                               1.0,
                               {1.01, 1.0, .97},
                               .88,
                               .9},
                              {{.27, .36, .55},
                               {.046, .064, .112},
                               {.050, .066, .102},
                               {.010, .014, .021},
                               {.008, .009, .011},
                               {.022, .030, .046},
                               .15,
                               1.9,
                               {.94, 1.0, 1.08},
                               .84,
                               1}};
constexpr int SHADOW = 2048;

static V3 mul(V3 a, double s) {
  return a * s;
}

/** A sheet of ground, laid column by column along the trail, so that only the columns in view need drawing.
 * band: in narrow strips instead, so that the card can use each corner again while it still has it. */
static Geo lay(int nx, int nz, double c, double z0, int band) {
  Mesh m;
  std::vector<int> starts{0};
  m.v.reserve((nx + 1) * (nz + 1) * 13);
  m.i.reserve(nx * nz * 6);
  std::vector<double> xs;
  for (int i = 0; i <= nx; i++) {
    xs.push_back(i * c);
    for (int j = 0; j <= nz; j++) m.put({i * c, 0, z0 + j * c}, {0, 1, 0});
  }
  const int R = nz + 1;
  auto square = [&](int i, int j) {
    const int o = i * R + j;
    m.quad(o, o + 1, o + R + 1, o + R);
  };
  if (band) {
    for (int b = 0; b < nz; b += band)
      for (int i = 0; i < nx; i++)
        for (int j = b; j < std::min(nz, b + band); j++) square(i, j);
    return upload(m);
  }
  for (int i = 0; i < nx; i++) {
    for (int j = 0; j < nz; j++) square(i, j);
    starts.push_back(m.i.size());
  }
  Geo g = upload(m);
  g.xs = xs;
  g.at = starts;
  return g;
}

Steps Stage::load(bool small) {
  far.clear();
  fixed.clear();
  for (Herd* h : {&trunks[0], &trunks[1], &rocks[0], &rocks[1], &rocks[2], &tall}) *h = {};
  t = {};
  w = h = 0;
  out = {};
  current = -1;
  near = {};
  ground_ = groundFar = rope = quad = loose = {};  // if the card has forgotten everything, so do we
  slim = has("GL_EXT_color_buffer_float");
  fine = has("GL_OES_texture_float_linear");
  const std::string def = fine ? "#define FLOAT_LINEAR\n" : "";
  // every program is started at once and then waited for, so that the driver can build them side by side
  static const char* const NAMES[] = {"back",  "skin",   "land", "thing",  "cast",  "glass",  "leaf",
                                      "water", "bits",   "fall", "splash", "drops", "span",   "beams",
                                      "halve", "soften", "pre",  "tile",   "wide",  "lens",   "fill",
                                      "down",  "up",     "post", "sod",    "soil",  "thing+", "cast+"};
  for (int i = 0; i < PROGRAMS; i++)
    programs[i].start(i == P_THING_PLUS  ? S_thing
                      : i == P_CAST_PLUS ? S_cast
                                         : i,
                      (def + (i >= P_THING_PLUS ? "#define COPIES\n" : "")).c_str());
  co_yield .12;
  for (int i = 0; i < PROGRAMS; i++) {
    const double at = .12 + .30 * i / (int)PROGRAMS;
    co_yield at;
    while (!programs[i].built()) co_yield at;
    programs[i].finish(NAMES[i]);
  }
  noise = texture(TILE_N, TILE_N, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, GL_REPEAT, true},
                  tile().data());
  glGenVertexArrays(1, &none);
  co_yield .45;
  leafAtlas();
  co_yield .52;
  for (Steps b = bake(small); b.next();) co_yield lerp(.52, .62, b.at());
  co_yield .62;
  // the grids of the world. sky: how much of it each spot sees. place: what does not change about each cell,
  // how much sun, how soggy, how much snow it catches, and which puddle it belongs to
  sky_ = texture(World::w, World::d, {GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR, GL_REPEAT});
  place = texture(World::w, World::d, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST, GL_REPEAT});
  pack.resize(World::w * World::d * 4);
  ground = texture(World::w, World::d,
                   {GL_RGBA32F, GL_RGBA, GL_FLOAT, (GLenum)(fine ? GL_LINEAR : GL_NEAREST), GL_REPEAT});
  solid = texture(World::w, World::d, {GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST, GL_REPEAT});
  {
    std::vector<float> flat(PRINT::w * PRINT::d);
    prints = texture(PRINT::w, PRINT::d, {GL_R16F, GL_RED, GL_FLOAT, GL_LINEAR, GL_REPEAT}, flat.data());
  }
  ink.resize(PRINT::page * PRINT::d);
  world.inked.assign(1, {0, 0, PRINT::w, PRINT::d});
  world.dirty.assign(1, {0, 0, World::w, World::d});
  world.stirred = true;
  kinds = texture(KINDS, KINDS, {GL_RGBA16F, GL_RGBA, GL_FLOAT});
  heights = texture(256, 1, {GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST});
  skin = target(World::w, World::d, {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_REPEAT});
  // sheets of ground: a fine one that travels with the truck, and a coarse one that travels with the grid
  constexpr double C = World::cell;
  near = lay(280, 252, C, World::z0 + C * 2, 14);
  co_yield .70;
  mid = lay(381, 63, C * 4, World::z0 + C * 2, 0);
  co_yield .76;
  Mesh glass;
  shell = upload(bodyModel(glass));
  panes = upload(glass);
  cabin = upload(cabinModel());
  helm = upload(helmModel());
  tyre = upload(tyreModel());
  rim = upload(rimModel());
  axle = upload(axleModel());
  shock = upload(shockModel());
  coil = upload(coilModel());
  link = upload(unitRod(0x2b2e32, .0036));
  shaft = upload(unitRod(0x8b9095, .0042, .95));
  co_yield .82;
  for (int i = 0; i < LOAD; i++) cargo[i] = upload(cargoModel(i));
  co_yield .88;
  plant();
  open();
  quad = upload(sheetModel(1, 1), true);
  loose = upload(sheetModel(4, 3), true);
  rope = upload(Mesh());
  blocks = texture(BLOCKS, 4, {GL_RGBA32F, GL_RGBA, GL_FLOAT, GL_NEAREST});
  wave.a.assign(wave.n * wave.n, 0);
  wave.b = wave.a;
  wave.pool = nullptr;
  wave.tex = texture(wave.n, wave.n, {GL_R16F, GL_RED, GL_FLOAT}, wave.a.data());  // still water
  shadow = texture(SHADOW, SHADOW, {GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT});
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
  glGenFramebuffers(1, &shadowTo);
  glBindFramebuffer(GL_FRAMEBUFFER, shadowTo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadow, 0);
  {
    const GLenum no = GL_NONE;
    glDrawBuffers(1, &no);
  }
  for (Target& s : spans)
    s = target(SHADOW / 8, SHADOW / 8, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST});
  rings = target(512, 512, {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_REPEAT, true});
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LOD, 2);
  glGenSamplers(1, &bare);
  glSamplerParameteri(bare, GL_TEXTURE_COMPARE_MODE, GL_NONE);
  glSamplerParameteri(bare, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glSamplerParameteri(bare, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  co_yield .95;
}

/** Shapes of which there are many: trees, stones, plants, leaves. Which of them stand where, the plots say.
 */
void Stage::plant() {
  if (!fallen) fallen = std::make_unique<Leaves>(world);
  for (int i = 0; i < 2; i++) {
    trunksCast[i] = upload(trunkModel(i * 7 + 2, 24, 14), true);
    trunks[i].make(
        {trunkModel(i * 7 + 2, 48, 36, 9), trunkModel(i * 7 + 2, 24, 17, 9), trunkModel(i * 7 + 2, 10, 7, 9)},
        {.035, .011});
  }
  for (int i = 0; i < 3; i++) {
    rocksCast[i] = upload(rockModel(20 + i, 14), true);
    rocks[i].make({rockModel(20 + i), rockModel(20 + i, 14), rockModel(20 + i, 6), rockModel(20 + i, 4)},
                  {.040, .012, .006});
  }
  tall.make({sheetModel(7, 2), sheetModel(4, 1), sheetModel(2, 1)}, {.055, .016}, true);
  ground_ = upload(sheetModel(4, 3), true);
  attach(ground_, fallen->data.data(), fallen->data.size() / 12);
  groundFar = upload(sheetModel(2, 1));
  groundFar.inst = ground_.inst;
}

/** Another trail, or another place on it: everything that stood is cleared away. */
void Stage::open() {
  while (!far.empty()) drop(far.begin()->first);
  while (!fixed.empty()) unfix(fixed.begin()->first);
  for (auto& p : world.plots) adopt(*p);
  wave.pool = nullptr;
  fallen->open();
  reach();
}

/** The world has moved on by a plot. */
void Stage::follow(const std::shared_ptr<Plot>& p) {
  unfix(p->c - 3);
  adopt(*p);
  fallen->follow();
  reach();
}

/** Sends what is new about a plot: it takes the place of the one three before it. */
void Stage::adopt(const Plot& p) {
  const int x = World::slot(p.c) * PLOT::w;
  glActiveTexture(GL_TEXTURE15);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  auto send = [&](GLuint t, GLenum f, GLenum y, const void* d) {
    glBindTexture(GL_TEXTURE_2D, t);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, 0, PLOT::w, PLOT::d, f, y, d);
  };
  send(sky_, GL_RED, GL_UNSIGNED_BYTE, p.sky.data());
  send(place, GL_RGBA, GL_UNSIGNED_BYTE, p.place.data());
  send(solid, GL_RED, GL_FLOAT, p.solid.data());
  const Mesh m = fixedModel(p.c);
  if (m.n) fixed[p.c] = upload(m);
}

void Stage::unfix(int c) {
  auto i = fixed.find(c);
  if (i != fixed.end()) {
    scrap(i->second);
    fixed.erase(i);
  }
}

void Stage::drop(int c) {
  FarGeo& g = far[c];
  glDeleteVertexArrays(1, &g.vao);
  glDeleteBuffers(1, &g.vb);
  glDeleteBuffers(1, &g.ib);
  far.erase(c);
}

/** Has as much land, wood and plants standing before and behind the truck as can be seen, and asks the other
 * cores for what is missing. */
void Stage::reach() {
  World& W = world;
  const int lo = W.c - 1 - iceil(deep), hi = W.c + 1 + iceil(FAR_ALL * deep / PLOT::longs);
  bool news = false;
  {
    std::vector<int> gone;
    for (auto& [c, g] : far)
      if (c < lo || c > hi) gone.push_back(c);
    for (int c : gone) {
      drop(c);
      news = true;
    }
  }
  for (int k = 0; k <= hi - lo; k++) {
    const int c = W.c + (k <= hi - W.c ? k : hi - W.c - k);
    if (far.count(c)) continue;
    auto p = crew.far(W.seed, c);
    if (!p) continue;
    news = true;
    FarGeo g{p};
    glGenVertexArrays(1, &g.vao);
    glGenBuffers(1, &g.vb);
    glGenBuffers(1, &g.ib);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vb);
    glBufferData(GL_ARRAY_BUFFER, p->v.size() * 4, p->v.data(), GL_STATIC_DRAW);
    for (int i = 0; i < 2; i++) {
      glEnableVertexAttribArray(i);
      glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, 24, (void*)(intptr_t)(i * 12));
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ib);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, p->i.size() * 2, p->i.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
    far[c] = g;
  }
  crew.forget([&](const Crew::Job& e) {
    return e.seed != W.seed        ? e.seed == crew.after
           : e.what == Crew::PLOT_ ? e.c > W.c + 2
                                   : e.c >= lo && e.c <= hi && !far.count(e.c);
  });
  if (!news) return;
  auto join = [&](int last, auto pick) {
    std::vector<float> o;
    for (auto& [c, g] : far)
      if (c >= (last == hi ? lo : W.c - 1) && c <= last) {
        const std::vector<float>& d = pick(*g.p);
        o.insert(o.end(), d.begin(), d.end());
      }
    return o;
  };
  const int small = std::min(hi - 1, W.c + 2 + iceil(FAR_NEAR * deep / PLOT::longs)), close = W.c + 3;
  for (int i = 0; i < 2; i++) {
    auto f = [i](const Far& p) -> const std::vector<float>& { return p.trunk[i]; };
    trunks[i].set(join(hi, f));
    row(trunksCast[i], join(close, f));
  }
  for (int i = 0; i < 3; i++) {
    auto f = [i](const Far& p) -> const std::vector<float>& { return p.rocks[i]; };
    rocks[i].set(join(small, f));
    row(rocksCast[i], join(close, f));
  }
  tall.set(join(small, [](const Far& p) -> const std::vector<float>& { return p.tall; }));
  saw.k = -1;
}

/** Copies of a mesh in order along the trail, so that only the stretch a picture needs is drawn. */
void Stage::row(Geo& g, const std::vector<float>& d) {
  const int n = d.size() / 12;
  std::vector<int> o(n);
  for (int i = 0; i < n; i++) o[i] = i;
  std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return d[a * 12] < d[b * 12]; });
  std::vector<float> s(d.size());
  g.x.resize(n);
  for (int k = 0; k < n; k++) {
    std::copy_n(&d[o[k] * 12], 12, &s[k * 12]);
    g.x[k] = d[o[k] * 12];
  }
  attach(g, s.data(), n);
}

void Stage::stretch(const Geo& g, double x0, double x1) {
  auto find = [&](double x) { return int(std::lower_bound(g.x.begin(), g.x.end(), (float)x) - g.x.begin()); };
  const int a = find(x0);
  drawSome(g, a, find(x1) - a);
}

/** Straps and the aerial change shape every picture, so they are made anew. Model coordinates. */
void Stage::weave() {
  Mesh m;
  m.ink(0xd8541c, .8, 0, KIND::cloth);

  struct Q {
    V2 q, n;
  };

  std::vector<Q> pts;
  for (const Rope& r : truck.ropes) {
    const auto& p = r.line;
    const int L = p.size();
    if (L < 2) continue;
    constexpr double wide = .0042, thick = .0007;
    auto nrm = [&](int i) {
      const auto &a = p[std::max(0, i - 1)], &b = p[std::min(L - 1, i + 1)];
      const double dz = b.z - a.z, dy = b.y - a.y;
      double l = hyp2(dz, dy);
      if (l == 0) l = 1;
      return V2{-dy / l, dz / l};
    };
    const double slack = clamp(1 - r.pull / .5) * .004;
    pts.clear();
    for (int i = 0; i < L; i++) {
      pts.push_back({{p[i].z, p[i].y}, nrm(i)});
      if (i < L - 1) {
        const V2 a = nrm(i), b = nrm(i + 1), n{(a.x + b.x) / 2, (a.y + b.y) / 2};
        pts.push_back(
            {{(p[i].z + p[i + 1].z) / 2 + n.x * slack, (p[i].y + p[i + 1].y) / 2 + n.y * slack}, n});
      }
    }
    int was[2] = {-1, -1};
    for (auto& [q, n] : pts) {
      int id[2], k = 0;
      for (double W : {-wide, wide})
        id[k++] = m.put({r.x + W, q.y + n.y * (thick + .0004), q.x + n.x * (thick + .0004)}, {0, n.y, n.x});
      if (was[0] >= 0) m.quad(was[0], was[1], id[1], id[0]);
      was[0] = id[0];
      was[1] = id[1];
    }
  }
  m.ink(0x141414, .5);
  Path w;
  for (int i = 0; i <= 14; i++) {
    const double t = i / 14.0;
    w.push_back({-.196 - .02 * t + truck.whip.x * t * t, .160 + .30 * t, -.081 + truck.whip.z * t * t});
  }
  m.tube(w, [](double t) { return .0017 - .0005 * t; }, 6);
  m.ink(0xc4281b, .6).ball(w[14], .0026, .0026, .0026, 8);
  glBindVertexArray(rope.vao);
  glBindBuffer(GL_ARRAY_BUFFER, rope.vb);
  glBufferData(GL_ARRAY_BUFFER, m.v.size() * 4, m.v.data(), GL_STREAM_DRAW);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.i.size() * 4, m.i.data(), GL_STREAM_DRAW);
  glBindVertexArray(0);
  rope.count = m.i.size();
}

void Stage::resize(int W, int H) {
  const int a0 = std::max(320, iround(W * scale)), b0 = std::max(240, iround(H * scale));
  if (w == a0 && h == b0) return;
  w = a0;
  h = b0;
  auto scrapT = [](Target& k) {
    if (k.tex) glDeleteTextures(1, &k.tex);
    if (k.fb) glDeleteFramebuffers(1, &k.fb);
    k = {};
  };
  for (Target* k :
       {&t.full, &t.zh, &t.aux, &t.soft, &t.lens, &t.fill, &t.pre, &t.tile, &t.wide, &t.mirror, &out})
    scrapT(*k);
  for (Target& k : t.glow) scrapT(k);
  if (t.ms) {
    glDeleteFramebuffers(1, &t.ms);
    for (GLuint r : {t.msc, t.msd, t.md}) glDeleteRenderbuffers(1, &r);
    glDeleteTextures(1, &t.z);
  }
  GLint most = 0;
  glGetIntegerv(GL_MAX_SAMPLES, &most);
  const int n = std::min(4, most);
  glActiveTexture(GL_TEXTURE15);
  glGenFramebuffers(1, &t.ms);
  auto rb = [&](GLenum f, GLenum at) {
    GLuint b;
    glGenRenderbuffers(1, &b);
    glBindRenderbuffer(GL_RENDERBUFFER, b);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, n, f, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, t.ms);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, at, GL_RENDERBUFFER, b);
    return b;
  };
  t.msc = rb(slim ? GL_R11F_G11F_B10F : GL_RGBA16F, GL_COLOR_ATTACHMENT0);
  t.msd = rb(GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL_ATTACHMENT);
  const Format deepF{GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, GL_NEAREST};
  t.full = slim ? target(w, h, {GL_R11F_G11F_B10F, GL_RGB, GL_HALF_FLOAT}) : target(w, h);
  t.z = texture(w, h, deepF);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, t.z, 0);
  const int a = w >> 1, b = h >> 1, c = (a + 7) / 8, d = (b + 7) / 8;
  {
    t.zh = {texture(a, b, deepF), 0, a, b};
    glGenFramebuffers(1, &t.zh.fb);
    glBindFramebuffer(GL_FRAMEBUFFER, t.zh.fb);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, t.zh.tex, 0);
    const GLenum no = GL_NONE;
    glDrawBuffers(1, &no);
    glReadBuffer(GL_NONE);
  }
  for (Target* k : {&t.aux, &t.soft, &t.lens, &t.fill, &t.pre}) *k = target(a, b);
  t.tile = target(c, d);
  t.wide = target(c, d);
  t.mirror = target(a, b, {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE, true});
  glGenRenderbuffers(1, &t.md);
  glBindRenderbuffer(GL_RENDERBUFFER, t.md);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, a, b);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.md);
  int gw = a, gh = b;
  for (Target& g : t.glow) {
    gw = std::max(2, gw >> 1);
    gh = std::max(2, gh >> 1);
    g = target(gw, gh);
  }
  out = target(w, h, {});
}

/** Sends the prints that are new, or worn, or gone. */
void Stage::sendPrints() {
  if (world.inked.empty()) return;
  glActiveTexture(GL_TEXTURE15);
  glBindTexture(GL_TEXTURE_2D, prints);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  for (auto [x, y, w, d] : world.inked)
    for (int a = x; a < x + w; a += PRINT::page) {
      const int n = std::min(PRINT::page, x + w - a);
      float* o = ink.data();
      for (int j = y; j < y + d; j++) {
        const int16_t* q = &world.print[j * PRINT::w + a];
        for (int k = 0; k < n; k++) *o++ = q[k] * (float)PRINT::unit;
      }
      glTexSubImage2D(GL_TEXTURE_2D, 0, a, y, n, d, GL_RED, GL_FLOAT, ink.data());
    }
  world.inked.clear();
}

static void poolsOf(const World& W, float* rects, float* levels) {
  for (int k = 0; k < 3; k++) {
    const Pool& p = W.pools[k];
    const double q[4] = {p.x[0], p.x[1], p.across[0], p.across[1]};
    for (int i = 0; i < 4; i++) rects[k * 4 + i] = q[i];
    levels[k] = p.level + W.rise * p.rises;
  }
}

/** Sends what wheels and weather have changed, and has the card work out again what lies on the soil: only
 * where wheels went, or everywhere if the weather is at work. */
void Stage::sendGround(const Weather& sky) {
  World& W = world;
  if (W.dirty.empty() && !W.stirred) return;
  glActiveTexture(GL_TEXTURE15);
  glBindTexture(GL_TEXTURE_2D, ground);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  const int r = ring();
  std::vector<Box4> news;
  for (auto [I, j0, wide, d] : W.dirty)
    for (int a = I; a < I + wide;) {  // cut where the picture goes round
      const int x = (a + r) % W.w, w = std::min(I + wide - a, W.w - x);
      float* o = pack.data();
      for (int j = j0; j < j0 + d; j++)
        for (int q = j * W.w + a, e = q + w; q < e; q++) {
          *o++ = W.soil[q];
          *o++ = W.mud[q];
          *o++ = W.pack[q];
          *o++ = W.track[q];
        }
      glTexSubImage2D(GL_TEXTURE_2D, 0, x, j0, w, d, GL_RGBA, GL_FLOAT, pack.data());
      news.push_back({x, j0, w, d});
      a += w;
    }
  W.dirty.clear();
  if (W.stirred) {
    W.stirred = false;
    news.assign(1, {0, 0, W.w, W.d});
    float k[KINDS * KINDS * 4];
    for (int o = 0; o < KINDS * KINDS; o++) {
      k[o * 4] = sky.snow[o];
      k[o * 4 + 1] = sky.damp[o];
      k[o * 4 + 2] = sky.slush[o];
      k[o * 4 + 3] = sky.loft[o];
    }
    glBindTexture(GL_TEXTURE_2D, kinds);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, KINDS, KINDS, GL_RGBA, GL_FLOAT, k);
    glBindTexture(GL_TEXTURE_2D, heights);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RED, GL_FLOAT, W.levels);
  }
  show(1, ground);
  show(8, place);
  show(9, heights);
  show(14, kinds);
  glActiveTexture(GL_TEXTURE15);
  glBindFramebuffer(GL_FRAMEBUFFER, skin.fb);
  glViewport(0, 0, W.w, W.d);
  glEnable(GL_SCISSOR_TEST);
  Program& p = use(S_skin);
  float rects[12], levels[3];
  poolsOf(W, rects, levels);
  p.set(uGround, 1);
  p.set(uPlace, 8);
  p.set(uLevels, 9);
  p.set(uKinds, 14);
  p.set(uGrid, {W.x0, W.z0, (double)W.w, (double)W.d});
  p.set(uRing, r);
  p.set(uCell, W.cell);
  p.set(uPool, rects);
  p.set(uLevel, levels);
  p.set(uSkim, W.skim);
  p.set(uIce, W.ice);
  for (auto [x, y, w, d] : news) {
    glScissor(x, y, w, d);
    tri();
  }
  glDisable(GL_SCISSOR_TEST);
}

/** Tells the card which leaves have gone or come, and how every block of the four tyres stands. */
void Stage::sendLeaves() {
  Leaves& L = *fallen;
  auto& c = L.changed;
  if (L.all || !c.empty()) {
    glBindBuffer(GL_ARRAY_BUFFER, ground_.inst);
    if (L.all || c.size() > 700)
      glBufferSubData(GL_ARRAY_BUFFER, 0, L.n * 48, L.data.data());
    else
      for (int i : std::set<int>(c.begin(), c.end()))
        glBufferSubData(GL_ARRAY_BUFFER, i * 48, 48, &L.data[i * 12]);
    L.all = false;
    c.clear();
  }
  ground_.many = L.n;
  float d[BLOCKS * 16], *o = d;
  for (const Wheel& w : truck.wheels)
    for (int b = 0; b < BLOCKS; b++) {
      *o++ = w.tyre.deep[b];
      *o++ = w.tyre.along[b];
      *o++ = w.tyre.aside[b];
      *o++ = w.tyre.clay[b];
    }
  show(16, blocks);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, BLOCKS, 4, GL_RGBA, GL_FLOAT, d);
  glActiveTexture(GL_TEXTURE15);
}

/** Waves on the pool the truck is nearest to. */
void Stage::waves(double dt) {
  World& W = world;
  Truck& T = truck;
  auto& v = wave;
  const int n = v.n;
  const double x = T.body.p.x;
  const Pool* pool = nullptr;
  double best = 1.6;
  for (const Pool& p : W.pools) {
    const double d = std::max({p.x[0] - x, x - p.x[1], 0.0});
    if (d < best) {
      best = d;
      pool = &p;
    }
  }
  if (pool != v.pool || (pool && pool->at != v.at)) {
    v.pool = pool;
    v.at = pool ? pool->at : 0;
    std::fill(v.a.begin(), v.a.end(), 0.f);
    std::fill(v.b.begin(), v.b.end(), 0.f);
  }
  if (!pool) return;
  const double X = pool->x[1] - pool->x[0], Z = pool->z[1] - pool->z[0],
               level = pool->level + W.rise * pool->rises;
  const bool calm = W.ice > .5;
  auto poke = [&](double px, double pz, double s, double r) {
    const double u = (px - pool->x[0]) / X * n, w = (pz - pool->z[0]) / Z * n, ru = r / X * n, rw = r / Z * n;
    for (int j = std::max(1, (int)(w - rw)); j <= std::min(n - 2., w + rw); j++)
      for (int i = std::max(1, (int)(u - ru)); i <= std::min(n - 2., u + ru); i++) {
        const double q = sq((i - u) / ru) + sq((j - w) / rw);
        if (q < 1) v.a[j * n + i] += s * (1 - q);
      }
  };
  if (!calm)
    for (Item& it : T.items)
      if (it.wet && std::abs(it.p.y - level) < it.rad) {
        poke(it.p.x, it.p.z, clamp(-it.v.y * .02 + hyp2(it.v.x, it.v.z) * .004, -.002, .002), it.rad);
        it.wet = false;
      }
  if (!calm)
    for (Wheel& w : T.wheels) {
      const double under = level - (w.c.y - RIG::wheelR);
      if (under > .002 && under < .12) {
        const double s = hyp2(T.body.v.x, T.body.v.z) + std::abs(w.slip) * .3;
        poke(w.c.x + w.f.x * .04, w.c.z + w.f.z * .04, s * .0034, .045);
        poke(w.c.x - w.f.x * .05, w.c.z - w.f.z * .05, -s * .0030, .045);
      }
    }
  v.left = std::min(v.left + dt, .05);
  const float kx = sq(.30 / 60 / (X / n)), kz = sq(.30 / 60 / (Z / n));
  while (v.left > 1 / 60.) {
    v.left -= 1 / 60.;
    const float* __restrict a = v.a.data();
    float* __restrict b = v.b.data();
    for (int j = 1; j < n - 1; j++)
      for (int o = j * n + 1, e = j * n + n - 1; o < e; o++) {
        const float q = (2 * a[o] - b[o] + kx * (a[o - 1] + a[o + 1] - 2 * a[o]) +
                         kz * (a[o - n] + a[o + n] - 2 * a[o])) *
                        .985f;
        b[o] = q < -.012f ? -.012f : q > .012f ? .012f : q;
      }
    std::swap(v.a, v.b);
  }
  glActiveTexture(GL_TEXTURE15);
  glBindTexture(GL_TEXTURE_2D, v.tex);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, n, n, GL_RED, GL_FLOAT, v.a.data());
}

Program& Stage::use(int name) {
  Program& p = programs[name];
  if (name != current) {
    glUseProgram(p.p);
    current = name;
  }
  for (const Program::U& u : p.all) {
    const auto& e = common.e[u.id];
    if (e.n) p.set((Uniform)u.id, e.v, e.n);
  }
  return p;
}

Mat Stage::modelMatrix() const {
  const Body& b = truck.body;
  return basis(b.X(), b.Y(), b.Z(), b.p - b.X() * RIG::cg.x - b.Y() * RIG::cg.y - b.Z() * RIG::cg.z);
}

/** Everything that belongs to the truck: mesh, place, and what lies on it. */
void Stage::gather(const Fx& s) {
  Truck& T = truck;
  const Mat M = modelMatrix();
  parts.clear();
  auto add = [&](const Geo& g, const Mat& m, double mud, double wet, double snow, double white = 0,
                 double shell = 0) -> Thing& {
    Thing k{&g, m, {(float)mud, (float)wet, (float)snow, (float)white}, (float)shell};
    parts.push_back(k);
    return parts.back();
  };
  auto three = [](float* o, V3 v) {
    o[0] = v.x;
    o[1] = v.y;
    o[2] = v.z;
  };
  {
    const double a = -T.steer * 4, c = std::cos(a), n = std::sin(a);
    const V3 Y = norm({.40, .92, 0}), Z = norm({-.92, .40, 0}), X = cross(Y, Z);
    add(cabin, M, 0, 0, 0).inside = true;
    add(helm, M * basis(mad(mul(X, c), Y, n), mad(mul(Y, c), X, -n), Z, {.0375, .1645, -.0345}), 0, 0, 0)
        .inside = true;
  }
  add(shell, M, s.mud, s.wet, s.snow, 0, 1);
  add(rope, M, 0, s.wet, s.snow * .7);
  auto stretch = [&](const Geo& g, V3 a, V3 b, double w = 1) {
    const V3 y = b - a, z = norm(cross(std::abs(y.y) < .02 ? V3{0, 1, 0} : V3{1, 0, 0}, y)),
             x = norm(cross(y, z));
    add(g, M * basis(mul(x, w), y, mul(z, w), a), .5, s.wet, 0);
  };
  for (int i = 0; i < 4; i++) {
    const Wheel& w = T.wheels[i];
    const V3 f = w.f, a = w.a, u = cross(a, f);
    const double c = std::cos(w.roll - T.nod), n = std::sin(w.roll - T.nod), k = w.side;
    const V3 X = (f * c - u * n) * k, Y = f * n + u * c, Z = a * k;
    const Mat m = basis(X, Y, Z, w.c);
    const double level = world.waterAt(w.c.x, w.c.z),
                 damp = std::max({s.wet, clamp(w.wet * 2), w.damp * .6, w.soak});
    Thing& t = add(tyre, m, w.dirt, damp, 0, w.white);
    t.out = 2;
    three(t.side, Z);
    three(t.fwd, f);
    three(t.axle, a);
    t.iceY = world.frozen > .55 ? level : -9;
    t.tyre = i;
    add(rim, m, w.dirt * .6, damp, 0);
  }
  {
    const Mat k = M * basis({0, 0, 1}, {0, 1, 0}, {-1, 0, 0}, {-.2465, .150, 0});
    add(tyre, k, s.mud * .45, s.wet, 0).out = 1;
    add(rim, k, s.mud * .4, s.wet, 0);
  }
  for (const bool front : {true, false}) {
    const Wheel *L = nullptr, *R = nullptr;
    for (const Wheel& w : T.wheels)
      if (w.front == front) (L ? R : L) = &w;
    const double k = front ? 1 : -1;
    const V3 z = norm(R->c - L->c), x0{M[0], M[1], M[2]}, y = norm(cross(z, x0));
    add(axle, basis(cross(y, z), y, z, (L->c + R->c) * .5), .5, s.wet, 0);
    for (const Wheel* w : {L, R}) {
      const double h = RIG::hub + w->s, X = w->fore, Z = w->out;
      const V3 low{k * .128 + X, h + .004, w->side * .060 + Z}, top{k * .104, .148, w->side * .050};
      stretch(shock, low, top);
      stretch(coil, low, top);
      stretch(link, {k * .140 + X, h - .006, w->side * .048 + Z}, {k * .050, .078, w->side * .030});
      stretch(link, {k * .142 + X, h + .014, w->side * .026 + Z}, {k * .070, .090, w->side * .034});
    }
    const double X = (L->fore + R->fore) / 2, Z = (L->out + R->out) / 2, h = RIG::hub + (L->s + R->s) / 2;
    stretch(shaft, {k * .132 + X, h + .001, .014 + Z}, {k * .035 + .02, .082, .008});
    if (front) {
      const double t = T.steer * .03;
      stretch(link, {.172 + X, h + .004, -.070 + t + Z}, {.172 + X, h + .004, .070 + t + Z}, .7);
    }
  }
  for (const Item* it : T.near)
    add(cargo[it->id], basis(it->X(), it->Y(), it->Z(), it->p), it->gone ? .3 : 0, s.wet, s.snow * .9, 0,
        it->id == CRATE ? -1 : 0);
}

/** A corner of the picture, as far away as one sees. */
static V3 corner(const Mat& I, double u, double v) {
  double q[4];
  for (int k = 0; k < 4; k++) q[k] = I[k] * u + I[k + 4] * v + I[k + 8] + I[k + 12];
  return {q[0] / q[3], q[1] / q[3], q[2] / q[3]};
}

/** Finds the trees, stones and plants in view. The answer is kept until the eye has moved or turned a little:
 * what is picked has that much to spare. */
void Stage::choose(const Camera& cam, const Mat& V) {
  const V3 e = cam.eye;
  double l = hyp2(V[2], V[10]);
  if (l == 0) l = 1;
  const double fx = -V[2] / l, fz = -V[10] / l;
  Mat I;
  std::copy_n(common.e[uInvVP].v, 16, I.m);
  double t = 0;
  for (int u : {-1, 1})
    for (int v : {-1, 1}) {
      const V3 q = corner(I, u, v) - e;
      const double on = q.x * fx + q.z * fz;
      t = on > .02 * hyp2(q.x, q.z) ? std::max(t, std::abs(q.z * fx - q.x * fz) / on) : 60;
    }
  t = std::min(t, 60.);
  if (saw.k == deep && hyp2(saw.x - e.x, saw.z - e.z) < .15 && saw.fx * fx + saw.fz * fz > .9998 &&
      std::abs(saw.t - t) < .02)
    return;
  saw = {e.x, e.z, fx, fz, t, deep};
  Herd::See wide = saw;
  wide.t = t * 1.05 + .06;
  for (Herd& h : trunks) h.pick(wide, FAR_ALL * deep);
  for (Herd& h : rocks) h.pick(wide, FAR_NEAR * deep);
  tall.pick(wide, FAR_NEAR * deep);
}

void Stage::things(const Mirror* m) {
  auto begin = [&](int name) -> Program& {
    Program& p = use(name);
    if (m) {
      p.set(uVP, m->vp);
      p.set(uInvVP, m->inv);
      p.set(uEye, m->eye);
    }
    p.set(uDirt, {0, 0, 0, 0});
    p.set(uShell, 0.);
    p.set(uSoft, 0.);
    p.set(uWild, 1.);
    return p;
  };
  begin(P_THING_PLUS);
  for (Herd& h : rocks) h.draw(m ? 2 : 9);
  for (Herd& h : trunks) h.draw();  // the mirror leaves out the small stones far off
  Program& p = begin(S_thing);
  p.set(uModel, Mat());
  p.set(uIceY, -9.);
  p.set(uTyre, -1);
  for (auto& [c, g] : fixed) draw(g);
  p.set(uWild, 0.);
  for (const Thing& k : parts) {
    if (m && k.inside) continue;
    p.set(uModel, k.m);
    p.set(uSoft, k.out == 2 ? 1. : 0.);
    p.set(uDirt, k.dirt);
    p.set(uShell, &k.shell, 1);
    if (k.out) p.set(uOut, k.side);
    if (k.out == 2) {
      p.set(uIceY, &k.iceY, 1);
      p.set(uTyre, k.tyre);
      p.set(uFwd, k.fwd);
      p.set(uAxle, k.axle);
    }
    draw(*k.g);
  }
}

/** The trail itself: fine round the truck, coarser beyond. */
void Stage::sod(double from) {
  Program& p = use(S_sod);
  p.set(uShift, {from, 0});
  const double end = from + 280 * world.cell, m = world.x0 + world.cell * 2;
  draw(near);
  p.set(uShift, {m, 0});
  if (seen[0] < from) drawColumns(mid, seen[0] - m, from - .01 - m);
  if (seen[1] > end) drawColumns(mid, end + .01 - m, seen[1] - m);
}

/** One sheet over the whole picture. over: added to what is there. */
Program& Stage::pass(int name, const Target& to, std::initializer_list<std::pair<Uniform, GLuint>> tex,
                     const std::function<void(Program&)>& more, bool over) {
  glBindFramebuffer(GL_FRAMEBUFFER, to.fb);
  if (!over && name != S_halve) {
    const GLenum c = GL_COLOR_ATTACHMENT0;
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &c);
  }
  glViewport(0, 0, to.w, to.h);
  int i = 8;
  for (auto& q : tex) show(i++, q.second);
  glActiveTexture(GL_TEXTURE15);
  Program& p = use(name);
  p.set(uSize, {(double)to.w, (double)to.h});
  i = 8;
  for (auto& q : tex) p.set(q.first, i++);
  if (more) more(p);
  tri();
  return p;
}

void Stage::render(double dt, const Camera& cam, const Weather& sky, const Fx& fx) {
  World& W = world;
  Truck& T = truck;
  time += dt;
  current = -1;
  sendGround(sky);
  sendPrints();
  sendLeaves();
  weave();
  waves(dt);
  {  // ease the light
    const Look& to = LOOKS[sky.kind];
    Look& L = look;
    const double e = fx.jump || looked < 0 ? 1 : 1 - std::exp(-dt / 2.4);
    looked = 1;
    for (V3 Look::*k :
         {&Look::sun, &Look::top, &Look::low, &Look::wood, &Look::floor, &Look::fog, &Look::tint})
      L.*k = mix(L.*k, to.*k, e);
    for (double Look::*k : {&Look::haze, &Look::expo, &Look::sat, &Look::lamp}) L.*k = lerp(L.*k, to.*k, e);
  }
  const Look& L = look;
  const double aspect = (double)w / h, near_ = .06, far_ = FAR_ALL * deep,
               tall_ = aspect < 1 ? cam.fov * 1.35 : cam.fov;
  const Mat P = perspective(tall_, aspect, near_, far_), V = lookAt(cam.eye, cam.at), VP = P * V,
            M = modelMatrix(), inv = invert(VP);
  const V3 sun = SUN;
  const double big = std::max(w, h);
  // the lens, as on a camera with a film 36 mm wide: how long it is follows from the angle of view, how much
  // it smears from that, from its opening and from how near the truck is
  const double focus = cam.focus,
               longs = std::max(24., 18 / std::tan(tall_ / 2) * std::min(1., (double)h / w)) / 1000,
               iris = longs / stop;
  const float uLens_[4] = {(float)focus, (float)(iris * longs / (focus - longs) / .036 * big / 4),
                           (float)std::min(18., big / 80), (float)cam.hold};
  const double uDeep_ = 1 / (1 + .3 * (deep - 1));
  constexpr double R = 1.55, texel = 2 * R / SHADOW;
  Mat SV = lookAt(sun * 4, {0, 0, 0});
  {
    const V3 q = apply(SV, {T.body.p.x + .35, T.body.p.y, T.body.p.z});
    SV[12] -= std::floor(q.x / texel + .5) * texel;
    SV[13] -= std::floor(q.y / texel + .5) * texel;
    SV[14] -= q.z + 4;
  }
  const Mat SP = ortho(R, R, .5, 9) * SV;
  Mat bias;
  bias[0] = bias[5] = bias[10] = bias[12] = bias[13] = bias[14] = .5f;
  const double lamp = L.lamp, beam = fx.lamps,
               flick = .85 + .15 * std::sin(time * 11) * std::sin(time * 7.3 + 1);
  const Item* lantern = &T.items[LANTERN];
  const double px = 2 * std::tan(tall_ / 2) / h;  // the headlights go by the slider; all other lamps do not
  {
    const std::pair<int, GLuint> all[] = {
        {16, blocks},      {0, noise},        {1, ground},       {2, solid},        {3, shadow},
        {4, scans[0][0]},  {17, scans[0][1]}, {18, scans[1][0]}, {19, scans[1][1]}, {20, scans[2][0]},
        {21, scans[2][1]}, {22, scans[3][0]}, {23, scans[3][1]}, {24, sky_},        {5, leaves},
        {6, wave.tex},     {13, skin.tex},    {14, kinds},       {25, prints}};
    for (auto [i, x] : all) show(i, x);
    glActiveTexture(GL_TEXTURE15);
  }
  // the mirror is drawn for one height of water: the pool that is near, or else the nearest puddle. The
  // others borrow that picture, moved up or down a little
  const Pool* pool = wave.pool;
  double plane = pool ? pool->level + W.rise * pool->rises : -9;
  if (!pool) {
    double best = 1.6;
    for (const Pond& p : W.ponds) {
      if (p.depth < .0006) continue;
      const double d =
          hyp2(p.x - T.body.p.x - .2, p.z - T.body.p.z) - std::sqrt((double)p.size) * W.cell * .5;
      if (d < best) {
        best = d;
        plane = W.levels[p.id];
      }
    }
  }
  {
    Common& c = common;
    float* f = c.room(uThings, 32);
    std::fill(f, f + 32, 0.f);
    for (size_t i = 0; i < T.near.size(); i++)
      if (const Item* it = T.near[i]; it->gone) {
        f[i * 4] = it->p.x;
        f[i * 4 + 1] = it->p.y;
        f[i * 4 + 2] = it->p.z;
        f[i * 4 + 3] = it->rad * 1.1;
      }
    poolsOf(W, c.room(uPool, 12), c.room(uLevel, 3));
    f = c.room(uFeet, 16);
    for (const Wheel& q : T.wheels) {
      *f++ = q.c.x;
      *f++ = q.c.z;
      *f++ = q.wet > .02 ? clamp(hyp2(T.body.v.x, T.body.v.z) + q.slip * .3) * .16 : 0;
      *f++ = 0;
    }
    c.set(uEye, cam.eye);
    c.set(uTime, std::fmod(time, 1000));
    c.set(uSun, sun);
    c.set(uSunCol, L.sun);
    c.set(uSkyTop, L.top);
    c.set(uSkyLow, L.low);
    c.set(uWood, L.wood);
    c.set(uFloor, mix(L.floor, L.low * .55, sky.cover * .8));
    c.set(uFogCol, L.fog);
    c.set(uBeams, sky.now.night * beam);
    c.set(uHalo, {.125, .105, .072});
    c.set(uFog, L.haze / std::pow(deep, .6));
    c.set(uBeyond, (deep - 1) * 41);
    c.set(uRain, sky.now.rain);
    c.set(uSlush, sky.thaw);
    c.set(uIce, sky.ice);
    c.set(uSkim, sky.skim);
    c.set(uIceSnow, sky.glaze);
    c.set(uWind, sky.now.wind);
    c.set(uFlash, sky.flash);
    static const std::pair<Uniform, int> units[] = {
        {uNoise, 0},  {uGround, 1},   {uSolid, 2},   {uShadow, 3},  {uSpan, 26}, {uRings, 27},
        {uLitter, 4}, {uLitterB, 17}, {uEarth, 18},  {uEarthB, 19}, {uRock, 20}, {uRockB, 21},
        {uBark, 22},  {uBarkB, 23},   {uSky, 24},    {uLeaf, 5},    {uWave, 6},  {uMirror, 7},
        {uSkin, 13},  {uKinds, 14},   {uBlocks, 16}, {uPrint, 25}};
    for (auto [u, i] : units) c.set(u, i);
    c.set(uPrintAt, {TRAIL::back, TRAIL::left, std::isnan(W.printed) ? T.body.p.x : W.printed, PRINT::reach});
    c.set(uBody, {T.body.p.x, T.body.p.z, T.body.R[0], T.body.R[2]});
    c.set(uPlane, {plane, 1 / (std::tan(tall_ / 2) * len(T.body.p - cam.eye))});
    c.set(uTruckAt, T.body.p);
    c.set(uGrid, {W.x0, W.z0, (double)W.w, (double)W.d});
    c.set(uRing, ring());
    c.set(uBend, {LINE.bend[0], LINE.bend[1], LINE.bend[2], LINE.bend[3]});
    c.set(uCell, W.cell);
    c.set(uShadowM, bias * SP);
    c.set(uVP, VP);
    c.set(uInvVP, inv);
    c.set(uTruckInv, invert(M));
    const V3 X = T.body.X();
    c.set(uLampA, apply(M, {.235, .131, -.0605}));
    c.set(uLampB, apply(M, {.235, .131, .0605}));
    c.set(uLampD, norm(mad(X, {0, 1, 0}, -.16)));
    c.set(uLamp, std::max(lamp, .35) * 1.1 * beam);
    c.set(uBeam, (.12 + lamp * 1.5) * beam);
    c.set(uBrake, fx.brake);
    c.set(uBack, fx.back);
    c.set(uTailA, apply(M, {-.232, .131, -.0640}));
    c.set(uTailB, apply(M, {-.232, .131, .0640}));
    c.set(uTailD, norm(mad(X * -1, {0, 1, 0}, -.30)));
    c.set(uTail, {.014 * lamp + .040 * fx.brake, .24 * fx.back});
    c.set(uLantern, {lantern->p.x, lantern->p.y, lantern->p.z, lamp * .018 * flick});
    c.set(uGlowI, .4 + lamp * 5 * flick);
    c.set(uRight, V3{V[0], V[4], V[8]});
    c.set(uUp, V3{V[1], V[5], V[9]});
    c.set(uSize, {(double)w, (double)h});
    c.set(uClip, {near_, far_});
    c.set(uIris, {focus, iris / 2});
  }
  {
    double a = cam.eye.x, b = a;
    for (int u : {-1, 1})
      for (int v : {-1, 1}) {
        const double x = corner(inv, u, v).x;
        a = std::min(a, x);
        b = std::max(b, x);
      }
    seen[0] = a - 1.2;
    seen[1] = b + 1.2;
  }  // how far along the trail the picture reaches to either side: where the corners of what the eye sees lie
  choose(cam, V);
  gather(fx);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);

  // 1 shadows
  if (L.sun.x >= .03) {  // without sun nothing asks for them
    glBindFramebuffer(GL_FRAMEBUFFER, shadowTo);
    glViewport(0, 0, SHADOW, SHADOW);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5, 3);
    use(P_CAST_PLUS).set(uVP, SP);
    {
      const double x = T.body.p.x + .35;
      for (Geo& r : rocksCast) stretch(r, x - 1.9, x + 1.9);
      for (Geo& r : trunksCast) stretch(r, x - 2.4, x + 7);
    }
    {
      Program& p = use(S_cast);
      p.set(uVP, SP);
      p.set(uModel, Mat());
      for (auto& [c, g] : fixed) draw(g);
      for (const Thing& k : parts)
        if (!k.inside) {
          p.set(uModel, k.m);
          draw(*k.g);
        }
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, SHADOW / 8, SHADOW / 8);
    glActiveTexture(GL_TEXTURE15);
    for (int i = 0; i < 2; i++) {
      glBindFramebuffer(GL_FRAMEBUFFER, spans[i].fb);
      glBindTexture(GL_TEXTURE_2D, i ? spans[0].tex : shadow);
      glBindSampler(15, i ? 0 : bare);
      Program& p = use(S_span);
      p.set(uA, 15);
      p.set(uWiden, i);
      tri();
    }
    show(26, spans[1].tex);
    glActiveTexture(GL_TEXTURE15);
    glEnable(GL_DEPTH_TEST);
  }
  if (sky.now.rain > .001) {
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, rings.fb);
    glViewport(0, 0, 512, 512);
    use(S_drops);
    tri();
    show(27, rings.tex);
    glGenerateMipmap(GL_TEXTURE_2D);
    glActiveTexture(GL_TEXTURE15);
    glEnable(GL_DEPTH_TEST);
  }

  // 2 what the water mirrors
  const bool mirrored = plane > -8;
  if (mirrored) {
    Mat F;
    F[5] = -1;
    F[13] = 2 * plane;
    Mirror m;
    m.vp = VP * F;
    m.inv = invert(m.vp);
    m.eye = {cam.eye.x, 2 * plane - cam.eye.y, cam.eye.z};
    glBindFramebuffer(GL_FRAMEBUFFER, t.mirror.fb);
    glViewport(0, 0, t.mirror.w, t.mirror.h);
    {
      const GLenum c = GL_COLOR_ATTACHMENT0;
      glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &c);
    }
    glClear(GL_DEPTH_BUFFER_BIT);
    glDepthMask(GL_FALSE);
    Program& p = use(S_back);
    p.set(uVP, m.vp);
    p.set(uInvVP, m.inv);
    p.set(uEye, m.eye);
    tri();
    glDepthMask(GL_TRUE);
    things(&m);
    const GLenum d = GL_DEPTH_ATTACHMENT;
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &d);
  }
  show(7, t.mirror.tex);
  if (mirrored) glGenerateMipmap(GL_TEXTURE_2D);
  glActiveTexture(GL_TEXTURE15);

  // 3 the picture
  const double c4 = W.cell * 4, sod0 = std::floor((clamp(T.body.p.x - 1.35, W.x0 + W.cell * 2,
                                                         W.x0 + W.w * W.cell - 280 * W.cell - .05) -
                                                   W.x0 - W.cell * 2) /
                                                      c4 +
                                                  .5) *
                                           c4 +
                                       W.x0 + W.cell * 2;
  const GLboolean Y = GL_TRUE, N = GL_FALSE;
  glColorMask(N, N, N, N);
  show(8, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, t.full.fb);
  glViewport(0, 0, w, h);
  glClear(GL_DEPTH_BUFFER_BIT);
  sod(sod0);
  glColorMask(Y, Y, Y, Y);
  glBindFramebuffer(GL_FRAMEBUFFER, t.ms);
  {
    const GLenum c = GL_COLOR_ATTACHMENT0;
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &c);
  }
  glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
  things(nullptr);
  glEnable(GL_STENCIL_TEST);
  glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
  glStencilFunc(GL_ALWAYS, 1, 255);
  glColorMask(N, N, N, N);
  sod(sod0);
  glColorMask(Y, Y, Y, Y);
  glStencilFunc(GL_ALWAYS, 0, 255);
  use(S_land);
  for (auto& [c, g] : far) {
    const Far& p = *g.p;
    if (p.x0 > seen[1] || p.x0 + PLOT::longs < seen[0]) continue;
    const bool plain = std::max(p.x0 - cam.eye.x, cam.eye.x - p.x0 - PLOT::longs) > 14;
    glBindVertexArray(g.vao);
    glDrawElements(GL_TRIANGLES, plain ? p.plain : p.fine, GL_UNSIGNED_SHORT,
                   (void*)(intptr_t)(plain ? p.fine * 2 : 0));
  }
  glStencilFunc(GL_EQUAL, 1, 255);
  glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
  glDisable(GL_DEPTH_TEST);
  glDepthMask(N);
  show(8, t.z);
  glActiveTexture(GL_TEXTURE15);
  use(S_soil).set(uZ, 8);
  tri();
  glDisable(GL_STENCIL_TEST);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(Y);
  show(8, 0);
  glActiveTexture(GL_TEXTURE15);
  glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
  use(S_leaf);
  tall.draw();
  {
    const Leaves& L = *fallen;
    const double x = cam.eye.x, far = std::min(8 * deep, 20.);
    int at[4], i = 0;
    for (double v : {x - far, x - 3, x + 3, x + far}) at[i++] = L.before(clamp(v, seen[0], seen[1]));
    drawSome(ground_, at[1], at[2] - at[1]);
    drawSome(ground_, L.first, L.n - L.first);
    drawSome(groundFar, at[0], at[1] - at[0]);
    drawSome(groundFar, at[2], at[3] - at[2]);
  }
  if (fx.flying && !fx.flying->empty()) {
    attach(loose, fx.flying->data(), fx.flying->size() / 12);
    draw(loose);
  }
  glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
  glDepthFunc(GL_LEQUAL);
  use(S_back);
  tri();
  glDepthFunc(GL_LESS);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  {
    Program& p = use(S_water);
    glBindVertexArray(none);
    for (int i = 0; i < 3; i++) {
      const Pool& q = W.pools[i];
      if (q.x[1] < T.body.p.x - 2.5 || q.x[0] > T.body.p.x + 9) continue;
      const double more = q.bed[2] ? 7.5 : 0;
      p.set(uRect, {q.x[0], q.x[1], q.z[0] - more, q.z[1] + more});
      p.set(uBed, {q.bed[0], q.bed[1], q.bed[2], q.bed[3]});
      p.set(uKind_, {q.at, q.murk, q.deep, q.across[1]});
      p.set(uY, q.level + W.rise * q.rises);
      if (&q == pool)
        p.set(uWaveAt, {q.x[0], q.z[0], q.x[1] - q.x[0], q.z[1] - q.z[0]});
      else
        p.set(uWaveAt, {99, 99, 1, 1});
      glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
  }
  glDepthMask(N);
  {
    Program& p = use(S_glass);
    p.set(uModel, M);
    p.set(uDirt, {fx.mud, fx.wet, fx.snow, 0});
    draw(panes);
  }
  if (fx.bits && !fx.bits->empty()) {
    attach(quad, fx.bits->data(), fx.bits->size() / 12);
    use(S_bits);
    draw(quad);
  }
  const Now& n = sky.now;
  const V3 ahead{-V[2] * 1.1, 0, -V[10] * 1.1};
  auto fall = [&](int kind, double much, V3 box, int many) {
    Program& p = use(S_fall);
    p.set(uAhead, ahead);
    p.set(uPixel, px);
    p.set(uKind, kind);
    p.set(uMuch, much);
    p.set(uBox, box);
    if (kind == 3) p.set(uSunCol, V3{.9, 1.25, .22});
    glBindVertexArray(none);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, many);
  };
  {
    const double drip = clamp(sky.drip - n.rain) * .05, much = n.rain + drip;
    if (much > .004) {
      const double strong = std::max(n.rain, std::min(1., drip * 40));
      Program& p = use(S_splash);
      p.set(uMuch, strong);
      p.set(uAt, V3{T.body.p.x + .3, 0, T.body.p.z});
      glBindVertexArray(none);
      glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, iround(1500 * much));
      fall(0, strong, {3.4, 2.0, 3.4}, iround(5200 * much));
    }
  }  // after rain, and under melting snow, the crowns go on dripping
  if (n.snow > .02) fall(1, std::min(1., n.snow * 1.5), {3.4, 1.8, 3.4}, iround(8000 * n.snow));
  if (n.sun > .3) {
    glBlendFunc(GL_ONE, GL_ONE);
    fall(2, n.sun * .5, {2.6, 1.2, 2.6}, 420);
  }
  if (n.night > .3) {
    glBlendFunc(GL_ONE, GL_ONE);
    fall(3, n.night, {3.2, .9, 3.2}, 34);
  }  // glow-worms
  glDisable(GL_BLEND);
  glDisable(GL_DEPTH_TEST);
  glDepthMask(Y);

  // 4 join the samples, then the lens
  glBindFramebuffer(GL_READ_FRAMEBUFFER, t.ms);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, t.full.fb);
  glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
  {
    const GLenum all[] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_STENCIL_ATTACHMENT};
    glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, all);
  }
  glActiveTexture(GL_TEXTURE15);
  glBindTexture(GL_TEXTURE_2D, 0);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_ALWAYS);
  pass(S_halve, t.zh, {{uZ, t.z}});
  glDepthFunc(GL_LESS);
  glDisable(GL_DEPTH_TEST);
  const V3 shaft_ = L.sun * .0048;
  auto lens = [&](Program& p) {
    p.set(uLens, uLens_);
    p.set(uDeep, uDeep_);
    p.set(uShaft, shaft_);
  };
  pass(S_beams, t.aux, {{uZ, t.zh.tex}}, [&](Program& p) {
    auto ray = [&](double x, double y) { return (corner(inv, x, y) - cam.eye) * (1 / far_); };
    const V3 a = ray(-1, -1), b = ray(1, -1) - a, c = ray(-1, 1) - a;
    p.set(uRay, {a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z});
  });
  pass(S_soften, t.soft, {{uA, t.aux.tex}});
  pass(S_pre, t.pre, {{uA, t.full.tex}, {uZ, t.z}, {uB, t.soft.tex}}, lens);
  pass(S_tile, t.tile, {{uA, t.pre.tex}});
  pass(S_wide, t.wide, {{uA, t.tile.tex}});
  pass(S_lens, t.lens, {{uA, t.pre.tex}, {uB, t.wide.tex}});
  pass(S_fill, t.fill, {{uA, t.lens.tex}, {uB, t.pre.tex}, {uC, t.wide.tex}});
  for (int i = 0; i < 6; i++) {
    const Target& from = i ? t.glow[i - 1] : t.fill;
    pass(S_down, t.glow[i], {{uA, from.tex}}, [&](Program& p) {
      p.set(uSize, {(double)from.w, (double)from.h});
      p.set(uFirst, i ? 0 : 1);
    });
  }
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  for (int i = 5; i > 0; i--)
    pass(
        S_up, t.glow[i - 1], {{uA, t.glow[i].tex}},
        [&](Program& p) { p.set(uSize, {(double)t.glow[i].w, (double)t.glow[i].h}); }, true);
  glDisable(GL_BLEND);
  pass(S_post, out,
       {{uA, t.full.tex},
        {uB, t.soft.tex},
        {uZ, t.z},
        {uSoft_, t.fill.tex},
        {uBloom, t.glow[0].tex},
        {uPre, t.pre.tex}},
       [&](Program& p) {
         lens(p);
         p.set(uExposure, L.expo * (1 - .55 * sky.cover * clamp(L.sun.y / 3 - .2)));
         p.set(uTint, L.tint);
         p.set(uSat, L.sat);
         p.set(uDrops, fx.drops);
         p.set(uFade, fx.fade);
         p.set(uDim, fx.dim);
       });  // the eye shuts down for sun on snow
}
