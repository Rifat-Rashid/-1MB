// Surfaces as rich as photographs, but made here when the game opens, so that nothing has to be sent:
// thousands of single leaves, needles and twigs are dropped on a square of soil and seen from above, and so
// are pebbles in trodden earth. Then the card works out slopes and how deep each nook lies. Every picture
// repeats without a seam. Two of each: colour with height, and slope (x, z), open sky, leaf or not.
#include "stage.h"

/** What lies on the soil in the picture of the forest floor (thick) or of the trodden way (a few old leaves,
 * half sunk). */
static std::vector<float> scatter(bool thick) {
  Rng r(thick ? 31 : 32);
  std::vector<float> o;
  static const uint32_t OLD[12] = {0x8d6640, 0x7a563a, 0xa27a48, 0x634a38, 0x8a5838, 0x746644,
                                   0x544436, 0x9c6c40, 0xb08c52, 0x6a503c, 0x937648, 0x7c4c36};
  V3 old[12];
  for (int i = 0; i < 12; i++) old[i] = lit(OLD[i]);
  auto add = [&](std::initializer_list<double> q) {
    for (double d : q) o.push_back((float)d);
  };
  for (int n = thick ? 5200 : 900, i = 0; i < n; i++) {
    const double t = (double)i / n, k = .35 + r() * 1.1;
    add({r(), r(), thick ? -3 + 14 * t + r() * 3 : -2.2 + r() * 3.4, .008 + r() * .020, r() * TAU,
         (r() - .5) * .9, (r() - .5) * .3, 0, .17 * k, .105 * k, .058 * k * (.7 + .6 * r()), 1});
  }
  for (int n = thick ? 5600 : 130, i = 0; i < n; i++) {
    const double t = (double)i / n;
    const V3 c = old[(int)(r() * 12)];
    const double k = (thick ? .42 + .75 * t : .5) * (.7 + r() * .6),
                 y = thick ? -2 + 15 * t + r() * 2.5 : -1.2 + r() * 2.2, e = thick ? .50 : .16;
    add({r(), r(), y, .015 + r() * .024, r() * TAU, (r() - .5) * e, (r() - .5) * e, r() < .6 ? 0. : 1.,
         c.x * k, c.y * k, c.z * k, 0});
  }
  for (int n = thick ? 110 : 26, i = 0; i < n; i++) {
    const double t = (double)i / n, k = .6 + r() * .8;
    add({r(), r(), thick ? 4 + 9 * t : -1.4, .03 + r() * .09, r() * TAU, (r() - .5) * .3, (r() - .5) * .08, 0,
         .115 * k, .082 * k, .058 * k, 2});
  }
  for (int n = thick ? 1400 : 0, i = 0; i < n; i++) {
    const double k = .5 + r();
    add({r(), r(), 8 + r() * 7, .010 + r() * .020, r() * TAU, (r() - .5) * .9, (r() - .5) * .3, 0, .22 * k,
         .14 * k, .075 * k, 1});
  }
  return o;
}

Steps Stage::bake(bool small) {
  constexpr double WIDE = .72;

  static const struct {
    int size;
    double low, high;
  } KINDS_[4] = {{2048, -5, 22},
                 {2048, -5, 9},
                 {1024, -8, 8},
                 {1024, -9, 9}};  // litter, earth, rock, bark: heights in millimetres

  Program base, piece, finish;
  base.start(S_bake_base, "");
  piece.start(S_bake_piece, "");
  finish.start(S_bake_finish, "");
  for (const Program* p : {&base, &piece, &finish})
    while (!p->built()) co_yield 0;
  base.finish("base");
  piece.finish("piece");
  finish.finish("finish");
  for (GLenum e : {GL_BLEND, GL_CULL_FACE, GL_SAMPLE_ALPHA_TO_COVERAGE, GL_SCISSOR_TEST}) glDisable(e);
  auto join = [](GLuint a, GLuint b) {
    GLuint f;
    glGenFramebuffers(1, &f);
    glBindFramebuffer(GL_FRAMEBUFFER, f);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, a, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, b, 0);
    const GLenum to[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, to);
    return f;
  };
  for (int k = 0; k < 4; k++) {
    co_yield (k + 1) / 5.;
    const int S = KINDS_[k].size >> (small ? 1 : 0);
    glActiveTexture(GL_TEXTURE15);
    GLuint col = texture(S, S, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST, GL_REPEAT}),
           high = texture(S, S, {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_NEAREST, GL_REPEAT}),
           fb = join(col, high), z;
    glGenRenderbuffers(1, &z);
    glBindRenderbuffer(GL_RENDERBUFFER, z);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, S, S);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, z);
    glViewport(0, 0, S, S);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glClear(GL_DEPTH_BUFFER_BIT);
    show(0, noise);
    show(5, leaves);
    glUseProgram(base.p);
    base.set(uNoise, 0.);
    base.set(uKind, k);
    glBindVertexArray(none);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    if (k < 2) {
      Geo g = upload(sheetModel(5, 4), true);
      const auto d = scatter(!k);
      attach(g, d.data(), d.size() / 12);
      glUseProgram(piece.p);
      piece.set(uNoise, 0.);
      piece.set(uLeaf, 5);
      piece.set(uWide, WIDE);
      for (int x = -1; x < 2; x++)
        for (int y = -1; y < 2; y++) {
          piece.set(uOff, {(double)x, (double)y});
          draw(g);
        }
      scrap(g);
    }
    glActiveTexture(GL_TEXTURE15);
    const Format U8{GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, GL_REPEAT, true};
    for (GLuint& t : scans[k]) t = texture(S, S, U8);
    GLuint to = join(scans[k][0], scans[k][1]);
    glDisable(GL_DEPTH_TEST);
    show(8, col);
    show(9, high);
    glUseProgram(finish.p);
    finish.set(uC, 8);
    finish.set(uH, 9);
    finish.set(uStep, WIDE * 1000 / S);
    finish.set(uLow, KINDS_[k].low);
    finish.set(uHigh, KINDS_[k].high);
    finish.set(uKind, k);
    glBindVertexArray(none);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE15);
    for (GLuint t : scans[k]) {
      glBindTexture(GL_TEXTURE_2D, t);
      glGenerateMipmap(GL_TEXTURE_2D);
      sharpen();
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    for (GLuint f : {fb, to}) glDeleteFramebuffers(1, &f);
    glDeleteRenderbuffers(1, &z);
    show(8, 0);
    show(9, 0);
    glDeleteTextures(1, &col);
    glDeleteTextures(1, &high);
  }
  for (const Program* p : {&base, &piece, &finish}) glDeleteProgram(p->p);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
}

