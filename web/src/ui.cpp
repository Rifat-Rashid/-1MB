#include "ui.h"
#include <cstdlib>

static const char* const HEAD = "#version 300 es\nprecision highp float;precision highp int;";
static const char* const SHEET =
    "out vec2 t;void main(){t=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(t*2.-1.,0.,1.);}";
static const char* const COPY =
    "in vec2 t;out vec4 o;uniform sampler2D a;void main(){o=vec4(texture(a,t).rgb,1.);}";
// what lies behind dull glass: first an eighth as large, then smeared one way and the other
static const char* const SOFT =
    "in vec2 t;out vec4 o;uniform sampler2D a;uniform vec3 s;void main(){vec3 c=vec3(0.);float "
    "n=0.;if(s.z>.5){for(int j=0;j<4;j++)for(int "
    "i=0;i<4;i++)c+=texture(a,t+(vec2(i,j)*2.-3.)*s.xy).rgb;n=16.;}else for(int i=-9;i<10;i++){float "
    "w=exp(-float(i*i)/24.5);c+=w*texture(a,t+float(i)*s.xy).rgb;n+=w;}o=vec4(c/n,1.);}";
static const char* const PIECE_V =
    "layout(location=0)in vec4 r;layout(location=1)in vec4 u;layout(location=2)in vec4 "
    "c;layout(location=3)in vec4 p;uniform vec2 s;out vec2 q,uv;flat out vec4 C,P,U;flat out vec2 H;out vec2 "
    "at;"
    "void main(){vec2 "
    "k=vec2(gl_VertexID&1,gl_VertexID>>1),h=r.zw*.5;q=(k-.5)*(r.zw+2.);H=h;uv=mix(u.xy,u.zw,k+(k-.5)*2./"
    "max(r.zw,vec2(1.)));float a=cos(p.z),b=sin(p.z);vec2 "
    "e=r.xy+h+(int(p.x)==3?q:vec2(q.x*a-q.y*b,q.x*b+q.y*a));at=e;C=c;P=p;U=u;gl_Position=vec4(e.x/"
    "s.x*2.-1.,1.-e.y/s.y*2.,0.,1.);}";
static const char* const PIECE_F =
    "in vec2 q,uv,at;flat in vec4 C,P,U;flat in vec2 H;uniform sampler2D atlas,back;uniform vec2 s;out vec4 "
    "o;void main(){int k=int(P.x);vec3 c=C.rgb;float a;"
    "if(k==2)a=texture(atlas,uv).r;else if(k==3){float n=cos(P.z),m=sin(P.z);vec2 "
    "z=vec2(q.x*n+q.y*m,q.y*n-q.x*m);float "
    "l=length(z),g=atan(z.x,-z.y),f=(g/"
    "U.z+1.)*.5,w=U.y*.5*mix(1.,max(.12,pow(max(sin(3.14159265*f),0.),.7)),U.w),d=abs(l-U.x)-w;if(U.z<3.13)d="
    "max(d,(abs(g)-U.z)*l);a=clamp(.5-d,0.,1.);}"
    "else{vec2 e=abs(q)-H+P.y;float "
    "d=length(max(e,0.))+min(max(e.x,e.y),0.)-P.y;if(k==4)a=1.-smoothstep(-U.x,U.x,d+U.x);else "
    "a=clamp(.5-d,0.,1.);if(k==1)c=mix(texture(back,vec2(at.x/s.x,1.-at.y/"
    "s.y)).rgb,c,.46);}a*=C.a*clamp(at.y-P.w+.5,0.,1.);o=vec4(c*a,a);}";

