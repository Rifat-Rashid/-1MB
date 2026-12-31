#pragma once
// Draws one picture of the world. Knows nothing of rules or input.
#include <map>
#include <optional>
#include "crew.h"
#include "gfx.h"
#include "pen.h"
#include "sim.h"

struct Look {
  V3 sun, top, low, wood, floor, fog;
  double haze, expo;
  V3 tint;
  double sat, lamp;
};

struct Camera {
  V3 eye, at;
  double fov = .45, focus = 1, hold = .1;
};

/** What the picture shows besides the world itself: dirt on the truck (0..1), its lamps, loose bits and
 * flying leaves. */
struct Fx {
  double mud = .32, wet = 0, snow = 0, brake = 1, back = 0, fade = 0, dim = 0, drops = 0, lamps = 1;
  bool jump = true;
  const std::vector<float>*bits = nullptr, *flying = nullptr;
};

// how far one sees at the least setting: the farthest thing at all, and small things. `deep`, 1 to 5, is how
// many times as far.
constexpr double FAR_ALL = 34, FAR_NEAR = 9;

struct Stage {
  World& world;
  Truck& truck;
  Crew& crew;
  std::unique_ptr<Leaves> fallen;
  double deep = 1, stop = 2.8, scale = 1, time = 0;
  int w = 0, h = 0;
  Target out;  // out: the finished picture

  Stage(World& w, Truck& t, Crew& c) : world(w), truck(t), crew(c) {}

  /** All the slow work; tell says how far it is. Call it again if the card has forgotten everything. */
  void load(bool small, const std::function<void(double)>& tell);
  void open();
  void follow(const std::shared_ptr<Plot>& p);
  void reach();
  void resize(int W, int H);
  void render(double dt, const Camera& cam, const Weather& sky, const Fx& fx);

 private:
  struct Thing {
    const Geo* g;
    Mat m;
    float dirt[4];
    float shell = 0;
    bool inside = false;
    int out = 0;
    float side[3] = {}, fwd[3] = {}, axle[3] = {};
    float iceY = -9;
    int tyre = -1;
  };  // out: 0 no tyre, 1 a tyre that is carried, 2 one that rolls

  struct Mirror {
    Mat vp, inv;
    V3 eye;
  };

  struct FarGeo {
    std::shared_ptr<Far> p;
    GLuint vao = 0, vb = 0, ib = 0;
  };

  enum { P_THING_PLUS = S_bake_base, P_CAST_PLUS, PROGRAMS };

  Program programs[PROGRAMS];
  Common common;
  bool slim = true, fine = false;
  int current = -1;
  Look look;
  int looked = -1;
  GLuint noise = 0, none = 0, leaves = 0, scans[4][2] = {}, sky_ = 0, place = 0, ground = 0, solid = 0,
         prints = 0, kinds = 0, heights = 0, blocks = 0, shadow = 0, shadowTo = 0, bare = 0;
  Target skin, rings, spans[2];
  std::vector<float> pack, ink;
  Geo near, mid, shell, panes, cabin, helm, tyre, rim, axle, shock, coil, link, shaft, cargo[LOAD], quad,
      loose, rope, ground_, groundFar, trunksCast[2], rocksCast[3];
  Herd trunks[2], rocks[3], tall;
  std::map<int, FarGeo> far;
  std::map<int, Geo> fixed;
  std::vector<Thing> parts;
  double seen[2] = {};
  Herd::See saw;

  struct {
    int n = 128;
    std::vector<float> a, b;
    const Pool* pool = nullptr;
    double at = 0, left = 0;
    GLuint tex = 0;
  } wave;

  struct {
    GLuint ms = 0, msc = 0, msd = 0, md = 0, z = 0;
    Target full, zh, aux, soft, lens, fill, pre, tile, wide, mirror, glow[6];
  } t;

  void bake(bool small);
  void leafAtlas();
  void plant();
  void adopt(const Plot& p);
  void unfix(int c);
  void drop(int c);
  void row(Geo& g, const std::vector<float>& d);
  void stretch(const Geo& g, double x0, double x1);
  void weave();
  void sendPrints();
  void sendGround(const Weather& sky);
  void sendLeaves();
  void waves(double dt);

  int ring() const {
    return World::slot(world.c) * PLOT::w;
  }

  Program& use(int name);
  Mat modelMatrix() const;
  void gather(const Fx& s);
  void choose(const Camera& cam, const Mat& V);
  void things(const Mirror* m);
  void sod(double from);

  void tri() {
    glBindVertexArray(none);
    glDrawArrays(GL_TRIANGLES, 0, 3);
  }

  Program& pass(int name, const Target& to, std::initializer_list<std::pair<Uniform, GLuint>> tex,
                const std::function<void(Program&)>& more = {}, bool over = false);
};
