#pragma once
// Draws what lies over the picture: rounded panels of dull glass, words, icons and the line round the thumb.
// Everything goes to the card in one go.
#include "gfx.h"
#include "pen.h"

enum Icon { I_SUN, I_RAIN, I_SNOW, I_MIST, I_NIGHT, I_AUTO, I_EAR, I_MUTE, I_TORCH, I_GEAR, ICONS };

enum Font { TEXT, CLOCK, CLOCK_WIDE, NOTE, SMALL, GO, HELP, FONTS };

constexpr uint32_t PAPER = 0xf4f0e4, INK = 0x1a1f1a, YOLK = 0xefb42a, GLASS = 0x141a15, NIGHTFALL = 0x161a15;

struct Rect {
  double x = 0, y = 0, w = 0, h = 0;

  bool in(double X, double Y) const {
    return X >= x && X < x + w && Y >= y && Y < y + h;
  }

  double cx() const {
    return x + w / 2;
  }

  double cy() const {
    return y + h / 2;
  }

  double r() const {
    return x + w;
  }

  double b() const {
    return y + h;
  }
};

/** All places and sizes are in dots, as in a web page: `dense` points of the screen each. */
struct Ui {
  double dense = 1;
  int W = 0, H = 0;
  void load(double dense);

  void begin(int W, int H) {
    this->W = W;
    this->H = H;
    list.clear();
  }

  void box(Rect r, double round, uint32_t colour, double alpha = 1, double top = -1e4);
  void glass(Rect r, double round, double alpha = 1);
  void shade(Rect r, double soft, double alpha);
  void spin(Rect r, double round, uint32_t colour, double alpha, double angle);
  void icon(int which, double cx, double cy, uint32_t colour, double alpha = 1, double angle = 0,
            double top = -1e4);
  double wide(const std::string& s, Font f) const;
  static double size(Font f);
  void text(const std::string& s, double x, double top, Font f, uint32_t colour,
            double alpha = 1);  // top: of a line, which is 1.45 times as high as its letters
  void arc(double x, double y, double turn, double r, double w, double half, double open, uint32_t colour,
           double alpha);
  void draw(const Target* picture);  // null: only a dark ground
 private:
  struct One {
    float r[4], uv[4], c[4], p[4];
  };

  struct Glyph {
    float x = 0, y = 0, w = 0, adv = 0;
  };

  std::vector<One> list;
  Glyph glyphs[FONTS][128];
  Rect icons[ICONS];
  int high[FONTS], base[FONTS], aw = 1024, ah = 0;
  GLuint p[3] = {}, vao = 0, vb = 0, atlas = 0;
  Target soft[2];
  One& add(Rect r, uint32_t colour, double alpha, int kind, double round = 0, double angle = 0,
           double top = -1e4);
};