static GLuint program(const char* v, const char* f) {
  GLuint p = glCreateProgram();
  for (int k = 0; k < 2; k++) {
    GLuint s = glCreateShader(k ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
    const char* all[2] = {HEAD, k ? f : v};
    glShaderSource(s, 2, all, nullptr);
    glCompileShader(s);
    glAttachShader(p, s);
    glDeleteShader(s);
  }
  glLinkProgram(p);
  return p;
}

static const struct {
  double size;
  bool bold;
  const char* signs;
} FACES[FONTS] = {{17, false, nullptr},        {21, false, "0123456789 m"},   {25, false, "0123456789 m"},
                  {23, false, nullptr},        {15, false, "0123456789 FPS"}, {20, true, "Drive"},
                  {17, true, "Set it upright"}};

static const char* const ICON[ICONS][2] = {
    {"M12 2.5v2.5M12 19v2.5M2.5 12H5M19 12h2.5M5.3 5.3 7 7M17 17l1.7 1.7M18.7 5.3 17 7M7 17l-1.7 1.7", "4.2"},
    {"M7 14.5a4 4 0 0 1 .4-8A5.2 5.2 0 0 1 17.3 8a3.3 3.3 0 0 1-.3 6.5zM8.5 17.5l-1 3M12.5 17.5l-1 3M16.5 "
     "17.5l-1 3"},
    {"M12 3v18M4.2 7.5l15.6 9M19.8 7.5l-15.6 9M9.5 4.5 12 7l2.5-2.5M9.5 19.5 12 17l2.5 2.5"},
    {"M4 8h11M18 8h2M4 12h3M10 12h10M4 16h9M16 16h4"},
    {"M18.2 11.8A7 7 0 1 1 10.7 3.5a5.6 5.6 0 0 0 7.5 8.3zM3 20.5h8M14 20.5h7"},
    {"M19.5 12a7.5 7.5 0 0 1-13.3 4.7M4.5 12a7.5 7.5 0 0 1 13.3-4.7M18.2 3.5v4h-4M5.8 20.5v-4h4"},
    {"M4 9.5v5h3.5L12 18.5v-13L7.5 9.5zM15 9a4.2 4.2 0 0 1 0 6M17.5 6.5a7.8 7.8 0 0 1 0 11"},
    {"M4 9.5v5h3.5L12 18.5v-13L7.5 9.5zM15.5 9.5l5 5M20.5 9.5l-5 5"},
    {"M7.5 3.5h9v3.2L14 10.5v10h-4v-10L7.5 6.7zM7.5 6.7h9M12 13.5v2"},
    {"M9.9 5.3L10.2 2.9L13.8 2.9L14.1 5.3L15.3 5.8L17.2 4.3L19.7 6.8L18.2 8.7L18.7 9.9L21.1 10.2L21.1 "
     "13.8L18.7 14.1L18.2 15.3L19.7 17.2L17.2 19.7L15.3 18.2L14.1 18.7L13.8 21.1L10.2 21.1L9.9 18.7L8.7 "
     "18.2L6.8 19.7L4.3 17.2L5.8 15.3L5.3 14.1L2.9 13.8L2.9 10.2L5.3 9.9L5.8 8.7L4.3 6.8L6.8 4.3L8.7 5.8z",
     "2.9"}};

double Ui::size(Font f) {
  return FACES[f].size;
}

void Ui::load(double d) {
  dense = d;
  p[0] = program(SHEET, COPY);
  p[1] = program(SHEET, SOFT);
  p[2] = program(PIECE_V, PIECE_F);
  glUseProgram(p[2]);
  glUniform1i(glGetUniformLocation(p[2], "atlas"), 28);
  glUniform1i(glGetUniformLocation(p[2], "back"), 29);
  for (int i = 0; i < 2; i++) {
    glUseProgram(p[i]);
    glUniform1i(glGetUniformLocation(p[i], "a"), 28);
  }
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vb);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vb);
  glBufferData(GL_ARRAY_BUFFER, sizeof(One), nullptr, GL_STREAM_DRAW);
  for (int i = 0; i < 4; i++) {
    glEnableVertexAttribArray(i);
    glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(One), (void*)(intptr_t)(i * 16));
    glVertexAttribDivisor(i, 1);
  }
  glBindVertexArray(0);
  soft[0] = soft[1] = {};
  int x = 1, y = 1, row = 0;
  auto place = [&](int w, int h) {
    if (x + w + 1 > aw) {
      x = 1;
      y += row + 1;
      row = 0;
    }
    const std::pair<int, int> at{x, y};
    x += w + 1;
    row = std::max(row, h);
    return at;
  };
  auto sign = [](int c) { return c == 127 ? std::string("\u00d7") : std::string(1, (char)c); };
  for (auto& f : glyphs)
    for (Glyph& g : f) g = {};
  for (int f = 0; f < FONTS; f++) {
    const double px = FACES[f].size * d;
    high[f] = iceil(px * 1.25);
    base[f] = iround(px * .98);
    std::string all;
    if (FACES[f].signs)
      all = FACES[f].signs;
    else
      for (int c = 32; c < 128; c++) all += (char)c;
    for (unsigned char c : all) {
      Glyph& g = glyphs[f][c];
      if (g.w) continue;
      g.adv = Pen::measure(sign(c).c_str(), px, FACES[f].bold);
      g.w = iceil(g.adv) + 4;
      auto [a, b] = place(g.w, high[f]);
      g.x = a;
      g.y = b;
    }
  }
  const int I = iceil(22 * d) + 2;
  for (Rect& r : icons) {
    auto [a, b] = place(I, I);
    r = {(double)a, (double)b, (double)I, (double)I};
  }
  ah = y + row + 1;
  Pen g(aw, ah);
  g.colour(255, 255, 255);
  for (int f = 0; f < FONTS; f++) {
    g.font(FACES[f].size * d, FACES[f].bold);
    for (int c = 32; c < 128; c++)
      if (const Glyph& q = glyphs[f][c]; q.w) g.write(sign(c).c_str(), q.x + 2, q.y + base[f]);
  }
  for (int k = 0; k < ICONS; k++) {
    g.save();
    g.move(icons[k].x + 1, icons[k].y + 1);
    g.grow(22 * d / 24, 22 * d / 24);
    g.nib(1.7, true);
    g.begin();
    g.svg(ICON[k][0]);
    if (ICON[k][1]) g.ring(12, 12, atof(ICON[k][1]));
    g.stroke();
    g.restore();
  }
  const auto px = g.pixels();
  std::vector<uint8_t> a(aw * ah);
  for (size_t i = 0; i < a.size(); i++) a[i] = px[i * 4 + 3];
  glActiveTexture(GL_TEXTURE28);
  atlas = texture(aw, ah, {GL_R8, GL_RED, GL_UNSIGNED_BYTE}, a.data());
  glActiveTexture(GL_TEXTURE15);
}

