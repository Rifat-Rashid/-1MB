#include "crew.h"
#include "browser.h"

/** Plots as bytes. The same lines write them and read them, so the two cannot differ. */
struct Parcel {
  std::vector<uint8_t> out;
  const uint8_t* in = nullptr;
  const uint8_t* end = nullptr;

  void bytes(void* p, size_t n) {
    if (!in)
      out.insert(out.end(), (uint8_t*)p, (uint8_t*)p + n);
    else if (n <= size_t(end - in)) {
      std::memcpy(p, in, n);
      in += n;
    }
  }

  template <class T>
  void one(T& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    bytes(&v, sizeof v);
  }

  template <class T>
  void many(std::vector<T>& v) {
    uint32_t n = v.size();
    one(n);
    if (in) v.resize(n);
    if constexpr (std::is_trivially_copyable_v<T>)
      bytes(v.data(), n * sizeof(T));
    else
      for (T& e : v) all(e);
  }

  void all(Pond& p) {
    for (double* d : {&p.floor, &p.spill, &p.max, &p.sun, &p.gain, &p.depth, &p.x, &p.z}) one(*d);
    one(p.wide);
    one(p.size);
    one(p.id);
    many(p.cells);
  }

  void all(Plot& p) {
    one(p.seed);
    one(p.x0);
    one(p.c);
    one(p.ford);
    for (auto* v : {&p.soil, &p.mud, &p.solid, &p.catch_, &p.sunny, &p.soggy, &p.leaves}) many(*v);
    for (auto* v : {&p.kind, &p.pond, &p.sky, &p.place}) many(*v);
    many(p.ponds);
    many(p.trunks);
  }

  void all(Far& f) {
    one(f.seed);
    one(f.x0);
    one(f.c);
    one(f.fine);
    one(f.plain);
    many(f.v);
    many(f.i);
    for (auto* v : {&f.rocks[0], &f.rocks[1], &f.rocks[2], &f.trunk[0], &f.trunk[1], &f.tall}) many(*v);
  }
};

// this half runs in a worker

static Parcel parcel;

/** Lays a plot, or its look from afar, and says where its bytes are. */
FROM_PAGE const uint8_t* lay(int what, double seed, int c) {
  makeTile();
  parcel.out.clear();
  if (what == Crew::PLOT_)
    parcel.all(*layPlot(seed, c));
  else
    parcel.all(*layFar(seed, c));
  return parcel.out.data();
}

FROM_PAGE int laid() {
  return parcel.out.size();
}

// and this half in the game

Crew::Crew(int hands) : doing(crew_open(hands)) {}

/** Gives work to whoever has none. */
void Crew::share() {
  for (size_t h = 0; h < doing.size() && !waiting.empty(); h++) {
    if (doing[h]) continue;
    doing[h] = waiting.front();
    waiting.pop_front();
    doing[h]->busy = true;
    crew_send(h, doing[h]->what, doing[h]->seed, doing[h]->c);
  }
}

void Crew::done(int hand, uint8_t* bytes, size_t n) {
  Parcel p;
  p.in = bytes;
  p.end = bytes + n;
  if (auto j = std::exchange(doing[hand], nullptr); j && n) {
    if (j->what == PLOT_)
      p.all(*(j->plot = std::make_shared<Plot>()));
    else
      p.all(*(j->far = std::make_shared<Far>()));
  }
  share();
}

void Crew::step() {
  if (!doing.empty() || waiting.empty()) return;
  auto j = waiting.front();
  waiting.pop_front();
  j->busy = true;
  if (j->what == PLOT_)
    j->plot = layPlot(j->seed, j->c);
  else
    j->far = layFar(j->seed, j->c);
}

Crew::Job Crew::ask(What w, double seed, int c, bool pressing) {
  for (auto& q : store)
    if (q->what == w && q->seed == seed && q->c == c) return *q;
  auto j = std::make_shared<Job>(Job{w, seed, c});
  store.push_back(j);
  if (pressing)
    waiting.push_front(j);
  else
    waiting.push_back(j);
  share();
  return *j;
}

std::vector<std::shared_ptr<Plot>> Crew::prepare(double seed) {
  std::vector<std::shared_ptr<Plot>> p;
  bool all = true;
  for (int k = 0; k < 3; k++) p.push_back(plot(seed, k));
  for (int k = -1; k < 4; k++) all &= !!far(seed, k);
  for (auto& q : p) all &= !!q;
  if (!all) p.clear();
  return p;
}

/** Forgets what `keep` does not want any more. */
void Crew::forget(const std::function<bool(const Job&)>& keep) {
  auto gone = [&](const std::shared_ptr<Job>& j) { return !keep(*j); };
  std::erase_if(waiting, gone);
  std::erase_if(store, gone);
}