/** Six sheets side by side: birch leaf, oak leaf, fern frond, tuft of grass, a spray of young beech, a branch
 * of spruce. */
void Stage::leafAtlas() {
  constexpr int S = 512;
  Pen g(S * 6, S);
  Rng r(11);
  auto cell = [&](int k, auto f) {
    g.save();
    g.clip(k * S, 0, S, S);
    g.move(k * S, S / 2.0);
    g.atop = false;
    f();
    g.atop = false;
    g.restore();
  };
  auto veins = [&](int n, double spread, double L) {
    g.colour(70, 45, 20, .55);
    g.nib(5);
    g.begin();
    g.to(10, 0);
    g.line(S * .95, 0);
    g.stroke();
    g.nib(2.4);
    for (int i = 1; i < n; i++)
      for (int s : {-1, 1}) {
        const double x = S * (.12 + .75 * i / n);
        g.begin();
        g.to(x, 0);
        g.bend(x + L * .4, s * spread * .5, x + L, s * spread);
        g.stroke();
      }
  };
  auto blotch = [&](int n) {
    g.atop = true;
    for (int i = 0; i < n; i++) {
      if (r() < .5) {
        const double a = r() * .25;
        g.colour(90, 50, 20, a);
      } else {
        const double a = r() * .22;
        g.colour(255, 240, 190, a);
      }
      const double x = r() * S, y = (r() - .5) * S, R = 6 + r() * 42;
      g.begin();
      g.ring(x, y, R);
      g.fill();
    }
  };
  auto blade = [&](uint32_t hex, double foot, const std::vector<V2>& up) {
    g.hex(hex);
    g.begin();
    g.to(S * foot, 0);
    for (V2 p : up) g.line(p.x, -p.y);
    for (size_t i = up.size(); i-- > 0;) g.line(up[i].x, up[i].y);
    g.close();
    g.fill();
    g.begin();
    g.to(0, -4);
    g.line(S * .14, -4);
    g.line(S * .14, 4);
    g.line(0, 4);
    g.close();
    g.fill();
    blotch(26);
  };
  cell(0, [&] {
    std::vector<V2> up;
    for (int i = 0; i <= 26; i++) {
      const double t = i / 26.0,
                   w = std::sin(PI * std::pow(t, .72)) * S * .40 * (1 - t * .12) + (i % 2 ? 9 : -5);
      up.push_back({S * (.12 + t * .85), w});
    }
    blade(0xe9e0c8, .1, up);
    veins(8, S * .30, S * .16);
  });
  cell(1, [&] {
    std::vector<V2> up;
    for (int i = 0; i <= 60; i++) {
      const double t = i / 60.0;
      up.push_back({S * (.1 + t * .87),
                    std::max(6.0, (std::pow(std::max(0.0, std::sin(PI * std::min(1.0, t * .96 + .02))), .7) *
                                       (.22 + .12 * t) +
                                   .075 * std::sin(t * TAU * 3.6 - 1.3)) *
                                      S * (t > .97 ? .4 : 1))});
    }
    blade(0xe4d8bd, .08, up);
    veins(6, S * .24, S * .12);
  });
  cell(2, [&] {  // a frond: leaflets with air between them, curved toward the tip, each with a lit and a
                 // shaded half and a nick here and there
    for (int i = 0; i < 19; i++) {
      const double t = i / 19.0, x = S * (.07 + t * .86),
                   L = S * .46 * std::pow(std::sin(PI * (t * .80 + .17)), .85),
                   W = std::min(15.0, 8 + L * .035) * (1 - .45 * t);
      for (int s : {-1, 1}) {
        const double v = .84 + r() * .16, bend = L * (.10 + r() * .08), q = L * (.94 + r() * .12);
        g.save();
        g.move(x + (s > 0 ? S * .012 : 0), 0);
        g.turn(s * (1.30 - t * .50 + (r() - .5) * .08));
        g.grow(1, s);
        for (int h : {-1, 1}) {
          const double k = v * (h < 0 ? 1 : .80);
          g.colour(std::floor(226 * k), std::floor(246 * k), std::floor(178 * k));
          g.begin();
          g.to(0, 0);
          for (int n = 0; n <= 12; n++) {
            const double f = n / 12.0;
            g.line(q * f, h * W * (.55 + 1.3 * f) * std::pow(1 - f, .7) * (n % 2 ? 1 : .80) - bend * f * f);
          }
          for (int n = 6; n >= 0; n--) {
            const double f = n / 6.0;
            g.line(q * f, -bend * f * f);
          }
          g.fill();
        }
        g.restore();
      }
    }
    g.hex(0xa8a468);
    for (int i = 0; i < 12; i++) {
      g.nib(9 - i * .55, true);
      g.begin();
      g.to(S * .97 * i / 12, 0);
      g.line(S * .97 * (i + 1) / 12, 0);
      g.stroke();
    }
  });
  cell(3, [&] {
    for (int i = 0; i < 34; i++) {
      const double y = (r() - .5) * S * .5, e = (r() - .5) * S * .96, L = S * (.45 + r() * .53),
                   w = 5 + r() * 7, a = 200 + r() * 50, b = 205 + r() * 45, c = 130 + r() * 60;
      g.colour(a, b, c);
      g.begin();
      g.to(0, y - w);
      g.bend(L * .5, y * .8 - w, L, e);
      g.bend(L * .5, y * .8 + w, 0, y + w);
      g.fill();
    }
  });
  cell(4, [&] {
    g.hex(0x8a6a48);
    g.nib(6);
    g.begin();
    g.to(0, 0);
    g.bend(S * .5, S * .05, S * .93, 0);
    g.stroke();  // its leaves by turns left and right
    for (int i = 0; i < 13; i++) {
      const double t = i / 12.0, x = S * (.10 + t * .80), L = S * (.40 - .20 * t) * (.85 + r() * .3),
                   W = L * .30;
      const int s = i % 2 ? 1 : -1;
      g.save();
      g.move(x, S * .1 * t * (1 - t));
      g.turn(s * (.95 - t * .75) + (r() - .5) * .25);
      const double v = std::floor(200 + r() * 50), u = std::floor(v - 6 + r() * 12);
      g.colour(v, u, std::floor(v * .62));
      g.begin();
      g.to(0, 0);
      for (int k = 1; k <= 12; k++)
        g.line(L * k / 12, -std::sin(PI * std::pow(k / 12.0, .8)) * W - (k % 2 ? 3 : 0));
      for (int k = 12; k >= 1; k--)
        g.line(L * k / 12, std::sin(PI * std::pow(k / 12.0, .8)) * W + (k % 2 ? 3 : 0));
      g.fill();
      g.colour(80, 60, 25, .45);
      g.nib(3);
      g.begin();
      g.to(0, 0);
      g.line(L * .95, 0);
      g.stroke();
      g.nib(1.6);
      for (int k = 1; k < 7; k++)
        for (int e : {-1, 1}) {
          g.begin();
          g.to(L * k / 8, 0);
          g.line(L * (k / 8.0 + .14), e * W * .85 * std::sin(PI * k / 8));
          g.stroke();
        }
      g.restore();
    }
  });
  cell(5, [&] {
    auto twig = [&](double x, double y, double a, double L, double w) {
      g.save();
      g.move(x, y);
      g.turn(a);
      g.hex(0x7a5a3c);
      g.nib(w);
      g.begin();
      g.to(0, 0);
      g.line(L, 0);
      g.stroke();
      for (double q = 0; q < L; q += 3.1)
        for (int s : {-1, 1}) {
          const double v = 150 + r() * 90, l = 25 * (1 - .45 * q / L) * (.8 + r() * .4);
          g.colour(std::floor(v * .78), std::floor(v), std::floor(v * .72));
          g.nib(3.4);
          g.begin();
          g.to(q, 0);
          g.line(q + l * .62, s * l);
          g.stroke();
        }
      g.restore();
    };
    for (int i = 1; i < 9; i++)
      for (int s : {-1, 1}) {
        const double t = i / 9.0;
        twig(S * (.04 + t * .72), 0, s * (.85 - t * .2), S * .50 * (1 - t * .78) * (.85 + r() * .25), 4);
      }
    twig(0, 0, 0, S * .93, 8);
  });
  const auto px = g.pixels(true);
  leaves = texture(S * 6, S, {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, GL_REPEAT, true}, px.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LOD, 5);
  sharpen();
}