Ui::One& Ui::add(Rect r, uint32_t c, double alpha, int kind, double round, double angle, double top) {
  const float d = dense;
  list.push_back({{(float)r.x * d, (float)r.y * d, (float)r.w * d, (float)r.h * d},
                  {},
                  {(c >> 16) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f, (float)alpha},
                  {(float)kind, (float)round * d, (float)angle, (float)top * d}});
  return list.back();
}

void Ui::box(Rect r, double round, uint32_t c, double alpha, double top) {
  if (alpha > .003) add(r, c, alpha, 0, round, 0, top);
}

void Ui::spin(Rect r, double round, uint32_t c, double alpha, double angle) {
  if (alpha > .003) add(r, c, alpha, 0, round, angle);
}

void Ui::glass(Rect r, double round, double alpha) {
  if (alpha > .003) add(r, GLASS, alpha, 1, round);
}

void Ui::shade(Rect r, double soft, double alpha) {
  if (alpha > .003)
    add({r.x - soft, r.y - soft, r.w + soft * 2, r.h + soft * 2}, 0, alpha, 4, soft + 2).uv[0] = soft * dense;
}

void Ui::icon(int k, double cx, double cy, uint32_t c, double alpha, double angle, double top) {
  if (alpha < .004) return;
  const Rect& i = icons[k];
  const double s = i.w / dense;
  Rect r{std::round((cx - s / 2) * dense) / dense, std::round((cy - s / 2) * dense) / dense, s, s};
  One& o = add(r, c, alpha, 2, 0, angle, top);
  o.uv[0] = i.x / aw;
  o.uv[1] = i.y / ah;
  o.uv[2] = i.r() / aw;
  o.uv[3] = i.b() / ah;
}

