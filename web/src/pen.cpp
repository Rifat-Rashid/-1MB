#include "pen.h"
#include <cstdlib>
#include "browser.h"

Pen::Pen(int w, int h) : w(w), h(h), id(pen_new(w, h)) {}

Pen::~Pen() {
  pen_drop(id);
}

void Pen::save() {
  pen_save(id);
}

void Pen::restore() {
  pen_restore(id);
}

void Pen::clip(double x, double y, double W, double H) {
  pen_clip(id, x, y, W, H);
}

void Pen::move(double x, double y) {
  pen_move(id, x, y);
}

void Pen::turn(double a) {
  pen_turn(id, a);
}

void Pen::grow(double x, double y) {
  pen_grow(id, x, y);
}

void Pen::begin() {
  pen_begin(id);
}

void Pen::to(double x, double y) {
  pen_to(id, x, y);
}

void Pen::line(double x, double y) {
  pen_line(id, x, y);
}

void Pen::bend(double cx, double cy, double x, double y) {
  pen_bend(id, cx, cy, x, y);
}

void Pen::curve(double a, double b, double c, double d, double x, double y) {
  pen_curve(id, a, b, c, d, x, y);
}

void Pen::ring(double x, double y, double r) {
  pen_ring(id, x, y, r);
}

void Pen::close() {
  pen_close(id);
}

void Pen::colour(double r, double g, double b, double a) {
  pen_colour(id, r, g, b, a);
}

void Pen::nib(double width, bool round) {
  pen_nib(id, width, round);
}

void Pen::font(double size, bool bold) {
  pen_font(id, size, bold);
}

void Pen::write(const char* t, double x, double y) {
  pen_write(id, t, x, y);
}

void Pen::fill() {
  pen_fill(id, atop);
}

void Pen::stroke() {
  pen_stroke(id, atop);
}

double Pen::wide(const char* t) {
  return pen_wide(id, t);
}

double Pen::measure(const char* t, double size, bool bold) {
  static Pen ruler(1, 1);
  ruler.font(size, bold);
  return ruler.wide(t);
}

/** An arc as in an SVG path: from (x0, y0) to (x, y) on a circle of radius r. */
static void svgArc(Pen& p, double x0, double y0, double r, bool large, bool sweep, double x, double y) {
  const double dx = (x0 - x) / 2, dy = (y0 - y) / 2, q = dx * dx + dy * dy;
  r = std::max(r, std::sqrt(q));
  const double k = std::sqrt(std::max(0.0, r * r / q - 1)) * (large == sweep ? -1 : 1),
               cx = k * dy + (x0 + x) / 2, cy = -k * dx + (y0 + y) / 2;
  double a = std::atan2(y0 - cy, x0 - cx), b = std::atan2(y - cy, x - cx), d = b - a;
  if (sweep && d < 0) d += TAU;
  if (!sweep && d > 0) d -= TAU;
  const int n = iceil(std::abs(d) / (PI / 2));
  const double s = d / n, t = 4 / 3. * std::tan(s / 4);
  for (int i = 0; i < n; i++, a += s) {
    const double c0 = std::cos(a), s0 = std::sin(a), c1 = std::cos(a + s), s1 = std::sin(a + s);
    p.curve(cx + r * (c0 - t * s0), cy + r * (s0 + t * c0), cx + r * (c1 + t * s1), cy + r * (s1 - t * c1),
            cx + r * c1, cy + r * s1);
  }
}

void Pen::svg(const char* s) {
  double x = 0, y = 0, x0 = 0, y0 = 0;
  char c = 0;
  auto num = [&] {
    while (*s == ' ' || *s == ',') s++;
    char* e;
    double v = strtod(s, &e);
    s = e;
    return v;
  };
  auto more = [&] {
    while (*s == ' ' || *s == ',') s++;
    return *s;
  };
  while (more()) {
    if (isalpha(*s)) c = *s++;
    const bool rel = islower(c);
    const double ox = rel ? x : 0, oy = rel ? y : 0;
    switch (toupper(c)) {
      case 'M':
        x = ox + num();
        y = oy + num();
        to(x0 = x, y0 = y);
        c = rel ? 'l' : 'L';
        break;
      case 'L':
        x = ox + num();
        y = oy + num();
        line(x, y);
        break;
      case 'H':
        x = ox + num();
        line(x, y);
        break;
      case 'V':
        y = oy + num();
        line(x, y);
        break;
      case 'Z':
        close();
        x = x0;
        y = y0;
        break;
      case 'A': {
        const double r = num();
        num();
        num();
        const bool large = num() != 0, sweep = num() != 0;
        const double X = ox + num(), Y = oy + num();
        svgArc(*this, x, y, r, large, sweep, X, Y);
        x = X;
        y = Y;
        break;
      }
      default:
        return;
    }
  }
}

std::vector<uint8_t> Pen::pixels(bool straight) {
  std::vector<uint8_t> o(w * h * 4);
  pen_pixels(id, o.data());
  if (!straight)
    for (size_t k = 0; k < o.size(); k += 4)
      for (int c = 0; c < 3; c++) o[k + c] = (o[k + c] * o[k + 3] + 127) / 255;
  return o;
}
