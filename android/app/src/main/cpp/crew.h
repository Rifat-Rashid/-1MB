#pragma once
// Work for the other cores while you drive: the trail ahead, plot by plot.
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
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

  double after = 0;
  explicit Crew(int hands);
  ~Crew();  // after: the seed of the trail that comes next, if one is being laid

  /** A plot, or how it looks from afar, if it is there already; if not, null, and it is made meanwhile. */
  std::shared_ptr<Plot> plot(double seed, int c, bool pressing = false) {
    return ask(PLOT_, seed, c, pressing, false).plot;
  }

  std::shared_ptr<Far> far(double seed, int c, bool pressing = false) {
    return ask(FAR_, seed, c, pressing, false).far;
  }

  /** What a trail needs before anyone can stand on it: three plots, and the look of the land round them.
   * Waits for it, or says whether it is there. */
  std::vector<std::shared_ptr<Plot>> prepare(double seed, bool wait);
  void forget(const std::function<bool(const Job&)>& keep);

 private:
  std::mutex m;
  std::condition_variable news, ready;
  std::vector<std::shared_ptr<Job>> store;
  std::deque<std::shared_ptr<Job>> waiting;
  std::vector<std::thread> hands;
  bool stop = false;
  Job ask(What w, double seed, int c, bool pressing, bool wait);
  void work();
};