double Ui::wide(const std::string& s, Font f) const {
  double w = 0;
  for (unsigned char c : s) w += glyphs[f][c & 127].adv;
  return w / dense;
}

void Ui::text(const std::string& s, double x, double top, Font f, uint32_t c, double alpha) {
  if (alpha < .004) return;
  double X = x * dense;
  const double y = std::round((top + FACES[f].size * 1.0668) * dense) - base[f];
  for (unsigned char q : s) {
    const Glyph& g = glyphs[f][q & 127];
    if (q != ' ') {
      One& o = add({0, 0, 0, 0}, c, alpha, 2);
      o.r[0] = std::round(X) - 2;
      o.r[1] = y;
      o.r[2] = g.w;
      o.r[3] = high[f];
      o.uv[0] = g.x / aw;
      o.uv[1] = g.y / ah;
      o.uv[2] = (g.x + g.w) / aw;
      o.uv[3] = (g.y + high[f]) / ah;
    }
    X += g.adv;
  }
}

void Ui::arc(double x, double y, double turn, double r, double w, double half, double open, uint32_t c,
             double alpha) {
  if (alpha < .004) return;
  const double s = r + w;
  One& o = add({x - s, y - s, s * 2, s * 2}, c, alpha, 3, 0, turn);
  o.uv[0] = r * dense;
  o.uv[1] = w * dense;
  o.uv[2] = half;
  o.uv[3] = open;
}

void Ui::draw(const Target* pic) {
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glActiveTexture(GL_TEXTURE28);
  bool glassy = false;
  for (const One& o : list) glassy |= o.p[0] == 1;
  if (pic && glassy) {
    glBindVertexArray(vao);
    const int a = std::max(2, pic->w / 8), b = std::max(2, pic->h / 8);
    if (soft[0].w != a || soft[0].h != b)
      for (Target& t : soft) {
        if (t.fb) {
          glDeleteFramebuffers(1, &t.fb);
          glDeleteTextures(1, &t.tex);
        }
        t = target(a, b, {});
      }
    glUseProgram(p[1]);
    const GLint s = glGetUniformLocation(p[1], "s");
    glViewport(0, 0, a, b);
    const float step = 14 * dense * pic->w / W / 8 / 3.5f;  // 14 dots, as the page has it
    const GLenum c = GL_COLOR_ATTACHMENT0;
    glDisable(GL_CULL_FACE);
    for (int k = 0; k < 3; k++) {
      glBindFramebuffer(GL_FRAMEBUFFER, soft[k & 1].fb);
      glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &c);
      glBindTexture(GL_TEXTURE_2D, k ? soft[(k + 1) & 1].tex : pic->tex);
      if (!k)
        glUniform3f(s, 1.f / pic->w, 1.f / pic->h, 1);
      else
        glUniform3f(s, k == 1 ? step / a : 0, k == 2 ? step / b : 0, 0);
      glDrawArrays(GL_TRIANGLES, 0, 3);
    }
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, W, H);
  {
    const GLenum c = GL_COLOR;
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &c);
  }
  if (pic) {
    glBindVertexArray(vao);
    glUseProgram(p[0]);
    glBindTexture(GL_TEXTURE_2D, pic->tex);
    glDrawArrays(GL_TRIANGLES, 0, 3);
  } else {
    glClearColor(22 / 255.f, 26 / 255.f, 21 / 255.f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
  }
  if (!list.empty()) {
    glUseProgram(p[2]);
    glUniform2f(glGetUniformLocation(p[2], "s"), W, H);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glActiveTexture(GL_TEXTURE29);
    glBindTexture(GL_TEXTURE_2D, soft[0].tex);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBufferData(GL_ARRAY_BUFFER, list.size() * sizeof(One), list.data(), GL_STREAM_DRAW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, list.size());
    glDisable(GL_BLEND);
  }
  glBindVertexArray(0);
  glActiveTexture(GL_TEXTURE15);
}
