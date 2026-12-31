#include "crew.h"
#include <sys/resource.h>
#include <unistd.h>

Crew::Crew(int n) {
  for (int i = 0; i < n; i++)
    hands.emplace_back([this] {
      setpriority(PRIO_PROCESS, gettid(), 4);
      work();
    });
}  // the picture goes first

Crew::~Crew() {
  {
    std::lock_guard l(m);
    stop = true;
  }
  news.notify_all();
  for (auto& h : hands) h.join();
}

void Crew::work() {
  for (;;) {
    std::shared_ptr<Job> j;
    {
      std::unique_lock l(m);
      news.wait(l, [&] { return stop || !waiting.empty(); });
      if (stop) return;
      j = waiting.front();
      waiting.pop_front();
      j->busy = true;
    }
    auto p = j->what == PLOT_ ? layPlot(j->seed, j->c) : nullptr;
    auto f = j->what == FAR_ ? layFar(j->seed, j->c) : nullptr;
    {
      std::lock_guard l(m);
      j->plot = p;
      j->far = f;
    }
    ready.notify_all();
  }
}

Crew::Job Crew::ask(What w, double seed, int c, bool pressing, bool wait) {
  std::unique_lock l(m);
  std::shared_ptr<Job> j;
  for (auto& q : store)
    if (q->what == w && q->seed == seed && q->c == c) j = q;
  if (!j) {
    j = std::make_shared<Job>(Job{w, seed, c});
    store.push_back(j);
    if (pressing)
      waiting.push_front(j);
    else
      waiting.push_back(j);
    news.notify_one();
  }
  if (wait) ready.wait(l, [&] { return j->done(); });
  return *j;
}

std::vector<std::shared_ptr<Plot>> Crew::prepare(double seed, bool wait) {
  std::vector<std::shared_ptr<Plot>> p;
  bool all = true;
  for (int k = 0; k < 3; k++) {
    ask(PLOT_, seed, k, false, false);
  }
  for (int k = -1; k < 4; k++) all &= ask(FAR_, seed, k, false, false).done();
  for (int k = 0; k < 3; k++) {
    p.push_back(ask(PLOT_, seed, k, false, wait).plot);
    all &= !!p.back();
  }
  if (wait)
    for (int k = -1; k < 4; k++) ask(FAR_, seed, k, false, true);
  else if (!all)
    p.clear();
  return p;
}

/** Forgets what `keep` does not want any more. */
void Crew::forget(const std::function<bool(const Job&)>& keep) {
  std::lock_guard l(m);
  auto gone = [&](const std::shared_ptr<Job>& j) { return !keep(*j); };
  std::erase_if(waiting, gone);
  std::erase_if(store, gone);
}
