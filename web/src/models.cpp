// Every shape in the game, built from numbers. The truck stands in model coordinates (sim.h): ground at y 0,
// x forward.
#include "mesh.h"
#include "sim.h"
using namespace RIG;
constexpr uint32_t COAT = 0xe0a51c, ROOF = 0xe9e6dc, STEEL = 0x23262a, PLASTIC = 0x17181a, CHROME = 0xb9bec4;

static Poly arc(double cx, double cy, double r, double from, double to, int n = 12) {
  Poly o;
  for (int i = 0; i <= n; i++) {
    const double a = lerp(from, to, (double)i / n) * PI / 180;
    o.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
  }
  return o;
}

static Poly cat(Poly a, const Poly& b, const Poly& c = {}) {
  a.insert(a.end(), b.begin(), b.end());
  a.insert(a.end(), c.begin(), c.end());
  return a;
}

static Poly rev(Poly a) {
  std::reverse(a.begin(), a.end());
  return a;
}

template <class F>
static void both(F f) {
  for (double s : {-1., 1.}) f(s);
}

static auto lean(double k) {
  return [k](V3 p) {
    return V3{p.x, p.y, p.y > .155 ? p.z - sign(p.z) * std::min(std::abs(p.z), (p.y - .155) * k) : p.z};
  };
}

