'use strict';

// The joystick for a thumb: where the thumb is, what that asks of the truck, and how it looks.

/**
 * A round stick that begins wherever the thumb lands. It has no picture of its own, so it can be tested
 * without a page.
 */
class Stick {
  constructor() {
    this.R = 58;
    this.dead = .1;
    this.held = false;
    this.id = null;
    this.base = [0, 0];
    this.at = [0, 0];
    this.push = 0;
    this.dir = [0, -1];
  }

  /** As far as a thumb likes to go on a screen of this size, in dots. */
  fit(w, h) {
    this.R = clamp(Math.min(w, h) * .15, 48, 64);
  }

  down(id, x, y) {
    this.held = true;
    this.id = id;
    this.base = [x, y];
    this.move(x, y);
  }

  /** The base comes along when the thumb goes well past the rim, so turning back always answers at once. */
  move(x, y) {
    this.at = [x, y];
    let dx = x - this.base[0], dy = y - this.base[1], l = Math.hypot(dx, dy);
    const far = this.R * 1.2;
    if (l > far) {
      const k = 1 - far / l;
      this.base[0] += dx * k;
      this.base[1] += dy * k;
      dx *= 1 - k;
      dy *= 1 - k;
      l = far;
    }
    this.push = clamp((l / this.R - this.dead) / (1 - this.dead));
    if (l > 1) this.dir = [dx / l, dy / l];
  }

  up() {
    this.held = false;
    this.id = null;
    this.push = 0;
    this.dir = [0, -1];
  }

  /**
   * go: -1..1 back to ahead, side: -1..1 left to right. A slant gives most of both; a thumb that is only a
   * little off straight still goes straight.
   */
  get ask() {
    if (!this.held || !this.push) return {go: 0, side: 0};
    const x = clamp(this.dir[0] * this.push * 1.22, -1, 1), y = clamp(-this.dir[1] * this.push * 1.22, -1, 1);
    return {go: Math.sign(y) * Math.abs(y) ** 1.15, side: Math.sign(x) * Math.abs(x) ** 1.5};
  }
}

/**
 * What one sees of it: one line. A circle round the thumb while it pushes gently; past `OPEN` the circle
 * opens at the back and becomes an arc ahead of the thumb, on the side it is dragged to. The faster it goes,
 * the farther out and the longer the arc. No outline, no colour, no trembling: it is read by its place and
 * its length alone.
 */
class StickView {
  constructor(stick) {
    this.s = stick;
    this.home = document.getElementById('stick');
    this.line = this.home.querySelector('path');
    this.still = matchMedia('(prefers-reduced-motion: reduce)');
    this.p = [0, 0];
    this.dark = 0;
    this.force = 0;
    this.open = 0;
    this.turn = 0;
    this.in = 0;
    this.t = 0;
    this.used = false;
    this.where();
  }

  where() {
    const r = this.home.getBoundingClientRect();
    this.rest = [r.left, r.top];
    this.s.fit(innerWidth, innerHeight);
    if (!this.s.held) this.p = [...this.rest];
  }

  /** Is this place on the waiting circle? There a thumb always drives, even with the truck behind it. */
  over(x, y) {
    return Math.hypot(x - this.rest[0], y - this.rest[1]) < 52;
  }

  /**
   * The line's outline: radius r, w wide, `half` a turn to each side of straight up (all the way round: a
   * circle). open 1: it runs out into points at both ends.
   */
  static line(r, w, half, open, n = 48) {
    const out = [], back = [];
    for (let i = 0; i <= n; i++) {
      const t = i / n, a = (t * 2 - 1) * half,
            k = w / 2 * lerp(1, Math.max(.12, Math.sin(Math.PI * t) ** .7), open), x = Math.sin(a),
            y = -Math.cos(a);
      out.push(`${(x * (r + k)).toFixed(1)} ${(y * (r + k)).toFixed(1)}`);
      back.unshift(`${(x * (r - k)).toFixed(1)} ${(y * (r - k)).toFixed(1)}`);
    }
    return half > Math.PI - .01 ? `M${out.join('L')}ZM${back.join('L')}Z` : `M${out.concat(back).join('L')}Z`;
  }

  /** How it looks at this much push: radius, width, half its length in radians, how far open. */
  static shape(push) {
    const open = smooth(StickView.OPEN - .10, StickView.OPEN + .10, push),
          fast = clamp((push - StickView.OPEN) / (1 - StickView.OPEN));
    return {
      r: lerp(25, 35, open) + 9 * fast,
      w: lerp(2.1, 4.3, open) + .9 * fast,
      half: lerp(Math.PI, .56 + .36 * fast, open),
      open
    };
  }

  /** white: how white the ground is, 0 to 1. On snow the line is drawn dark. */
  step(dt, white) {
    const s = this.s, ease = k => 1 - Math.exp(-dt * k), still = this.still.matches;
    this.t += dt;
    if (s.held && s.push > .4) this.used = true;
    this.dark = lerp(this.dark, white > .5 ? 1 : 0, ease(3));
    let push, seen = 1;
    if (s.held) {  // it stands under the thumb and turns the short way round to where that is dragged
      for (const i of [0, 1]) this.p[i] = lerp(this.p[i], s.at[i], ease(34));
      this.force = lerp(this.force, s.push, ease(18));
      push = this.force;
      const to = Math.atan2(s.dir[0], -s.dir[1]),
            d = Math.atan2(Math.sin(to - this.turn), Math.cos(to - this.turn));
      this.turn += d * (this.force < .15 ? 1 : ease(18));
      this.t = 0;
    } else {  // at rest a circle; until it has been used once it shows how: up, and it opens
      this.force = lerp(this.force, 0, ease(12));
      push = this.force;
      const k = ease(9);
      let lift = 0;
      if (!this.used && this.force < .02) {
        this.turn = 0;
        const t = this.t % 2.1;
        push = still ? 0 : .85 * smooth(.45, 1.15, t) * (t < 1.5 ? 1 : 0);
        lift = s.R * .8 * push;
        seen = still ? 1 : t < 1.5 ? smooth(0, .25, t) : 1 - smooth(1.5, 1.7, t);
        if (t >= 1.5) {
          push = .85;
          lift = s.R * .8 * push;
        }
      }
      if (this.used || this.force >= .02)
        for (const i of [0, 1]) this.p[i] = lerp(this.p[i], this.rest[i], k);
      else
        this.p = [this.rest[0], this.rest[1] - lift];
      seen *= .85;
    }
    const f = StickView.shape(push), x = this.p[0] - this.rest[0], y = this.p[1] - this.rest[1],
          d = Math.round(this.dark * 100);
    this.line.setAttribute('d', StickView.line(f.r, f.w, f.half, f.open));
    this.line.style.transform =
        `translate(${x.toFixed(2)}px, ${y.toFixed(2)}px) rotate(${this.turn.toFixed(3)}rad)`;
    this.line.style.opacity = seen.toFixed(2);
    this.line.style.fill = d ? `color-mix(in srgb, var(--ink) ${d}%, var(--paper))` : 'var(--paper)';
  }
}

StickView.OPEN = .64;  // about two thirds of the way out: until there the circle goes along with the thumb
