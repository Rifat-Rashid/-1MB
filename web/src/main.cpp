// Where the page and the game meet: the canvas, the fingers, the clock. browser.js calls all of this.
#include <cstdlib>
#include "browser.h"
#include "game.h"

struct App {
  Start from;
  std::unique_ptr<Crew> crew;
  std::unique_ptr<Game> game;
  Ui ui;
  Steps loading;
  bool ready = false, small = false, still = false;
  int W = 0, H = 0, n = 0;
  double dense = 1, edge[4] = {}, was = 0, bar = 0;

  /** The words and the line that you see before the forest is there. */
  void tell() {
    const double w = W / dense, y = H / dense / 2 - 21;
    ui.begin(W, H);
    const std::string s = "Packing the truck";
    ui.text(s, w / 2 - ui.wide(s, TEXT) / 2, y, TEXT, PAPER);
    const Rect r{w / 2 - 95, y + 38.6, 190, 3};
    ui.box(r, 0, PAPER, .16);
    ui.box({r.x, r.y, r.w * bar, r.h}, 0, YOLK);
    ui.draw(nullptr);
  }

  /** Everything that takes long. The first part is waiting for the workers, who lay the first three plots. */
  Steps load() {
    if (!game) {
      co_yield .02;
      makeTile();
      const int k = std::max(0, plotOf(from.x) - 1);
      std::vector<std::shared_ptr<Plot>> p;
      for (int i = 0; k && i < 3; i++) p.push_back(layPlot(from.seed, k + i));
      while (p.empty()) {
        p = crew->prepare(from.seed);
        co_yield bar;
      }
      co_yield .15;
      game = std::make_unique<Game>(from, *crew, p);
      game->hud.still = still;
      game->hud.touch = small;
      game->hud.read();
    }
    for (Steps s = game->stage.load(small); s.next();) co_yield lerp(.15, 1, s.at());
  }

  void begin() {
    ready = false;
    bar = 0;
    page_gl();
    ui.load(dense);
    loading = load();
  }

  void where() {
    if (game) game->hud.where(W / dense, H / dense, edge[0], edge[1], edge[2], edge[3]);
  }

  /** As many steps as fit into a picture, and then the picture. */
  void pack() {
    const double t = now();
    while (now() - t < .012) {
      if (!loading.next()) {
        loading = {};
        ready = true;
        where();
        game->hud.fWait = 1;
        game->dirt.jump = true;
        was = 0;
        n = 0;
        if (game->from.demo > 0) game->start();
        return;
      }
      const double at = loading.at();
      if (at <= bar) {
        bar = std::min(bar + (.15 - bar) * .02 * (bar < .15), 1.);  // waiting, but not standing still
        break;
      }
      bar = at;
    }
    tell();
  }

  void picture(double t) {
    crew->step();
    if (!W || !H) return;
    if (!ready) {
      pack();
      if (!ready) return;
    }
    const double ms = was ? t - was : 16;
    was = t;
    const double dt = clamp(ms / 1000, .001, .05);
    Game& g = *game;
    const double k = std::min(dense, 2.) / dense;
    g.stage.resize(iround(W * k), iround(H * k));
    g.step(dt);
    g.draw(dt);
    if (++n > 30) g.pace(ms);
    g.hud.count(t / 1000);
    ui.begin(W, H);
    g.hud.draw(ui);
    ui.draw(&g.stage.out);
  }
};

static App* app;

static Game* game() {
  return app && app->ready ? app->game.get() : nullptr;
}

/** weather: 0 to 4, sun, rain, snow, mist, night. seed 0: any trail. small: a phone. still: no needless
 * motion. */
FROM_PAGE void page_start(double seed, double x, double demo, int weather, bool right, bool small, bool still,
                          int hands) {
  app = new App;
  Start& s = app->from;
  s.seed = seed ? seed : 1 + std::floor(chance() * 1e6);
  s.x = x;
  s.demo = demo;
  s.right = right;
  s.weather = weather;
  app->small = small;
  app->still = still;
  app->crew = std::make_unique<Crew>(hands);
}

/** W and H in points of the screen, the edges (what a camera or a round corner takes away) in dots. */
FROM_PAGE void page_size(int W, int H, double dense, double top, double left, double right, double bottom) {
  const bool first = !app->W, sharper = dense != app->dense;
  app->W = W;
  app->H = H;
  app->dense = dense;
  double* e = app->edge;
  e[0] = top;
  e[1] = left;
  e[2] = right;
  e[3] = bottom;
  if (first)
    app->begin();
  else if (sharper)
    app->ui.load(dense);
  app->where();
}

FROM_PAGE void page_frame(double ms) {
  app->picture(ms);
}

FROM_PAGE void page_restored() {
  app->begin();
}

FROM_PAGE void page_key(int key, bool down, bool again) {
  if (Game* g = game()) {
    g->sound.open();
    g->key(key, down, again);
  }
}

enum { DOWN, MOVE, UP, CANCEL };

FROM_PAGE void page_touch(int what, int id, double x, double y, bool mouse) {
  Game* g = game();
  if (!g) return;
  const Touch t{id, x, y, mouse};
  if (what == MOVE)
    g->move(t);
  else {
    g->sound.open();
    if (what == DOWN)
      g->down(t);
    else
      g->up(t, what == CANCEL);
  }
}

FROM_PAGE void page_wheel(double by) {
  if (Game* g = game()) g->wheel(by);
}

FROM_PAGE int page_cursor(double x, double y) {
  Game* g = game();
  return g ? g->cursor(x, y) : 0;
}

FROM_PAGE void page_pad(double go, double side) {
  if (Game* g = game()) {
    g->pad.on = true;
    g->pad.go = go;
    g->pad.side = side;
  }
}

/** Someone looks elsewhere: all fingers and keys are let go. */
FROM_PAGE void page_away() {
  if (Game* g = game()) {
    g->letGo();
    g->hud.keep();
  }
  app->was = 0;
}

FROM_PAGE uint8_t* page_room(int n) {
  return (uint8_t*)std::malloc(n);
}

FROM_PAGE void page_parcel(int hand, uint8_t* bytes, int n) {
  app->crew->done(hand, bytes, n);
  std::free(bytes);
}

/** For tests: where things stand. */
FROM_PAGE double page_tell(int what) {
  Game* g = game();
  if (!g) return -1;
  switch (what) {
    case 0:
      return g->trip.far;
    case 1:
      return g->trip.aboard();
    case 2:
      return g->stage.scale;
    case 3:
      return g->started;
    case 4:
      return g->world.seed;
    default:
      return g->sound.on;
  }
}
