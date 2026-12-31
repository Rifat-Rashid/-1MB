#pragma once
// Work for the other cores while you drive: the trail ahead, plot by plot. Each hand is a web worker with a
// copy of this program and a memory of its own. It is told which plot to lay and sends it back as bytes.
#include <deque>
#include "world.h"

struct Crew {
  enum What { PLOT_, FAR_ };

  struct Job {
    What what;
    double seed;
    int c;
    bool busy = false;
    std::shared_ptr<Plot> plot;
    std::shared_ptr<Far> far;

    bool done() const {
      return plot || far;
    }
  };

  double after = 0;  // the seed of the trail that comes next, if one is being laid
  explicit Crew(int hands);

  /** A plot, or how it looks from afar, if it is there already; if not, null, and it is made meanwhile. */
  std::shared_ptr<Plot> plot(double seed, int c, bool pressing = false) {
    return ask(PLOT_, seed, c, pressing).plot;
  }

  std::shared_ptr<Far> far(double seed, int c, bool pressing = false) {
    return ask(FAR_, seed, c, pressing).far;
  }

  /** What a trail needs before anyone can stand on it: three plots, and the look of the land round them.
   * Nothing until all of it is there. */
  std::vector<std::shared_ptr<Plot>> prepare(double seed);
  void forget(const std::function<bool(const Job&)>& keep);

  /** A hand is done, and this is what it has made. */
  void done(int hand, uint8_t* bytes, size_t n);

  /** Without workers the work is done here, one piece a picture. */
  void step();

 private:
  std::vector<std::shared_ptr<Job>> store, doing;  // doing: what each hand is busy with
  std::deque<std::shared_ptr<Job>> waiting;
  Job ask(What w, double seed, int c, bool pressing);
  void share();
};
