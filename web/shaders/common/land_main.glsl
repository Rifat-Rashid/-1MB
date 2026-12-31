  vec2 q = vP.xz;
  vec4 g, k;
  vec3 N;
#ifdef ONE_LANE
  lane_ = vec3(q.x, middle(q.x), (middle(q.x + .02) - middle(q.x - .02)) * 25.);
#endif
  if (uFar < .5) {
    if (q.x > uHole.x && q.x < uHole.y) discard;
    g = ground(q);
    k = skin(q);
    vec2 a = vec2(uCell, 0), b = a.yx;
    N = normalize(vec3(ground(q - a).r + skin(q - a).r - ground(q + a).r - skin(q + a).r, 2. * uCell,
        ground(q - b).r + skin(q - b).r - ground(q + b).r - skin(q + b).r));
  } else {
    vec4 w = wild(vP);
    k = vec4(w.r * w.a, w.g, 0., -.02);
    g = vec4(vP.y - k.r, .002, 0., 0.);
    N = normalize(vN);
  }  // prints: how deep, which way they slope, and how much of the sun their rims keep out
  float near = uFar < .5 ? 1. - smoothstep(uPrintAt.w - .15, uPrintAt.w, abs(q.x - uPrintAt.z)) : 0., fw =
      length(fwidth(q)), lost = 1. - near, pr = 0., rim = 1.;
  vec2 ps = vec2(0);
  near *= 1. - smoothstep(.0045, .0100, fw);
  if (near > 0. && max(g.a, k.b) > .01) {
    float pe = max(.0016, fw * .5);
    vec2 a = vec2(pe, 0);
    vec4 h = vec4(dent_(q - a), dent_(q + a), dent_(q - a.yx), dent_(q + a.yx));
    pr = (dent_(q) * 2. + dot(h, vec4(1))) / 6. * near;
    ps = vec2(h.y - h.x, h.w - h.z) / (2. * pe) * near;
    if (uSun.y > .05) {
      vec2 d = uSun.xz / uSun.y;
      float over = 0.;
      for (int i = 1; i < 6; i++) {
        float up = float(i) * .0009;
        over = max(over, dent_(q + d * up) - pr - up);
      }
      rim = 1. - smoothstep(.0001, .0009, over) * near * .85;
    }
  }
  float pressed = smoothstep(.0004, .0024, -pr);
  vec4 n1 = texture(uNoise, q * .55), n2 = texture(uNoise, q * 2.3 + .4), n3 = texture(uNoise, q * 8.);
  float off = abs(q.y - way_(q.x)), track = g.a;
  float way = (1. - smoothstep(.16, .50, off + (n1.r - .5) * .6)) * .92, mud =
      smoothstep(.0045, .014, g.g + (n2.r - .5) * .006);
  float turn = smoothstep(.44, .56, n1.g * .7 + n2.g * .3), bare = (1. - way) * 1.25 - mud * .9 - track *
      .30;
  vec4 li = vec4(.03, .02, .012, .5), lb = vec4(0, 0, 1, 1), ea = li, eb = lb, dq = vec4(dFdx(q), dFdy(q));
  bool seen = k.r - max(k.a, 0.) < .0075;
  float kl = 0., ke = 0.;
  if (seen && bare > -.25) kl = lay(uLitter, q, dq, turn, li);
  if (seen && bare < 1.2) ke = lay(uEarth, q, dq, turn, ea);
  float cover = smoothstep(.34, .52, clamp(bare + (li.a - .5) * .75 - (ea.a - .5) * .45, 0., 1.));
  if (seen && bare > -.25 && cover > 0.) lb = relief(uLitterB, q, dq, kl);
  if (seen && bare < 1.2 && cover < 1.) eb = relief(uEarthB, q, dq, ke);
  vec3 soil = ea.rgb * mix(vec3(.78, .76, .74), vec3(1.30, 1.24, 1.16), n2.r * .6 + n1.g * .4);
  vec3 mudc = mix(vec3(.060, .040, .026), vec3(.118, .083, .054), n2.g) * (.62 + .76 * ea.a);
  soil = mix(soil, mudc, mud * .82);
  vec3 alb = mix(soil, li.rgb * (.82 + .40 * n2.r), cover);
  vec2 slope = mix(eb.xy * mix(1., .55, mud), lb.xy, cover);
  float nook = mix(eb.b, lb.b, cover);
  float moss = smoothstep(.54, .66, n1.b * .3 + n1.g * .8 + n2.g * .18 + (nook - .6) * .06) *
      smoothstep(.40, .75, off) * .9;
  {
    vec4 f = texture(uNoise, TURN * q * 5.3), g2 = texture(uNoise, q * 8.9 + .2);
    float up = smoothstep(.25, .75, f.r * .45 + g2.g * .55);
    alb = mix(alb, mix(vec3(.022, .034, .008), vec3(.125, .150, .038), up * up * 1.7), moss);
    slope = mix(slope, (vec2(f.g, g2.r) - .5) * 2.2, moss * .8);
    nook = mix(nook, .45 + .75 * up, moss * .8);
  }
  float rough = mix(mix(.90, .74, cover), .60, mud * (1. - cover)), e = max(.0010, length(fwidth(q)) * .5);
  nook = clamp(nook, 0., 1.);
  alb *= mix(1., .55 + .45 * nook, .8);
  // wet: single drops that grow together while it rains, dry patches that open and join up once it is over
  vec4 dots = texture(uNoise, q * 9. + .21);
  float wet = smoothstep(0., .30, k.g * 1.30 - .10 - (n1.g * .45 + n2.g * .35 + n3.r * .20) * .75);
  wet = max(wet, smoothstep(dots.a - .05, dots.a + .05, k.g * 1.5) * smoothstep(.44, .30, dots.b) *
      smoothstep(0., .2, uRain) * .9);
  wet = max(wet, mud * mix(.55, .92, pressed));
  alb *= mix(vec3(1), vec3(.50, .47, .45), wet * .9);
  rough = mix(rough, mix(.34, .56, cover), wet * .75);
  float drowned = max(smoothstep(0., .003, k.a), clamp(k.g - 1., 0., 1.));
  rough = mix(rough, .95, drowned);
  nook *= 1. - .50 * pressed;
  if (mud > .01) rough = mix(rough, .30, pressed * mud * (1. - cover) * (1. - drowned));
  float dent = track > .1 && lost > .01 ? print_(q, track) * -.0016 * (mud * (1. - cover) + .22) * lost :
      0., h0 = mix(ea.a, li.a, cover) * .0052 + dent;
  if (track > .1 && lost > .01) slope +=
      (vec2(print_(q + vec2(e, 0), track), print_(q + vec2(0, e), track)) * -.0016 *
      (mud * (1. - cover) + .22) * lost - dent) / e;
  slope += ps * 1.25;
  h0 += pr;
  vec3 M = normalize(N / N.y - vec3(slope.x, 0., slope.y) * (.85 - .60 * drowned));
  float film = smoothstep(.52, .40, n1.r * .55 + n2.r * .45 + (1. - N.y) * 5. + cover * .08) *
      smoothstep(.88, 1., k.g) * clamp(uRain * 1.5, 0., 1.) * step(k.r, .0006);
  film = max(film, smoothstep(.0009, .0016, -pr) * smoothstep(.55, .95, k.g) * step(k.r, .0006));
  // soaked earth shines while it still rains
  if (film > .01) {
    vec2 r = rings(q, uTime) * uRain * .22;
    M = normalize(mix(M, normalize(vec3(-r.x, 1., -r.y)), film));
    rough = mix(rough, .035, film);
    alb *= 1. - .35 * film;
  }
  float sky_ = uFar < .5 ? open_(q) : .9, shadow_ = under(vP), ao = shadow_ * mix(1., nook, .85) * sky_ *
      sky_;
  vec3 V = normalize(uEye - vP), c, more = vec3(0);
  float dap = dapple(vP), sh = shade(vP, N) * dap * rim, dim = 1.;
  // snow: flakes lie apart at first, then in patches, then over all but the tallest leaves. It leaves the
  // other way round, grey and shining
  float t = k.r - max(k.a, 0.), rolled = k.b, lo = (.0004 + (n3.g * .55 + n2.r * .45) * .0034 +
      (1. - li.a) * .0010 * cover) * (1. - .5 * rolled), sn = smoothstep(lo - .0007, lo + .0011, t);
  {
    vec4 f = texture(uNoise, q * 13. + .5);
    sn = max(sn, smoothstep(f.a - .04, f.a + .04, t / .0016) * smoothstep(.42, .26, f.b) * .92) *
        step(.00002, t);
  }
  sn *= 1. - .40 * uSlush * smoothstep(.007, .001, t);
  if (sn > .003) {
    float grain = texture(uNoise, q * 31.).a, d0 = drift(q, rolled);
    vec3 S = normalize(N / N.y - vec3(drift(q + vec2(e, 0), rolled) - d0, 0.,
        drift(q + vec2(0, e), rolled) - d0) / e * min(1., t / .008) - vec3(ps.x, 0., ps.y) * 1.1);
    vec3 sa = mix(mix(vec3(.80, .84, .90), vec3(.58, .62, .66), uSlush * .8), vec3(.50, .49, .49),
        clamp(rolled * .62 + (1. - smoothstep(.002, .012, t)) * mix(.40, .60, uSlush), 0., 1.));
    alb = mix(alb, sa, sn);
    rough = mix(rough, mix(.72, .40, max(rolled, uSlush * .9)), sn);
    M = normalize(mix(M, S, sn));
    ao = mix(ao, shadow_ * .97 * sky_ * (1. - .35 * pressed), sn);
    dim = mix(1., .62 + .38 * smoothstep(.72, 1., M.y), sn);
    more = sn * vec3(.02, .045, .09) * uSkyTop * (1. - .6 * M.y);
    vec3 sp = normalize(vec3(grain - .5, .55, texture(uNoise, q * 37. + .5).a - .5));
    more += sn * (1. - uSlush) * uSunCol * dap * smoothstep(.9975, 1., dot(sp, normalize(V + uSun))) * 5.;
  }
  c = light(vP, M, V, alb, rough, 0., ao, 0., sh) * dim + more;
  // water that stands in the hollows, and its ice, which grows from the edge. Needles and crumbs break the
  // surface where it is shallow
  float open = smoothstep(-.0002, .0009, k.a - (h0 - .0011) * 1.15) * step(-.0015, k.a) * (1. - sn);
  if (open > .003) {
    vec2 s = rings(q, uTime) * uRain * .24 +
        (vec2(texture(uNoise, q * 1.6 + uTime * .013).r, texture(uNoise, q * 1.6 - uTime * .011 + .4).r) -
        .5) * .03 * (.3 + uWind);
    for (int i = 0; i < 4; i++) {
      vec2 d = q - uFeet[i].xy;
      float l = length(d) + .001;
      s += d / l * sin(l * 130. - uTime * 16.) * exp(-l * 13.) * uFeet[i].z;
    }
    float ice = smoothstep(0., .22, uSkim * 1.25 - clamp(k.a / .009, 0., 1.) * .62 - n2.g * .38), rw =
        mix(.03, .20, ice);
    vec3 W = normalize(vec3(-s.x * (1. - ice), 1., -s.y * (1. - ice))), R = reflect(-V, W);
    R.y = abs(R.y) + mix(.07, .15, uRain);
    R = normalize(R);
    // small ripples lean this way and that, and between them show more of the sky than a flat mirror would
    float F = .04 + .96 * pow(1. - max(dot(W, V), .02), 3.6);
    vec3 w = mix(c, mix(vec3(.105, .074, .045), vec3(.040, .027, .015), cover) * (uSkyLow * .55 + uSunCol *
        .5 * sh) * shadow_, (1. - exp(-max(k.a, 0.) * mix(150., 70., cover))) * .88);
    w = mix(w, mix(vec3(.30, .38, .42), vec3(.62, .70, .76), n3.r * .5 + smoothstep(.3, .7, n2.r) * .5) *
        (uSkyLow * .7 + uSkyTop * .3 + uSunCol * .5 * sh), ice * .75);
    w = w * (1. - F) + mirrored(vP, W, ice, env(R, rw)) * F + uSunCol * sh *
        glare(W, V, uSun, max(rw, .07), vec3(.02)) + lamps(vP, W, V, vec3(0), max(rw, .16), vec3(.03));
    c = mix(c, w, open);
  }
  o = vec4(haze(c, vP), 1.);
}
