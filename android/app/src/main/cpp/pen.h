#pragma once
// Draws flat pictures (leaves, icons, words) with the canvas that every Android phone has. One thread, the
// one that uses() was called on.
#include <jni.h>
#include "core.h"

struct Pen {
  static void uses(JNIEnv* env);
  int w, h;
  bool atop = false;
  Pen(int w, int h);
  ~Pen();
  Pen(const Pen&) = delete;
  void save();
  void restore();
  void clip(double x, double y, double w, double h);
  void move(double x, double y);
  void turn(double a);
  void grow(double x, double y);  // of the paper
  void begin();
  void to(double x, double y);
  void line(double x, double y);
  void bend(double cx, double cy, double x, double y);
  void curve(double ax, double ay, double bx, double by, double x, double y);
  void ring(double x, double y, double r);
  void close();
  void colour(double r, double g, double b, double a = 1);

  void hex(uint32_t c, double a = 1) {
    colour(c >> 16, c >> 8 & 255, c & 255, a);
  }

  void nib(double width, bool round = false);
  void fill();
  void stroke();
  void svg(const char* path);  // an icon's path, as in a web page
  void font(double size, bool bold = false);
  double wide(const char* text);
  void write(const char* text, double x, double y);  // y: the foot of the letters
  std::vector<uint8_t> pixels(
      bool straight = false);  // four bytes a point. straight: colour not yet multiplied by alpha
  static double measure(const char* text, double size, bool bold = false);

 private:
  jobject bitmap, canvas, paint, path;
  bool faceBold = false;
};
