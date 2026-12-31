#pragma once
#include "sim.h"

struct Letter;

/** All sound is made while it plays; there are no recordings. What goes on all the time (motor, tyres, rain,
 * wind) runs in fixed voices that are only told what has changed, thirty times a second. What happens once (a
 * stone, a drop, a bird) is a short voice of its own. Both also go into an echo of the wood. */
struct Sound {
  bool on = true;
  Sound();
  ~Sound();
  void open();
  void toggle();
  void step(double dt, const Truck& T, const Weather& sky);
  void drop();
  void arrive();

 private:
  enum Pass { LOW, BAND, HIGH };

  std::unique_ptr<Letter> s;
  bool open_ = false;
  double next = 2, call = 6, hush = 0, wait = 0, gone = 0, time = 0, set[32] = {};
  void loud();
  void to(int dial, double v, double ease = .05);
  void puff(double f, double q, double vol, double len, double delay = 0, Pass type = BAND, double pan = 0,
            double slide = 1, double far = .12);

  struct Place {
    double pan, far;
  };

  void note(std::initializer_list<double> fs, double vol, double len, double delay, Place p,
            bool triangle = false, double rise = .012);
  void bubble(double vol, double f);
  void bang(bool shell, double hard);
  void bird(double loud);
  void owl();
  void frog(double near);
  void thunder();
  void play(double dt, const Truck& T, const Weather& sky);
};