Mesh bodyModel(Mesh& g) {  // g: the panes, drawn last
  Mesh m;
  // z grows from the inside out; for the left side the same slab is mirrored
  auto sides = [&](const Poly& poly, double z0, double z1, double b) {
    return both([&](double s) { return m.slab(poly, s > 0 ? z0 : -z1, s > 0 ? z1 : -z0, b); });
  };

  // lower shell with its two arches cut out
  m.ink(COAT, .34, 0, KIND::paint);
  // nose and tail go right across; between them two flanks, so that there is room to sit
  m.slab(cat({{.066, .101}}, arc(.15, .072, .067, 154, 26),
             {{.222, .101}, {.226, .110}, {.224, .148}, {.216, .1555}, {.07, .1575}, {.066, .1575}}),
         -.079, .079, .0032);
  m.slab({{-.222, .101}, {-.2125, .101}, {-.2125, .1565}, {-.218, .1565}, {-.224, .150}}, -.079, .079, .0032);
  sides(cat({{-.2125, .101}}, arc(-.15, .072, .067, 154, 26), {{.066, .101}, {.066, .1575}, {-.2125, .1565}}),
        .0725, .079, .0032);
  m.ink(PLASTIC, .8);
  m.slab(cat({{-.2125, .101}}, arc(-.15, .072, .067, 154, 26),
             {{.066, .101}, {.066, .107}, {-.080, .107}, {-.080, .1435}, {-.2125, .1435}}),
         -.0730, .0730, .0004);
  m.ink(COAT, .34, 0, KIND::paint);
  // bonnet
  m.box(.146, .1590, 0, .070, .0055, .062, .0045);
  m.box(.146, .1640, 0, .052, .0030, .036, .0028);
  m.ink(PLASTIC, .7, 0, 0);
  both([&](double s) {
    for (double k = 0; k < 4; k++) m.box(.112 + k * .008, .1652, s * .049, .0024, .0006, .008, .0005);
  });
  // cabin sides, windows left open
  int from = m.n;
  m.ink(COAT, .34, 0, KIND::paint);
  const double y0 = .155, y1 = .161, y2 = .2015, y3 = .209;
  sides({{-.222, y0}, {.072, y0}, {.0685, y1}, {-.2215, y1}}, .071, .079, .001);
  sides({{-.2185, y2}, {.0445, y2}, {.0400, y3}, {-.2150, y3}}, .071, .079, .001);
  sides({{.0685, y1}, {.0445, y2}, {.0375, y2}, {.0610, y1}}, .071, .079, .001);
  for (auto [a, b] : Twos{{-.032, -.024}, {-.122, -.112}, {-.2215, -.2125}})
    sides({{a, y1}, {b, y1}, {b, y2}, {a + (a < -.2 ? .003 : 0), y2}}, .071, .079, .001);
  // front and back frames of the cabin
  m.box(.0655, .1580, 0, .004, .0032, .074, .001);
  m.box(.0420, .2050, 0, .004, .0035, .074, .001);
  m.box(-.2195, .1580, 0, .003, .003, .076, .001);
  m.box(-.2170, .2050, 0, .003, .0037, .076, .001);
  m.box(-.2190, .181, 0, .0022, .021, .003, .001);
  m.bend(from, lean(.20));
  m.ink(ROOF, .40, 0, KIND::paint);
  m.box(-.0865, .2115, 0, .1310, .0048, .0705, .004);
  for (double k = -3; k <= 3; k++) m.box(-.0865, .2163, k * .018, .118, .0010, .0030, .0009);
  // window rubber and panes
  from = m.n;
  int gf = g.n;
  g.ink(0x0c1214, .05, 0, KIND::glass);
  auto pane = [&](const Poly& p) {
    both([&](double s) { return g.slab(p, s > 0 ? .0742 : -.0752, s > 0 ? .0752 : -.0742, .0002); });
  };
  pane({{-.023, y1}, {.060, y1}, {.037, y2}, {-.023, y2}});
  pane({{-.111, y1}, {-.033, y1}, {-.033, y2}, {-.111, y2}});
  pane({{-.212, y1}, {-.123, y1}, {-.123, y2}, {-.210, y2}});
  g.bend(gf, lean(.20));
  auto plate = [&](V2 a, V2 b, double w0, double w1, V3 n) {
    const int o = g.n;
    g.put({a.x, a.y, -w0}, n);
    g.put({a.x, a.y, w0}, n);
    g.put({b.x, b.y, w1}, n);
    g.put({b.x, b.y, -w1}, n);
    g.quad(o, o + 1, o + 2, o + 3);
  };
  plate({.0665, .1605}, {.0425, .2025}, .071, .0635, norm({.87, .5, 0}));
  plate({-.2205, .1605}, {-.2182, .2020}, .073, .065, {-1, .05, 0});
  // doors: hinges, handles, a line of trim
  m.ink(PLASTIC, .5);
  both([&](double s) {
    for (double x : Nums{-.018, -.106}) m.box(x, .1455, s * .0805, .0065, .0016, .0016, .001);
    for (double x : Nums{.064, -.028})
      for (double y : Nums{.115, .146}) m.box(x, y, s * .0800, .0028, .0022, .0012, .0008);
    m.box(-.036, .1065, s * .0797, .046, .0020, .0012, .0008);
  });
  // flares over the wheels
  m.ink(PLASTIC, .72);
  for (double x : Nums{-.15, .15})
    sides(cat(arc(x, .072, .0745, 12, 168, 16), arc(x, .072, .0668, 168, 12, 16)), .076, .1055, .0022);
  // face
  m.ink(0x0d0e0f, .8, 0, 0, .5);
  m.box(.2235, .129, 0, .0022, .0165, .044, .001);
  m.ink(CHROME, .3, .9);
  for (double k = -2; k <= 2; k++) m.box(.2262, .129 + k * .0066, 0, .0009, .0012, .043, .0006);
  m.box(.2268, .129, 0, .0008, .0165, .0014, .0006);
  auto facing = [&](double x, double y, double z, double s, auto f) {
    int o = m.n;
    f();
    m.place(o, basis({0, 0, -s}, {0, 1, 0}, {s, 0, 0}, {x, y, z}));
  };
  both([&](double s) {
    facing(.222, .131, s * .0605, 1, [&]() {
      m.ink(CHROME, .25, 1);
      m.lathe({{.0142, -.002}, {.0142, .0045}, {.0128, .0055}, {.0118, .0045}}, 24);
      m.ink(0xfff2d8, .08, 0, KIND::lamp);
      m.lathe({{.0120, .0042}, {.0085, .0062}, {.0001, .0070}}, 24);
    });
    m.ink(0xd06a10, .25, 0);
    m.box(.2245, .1105, s * .066, .0022, .0032, .0075, .0012);
    m.ink(0x9c0f0c, .2, 0, KIND::tail);
    m.box(-.2245, .1330, s * .0685, .0022, .0105, .0055, .0015);
    m.ink(0xd06a10, .25);
    m.box(-.2243, .1180, s * .0685, .0020, .0035, .0055, .0012);
    m.ink(PLASTIC, .5);
    m.box(-.2238, .1330, s * .0565, .0020, .0080, .0052, .0012);
    m.ink(0xf4f1e6, .12, 0, KIND::back);
    m.box(-.2248, .1330, s * .0565, .0018, .0064, .0038, .0010);
  });
  // bumpers, winch, bar, shackles
  m.ink(STEEL, .45, .75);
  m.box(.2415, .0945, 0, .0115, .0095, .090, .0028);
  m.box(-.2345, .0965, 0, .0095, .0085, .086, .0026);
  m.box(.2415, .1055, 0, .0100, .0014, .046, .001);
  m.ink(0x3b3f44, .35, .9);
  m.rod({.240, .1125, -.024}, {.240, .1125, .024}, .0072, 14);
  m.ink(0x4a4a48, .7, .2);
  m.rod({.240, .1125, -.015}, {.240, .1125, .015}, .0082, 14);
  m.ink(STEEL, .4, .8);
  both([&](double s) { return m.box(.240, .1125, s * .030, .0085, .0085, .0065, .002); });
  m.tube({{.250, .100, -.034},
          {.253, .128, -.034},
          {.252, .142, -.026},
          {.252, .142, .026},
          {.253, .128, .034},
          {.250, .100, .034}},
         .0026, 8);
  m.ink(0xb3231a, .4, .2);
  both([&](double s) {
    Path p;
    for (V2 q : arc(0, 0, .0052, -100, 100, 8)) p.push_back({.2555 + q.x, .0925 + q.y, s * .055});
    m.tube(p, .0016, 6);
  });
  m.box(.2555, .0965, 0, .003, .0035, .0030, .001);
  // sliders, mud flaps
  m.ink(STEEL, .5, .7);
  both([&](double s) {
    m.tube({{-.080, .087, s * .076}, {-.072, .083, s * .090}, {.072, .083, s * .090}, {.080, .087, s * .076}},
           .0036, 8);
    for (double x : Nums{-.04, .0, .04}) m.rod({x, .087, s * .05}, {x, .083, s * .088}, .0024, 6);
  });
  m.ink(0x111213, .85, 0, KIND::rubber);
  both([&](double s) {
    m.box(-.2235, .079, s * .093, .0010, .0190, .0160, .0008);
    m.box(.0790, .081, s * .093, .0010, .0130, .0160, .0008);
  });
  // mirrors, snorkel, aerial foot
  m.ink(PLASTIC, .5);
  both([&](double s) {
    m.rod({.053, .162, s * .078}, {.056, .168, s * .093}, .0014, 6);
    m.box(.056, .1735, s * .0975, .0026, .0082, .0055, .0022);
    m.ink(0x9fb0b8, .06, 1);
    m.box(.0532, .1735, s * .0975, .0003, .0068, .0043, .0002);
    m.ink(PLASTIC, .5);
  });
  m.tube({{.128, .149, .079},
          {.090, .152, .0835},
          {.076, .160, .0835},
          {.052, .206, .0760},
          {.050, .222, .0745}},
         .0042, 10);
  m.box(.0525, .2275, .0745, .0070, .0060, .0052, .002);
  m.box(-.196, .158, -.081, .004, .004, .003, .001);
  // rack: slats, rails, posts, lamps
  m.ink(0x8a6a44, .75, 0, KIND::wood);
  for (double i = 0; i < 7; i++)
    m.box((rackX[0] + rackX[1]) / 2, rackFloor - .0016, -.0600 + i * .02, (rackX[1] - rackX[0]) / 2, .0016,
          .0078, .0007);
  m.ink(STEEL, .45, .7);
  const double ry = rackFloor + rackRail, rz = rackZ + .0045, xa = rackX[0] - .0045, xb = rackX[1] + .0045;
  for (double y : Nums{ry, rackFloor - .002})
    m.tube({{xa, y, -rz + .006},
            {xa + .006, y, -rz},
            {xb - .006, y, -rz},
            {xb, y, -rz + .006},
            {xb, y, rz - .006},
            {xb - .006, y, rz},
            {xa + .006, y, rz},
            {xa, y, rz - .006},
            {xa, y, -rz + .006}},
           .0021, 8, false);
  for (double x : Nums{xa + .006, -.133, -.074, -.014, xb - .006})
    both([&](double s) {
      m.rod({x, .2125, s * (rz - .008)}, {x, rackFloor - .002, s * rz}, .0019, 6);
      m.rod({x, rackFloor - .002, s * rz}, {x, ry, s * rz}, .0016, 6);
    });
  for (double z : Nums{-.036, 0, .036}) {
    m.rod({xa, rackFloor - .002, z}, {xa, ry, z}, .0014, 6);
    m.rod({xb, rackFloor - .002, z}, {xb, ry, z}, .0014, 6);
  }
  m.ink(PLASTIC, .45);
  m.box(.0610, .2385, 0, .0045, .0058, .0600, .002);
  m.ink(0xfff2d8, .08, 0, KIND::lamp);
  for (double i = -2; i <= 2; i++) m.box(.0658, .2385, i * .0228, .0008, .0042, .0092, .0006);
  // underneath
  m.ink(0x1b1d1f, .6, .5, 0, .6);
  both([&](double s) { return m.box(0, .0885, s * .034, .215, .0060, .0050, .001); });
  m.box(.035, .0835, 0, .038, .0095, .022, .005);
  m.box(-.060, .0870, .0, .030, .0085, .024, .004);
  m.ink(0x6a6e72, .4, .9);
  m.box(.185, .0835, 0, .034, .0012, .032, .0008);
  m.box(0, .0745, 0, .045, .0010, .026, .0008);
  return m;
}

/** All that is inside: floor, seats, dashboard, doors, roof lining and the boot. Its own mesh, for no weather
 * gets at it and it throws no shadow that shows. */
Mesh cabinModel() {
  Mesh m;
  constexpr uint32_t HIDE = 0x9a7048, DARK = 0x25262a, TRIM = 0x34363b;
  auto hide = [&](double sh = .8) { return m.ink(HIDE, .62, 0, KIND::cloth, sh); };
  auto dark = [&](double sh = .7) { return m.ink(DARK, .72, 0, 0, sh); };
  auto rug = [&](double sh = .55) { return m.ink(0x2f2d2b, .95, 0, KIND::cloth, sh); };
  auto tip = [&](double x, double y, double z, double a, auto f) {
    int o = m.n;
    f();
    m.place(o, basis({std::cos(a), std::sin(a), 0}, {-std::sin(a), std::cos(a), 0}, {0, 0, 1}, {x, y, z}));
  };
  // floor, mats, and the raised floor over the rear axle
  rug();
  m.box(-.007, .1078, 0, .0725, .0009, .0722, .0004);
  m.box(-.146, .1443, 0, .0660, .0009, .0722, .0004);
  m.box(-.0795, .1255, 0, .0010, .0180, .0722, .0004);
  m.box(.0650, .1310, 0, .0008, .0240, .0722, .0004);
  m.ink(0x141516, .85, 0, KIND::rubber, .6);
  both([&](double s) {
    m.box(.044, .1092, s * .034, .0150, .0007, .0190, .0005);
    for (double k = 0; k < 5; k++) m.box(.034 + k * .005, .1100, s * .034, .0010, .0005, .0160, .0003);
  });
  // a seat: cushion with raised edges, a back that leans, a headrest on two posts
  auto back = [&](double w, double h, double lean) {
    return tip(0, 0, 0, lean, [&]() {
      hide();
      m.box(0, h / 2, 0, .0050, h / 2, w * .70, .0035);
      hide(.7);
      both([&](double s) {
        return m.box(.0012, h / 2 - .001, s * w * .84, .0064, h / 2 - .001, w * .17, .0040);
      });
      dark();
      m.box(-.0052, h / 2, 0, .0012, h * .44, w * .80, .0010);
      m.ink(CHROME, .3, .9);
      both([&](double s) { return m.rod({0, h - .002, s * w * .26}, {0, h + .008, s * w * .26}, .0009, 6); });
      hide();
      m.box(.0006, h + .0095, 0, .0042, .0052, w * .50, .0030);
    });
  };
  auto front = [&](double z) {
    int o = m.n;
    back(.0178, .0520, .20);
    m.place(o, basis({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {-.0125, .1300, z}));
    dark();
    m.box(.011, .1160, z, .0180, .0075, .0150, .002);
    both([&](double s) { return m.box(.008, .1100, z + s * .0120, .0220, .0014, .0016, .0006); });
    hide();
    tip(.0085, .1285, z, .07, [&]() {
      m.box(0, 0, 0, .0200, .0052, .0128, .0036);
      both([&](double s) { return m.box(-.001, .0014, s * .0150, .0195, .0058, .0032, .0028); });
    });
    dark();
    m.box(.006, .1220, z + sign(z) * .0186, .0090, .0024, .0011, .0008);
  };
  front(-.0345);
  front(.0345);
  for (double z : Nums{-.0410, 0, .0410}) {
    int o = m.n;
    back(.0196, .0360, .16);
    m.place(o, basis({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {-.1140, .1530, z}));
    hide();
    m.box(-.0975, .1500, z, .0160, .0050, .0192, .0034);
  }
  // dashboard: a padded top, a face with vents, screen and glove box, dials behind the wheel
  dark(.85);
  m.box(.0540, .1605, 0, .0118, .0024, .0708, .0020);
  m.ink(TRIM, .6, 0, 0, .75);
  m.box(.0565, .1510, 0, .0088, .0078, .0708, .0022);
  dark(.5);
  m.box(.0595, .1385, 0, .0056, .0060, .0700, .0015);
  hide(.75);
  m.box(.0474, .1545, .0350, .0008, .0016, .0240, .0006);
  dark(.8);
  m.box(.0480, .1652, -.0345, .0068, .0040, .0150, .0026);
  auto dial = [&](double y, double z, double r, uint32_t hex) {
    int o = m.n;
    m.ink(0x08090a, .3);
    m.lathe({{r, 0}, {.0001, .0002}}, 18);
    m.ink(CHROME, .3, .9);
    m.lathe({{r * 1.12, -.0002}, {r * 1.12, .0006}, {r, .0006}, {r, .0001}}, 18);
    m.ink(hex, .5, 0, KIND::dial);
    for (double k = 0; k < 9; k++) {
      const double a = (-40 + k * 32.5) * PI / 180;
      m.box(r * .78 * std::cos(a), r * .78 * std::sin(a), .0004, .00022, .00022, .0001, .0001);
    }
    m.tube({{0, 0, .0005}, {r * .62, r * .30, .0005}}, .00016, 4);
    m.place(o, basis({0, 0, 1}, {0, 1, 0}, {-1, 0, 0}, {.0411, y, z}));
  };
  dial(.1656, -.0400, .0031, 0xffc27a);
  dial(.1656, -.0290, .0031, 0xffc27a);
  dial(.1662, -.0345, .0016, 0x9fe0d2);
  dark(.8);
  m.box(.0470, .1540, 0, .0012, .0056, .0112, .0008);
  m.ink(0x2e6f73, .2, 0, KIND::dial);
  m.box(.0457, .1545, 0, .0002, .0042, .0092, .0001);
  m.ink(0xffd9a0, .2, 0, KIND::dial);
  m.box(.0455, .1532, -.003, .0001, .0003, .0050, .0001);
  m.box(.0455, .1552, .002, .0001, .0003, .0040, .0001);
  m.ink(CHROME, .35, .9);
  for (double z : Nums{-.0620, -.0170, .0170, .0620}) {
    m.ink(0x0b0c0d, .8);
    m.box(.0474, .1548, z, .0006, .0030, .0052, .0004);
    m.ink(TRIM, .45, .3);
    for (double k = -1; k <= 1; k++) m.box(.0468, .1548 + k * .0017, z, .0004, .0003, .0048, .0002);
  }
  m.ink(0x0d0e0f, .8);
  m.box(.0476, .1478, .0370, .0003, .0003, .0200, .0001);
  m.ink(CHROME, .3, .9);
  m.box(.0470, .1458, .0370, .0006, .0008, .0036, .0004);
  dark(.8);
  m.tube({{.0465, .1608, .024}, {.0430, .1622, .026}, {.0430, .1622, .046}, {.0465, .1608, .048}}, .0011, 6);
  // steering column with its stalks, pedals
  dark(.6);
  m.rod({.0560, .1545, -.0345}, {.0400, .1622, -.0345}, .0032, 12);
  m.rod({.0430, .1608, -.0450}, {.0430, .1608, -.0240}, .0007, 6);
  m.ink(0x8d9196, .35, .85, 0, .6);
  for (auto [z, w] : Twos{{-.0450, .0026}, {-.0345, .0032}, {-.0240, .0022}}) {
    m.box(.0540, .1170, z, .0008, .0036, w, .0005);
    m.rod({.0545, .1180, z}, {.0620, .1330, z}, .0007, 6);
  }
  // between the seats: console, two levers, handbrake, cups, armrest
  m.ink(TRIM, .6, 0, 0, .65);
  m.box(.0100, .1160, 0, .0420, .0085, .0100, .0025);
  dark(.8);
  m.box(.0320, .1250, 0, .0150, .0010, .0085, .0006);
  hide();
  m.box(-.0160, .1275, 0, .0135, .0032, .0092, .0024);
  m.ink(0x0a0b0c, .7);
  for (double x : Nums{.0030, .0120}) {
    int o = m.n;
    m.lathe({{.0036, 0}, {.0036, .0012}, {.0030, .0012}, {.0030, -.0006}, {.0001, -.0006}}, 14);
    m.place(o, basis({1, 0, 0}, {0, 0, -1}, {0, 1, 0}, {x, .1250, 0}));
  }
  for (auto [x, z, h] : Threes{{.0330, -.0030, .0230}, {.0260, .0042, .0150}}) {
    m.ink(CHROME, .3, .9);
    m.rod({x, .1255, z}, {x - .004, .1255 + h, z}, .0009, 8);
    m.ink(0x141414, .8, 0, KIND::cloth);
    m.tube({{x, .1255, z}, {x - .001, .1300, z}}, [&](double t) { return .0042 - .0026 * t; }, 10);
    m.ink(0x17181a, .3);
    m.ball({x - .004, .1262 + h, z}, .0026, .0028, .0026, 12);
  }
  m.ink(0x3a3d42, .45, .7);
  m.rod({.0130, .1250, .0075}, {-.0010, .1325, .0075}, .0011, 8);
  m.ink(0x17181a, .5);
  m.rod({.0020, .1310, .0075}, {-.0040, .1342, .0075}, .0017, 8);
  // doors: card, soft panel, armrest, pull, speaker, window switch
  both([&](double s) {
    for (auto [x, w] : Twos{{.0190, .0440}, {-.0700, .0400}}) {
      m.ink(TRIM, .75, 0, 0, .6);
      m.box(x, .1320, s * .0716, w, .0235, .0010, .0008);
      hide(.75);
      m.box(x, .1475, s * .0704, w * .86, .0052, .0007, .0006);
      dark(.8);
      m.box(x - .004, .1385, s * .0684, w * .52, .0024, .0034, .0016);
      m.ink(CHROME, .3, .9);
      m.box(x + w * .62, .1475, s * .0694, .0036, .0011, .0006, .0004);
      m.box(x + .006, .1412, s * .0680, .0030, .0004, .0010, .0002);
      if (x > 0) {
        int o = m.n;
        m.ink(0x0c0d0e, .8);
        m.lathe({{.0078, 0}, {.0072, .0008}, {.0058, .0004}, {.0001, .0002}}, 20);
        m.place(o, basis({1, 0, 0}, {0, s, 0}, {0, 0, -s}, {x + .024, .1240, s * .0706}));
      }
    }
    m.ink(TRIM, .75, 0, 0, .6);
    m.box(-.1620, .1500, s * .0716, .0500, .0060, .0010, .0008);
    m.ink(0x1a1a1b, .8, 0, KIND::cloth, .8);
    m.tube({{-.0275, .1985, s * .0635}, {-.0270, .1600, s * .0700}, {-.0240, .1130, s * .0700}}, .0011, 6);
    m.ink(0xb3231a, .5);
    m.box(-.0060, .1290, s * .0135, .0016, .0036, .0012, .0006);  // belts and their buckles
    dark(.7);
    m.tube({{.0300, .2020, s * .0560},
            {.0260, .1985, s * .0565},
            {.0100, .1985, s * .0565},
            {.0060, .2020, s * .0560}},
           .0009, 6);
    m.ink(0xb9b4a6, .9, 0, KIND::cloth, .7);
    tip(.0345, .2010, s * .0310, -.35, [&]() { return m.box(0, 0, 0, .0060, .0008, .0215, .0006); });
  });
  // roof lining, lamp, mirror
  m.ink(0xb9b4a6, .95, 0, KIND::cloth, .6);
  m.box(-.0865, .2056, 0, .1240, .0010, .0615, .0005);
  m.ink(0xfff0d0, .3, 0, KIND::dial);
  m.box(-.0300, .2042, 0, .0060, .0005, .0040, .0004);
  dark(.8);
  m.rod({.0400, .2040, 0}, {.0370, .1985, 0}, .0008, 6);
  m.box(.0372, .1962, 0, .0014, .0036, .0112, .0012);
  m.ink(0x9fb0b8, .05, 1);
  m.box(.0357, .1962, 0, .0002, .0030, .0104, .0001);
  // boot: hoop, ribbed mat, tied blanket, first aid, toolbag, jack
  m.ink(STEEL, .45, .7);
  m.tube({{-.1275, .1450, -.0650},
          {-.1275, .1640, -.0650},
          {-.1275, .1955, -.0570},
          {-.1275, .1995, -.0510},
          {-.1275, .1995, .0510},
          {-.1275, .1955, .0570},
          {-.1275, .1640, .0650},
          {-.1275, .1450, .0650}},
         .0021, 8);
  m.ink(0x141516, .85, 0, KIND::rubber, .6);
  m.box(-.1700, .1458, 0, .0390, .0007, .0580, .0004);
  for (double k = -5; k <= 5; k++) m.box(-.1700, .1466, k * .0100, .0370, .0004, .0014, .0002);
  {
    int o = m.n;
    m.ink(0x7d3b2c, .95, 0, KIND::cloth);
    m.lathe(rev({{.0001, .0300},
                 {.0060, .0296},
                 {.0100, .0300},
                 {.0108, .0280},
                 {.0108, -.0280},
                 {.0100, -.0300},
                 {.0060, -.0296},
                 {.0001, -.0300}}),
            20);
    m.ink(0xd8c9a0, .9, 0, KIND::cloth);
    for (double z : Nums{-.016, .016})
      m.lathe(rev({{.0106, z + .0016}, {.0111, z + .0014}, {.0111, z - .0014}, {.0106, z - .0016}}), 20);
    m.place(o, basis({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {-.1420, .1575, -.0200}));
  }
  m.ink(0xe9e8e2, .5);
  m.box(-.1850, .1545, .0350, .0130, .0080, .0170, .0020);
  m.ink(0xb3231a, .5);
  m.box(-.1850, .1626, .0350, .0022, .0002, .0070, .0001);
  m.box(-.1850, .1626, .0350, .0070, .0002, .0022, .0001);
  m.box(-.1981, .1550, .0350, .0002, .0040, .0013, .0001);
  m.box(-.1981, .1550, .0350, .0002, .0013, .0040, .0001);
  m.ink(0x4d5a3a, .92, 0, KIND::cloth);
  m.box(-.1900, .1530, -.0320, .0120, .0065, .0210, .0045);
  m.ink(0x26291f, .85, 0, KIND::cloth);
  m.tube({{-.1900, .1585, -.0420}, {-.1900, .1650, -.0380}, {-.1900, .1650, -.0260}, {-.1900, .1585, -.0220}},
         .0011, 6);
  m.ink(0xb3231a, .4, .3);
  m.rod({-.1520, .1500, .0250}, {-.1520, .1500, .0540}, .0036, 12);
  return m;
}

/** The steering wheel, turned about z, which points at the driver. */
Mesh helmModel() {
  Mesh m;
  m.ink(0x17181a, .55, 0, KIND::cloth);
  Path p;
  for (V2 q : arc(0, 0, .0125, 0, 360, 26)) p.push_back({q.x, q.y, 0});
  m.tube(p, .00155, 8, false);
  m.ink(0x2b2d31, .45, .5);
  for (double a : Nums{200, 340, 90}) {
    const double t = a * PI / 180;
    m.tube({{.003 * std::cos(t), .003 * std::sin(t), -.0014}, {.0118 * std::cos(t), .0118 * std::sin(t), 0}},
           .0011, 6);
  }
  m.ink(0x1b1c1f, .5);
  m.lathe({{.0038, -.0040}, {.0042, -.0010}, {.0034, .0008}, {.0001, .0012}}, 18);
  m.ink(CHROME, .3, .9);
  m.lathe({{.0012, .0010}, {.0001, .0016}}, 10);
  return m;
}

Mesh rimModel() {
  Mesh m;
  m.ink(0x2a2d31, .38, .85);
  m.lathe({{.0305, .0128},
           {.0290, .0150},
           {.0262, .0150},
           {.0250, .0120},
           {.0240, -.0100},
           {.0290, -.0130},
           {.0305, -.0128}},
          40);
  m.ink(CHROME, .28, 1);
  m.lathe({{.0312, .0132}, {.0308, .0158}, {.0274, .0162}, {.0268, .0140}}, 40);
  m.ink(STEEL, .4, .9);
  for (double k = 0; k < 12; k++) {
    const double a = k / 12 * TAU;
    m.box(.0290 * std::cos(a), .0290 * std::sin(a), .0164, .0012, .0012, .0010, .0005);
  }
  m.ink(0x33373c, .36, .85);
  for (double k = 0; k < 6; k++) {
    int o = m.n;
    m.box(.0160, 0, .0085, .0100, .0034, .0022, .0014);
    const double a = k / 6 * TAU;
    m.place(o, basis({std::cos(a), std::sin(a), 0}, {-std::sin(a), std::cos(a), 0}, {0, 0, 1}, {0, 0, 0}));
  }
  m.lathe({{.0250, .0040}, {.0001, .0040}}, 30);
  m.lathe({{.0085, .004}, {.0085, .0120}, {.0068, .0140}, {.0001, .0140}}, 20);
  m.ink(0xb3231a, .4, .3);
  m.lathe({{.0040, .0138}, {.0040, .0155}, {.0001, .0158}}, 6);
  return m;
}

Mesh axleModel() {
  Mesh m;
  m.ink(0x26292c, .5, .75);
  m.rod({0, 0, -.078}, {0, 0, .078}, .0070, 14);
  m.ball({0, 0, .014}, .0165, .0165, .0130, 18);
  m.ink(0x3a3e42, .45, .8);
  m.rod({-.017, 0, .014}, {.017, 0, .014}, .0085, 12);
  m.rod({-.0185, 0, .014}, {-.017, 0, .014}, .0118, 12);
  for (double s : Nums{-1, 1}) m.box(0, 0, s * .068, .0095, .0105, .0055, .003);
  return m;
}

/** One of the eight pieces, exactly as large as the physics has it. */
Mesh cargoModel(int which) {
  Mesh m;
  const V3 half = CARGO[which].half;
  const double a = half.x, b = half.y, d = half.z;
  if (which == CRATE) {
    m.ink(0x5d4326, .85, 0, KIND::wood, .6).box(0, 0, 0, a - .0025, b - .002, d - .0025, .0005);
    m.ink(0xb58a55, .75, 0, KIND::wood);
    for (double s : Nums{-1, 1}) {
      for (double k = -1; k <= 1; k++) {
        m.box(0, k * b * .66, s * (d - .0011), a, b * .29, .0011, .0005);
        m.box(s * (a - .0011), k * b * .66, 0, .0011, b * .29, d - .0022, .0005);
      }
      for (double t : Nums{-1, 1}) m.box(s * (a - .004), 0, t * (d - .0004), .0035, b, .0004, .0003);
    }
    for (double k = -2; k <= 2; k++) m.box(0, b - .0011, k * d * .392, a, .0011, d * .18, .0005);
    m.box(0, -b + .001, 0, a - .001, .001, d - .001, .0005);
  } else if (which == COOLBOX) {
    m.ink(0x1f5f86, .42).box(0, -b * .22, 0, a - .001, b * .78, d - .001, .005);
    m.ink(0xe6e8e6, .40).box(0, b * .76, 0, a, b * .24, d, .004);
    m.ink(0xf0f0ee, .4);
    for (double s : Nums{-1, 1}) m.box(0, b * .35, s * (d - .0008), a * .42, b * .08, .0012, .001);
    m.ink(PLASTIC, .5).box(a * .98, b * .5, 0, .0010, .004, .005, .0008);
  } else if (which == TOOLBOX) {
    m.ink(0xa8241b, .36, .35, KIND::paint).box(0, -b * .20, 0, a, b * .72, d, .0018);
    m.box(0, b * .52, 0, a * .985, b * .16, d * .94, .002);
    m.ink(CHROME, .3, .9);
    for (double s : Nums{-1, 1}) m.box(s * a * .55, b * .30, d - .0002, .004, .0042, .0009, .0005);
    m.ink(PLASTIC, .5)
        .tube({{-a * .45, b * .62, 0}, {-a * .4, b * .94, 0}, {a * .4, b * .94, 0}, {a * .45, b * .62, 0}},
              .0018, 8);
  } else if (which == DUFFEL) {
    m.ink(0x4d5a3a, .92, 0, KIND::cloth);
    int o = m.n;
    m.box(0, 0, 0, a, b, d, .0125);
    m.bend(o, [&](V3 p) {
      return V3{p.x, p.y * (1 - .16 * sq(p.x / a)) + .0012 * std::sin(p.x * 260 + p.z * 90),
                p.z * (1 - .08 * sq(sq(p.x / a)))};
    });
    m.ink(0x26291f, .85, 0, KIND::cloth);
    for (double x : Nums{-.45, .45}) {
      Path w;
      for (V2 q : Twos{{-.7, -.99},
                       {.7, -.99},
                       {.98, -.6},
                       {.98, .55},
                       {.7, .93},
                       {-.7, .93},
                       {-.98, .55},
                       {-.98, -.6},
                       {-.7, -.99}})
        w.push_back({x * a, q.y * b * .985, q.x * d});
      m.tube(w, .0014, 6, false);
    }
    m.ink(0x99958a, .4, .6).box(0, b * .985, 0, a * .7, .0004, .0008, .0003);
  } else if (which == FUEL || which == WATER_) {
    const uint32_t hex = which == FUEL ? 0xb02a1c : 0x3f7d93;
    m.ink(hex, .42, .2, KIND::paint).box(0, -b * .08, 0, a, b * .90, d, .0035);
    for (double s : Nums{-1, 1})
      for (double t : Nums{-1, 1}) {
        int o = m.n;
        m.box(0, 0, 0, .0007, .0018, d * .95, .0006);
        const double g = t * .72;
        m.place(o, basis({1, 0, 0}, {0, std::cos(g), std::sin(g)}, {0, -std::sin(g), std::cos(g)},
                         {s * (a + .0001), -b * .1, 0}));
      }
    m.ink(PLASTIC, .4)
        .tube({{0, b * .80, -d * .5}, {0, b * .98, -d * .4}, {0, b * .98, d * .25}, {0, b * .80, d * .35}},
              .0017, 8);
    m.ink(0x222222, .5).rod({0, b * .75, d * .68}, {0, b * .99, d * .78}, .0036, 12);
  } else if (which == TENT) {
    m.ink(0xc85a1e, .9, 0, KIND::cloth);
    const double r = a;
    m.lathe(rev({{.0001, d * .985},
                 {r * .3, d * .97},
                 {r * .55, d},
                 {r * .75, d * .97},
                 {r * .93, d * .985},
                 {r, d * .93},
                 {r * .98, d * .4},
                 {r * .96, d * .33},
                 {r, d * .26},
                 {r, -d * .26},
                 {r * .96, -d * .33},
                 {r * .98, -d * .4},
                 {r, -d * .93},
                 {r * .93, -d * .985},
                 {r * .7, -d * .96},
                 {.0001, -d * .98}}),
            28);
    m.ink(0x2a2521, .8, 0, KIND::cloth);
    for (double s : Nums{-1, 1})
      m.lathe(rev({{r * .97, s * d * .33 + .003},
                   {r * 1.0, s * d * .33 + .0028},
                   {r * 1.0, s * d * .33 - .0028},
                   {r * .97, s * d * .33 - .003}}),
              28);
  } else {
    const int o = m.n;
    m.ink(0x2e4a3a, .4, .5);
    m.lathe({{.0001, -b}, {a, -b}, {a, -b * .62}, {a * .8, -b * .5}, {a * .5, -b * .48}}, 20);
    m.lathe({{a * .55, b * .28}, {a * .95, b * .34}, {a * .8, b * .52}, {a * .35, b * .72}, {.0001, b * .76}},
            20);
    m.ink(0xffc568, .1, 0, KIND::glow);
    m.lathe({{a * .55, -b * .5}, {a * .78, -b * .2}, {a * .74, b * .1}, {a * .55, b * .3}}, 20);
    m.place(o, basis({1, 0, 0}, {0, 0, 1}, {0, 1, 0}, {0, 0, 0}));
    m.ink(CHROME, .3, .9)
        .tube({{0, b * .45, -a * .92},
               {0, b * .85, -a * .55},
               {0, b * .98, 0},
               {0, b * .85, a * .55},
               {0, b * .45, a * .92}},
              .0008, 6);
  }
  return m;
}

Mesh unitRod(uint32_t hex, double r, double metal) {
  Mesh m;
  m.ink(hex, .4, metal).tube({{0, 0, 0}, {0, 1, 0}}, r, 10);
  return m;
}

Mesh shockModel() {
  Mesh m;
  m.ink(CHROME, .2, 1).rod({0, 0, 0}, {0, .62, 0}, .0018, 8);
  m.ink(0x1c1f22, .4, .7).rod({0, .45, 0}, {0, 1, 0}, .0044, 12);
  return m;
}

Mesh coilModel() {
  Path p;
  for (int i = 0; i <= 120; i++) {
    const double t = i / 120.0;
    p.push_back({.0068 * std::cos(t * TAU * 6.5), .10 + t * .78, .0068 * std::sin(t * TAU * 6.5)});
  }
  Mesh m;
  m.ink(0xc4281b, .35, .3).tube(p, .0011, 6);
  return m;
}

/** The tyre the physics rolls on: 30 blocks round, 5 across, each a block of its own standing where Tyre has
 * it. Turned round z, its outer side at +z. Colour is put to other use here: g is 2 + the number of the
 * block, b how far up the block a point is, so that the shader can bend it. */
Mesh tyreModel() {
  Mesh m;
  m.ink(0x141415, .86, 0, KIND::rubber);
  const double dark = m.c[0], FLOOR = .0532;
  constexpr int N = 90;
  auto tag = [&](double g, double b) {
    m.c[0] = dark;
    m.c[1] = g;
    m.c[2] = b;
  };
  Poly ring = {{-.0125, .0298}, {-.0165, .0308}, {-.0198, .0345}, {-.0218, .0405},   {-.0224, .0455},
               {-.0218, .0498}, {-.0196, .0526}, {-.0150, FLOOR}, {0, FLOOR + .0002}};
  for (int k = 7; k >= 0; k--) ring.push_back({-ring[k].x, ring[k].y});
  const int M = ring.size();
  for (int i = 0; i <= N; i++)
    for (int j = 0; j < M; j++) {
      const double t = (double)i / N * TAU, z = ring[j].x, r = ring[j].y;
      const V2 p = ring[std::max(0, j - 1)], q = ring[std::min(M - 1, j + 1)];
      const V3 n = norm({q.x - p.x, -(q.y - p.y), 0});
      tag(0, 0);
      m.m[3] = r > .052 ? .42 : .85;
      m.put({r * std::cos(t), r * std::sin(t), z}, {n.x * std::cos(t), n.x * std::sin(t), n.y});
    }
  for (int i = 0; i < N; i++)
    for (int j = 0; j < M - 1; j++) {
      const int o = i * M + j;
      m.quad(o, o + 1, o + M + 1, o + M);
    }
  // a block: outline in (along, across), taken up from the carcass with a small bevel
  auto block = [&](double t0, double z0, double R, int id, const Poly& poly, double tall, double sag) {
    const double C = std::cos(t0), S = std::sin(t0), bev = .0006;
    auto out = [&](double a, double z, double h) { return norm({-S * a + C * h, C * a + S * h, z}); };
    auto put = [&](double a, double z, double h, V3 n, double up, double sh) {
      const double r = R - tall + h - std::max(0.0, std::abs(z0 + z) - .0165) * sag, t = t0 + a / R;
      tag(2 + id, up);
      m.m[3] = sh;
      return m.put({r * std::cos(t), r * std::sin(t), z0 + z}, n);
    };
    const int n = poly.size();
    for (int k = 0; k < n; k++) {
      const V2 A = poly[k], B = poly[(k + 1) % n];
      const double l = hyp2(B.x - A.x, B.y - A.y), na = (B.y - A.y) / l, nz = -(B.x - A.x) / l, s = 1.10;
      const V3 side = out(na, nz, .08), edge = out(na, nz, 1.1);
      int o = m.n;
      put(A.x * s, A.y * s, -.0008, side, 0, .40);
      put(B.x * s, B.y * s, -.0008, side, 0, .40);
      put(B.x, B.y, tall - bev, side, 1, .9);
      put(A.x, A.y, tall - bev, side, 1, .9);
      put(A.x, A.y, tall - bev, edge, 1, .95);
      put(B.x, B.y, tall - bev, edge, 1, .95);
      put(B.x * .88, B.y * .88, tall, edge, 1, 1);
      put(A.x * .88, A.y * .88, tall, edge, 1, 1);
      m.quad(o, o + 1, o + 2, o + 3);
      m.quad(o + 4, o + 5, o + 6, o + 7);
    }
    const V3 up = out(0, 0, 1);
    const int c = put(0, 0, tall, up, 1, 1);
    for (V2 p : poly) put(p.x * .88, p.y * .88, tall, up, 1, 1);
    for (int k = 0; k < n; k++) m.tri(c, c + 1 + k, c + 1 + (k + 1) % n);
  };
  for (int i = 0; i < TREAD::ring; i++)
    for (int r = 0; r < 5; r++) {
      const bool rim = r == 0 || r == 4;
      const double t = Tyre::angle(i, r), z = TREAD::across[r], h = TREAD::half[r],
                   s = z       ? sign(z)
                       : i & 1 ? 1
                               : -1,
                   a = TAU / TREAD::ring * TREAD::tall[2] * .5 * (rim ? .70 : .76),
                   tall = TREAD::tall[r] - FLOOR, slant = r == 2 ? 0 : s * h * .30;
      const int id = i * 5 + r;
      block(t, z, TREAD::tall[r], id,
            r == 2
                ? Poly{{-a, -h * .55}, {-a * .45, -h}, {a, -h * .8}, {a, h * .55}, {a * .45, h}, {-a, h * .8}}
                : Poly{{-a - slant, -h},
                       {a - slant, -h},
                       {a + slant * .2, -h * .1},
                       {a + slant, h},
                       {-a + slant, h},
                       {-a + slant * .2, h * .1}},
            tall, rim ? .5 : 0);
      if (rim) {  // shoulder lugs down the side
        tag(2 + id, .5);
        const double A = a * (i & 1 ? .92 : .62);
        const V3 q[4] = {{-A, .0562, .0222},
                         {A, .0562, .0222},
                         {A * .8, .0478, .0240},
                         {-A * .8, .0478, .0240}},
                 n{std::cos(t) * .2, std::sin(t) * .2, s * .98};
        const int o = m.n;
        auto w = [&](double a0, double r0, double z0) {
          const double T = t + a0 / .05;
          return V3{r0 * std::cos(T), r0 * std::sin(T), s * z0};
        };
        m.m[3] = .9;
        for (const V3& p : q) m.put(w(p.x, p.y, p.z), n);
        m.quad(o, o + 1, o + 2, o + 3);
        m.m[3] = .5;
        for (const V3& p : q) m.put(w(p.x * 1.14, p.y + (p.y > .05 ? 0 : -.0012), p.z - .0026), n);
        for (int k = 0; k < 4; k++) m.quad(o + k, o + 4 + k, o + 4 + (k + 1) % 4, o + (k + 1) % 4);
      }
    }
  return m;
}

/** A ball cut by planes, then roughened: reads as split stone. n: how finely it is cut; the shape is the
 * same. */
Mesh rockModel(int seed, int n) {
  Mesh m;
  Rng r(seed);
  double cuts[13][4];
  for (auto& c : cuts) {
    const double y = r() * 2 - 1, a = r() * TAU, s = std::sqrt(1 - y * y);
    c[0] = s * std::cos(a);
    c[1] = y;
    c[2] = s * std::sin(a);
    c[3] = .74 + r() * .22;
  }
  m.ink(V3{.5, .5, .5}, .85, 0, KIND::rock);
  auto f = [&](V3 d) {
    double q = 1.02;
    for (auto& c : cuts) {
      const double t = d.x * c[0] + d.y * c[1] + d.z * c[2];
      if (t > .05) q = std::min(q, c[3] / t);
    }
    return q * (1 + .05 * (fbm(d.x * 3 + seed, d.z * 3 + d.y * 4, 3) - .5) +
                .018 * (noise2(d.x * 14 + d.y * 9, d.z * 14 + seed) - .5));
  };
  for (int a = 0; a < 3; a++)
    for (int s : {-1, 1}) {
      const int id = m.n;
      for (int i = 0; i <= n; i++)
        for (int j = 0; j <= n; j++) {
          V3 p;
          p[a] = s;
          p[(a + 1) % 3] = std::tan(((double)i / n * 2 - 1) * PI / 4);
          p[(a + 2) % 3] = std::tan(((double)j / n * 2 - 1) * PI / 4);
          const V3 d = norm(p);
          m.put(d * f(d), d);
        }
      for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
          const int o = id + i * (n + 1) + j;
          if (s > 0)
            m.quad(o, o + n + 1, o + n + 2, o + 1);
          else
            m.quad(o, o + 1, o + n + 2, o + n + 1);
        }
    }
  return std::move(m.round());
}

/** A trunk one metre round, with feet. S round, H up: fewer for trees farther off. */
Mesh trunkModel(int seed, int S, int H, double high) {
  Mesh m;
  m.ink(V3{.5, .5, .5}, .95, 0, KIND::bark);
  for (int j = 0; j <= H; j++)
    for (int i = 0; i <= S; i++) {
      const double a = (double)i / S * TAU, t = (double)j / H, y = -.25 + high * t * t,
                   foot = std::exp(-std::max(0.0, y) * 5.5), c = std::cos(a), s = std::sin(a),
                   ridge = noise2(c * 5 + seed, s * 5 + y * .35) - .5,
                   r = (1 - y * .25 / high) *
                           (1 + foot * (.45 + .55 * std::max(0.0, std::sin(a * 5 + seed +
                                                                           noise2(c + seed, s) * 3)))) +
                       ridge * .10;
      m.m[3] = .6 + ridge;
      m.put({c * r, y, s * r}, {c, 0, s});
    }
  for (int j = 0; j < H; j++)
    for (int i = 0; i < S; i++) {
      const int o = j * (S + 1) + i;
      m.quad(o, o + S + 1, o + S + 2, o + 1);
    }
  return std::move(m.round());
}

/** Roots and log steps of one plot, in world coordinates; empty if it has none. */
Mesh fixedModel(int c) {
  Mesh m;
  for (int k : {c * 2, c * 2 + 1}) {
    const Part& p = props(k);
    for (const Root& q : p.roots) {
      m.ink(V3{.16, .105, .062}, .85, 0, KIND::bark, .9);
      m.tube(q.pts, [&](double t) { return q.r * (.72 + .28 * std::sin(t * PI)) * .99; }, 10);
    }
    for (const Log& q : p.logs) {
      m.ink(V3{.20, .135, .08}, .85, 0, KIND::bark);
      m.rod(q.a, q.b, q.r * .99, 16);
    }
  }
  return m;
}

/** A small curled sheet for leaves and fronds: x along, z across, both -.5 to .5. */
Mesh sheetModel(int nx, int nz) {
  Mesh m;
  m.ink(V3{1, 1, 1}, .7);
  for (int i = 0; i <= nx; i++)
    for (int j = 0; j <= nz; j++) m.put({(double)i / nx - .5, 0, (double)j / nz - .5}, {0, 1, 0});
  for (int i = 0; i < nx; i++)
    for (int j = 0; j < nz; j++) {
      const int o = i * (nz + 1) + j;
      m.quad(o, o + 1, o + nz + 2, o + nz + 1);
    }
  return m;
}
