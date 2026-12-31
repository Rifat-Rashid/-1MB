'use strict';
// Draws one picture of the world. Knows nothing of rules or input.

// light for each weather, linear. The stage eases from one to the next.
const LOOKS = {
  sun: {
    sun: [5.1, 4.15, 3.05],
    top: [.50, .66, .95],
    low: [1.12, 1.04, .86],
    wood: [.135, .135, .078],
    floor: [.135, .102, .065],
    fog: [.60, .56, .45],
    haze: .019,
    open: 1.0,
    expo: .74,
    tint: [1.01, 1.0, .985],
    sat: .98,
    lamp: 0
  },
  rain: {
    sun: [.02, .02, .02],
    top: [.44, .52, .60],
    low: [.50, .57, .62],
    wood: [.055, .074, .062],
    floor: [.055, .050, .040],
    fog: [.27, .32, .34],
    haze: .070,
    open: 1.0,
    expo: 1.32,
    tint: [.95, 1.0, 1.05],
    sat: .90,
    lamp: 1
  },
  snow: {
    sun: [.85, .76, .68],
    top: [.50, .60, .78],
    low: [.62, .70, .82],
    wood: [.105, .125, .150],
    floor: [.085, .085, .080],
    fog: [.56, .63, .72],
    haze: .080,
    open: 1.0,
    expo: .80,
    tint: [.97, 1.0, 1.05],
    sat: .96,
    lamp: .75
  },
  mist: {
    sun: [.62, .54, .40],
    top: [.62, .66, .64],
    low: [.78, .79, .72],
    wood: [.150, .165, .140],
    floor: [.100, .090, .060],
    fog: [.60, .61, .54],
    haze: .20,
    open: 1.0,
    expo: 1.0,
    tint: [1.01, 1.0, .97],
    sat: .88,
    lamp: .9
  },
  night: {
    sun: [.27, .36, .55],
    top: [.046, .064, .112],
    low: [.050, .066, .102],
    wood: [.010, .014, .021],
    floor: [.008, .009, .011],
    fog: [.022, .030, .046],
    haze: .15,
    open: 1.0,
    expo: 1.9,
    tint: [.94, 1.0, 1.08],
    sat: .84,
    lamp: 1
  },
};

// how far one sees at the least setting: the farthest thing at all, and small things. `deep`, 1 to 5, is how
// many times as far.
const FAR = {
  all: 34,
  near: 9
};

/** Four sheets side by side: birch leaf, oak leaf, fern frond, tuft of grass. */
function leafAtlas() {
  const S = 512, c = document.createElement('canvas');
  c.width = S * 6;
  c.height = S;
  const g = c.getContext('2d'), r = rng(11);
  const cell = (k, f) => {
    g.save();
    g.beginPath();
    g.rect(k * S, 0, S, S);
    g.clip();
    g.translate(k * S, S / 2);
    f();
    g.restore();
  };
  const veins = (n, spread, L) => {
    g.strokeStyle = 'rgba(70,45,20,.55)';
    g.lineWidth = 5;
    g.beginPath();
    g.moveTo(10, 0);
    g.lineTo(S * .95, 0);
    g.stroke();
    g.lineWidth = 2.4;
    for (let i = 1; i < n; i++)
      for (const s of [-1, 1]) {
        const x = S * (.12 + .75 * i / n);
        g.beginPath();
        g.moveTo(x, 0);
        g.quadraticCurveTo(x + L * .4, s * spread * .5, x + L, s * spread);
        g.stroke();
      }
  };
  const blotch = n => {
    g.globalCompositeOperation = 'source-atop';
    for (let i = 0; i < n; i++) {
      g.fillStyle = r() < .5 ? `rgba(90,50,20,${r() * .25})` : `rgba(255,240,190,${r() * .22})`;
      g.beginPath();
      g.arc(r() * S, (r() - .5) * S, 6 + r() * 42, 0, TAU);
      g.fill();
    }
  };
  cell(0, () => {
    g.fillStyle = '#e9e0c8';
    g.beginPath();
    g.moveTo(S * .1, 0);
    const up = [];
    for (let i = 0; i <= 26; i++) {
      const t = i / 26, w = Math.sin(Math.PI * t ** .72) * S * .40 * (1 - t * .12) + (i % 2 ? 9 : -5);
      up.push([S * (.12 + t * .85), w]);
    }
    for (const [x, w] of up) g.lineTo(x, -w);
    for (const [x, w] of up.reverse()) g.lineTo(x, w);
    g.closePath();
    g.fill();
    g.fillRect(0, -4, S * .14, 8);
    blotch(26);
    veins(8, S * .30, S * .16);
  });
  cell(1, () => {
    g.fillStyle = '#e4d8bd';
    g.beginPath();
    g.moveTo(S * .08, 0);
    const up = [];
    for (let i = 0; i <= 60; i++) {
      const t = i / 60;
      up.push([
        S * (.1 + t * .87),
        (Math.sin(Math.PI * Math.min(1, t * .96 + .02)) ** .7 * (.22 + .12 * t) +
         .075 * Math.sin(t * TAU * 3.6 - 1.3)) *
            S * (t > .97 ? .4 : 1)
      ]);
    }
    for (const [x, w] of up) g.lineTo(x, -Math.max(6, w));
    for (const [x, w] of up.reverse()) g.lineTo(x, Math.max(6, w));
    g.closePath();
    g.fill();
    g.fillRect(0, -4, S * .14, 8);
    blotch(26);
    veins(6, S * .24, S * .12);
  });
  cell(2, () => {  // a frond: leaflets with air between them, curved toward the tip, each with a lit and a
                   // shaded half and a nick here and there
    for (let i = 0; i < 19; i++) {
      const t = i / 19, x = S * (.07 + t * .86), L = S * .46 * Math.sin(Math.PI * (t * .80 + .17)) ** .85,
            W = Math.min(15, 8 + L * .035) * (1 - .45 * t);
      for (const s of [-1, 1]) {
        const v = .84 + r() * .16, bend = L * (.10 + r() * .08), q = L * (.94 + r() * .12);
        g.save();
        g.translate(x + (s > 0 ? S * .012 : 0), 0);
        g.rotate(s * (1.30 - t * .50 + (r() - .5) * .08));
        g.scale(1, s);
        for (const h of [-1, 1]) {
          const k = v * (h < 0 ? 1 : .80);
          g.fillStyle = `rgb(${226 * k | 0},${246 * k | 0},${178 * k | 0})`;
          g.beginPath();
          g.moveTo(0, 0);
          for (let n = 0; n <= 12; n++) {
            const f = n / 12;
            g.lineTo(q * f, h * W * (.55 + 1.3 * f) * (1 - f) ** .7 * (n % 2 ? 1 : .80) - bend * f * f);
          }
          for (let n = 6; n >= 0; n--) {
            const f = n / 6;
            g.lineTo(q * f, -bend * f * f);
          }
          g.fill();
        }
        g.restore();
      }
    }
    g.strokeStyle = '#a8a468';
    g.lineCap = 'round';
    for (let i = 0; i < 12; i++) {
      g.lineWidth = 9 - i * .55;
      g.beginPath();
      g.moveTo(S * .97 * i / 12, 0);
      g.lineTo(S * .97 * (i + 1) / 12, 0);
      g.stroke();
    }
  });
  cell(3, () => {
    for (let i = 0; i < 34; i++) {
      const y = (r() - .5) * S * .5, e = (r() - .5) * S * .96, L = S * (.45 + r() * .53), w = 5 + r() * 7;
      g.fillStyle = `rgb(${200 + r() * 50},${205 + r() * 45},${130 + r() * 60})`;
      g.beginPath();
      g.moveTo(0, y - w);
      g.quadraticCurveTo(L * .5, y * .8 - w, L, e);
      g.quadraticCurveTo(L * .5, y * .8 + w, 0, y + w);
      g.fill();
    }
  });
  // a spray of young beech, its leaves by turns left and right; and a branch of spruce
  cell(4, () => {
    g.strokeStyle = '#8a6a48';
    g.lineWidth = 6;
    g.beginPath();
    g.moveTo(0, 0);
    g.quadraticCurveTo(S * .5, S * .05, S * .93, 0);
    g.stroke();
    for (let i = 0; i < 13; i++) {
      const t = i / 12, x = S * (.10 + t * .80), s = i % 2 ? 1 : -1,
            L = S * (.40 - .20 * t) * (.85 + r() * .3), W = L * .30;
      g.save();
      g.translate(x, S * .1 * t * (1 - t));
      g.rotate(s * (.95 - t * .75) + (r() - .5) * .25);
      const v = 200 + r() * 50 | 0;
      g.fillStyle = `rgb(${v},${v - 6 + r() * 12 | 0},${v * .62 | 0})`;
      g.beginPath();
      g.moveTo(0, 0);
      for (let k = 1; k <= 12; k++)
        g.lineTo(L * k / 12, -Math.sin(Math.PI * (k / 12) ** .8) * W - (k % 2 ? 3 : 0));
      for (let k = 12; k >= 1; k--)
        g.lineTo(L * k / 12, Math.sin(Math.PI * (k / 12) ** .8) * W + (k % 2 ? 3 : 0));
      g.fill();
      g.strokeStyle = 'rgba(80,60,25,.45)';
      g.lineWidth = 3;
      g.beginPath();
      g.moveTo(0, 0);
      g.lineTo(L * .95, 0);
      g.stroke();
      g.lineWidth = 1.6;
      for (let k = 1; k < 7; k++)
        for (const e of [-1, 1]) {
          g.beginPath();
          g.moveTo(L * k / 8, 0);
          g.lineTo(L * (k / 8 + .14), e * W * .85 * Math.sin(Math.PI * k / 8));
          g.stroke();
        }
      g.restore();
    }
  });
  cell(5, () => {
    const twig = (x, y, a, L, w) => {
      g.save();
      g.translate(x, y);
      g.rotate(a);
      g.strokeStyle = '#7a5a3c';
      g.lineWidth = w;
      g.beginPath();
      g.moveTo(0, 0);
      g.lineTo(L, 0);
      g.stroke();
      for (let q = 0; q < L; q += 3.1)
        for (const s of [-1, 1]) {
          const v = 150 + r() * 90, l = 25 * (1 - .45 * q / L) * (.8 + r() * .4);
          g.strokeStyle = `rgb(${v * .78 | 0},${v | 0},${v * .72 | 0})`;
          g.lineWidth = 3.4;
          g.beginPath();
          g.moveTo(q, 0);
          g.lineTo(q + l * .62, s * l);
          g.stroke();
        }
      g.restore();
    };
    for (let i = 1; i < 9; i++)
      for (const s of [-1, 1]) {
        const t = i / 9;
        twig(S * (.04 + t * .72), 0, s * (.85 - t * .2), S * .50 * (1 - t * .78) * (.85 + r() * .25), 4);
      }
    twig(0, 0, 0, S * .93, 8);
  });
  return c;
}

class Stage {
  constructor(canvas, world, truck) {
    this.canvas = canvas;
    this.world = world;
    this.truck = truck;
    const gl = this.gl = canvas.getContext(
        'webgl2', {antialias: false, alpha: false, depth: false, powerPreference: 'high-performance'});
    if (!gl) throw Error('This game needs WebGL 2, which this browser does not offer.');
    this.slim = !!gl.getExtension('EXT_color_buffer_float');
    if (!gl.getExtension('EXT_color_buffer_float') && !gl.getExtension('EXT_color_buffer_half_float'))
      throw Error('This graphics chip cannot draw in high range, which the game needs.');
    this.fine = !!gl.getExtension('OES_texture_float_linear');
    this.scale = 1;
    this.stop = 2.8;
    this.look = structuredClone(LOOKS.sun);
    this.time = 0;
    this.programs = {};
    this.flameLight = 1;
    this.motes = [];
    this.deep = 1;
  }

  /** All the slow work, in pieces, so that the page can show how far it is. */
  async load(tell, crew) {
    const gl = this.gl, W = this.world, rest = () => new Promise(r => setTimeout(r));
    const def = this.fine ? '#define FLOAT_LINEAR\n' : '';
    // every program is started at once and then waited for, so that the driver can build them side by side
    const names = [...Object.keys(SHADERS), 'thing+', 'cast+'], jobs = names.map(n => {
      const [v, f] = SHADERS[n.replace('+', '')], d = def + (n.endsWith('+') ? '#define COPIES\n' : '');
      return begin(gl, n, d + v, d + f);
    }),
          side = gl.getExtension('KHR_parallel_shader_compile');
    gl.flush();
    tell(.10);
    this.crew = crew;
    await rest();
    if (side)
      for (let n = 0, was = -1; n < jobs.length; await new Promise(r => setTimeout(r, 8))) {
        n = 0;
        for (const j of jobs)
          if (gl.isContextLost() || gl.getProgramParameter(j.p, side.COMPLETION_STATUS_KHR)) n++;
        if (n !== was) tell(.10 + .30 * (was = n) / jobs.length);
      }
    for (const [i, j] of jobs.entries()) {
      this.programs[j.name] = whole(gl, j);
      if (!side && i % 4 === 3) {
        tell(.10 + .30 * i / jobs.length);
        await rest();
      }
    }
    const U8 = {internal: gl.RGBA8, format: gl.RGBA, type: gl.UNSIGNED_BYTE, wrap: gl.REPEAT, mips: true};
    this.noise = texture(gl, 512, 512, {...U8, data: tile()});
    this.none = gl.createVertexArray();
    tell(.45);
    await rest();
    {
      const c = leafAtlas();
      this.leaves = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, this.leaves);
      gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, c);
      gl.generateMipmap(gl.TEXTURE_2D);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAX_LOD, 5);
      this.sharpen();
    }
    this.scans = makeScans(gl, this.noise, this.leaves, this.none, matchMedia('(pointer: coarse)').matches);
    tell(.60);
    await rest();
    // the grids of the world. sky: how much of it each spot sees. place: what does not change about each
    // cell, how much sun, how soggy, how much snow it catches, and which puddle it belongs to
    const round = {wrap: gl.REPEAT};
    this.sky = texture(gl, W.w, W.d, {internal: gl.R8, format: gl.RED, type: gl.UNSIGNED_BYTE, ...round});
    this.place = texture(
        gl, W.w, W.d,
        {internal: gl.RGBA8, format: gl.RGBA, type: gl.UNSIGNED_BYTE, filter: gl.NEAREST, ...round});
    this.pack = new Float32Array(W.w * W.d * 4);
    this.ground = texture(gl, W.w, W.d, {
      internal: gl.RGBA32F,
      format: gl.RGBA,
      type: gl.FLOAT,
      filter: this.fine ? gl.LINEAR : gl.NEAREST,
      ...round
    });
    this.solid = texture(
        gl, W.w, W.d, {internal: gl.R32F, format: gl.RED, type: gl.FLOAT, filter: gl.NEAREST, ...round});
    this.prints =
        texture(gl, PRINT.w, PRINT.d, {internal: gl.R16F, format: gl.RED, type: gl.FLOAT, ...round});
    this.inkData = new Float32Array(PRINT.page * PRINT.d);
    this.kinds = texture(gl, KINDS, KINDS, {internal: gl.RGBA16F, format: gl.RGBA, type: gl.FLOAT});
    this.kindData = new Float32Array(KINDS * KINDS * 4);
    this.heights =
        texture(gl, 256, 1, {internal: gl.R32F, format: gl.RED, type: gl.FLOAT, filter: gl.NEAREST});
    this.skin = this.target(W.w, W.d, round);
    // sheets of ground: a fine one that travels with the truck, and a coarse one that travels with the grid,
    // laid column by column along the trail, so that only the columns in view need drawing
    const lay =
              (xs, zs, at, skip, band) => {
                const m = new Mesh(), nz = zs.length, starts = [0];
                for (const [i, x] of xs.entries())
                  for (const [j, z] of zs.entries()) m.put(...at(x, z, i, j));
                if (band) {
                  for (let b = 0; b < nz - 1; b += band)
                    for (let i = 0; i < xs.length - 1; i++)
                      for (let j = b; j < Math.min(nz - 1, b + band); j++) {
                        const o = i * nz + j;
                        m.quad(o, o + 1, o + nz + 1, o + nz);
                      }
                  return m.upload(gl);
                }  // in narrow strips, so that the card can use each corner again while it still has it
                for (let i = 0; i < xs.length - 1; i++) {
                  for (let j = 0; j < nz - 1; j++) {
                    if (skip && skip(i, j)) continue;
                    const o = i * nz + j;
                    m.quad(o, o + 1, o + nz + 1, o + nz);
                  }
                  starts.push(m.i.length);
                }
                const g = m.upload(gl);
                g.xs = xs;
                g.at = starts;
                return g;
              },
          even = (n, c, from) => Array.from({length: n + 1}, (_, i) => from + i * c),
          flat = (x, z) => [[x, 0, z], [0, 1, 0]];
    this.near = lay(even(280, W.cell, 0), even(252, W.cell, W.z0 + W.cell * 2), flat, null, 14);
    tell(.68);
    await rest();
    this.mid = lay(even(381, W.cell * 4, 0), even(63, W.cell * 4, W.z0 + W.cell * 2), flat);
    tell(.76);
    await rest();
    // things
    const b = bodyModel();
    this.shell = b.solid.upload(gl);
    this.panes = b.glass.upload(gl);
    this.cabin = cabinModel().upload(gl);
    this.helm = helmModel().upload(gl);
    this.tyre = tyreModel().upload(gl);
    this.rim = rimModel().upload(gl);
    this.axle = axleModel().upload(gl);
    this.shock = shockModel().upload(gl);
    this.coil = coilModel().upload(gl);
    this.link = unitRod(0x2b2e32, .0036).upload(gl);
    this.shaft = unitRod(0x8b9095, .0042, .95).upload(gl);
    tell(.82);
    await rest();
    this.cargo = {};
    for (const [n, m] of Object.entries(cargoModels())) this.cargo[n] = m.upload(gl);
    tell(.88);
    await rest();
    this.plant();
    this.open();
    this.quad = sheetModel(1, 1).upload(gl, new Float32Array(12));
    this.bits = new Float32Array(700 * 12);
    this.rope = this.ropeBuffer();
    this.blockData = new Float32Array(BLOCKS * 16);
    this.blocks =
        texture(gl, BLOCKS, 4, {internal: gl.RGBA32F, format: gl.RGBA, type: gl.FLOAT, filter: gl.NEAREST});
    // still water
    this.wave = {
      n: 128,
      a: new Float32Array(128 * 128),
      b: new Float32Array(128 * 128),
      pool: null,
      tex: texture(
          gl, 128, 128,
          {internal: gl.R16F, format: gl.RED, type: gl.FLOAT, data: new Float32Array(128 * 128)})
    };
    const S = this.shadowSize = 2048;
    this.shadow = texture(
        gl, S, S, {internal: gl.DEPTH_COMPONENT24, format: gl.DEPTH_COMPONENT, type: gl.UNSIGNED_INT});
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_FUNC, gl.LEQUAL);
    this.shadowTo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowTo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, this.shadow, 0);
    gl.drawBuffers([gl.NONE]);
    this.spans = [0, 1].map(() => {
      const tex = texture(
                gl, S / 8, S / 8,
                {internal: gl.RGBA8, format: gl.RGBA, type: gl.UNSIGNED_BYTE, filter: gl.NEAREST}),
            fb = gl.createFramebuffer();
      gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
      return {tex, fb};
    });
    this.rings = this.target(512, 512, {mips: true, wrap: gl.REPEAT});
    gl.bindTexture(gl.TEXTURE_2D, this.rings.tex);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAX_LOD, 2);
    this.bare = gl.createSampler();
    gl.samplerParameteri(this.bare, gl.TEXTURE_COMPARE_MODE, gl.NONE);
    for (const k of ['MIN', 'MAG']) gl.samplerParameteri(this.bare, gl[`TEXTURE_${k}_FILTER`], gl.NEAREST);
    this.resize();
    tell(.95);
    await rest();
  }

  sharpen() {
    const gl = this.gl, e = gl.getExtension('EXT_texture_filter_anisotropic');
    if (e)
      gl.texParameterf(
          gl.TEXTURE_2D, e.TEXTURE_MAX_ANISOTROPY_EXT,
          Math.min(8, gl.getParameter(e.MAX_TEXTURE_MAX_ANISOTROPY_EXT)));
  }

  /**
   * Shapes of which there are many: trees, stones, plants, leaves. Which of them stand where, the plots say.
   */
  plant() {
    const gl = this.gl, wide = (d, o) => Math.max(d[o + 4], d[o + 6]), none = new Float32Array(0),
          leaf = this.fallen = new Leaves(this.world);
    this.far = new Map();
    this.fixed = new Map();
    this.trunksCast = [0, 1].map(i => trunkModel(i * 7 + 2, 24, 14).upload(gl, new Float32Array(12)));
    this.rocksCast = [0, 1, 2].map(i => rockModel(20 + i, 14).upload(gl, new Float32Array(12)));
    this.ground_ = sheetModel(4, 3).upload(gl, leaf.data);
    {
      const g = this.groundFar = sheetModel(2, 1).upload(gl);
      g.inst = this.ground_.inst;
      gl.bindVertexArray(g.vao);
      for (let i = 4; i < 7; i++) {
        gl.enableVertexAttribArray(i);
        gl.vertexAttribDivisor(i, 1);
      }
      gl.bindVertexArray(null);
    }
    this.trunks = [0, 1].map(
        i => new Herd(
            gl,
            [
              trunkModel(i * 7 + 2, 48, 36, 9), trunkModel(i * 7 + 2, 24, 17, 9),
              trunkModel(i * 7 + 2, 10, 7, 9)
            ],
            none, wide, [.035, .011]));
    this.rocks = [0, 1, 2].map(
        i => new Herd(
            gl, [rockModel(20 + i), rockModel(20 + i, 14), rockModel(20 + i, 6), rockModel(20 + i, 4)], none,
            wide, [.040, .012, .006]));
    this.tall = new Herd(
        gl, [sheetModel(7, 2), sheetModel(4, 1), sheetModel(2, 1)], none, (d, o) => d[o + 3], [.055, .016],
        true);
  }

  /** Another trail, or another place on it: everything that stood is cleared away. */
  open() {
    for (const c of [...this.far.keys()]) this.drop(c);
    for (const c of [...this.fixed.keys()]) this.unfix(c);
    this.world.plots.forEach(p => this.adopt(p));
    this.wave && (this.wave.pool = null);
    this.fallen.open();
    this.reach();
  }

  /** The world has moved on by a plot. */
  follow(p) {
    this.unfix(p.c - 3);
    this.adopt(p);
    this.fallen.follow();
    this.reach();
  }

  /** Sends what is new about a plot: it takes the place of the one three before it. */
  adopt(p) {
    const gl = this.gl, x = this.world.slot(p.c) * PLOT.w;
    gl.activeTexture(gl.TEXTURE15);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    for (const [t, f, y, d] of [
             [this.sky, gl.RED, gl.UNSIGNED_BYTE, p.sky], [this.place, gl.RGBA, gl.UNSIGNED_BYTE, p.place],
             [this.solid, gl.RED, gl.FLOAT, p.solid]]) {
      gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texSubImage2D(gl.TEXTURE_2D, 0, x, 0, PLOT.w, PLOT.d, f, y, d);
    }
    const m = fixedModel(p.c);
    if (m) this.fixed.set(p.c, m.upload(gl));
  }

  unfix(c) {
    const g = this.fixed.get(c);
    if (g) {
      this.scrap(g);
      this.fixed.delete(c);
    }
  }

  drop(c) {
    this.scrap(this.far.get(c));
    this.far.delete(c);
  }

  scrap(g) {
    const gl = this.gl;
    gl.deleteVertexArray(g.vao);
    gl.deleteBuffer(g.vb);
    gl.deleteBuffer(g.ib);
  }

  /**
   * Has as much land, wood and plants standing before and behind the truck as can be seen, and asks the
   * other cores for what is missing.
   */
  reach() {
    const gl = this.gl, W = this.world, lo = W.c - 1 - Math.ceil(this.deep),
          hi = W.c + 1 + Math.ceil(FAR.all * this.deep / PLOT.long);
    let news = false;
    for (const c of [...this.far.keys()])
      if (c < lo || c > hi) {
        this.drop(c);
        news = true;
      }
    for (let k = 0; k <= hi - lo; k++) {
      const c = W.c + (k <= hi - W.c ? k : hi - W.c - k);
      if (this.far.has(c)) continue;
      const p = this.crew.ask('layFar', W.seed, c);
      if (!p) continue;
      news = true;
      const g = {...p, vao: gl.createVertexArray(), vb: gl.createBuffer(), ib: gl.createBuffer()};
      gl.bindVertexArray(g.vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, g.vb);
      gl.bufferData(gl.ARRAY_BUFFER, p.v, gl.STATIC_DRAW);
      for (const i of [0, 1]) {
        gl.enableVertexAttribArray(i);
        gl.vertexAttribPointer(i, 3, gl.FLOAT, false, 24, i * 12);
      }
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, g.ib);
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, p.i, gl.STATIC_DRAW);
      gl.bindVertexArray(null);
      g.v = g.i = null;
      this.far.set(c, g);
    }
    this.crew.forget(
        e =>
            (e.seed !== W.seed        ? e.seed === this.crew.after :
                 e.name === 'layPlot' ? e.c > W.c + 2 :
                                        e.c >= lo && e.c <= hi && !this.far.has(e.c)));
    if (!news) return;
    const all = [...this.far.values()].sort((a, b) => a.c - b.c),
          small =
              all.filter(p => p.c >= W.c - 1 && p.c <= W.c + 2 + Math.ceil(FAR.near * this.deep / PLOT.long)),
          close = all.filter(p => p.c >= W.c - 1 && p.c <= W.c + 3);
    this.trunks.forEach((h, i) => h.set(join(all.map(p => p.trunk[i]))));
    this.rocks.forEach((h, i) => h.set(join(small.map(p => p.rocks[i]))));
    this.tall.set(join(small.map(p => p.tall)));
    this.trunksCast.forEach((g, i) => this.row(g, join(close.map(p => p.trunk[i]))));
    this.rocksCast.forEach((g, i) => this.row(g, join(close.map(p => p.rocks[i]))));
    const xs = all.map(p => p.x0);
    this.edge = [Math.min(...xs), Math.max(...xs) + PLOT.long];
    this.saw = null;
  }

  /** Copies of a mesh in order along the trail, so that only the stretch a picture needs is drawn. */
  row(g, d) {
    const n = d.length / 12, o = Array.from({length: n}, (_, i) => i).sort((a, b) => d[a * 12] - d[b * 12]),
          t = new Float32Array(d.length);
    o.forEach((i, k) => t.set(d.subarray(i * 12, i * 12 + 12), k * 12));
    attachInstances(this.gl, g, t);
    g.x = Float32Array.from(o, i => d[i * 12]);
  }

  stretch(g, x0, x1) {
    const X = g.x, find = x => {
      let a = 0, b = X.length;
      while (a < b) {
        const m = a + b >> 1;
        if (X[m] < x)
          a = m + 1;
        else
          b = m;
      }
      return a;
    }, a = find(x0);
    drawSome(this.gl, g, a, find(x1) - a);
  }

  ropeBuffer() {
    const gl = this.gl,
          g = {vao: gl.createVertexArray(), vb: gl.createBuffer(), ib: gl.createBuffer(), count: 0, many: 0};
    gl.bindVertexArray(g.vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, g.vb);
    [[3, 0], [3, 12], [3, 24], [4, 36]].forEach(([n, o], i) => {
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i, n, gl.FLOAT, false, 52, o);
    });
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, g.ib);
    gl.bindVertexArray(null);
    return g;
  }

  /** Straps and the aerial change shape every picture, so they are made anew. Model coordinates. */
  weave() {
    const gl = this.gl, T = this.truck, m = new Mesh();
    m.ink(0xd8541c, .8, 0, KIND.cloth);
    for (const r of T.ropes) {
      const p = r.line.map(q => [q[0], q[1]]);
      if (p.length < 2) continue;
      const wide = .0042, thick = .0007, L = p.length;
      const nrm = i => {
        const a = p[Math.max(0, i - 1)], b = p[Math.min(L - 1, i + 1)], dz = b[0] - a[0], dy = b[1] - a[1],
              l = Math.hypot(dz, dy) || 1;
        return [-dy / l, dz / l];
      };
      const slack = clamp(1 - r.pull / .5) * .004;
      let was = null;
      const pts = [];
      for (let i = 0; i < L; i++) {
        pts.push([p[i], nrm(i)]);
        if (i < L - 1) {
          const a = nrm(i), b = nrm(i + 1), n = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2];
          pts.push(
              [[(p[i][0] + p[i + 1][0]) / 2 + n[0] * slack, (p[i][1] + p[i + 1][1]) / 2 + n[1] * slack], n]);
        }
      }
      for (const [q, n] of pts) {
        const N = [0, n[1], n[0]], id = [
          -wide, wide
        ].map(w => m.put([r.x + w, q[1] + n[1] * (thick + .0004), q[0] + n[0] * (thick + .0004)], N));
        if (was) m.quad(was[0], was[1], id[1], id[0]);
        was = id;
      }
    }
    m.ink(0x141414, .5);
    const h = T.whip, base = [-.196, .160, -.081], w = [];
    for (let i = 0; i <= 14; i++) {
      const t = i / 14;
      w.push([base[0] - .02 * t + h.x * t * t, base[1] + .30 * t, base[2] + h.z * t * t]);
    }
    m.tube(w, t => .0017 - .0005 * t, 6);
    m.ink(0xc4281b, .6).ball(w[14], .0026, .0026, .0026, 8);
    gl.bindVertexArray(null);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.rope.vb);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(m.v), gl.STREAM_DRAW);
    gl.bindVertexArray(this.rope.vao);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint32Array(m.i), gl.STREAM_DRAW);
    gl.bindVertexArray(null);
    this.rope.count = m.i.length;
  }

  target(w, h, o) {
    const gl = this.gl,
          tex = texture(gl, w, h, {internal: gl.RGBA16F, format: gl.RGBA, type: gl.HALF_FLOAT, ...o}),
          fb = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0);
    return {tex, fb, w, h};
  }

  resize() {
    const gl = this.gl, dpr = Math.min(devicePixelRatio || 1, 2),
          w = Math.max(320, Math.round(innerWidth * dpr * this.scale)),
          h = Math.max(240, Math.round(innerHeight * dpr * this.scale));
    if (this.size && this.size[0] === w && this.size[1] === h) return;
    const old = this.t;
    if (old) {
      for (const k of Object.values(old).flat()) {
        if (k.tex) gl.deleteTexture(k.tex);
        if (k.fb) gl.deleteFramebuffer(k.fb);
        if (k.rb) gl.deleteRenderbuffer(k.rb);
      }
    }
    this.canvas.width = w;
    this.canvas.height = h;
    this.size = [w, h];
    const n = Math.min(4, gl.getParameter(gl.MAX_SAMPLES)), t = this.t = {};
    const rb = (f, at, fb) => {
      const b = gl.createRenderbuffer();
      gl.bindRenderbuffer(gl.RENDERBUFFER, b);
      gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, f, w, h);
      gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, at, gl.RENDERBUFFER, b);
      return {rb: b};
    };
    const ms = gl.createFramebuffer();
    t.ms = {fb: ms};
    t.msc = rb(this.slim ? gl.R11F_G11F_B10F : gl.RGBA16F, gl.COLOR_ATTACHMENT0, ms);
    t.msd = rb(gl.DEPTH24_STENCIL8, gl.DEPTH_STENCIL_ATTACHMENT, ms);
    t.full = this.target(w, h, this.slim ? {internal: gl.R11F_G11F_B10F, format: gl.RGB} : {});
    t.z = {
      tex: texture(gl, w, h, {
        internal: gl.DEPTH24_STENCIL8,
        format: gl.DEPTH_STENCIL,
        type: gl.UNSIGNED_INT_24_8,
        filter: gl.NEAREST
      })
    };
    gl.bindFramebuffer(gl.FRAMEBUFFER, t.full.fb);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.TEXTURE_2D, t.z.tex, 0);
    const a = w >> 1, b = h >> 1;
    {
      const tex = texture(gl, a, b, {
        internal: gl.DEPTH24_STENCIL8,
        format: gl.DEPTH_STENCIL,
        type: gl.UNSIGNED_INT_24_8,
        filter: gl.NEAREST
      }),
            fb = gl.createFramebuffer();
      gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.TEXTURE_2D, tex, 0);
      gl.drawBuffers([gl.NONE]);
      gl.readBuffer(gl.NONE);
      t.zh = {tex, fb, w: a, h: b};
    }
    t.aux = this.target(a, b);
    t.soft = this.target(a, b);
    t.lens = this.target(a, b);
    t.fill = this.target(a, b);
    t.pre = this.target(a, b);
    {
      const c = Math.ceil(a / 8), d = Math.ceil(b / 8);
      t.tile = this.target(c, d);
      t.wide = this.target(c, d);
    }
    t.mirror = this.target(a, b, {mips: true});
    {
      const d = gl.createRenderbuffer();
      gl.bindRenderbuffer(gl.RENDERBUFFER, d);
      gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, a, b);
      gl.bindFramebuffer(gl.FRAMEBUFFER, t.mirror.fb);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, d);
      t.md = {rb: d};
    }
    t.glow = [];
    let gw = a, gh = b;
    for (let i = 0; i < 6; i++) {
      gw = Math.max(2, gw >> 1);
      gh = Math.max(2, gh >> 1);
      t.glow.push(this.target(gw, gh));
    }
  }

  /**
   * Sends what wheels and weather have changed, and has the card work out again what lies on the soil: only
   * where wheels went, or everywhere if the weather is at work.
   */
  /** Sends the prints that are new, or worn, or gone. */
  sendPrints() {
    const gl = this.gl, W = this.world, o = this.inkData;
    if (!W.inked.length) return;
    gl.activeTexture(gl.TEXTURE15);
    gl.bindTexture(gl.TEXTURE_2D, this.prints);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    for (const [x, y, w, d] of W.inked)
      for (let a = x; a < x + w; a += PRINT.page) {
        const n = Math.min(PRINT.page, x + w - a);
        let k = 0;
        for (let j = y; j < y + d; j++)
          for (let q = j * PRINT.w + a, e = q + n; q < e; q++) o[k++] = W.print[q] * PRINT.unit;
        gl.texSubImage2D(gl.TEXTURE_2D, 0, a, y, n, d, gl.RED, gl.FLOAT, o);
      }
    W.inked.length = 0;
  }

  sendGround(sky) {
    const gl = this.gl, W = this.world;
    if (!W.dirty.length && !W.stirred) return;
    gl.activeTexture(gl.TEXTURE15);
    gl.bindTexture(gl.TEXTURE_2D, this.ground);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    const ring = this.ring, new_ = [];
    for (const [I, j0, wide, d] of W.dirty)
      for (let a = I; a < I + wide;) {  // cut where the picture goes round
        const x = (a + ring) % W.w, w = Math.min(I + wide - a, W.w - x), o = this.pack;
        let k = 0;
        for (let j = j0; j < j0 + d; j++)
          for (let i = a; i < a + w; i++) {
            const q = j * W.w + i;
            o[k++] = W.soil[q];
            o[k++] = W.mud[q];
            o[k++] = W.pack[q];
            o[k++] = W.track[q];
          }
        gl.texSubImage2D(gl.TEXTURE_2D, 0, x, j0, w, d, gl.RGBA, gl.FLOAT, o);
        new_.push([x, j0, w, d]);
        a += w;
      }
    W.dirty.length = 0;
    if (W.stirred) {
      W.stirred = false;
      new_.length = 0;
      new_.push([0, 0, W.w, W.d]);
      const k = this.kindData;
      for (let o = 0; o < KINDS * KINDS; o++) {
        k[o * 4] = sky.snow[o];
        k[o * 4 + 1] = sky.damp[o];
        k[o * 4 + 2] = sky.slush[o];
        k[o * 4 + 3] = sky.loft[o];
      }
      gl.bindTexture(gl.TEXTURE_2D, this.kinds);
      gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, KINDS, KINDS, gl.RGBA, gl.FLOAT, k);
      gl.bindTexture(gl.TEXTURE_2D, this.heights);
      gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 256, 1, gl.RED, gl.FLOAT, W.levels);
    }
    [[1, this.ground], [8, this.place], [9, this.heights], [14, this.kinds]].forEach(([i, t]) => {
      gl.activeTexture(gl.TEXTURE0 + i);
      gl.bindTexture(gl.TEXTURE_2D, t);
    });
    gl.activeTexture(gl.TEXTURE15);
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.skin.fb);
    gl.viewport(0, 0, W.w, W.d);
    gl.enable(gl.SCISSOR_TEST);
    this.use('skin', {
      uGround: 1,
      uPlace: 8,
      uLevels: 9,
      uKinds: 14,
      uGrid: [W.x0, W.z0, W.w, W.d],
      uRing: ring,
      uCell: W.cell,
      uPool: W.pools.flatMap(p => [...p.x, ...p.across]),
      uLevel: W.pools.map(p => p.level + W.rise * p.rises),
      uSkim: W.skim,
      uIce: W.ice
    });
    gl.bindVertexArray(this.none);
    for (const q of new_) {
      gl.scissor(...q);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
    }
    gl.disable(gl.SCISSOR_TEST);
  }

  get ring() {
    return this.world.slot(this.world.c) * PLOT.w;
  }

  /** Tells the card which leaves have gone or come, and how every block of the four tyres stands. */
  sendLeaves() {
    const gl = this.gl, L = this.fallen, c = L.changed;
    if (L.all) {
      L.all = false;
      c.length = 0;
      gl.bindBuffer(gl.ARRAY_BUFFER, this.ground_.inst);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, L.data, 0, L.n * 12);
    }
    if (c.length) {
      gl.bindBuffer(gl.ARRAY_BUFFER, this.ground_.inst);
      if (c.length > 700)
        gl.bufferSubData(gl.ARRAY_BUFFER, 0, L.data, 0, L.n * 12);
      else
        for (const i of new Set(c)) gl.bufferSubData(gl.ARRAY_BUFFER, i * 48, L.data, i * 12, 12);
      gl.bindBuffer(gl.ARRAY_BUFFER, null);
      c.length = 0;
    }
    this.ground_.many = L.n;
    const d = this.blockData;
    this.truck.wheels.forEach((w, k) => {
      const t = w.tyre;
      for (let b = 0; b < BLOCKS; b++) {
        const o = (k * BLOCKS + b) * 4;
        d[o] = t.deep[b];
        d[o + 1] = t.along[b];
        d[o + 2] = t.aside[b];
        d[o + 3] = t.clay[b];
      }
    });
    gl.activeTexture(gl.TEXTURE16);
    gl.bindTexture(gl.TEXTURE_2D, this.blocks);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, BLOCKS, 4, gl.RGBA, gl.FLOAT, d);
    gl.activeTexture(gl.TEXTURE15);
  }

  /** Waves on the pool the truck is nearest to. */
  waves(dt) {
    const W = this.world, T = this.truck, v = this.wave, n = v.n, x = T.body.p[0];
    let pool = null, best = 1.6;
    for (const p of W.pools) {
      const d = Math.max(p.x[0] - x, x - p.x[1], 0);
      if (d < best) {
        best = d;
        pool = p;
      }
    }
    if (pool !== v.pool) {
      v.pool = pool;
      v.a.fill(0);
      v.b.fill(0);
    }
    if (!pool) return;
    const X = pool.x[1] - pool.x[0], Z = pool.z[1] - pool.z[0], level = pool.level + W.rise * pool.rises;
    const calm = W.ice > .5;
    const poke = (px, pz, s, r) => {
      const u = (px - pool.x[0]) / X * n, w = (pz - pool.z[0]) / Z * n, ru = r / X * n, rw = r / Z * n;
      for (let j = Math.max(1, w - rw | 0); j <= Math.min(n - 2, w + rw); j++)
        for (let i = Math.max(1, u - ru | 0); i <= Math.min(n - 2, u + ru); i++) {
          const q = ((i - u) / ru) ** 2 + ((j - w) / rw) ** 2;
          if (q < 1) v.a[j * n + i] += s * (1 - q);
        }
    };
    if (!calm)
      for (const it of T.items)
        if (it.wet && Math.abs(it.p[1] - level) < it.rad) {
          poke(
              it.p[0], it.p[2], clamp(-it.v[1] * .02 + Math.hypot(it.v[0], it.v[2]) * .004, -.002, .002),
              it.rad);
          it.wet = 0;
        }
    if (!calm)
      for (const w of T.wheels) {
        const under = level - (w.c[1] - RIG.wheelR);
        if (under > .002 && under < .12) {
          const s = Math.hypot(T.body.v[0], T.body.v[2]) + Math.abs(w.slip) * .3;
          poke(w.c[0] + w.f[0] * .04, w.c[2] + w.f[2] * .04, s * .0034, .045);
          poke(w.c[0] - w.f[0] * .05, w.c[2] - w.f[2] * .05, -s * .0030, .045);
        }
      }
    v.left = Math.min((v.left || 0) + dt, .05);
    const kx = (.30 / 60 / (X / n)) ** 2, kz = (.30 / 60 / (Z / n)) ** 2;
    while (v.left > 1 / 60) {
      v.left -= 1 / 60;
      const {a, b} = v;
      for (let j = 1; j < n - 1; j++)
        for (let i = 1; i < n - 1; i++) {
          const o = j * n + i;
          b[o] = clamp(
              (2 * a[o] - b[o] + kx * (a[o - 1] + a[o + 1] - 2 * a[o]) +
               kz * (a[o - n] + a[o + n] - 2 * a[o])) *
                  .985,
              -.012, .012);
        }
      v.a = b;
      v.b = a;
    }
    const gl = this.gl;
    gl.bindTexture(gl.TEXTURE_2D, v.tex);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, n, n, gl.RED, gl.FLOAT, v.a);
  }

  use(name, more) {
    const gl = this.gl, p = this.programs[name];
    gl.useProgram(p.p);
    setAll(gl, p, this.common);
    if (more) setAll(gl, p, more);
    return p;
  }

  modelMatrix() {
    const b = this.truck.body, R = b.R, c = RIG.cg,
          p = [0, 1, 2].map(a => b.p[a] - R[a] * c[0] - R[a + 3] * c[1] - R[a + 6] * c[2]);
    return mat.basis(R.slice(0, 3), R.slice(3, 6), R.slice(6, 9), p);
  }

  /** Everything that belongs to the truck, as [mesh, matrix, extras]. */
  parts() {
    const T = this.truck, M = this.modelMatrix(), out = [], s = this.state,
          body = {uDirt: [s.mud, s.wet, s.snow, 0], uShell: 1}, bare = {uDirt: [.5, s.wet, 0, 0], uShell: 0};
    {
      const a = -T.steer * 4, c = Math.cos(a), n = Math.sin(a), Y = vec.norm([.40, .92, 0]),
            Z = vec.norm([-.92, .40, 0]), X = vec.cross(Y, Z),
            dry = {uDirt: [0, 0, 0, 0], uShell: 0, inside: true};
      out.push([this.cabin, M, dry], [
        this.helm,
        mat.mul(
            M,
            mat.basis(
                vec.mad(vec.mul(X, c), Y, n), vec.mad(vec.mul(Y, c), X, -n), Z, [.0375, .1645, -.0345])),
        dry
      ]);
    }
    out.push([this.shell, M, body], [this.rope, M, {uDirt: [0, s.wet, s.snow * .7, 0], uShell: 0}]);
    const stretch = (g, a, b, w = 1) => {
      const y = vec.sub(b, a), z = vec.norm(vec.cross(Math.abs(y[1]) < .02 ? [0, 1, 0] : [1, 0, 0], y)),
            x = vec.norm(vec.cross(y, z));
      out.push([g, mat.mul(M, mat.basis(vec.mul(x, w), y, vec.mul(z, w), a)), bare]);
    };
    T.wheels.forEach((w, i) => {
      const [f, a] = [w.f, w.a], u = vec.cross(a, f), c = Math.cos(w.roll - T.nod),
                n = Math.sin(w.roll - T.nod), k = w.side;
      const X = [0, 1, 2].map(q => k * (f[q] * c - u[q] * n)), Y = [0, 1, 2].map(q => f[q] * n + u[q] * c),
            Z = vec.mul(a, k);
      const m = mat.basis(X, Y, Z, w.c), level = this.world.waterAt(w.c[0], w.c[2]),
            ice = this.world.frozen > .55 ? level : -9;
      const d = {
        uDirt: [w.dirt, Math.max(s.wet, clamp(w.wet * 2), w.damp * .6, w.soak || 0), 0, w.white],
        uShell: 0
      };
      out.push(
          [this.tyre, m, {...d, uSoft: 1, uOut: Z, uIceY: ice, uTyre: i, uFwd: f, uAxle: a}],
          [this.rim, m, {...d, uDirt: [w.dirt * .6, d.uDirt[1], 0, 0]}]);
    });
    {
      const m = mat.basis([0, 0, 1], [0, 1, 0], [-1, 0, 0], [-.2465, .150, 0]), k = mat.mul(M, m);
      out.push(
          [this.tyre, k, {uDirt: [s.mud * .45, s.wet, 0, 0], uShell: 0, uOut: [0, 0, 0]}],
          [this.rim, k, {uDirt: [s.mud * .4, s.wet, 0, 0], uShell: 0}]);
    }
    for (const front of [1, 0]) {
      const [L, R] = T.wheels.filter(w => w.front === front), k = front ? 1 : -1,
                z = vec.norm(vec.sub(R.c, L.c)), x0 = [M[0], M[1], M[2]], y = vec.norm(vec.cross(z, x0)),
                x = vec.cross(y, z), mid = vec.mul(vec.add(L.c, R.c), .5);
      out.push([this.axle, mat.basis(x, y, z, mid), bare]);
      for (const w of [L, R]) {
        const h = RIG.hub + w.s, X = w.fore, Z = w.out, low = [k * .128 + X, h + .004, w.side * .060 + Z],
              top = [k * .104, .148, w.side * .050];
        stretch(this.shock, low, top);
        stretch(this.coil, low, top);
        stretch(this.link, [k * .140 + X, h - .006, w.side * .048 + Z], [k * .050, .078, w.side * .030]);
        stretch(this.link, [k * .142 + X, h + .014, w.side * .026 + Z], [k * .070, .090, w.side * .034]);
      }
      const X = (L.fore + R.fore) / 2, Z = (L.out + R.out) / 2;
      stretch(
          this.shaft, [k * .132 + X, RIG.hub + (L.s + R.s) / 2 + .001, .014 + Z],
          [k * .035 + .02, .082, .008]);
      if (front) {
        const h = RIG.hub + (L.s + R.s) / 2, t = T.steer * .03;
        stretch(this.link, [.172 + X, h + .004, -.070 + t + Z], [.172 + X, h + .004, .070 + t + Z], .7);
      }
    }
    for (const it of T.near) {
      const R = it.R;
      out.push([
        this.cargo[it.name], mat.basis(R.slice(0, 3), R.slice(3, 6), R.slice(6, 9), it.p), {
          uDirt: [it.gone ? .3 : 0, s.wet, s.snow * .9, 0],
          uShell: it.name.length < 8 && it.name[0] === 'c' ? -1 : 0
        }
      ]);
    }
    return out;
  }

  /**
   * Finds the trees, stones and plants in view. The answer is kept until the eye has moved or turned a
   * little: what is picked has that much to spare.
   */
  choose(cam, V) {
    const e = cam.eye, l = Math.hypot(V[2], V[10]) || 1, fx = -V[2] / l, fz = -V[10] / l,
          I = this.common.uInvVP, k = this.deep, was = this.saw;
    let t = 0;
    for (const u of [-1, 1])
      for (const v of [-1, 1]) {
        const q = [0, 1, 2, 3].map(n => I[n] * u + I[n + 4] * v + I[n + 8] + I[n + 12]),
              a = q[0] / q[3] - e[0], b = q[2] / q[3] - e[2], on = a * fx + b * fz;
        t = on > .02 * Math.hypot(a, b) ? Math.max(t, Math.abs(b * fx - a * fz) / on) : 60;
      }
    t = Math.min(t, 60);
    if (was && was.k === k && Math.hypot(was.x - e[0], was.z - e[2]) < .15 &&
        was.fx * fx + was.fz * fz > .9998 && Math.abs(was.t - t) < .02)
      return;
    const see = this.saw = {x: e[0], z: e[2], fx, fz, t, k}, wide = {...see, t: t * 1.05 + .06},
          all = [-1e9, 1e9];
    for (const h of this.trunks) h.pick(wide, FAR.all * k, all);
    for (const h of [...this.rocks, this.tall]) h.pick(wide, FAR.near * k, all);
  }

  things(parts, common) {
    const gl = this.gl;
    this.use('thing+', {...common, uDirt: [0, 0, 0, 0], uShell: 0, uSoft: 0, uWild: 1});
    for (const h of this.rocks) h.draw(common ? 2 : 9);
    for (const h of this.trunks) h.draw();  // the mirror leaves out the small stones far off

    const p = this.use('thing', {
      ...common,
      uModel: mat.identity(),
      uDirt: [0, 0, 0, 0],
      uShell: 0,
      uSoft: 0,
      uWild: 1,
      uIceY: -9,
      uTyre: -1
    });
    for (const g of this.fixed.values()) draw(gl, g);
    setAll(gl, p, {uWild: 0});
    for (const [g, m, more] of parts) {
      if (common && more.inside) continue;
      setAll(gl, p, {uModel: m, uSoft: 0, ...more});
      draw(gl, g);
    }
  }

  render(dt, cam, sky, fx) {
    const gl = this.gl, W = this.world, T = this.truck;
    if (gl.isContextLost()) return;
    this.time += dt;
    this.resize();
    const t = this.t;
    this.sendGround(sky);
    this.sendPrints();
    this.sendLeaves();
    this.weave();
    this.waves(dt);
    const [w, h] = this.size;
    // ease the light
    const L = this.look, to = LOOKS[sky.kind], e = fx.jump ? 1 : 1 - Math.exp(-dt / 2.4);
    for (const k in L) L[k] = Array.isArray(L[k]) ? vec.mix(L[k], to[k], e) : lerp(L[k], to[k], e);
    const aspect = w / h, near = .06, far = FAR.all * this.deep, tall = aspect < 1 ? cam.fov * 1.35 : cam.fov,
          P = mat.perspective(tall, aspect, near, far), V = mat.look(cam.eye, cam.at), VP = mat.mul(P, V),
          sun = SUN, M = this.modelMatrix();
    // the lens, as on a camera with a film 36 mm wide: how long it is follows from the angle of view, how
    // much it smears from that, from its opening and from how near the truck is
    const focus = cam.focus, long = Math.max(24, 18 / Math.tan(tall / 2) * Math.min(1, h / w)) / 1000,
          iris = long / this.stop, lens = {
            uLens: [
              focus, iris * long / (focus - long) / .036 * Math.max(w, h) / 4,
              Math.min(18, Math.max(w, h) / 80), cam.hold
            ],
            uDeep: 1 / (1 + .3 * (this.deep - 1))
          },
          mid = [T.body.p[0] + .35, T.body.p[1], T.body.p[2]], R = 1.55, texel = 2 * R / this.shadowSize,
          SV = mat.look(vec.mad([0, 0, 0], sun, 4), [0, 0, 0]);
    {
      const q = mat.apply(SV, mid),
            s = [Math.round(q[0] / texel) * texel, Math.round(q[1] / texel) * texel, q[2]];
      SV[12] -= s[0];
      SV[13] -= s[1];
      SV[14] -= s[2] + 4;
    }
    const SP = mat.mul(mat.ortho(R, R, .5, 9), SV),
          bias = new Float32Array([.5, 0, 0, 0, 0, .5, 0, 0, 0, 0, .5, 0, .5, .5, .5, 1]);
    const right = [V[0], V[4], V[8]], up = [V[1], V[5], V[9]], px = 2 * Math.tan(tall / 2) / h, lamp = L.lamp,
          beam = fx.lamps,  // the headlights go by the slider; all other lamps do not
        flick = .85 + .15 * Math.sin(this.time * 11) * Math.sin(this.time * 7.3 + 1),
          lantern = T.items.find(i => i.name === 'lantern');
    this.state = {mud: fx.mud, wet: fx.wet, snow: fx.snow};
    const things = new Float32Array(32);
    T.near.forEach((it, i) => {
      if (it.gone) things.set([...it.p, it.rad * 1.1], i * 4);
    });
    const pools = W.pools.flatMap(p => [...p.x, ...p.across]),
          levels = W.pools.map(p => p.level + W.rise * p.rises);
    [[16, this.blocks], [0, this.noise], [1, this.ground], [2, this.solid], [3, this.shadow],
     [4, this.scans.litter[0]], [17, this.scans.litter[1]], [18, this.scans.earth[0]],
     [19, this.scans.earth[1]], [20, this.scans.rock[0]], [21, this.scans.rock[1]], [22, this.scans.bark[0]],
     [23, this.scans.bark[1]], [24, this.sky], [5, this.leaves], [6, this.wave.tex], [13, this.skin.tex],
     [14, this.kinds], [25, this.prints]]
        .forEach(([i, x]) => {
          gl.activeTexture(gl.TEXTURE0 + i);
          gl.bindTexture(gl.TEXTURE_2D, x);
        });
    gl.activeTexture(gl.TEXTURE15);
    // the mirror is drawn for one height of water: the pool that is near, or else the nearest puddle. The
    // others borrow that picture, moved up or down a little
    const pool = this.wave.pool;
    let plane = pool ? pool.level + W.rise * pool.rises : -9;
    if (!pool) {
      let best = 1.6;
      W.ponds.forEach(p => {
        if (p.depth < .0006) return;
        const d = Math.hypot(p.x - T.body.p[0] - .2, p.z - T.body.p[2]) - Math.sqrt(p.size) * W.cell * .5;
        if (d < best) {
          best = d;
          plane = W.levels[p.id];
        }
      });
    }
    const feet = T.wheels.flatMap(
        q =>
            [q.c[0], q.c[2],
             q.wet > .02 ? clamp(Math.hypot(T.body.v[0], T.body.v[2]) + q.slip * .3) * .16 : 0, 0]);
    this.common = {
      uEye: cam.eye,
      uTime: this.time % 1000,
      uSun: sun,
      uSunCol: L.sun,
      uSkyTop: L.top,
      uSkyLow: L.low,
      uWood: L.wood,
      uFloor: vec.mix(L.floor, vec.mul(L.low, .55), sky.cover * .8),
      uFogCol: L.fog,
      uBeams: sky.now.night * beam,
      uHalo: [.125, .105, .072],
      uFog: L.haze / this.deep ** .6,
      uBeyond: (this.deep - 1) * 41,
      uRain: sky.now.rain,
      uSlush: sky.thaw,
      uIce: sky.ice,
      uSkim: sky.skim,
      uIceSnow: sky.glaze,
      uWind: sky.now.wind,
      uFlash: sky.flash,
      uNoise: 0,
      uGround: 1,
      uSolid: 2,
      uShadow: 3,
      uSpan: 26,
      uRings: 27,
      uLitter: 4,
      uLitterB: 17,
      uEarth: 18,
      uEarthB: 19,
      uRock: 20,
      uRockB: 21,
      uBark: 22,
      uBarkB: 23,
      uSky: 24,
      uLeaf: 5,
      uWave: 6,
      uMirror: 7,
      uSkin: 13,
      uKinds: 14,
      uBlocks: 16,
      uPrint: 25,
      uPrintAt: [TRAIL.back, TRAIL.left, W.printed ?? T.body.p[0], PRINT.reach],
      uBody: [T.body.p[0], T.body.p[2], T.body.R[0], T.body.R[2]],
      uPlane: [plane, 1 / (Math.tan(tall / 2) * vec.len(vec.sub(T.body.p, cam.eye)))],
      uTruckAt: T.body.p,
      uFeet: feet,
      uGrid: [W.x0, W.z0, W.w, W.d],
      uRing: this.ring,
      uBend: LINE.bend,
      uCell: W.cell,
      uShadowM: mat.mul(bias, SP),
      uVP: VP,
      uInvVP: mat.invert(VP),
      uTruckInv: mat.invert(M),
      uThings: things,
      uPool: pools,
      uLevel: levels,
      uLampA: mat.apply(M, [.235, .131, -.0605]),
      uLampB: mat.apply(M, [.235, .131, .0605]),
      uLampD: vec.norm(vec.mad([M[0], M[1], M[2]], [0, 1, 0], -.16)),
      uLamp: Math.max(lamp, .35) * 1.1 * beam,
      uBeam: (.12 + lamp * 1.5) * beam,
      uBrake: fx.brake,
      uBack: fx.back,
      uTailA: mat.apply(M, [-.232, .131, -.0640]),
      uTailB: mat.apply(M, [-.232, .131, .0640]),
      uTailD: vec.norm(vec.mad(vec.mul([M[0], M[1], M[2]], -1), [0, 1, 0], -.30)),
      uTail: [.014 * lamp + .040 * fx.brake, .24 * fx.back],
      uLantern: [...lantern.p, lamp * .018 * flick],
      uGlowI: .4 + lamp * 5 * flick,
      uRight: right,
      uUp: up,
      uSize: [w, h],
      uClip: [near, far],
      uIris: [focus, iris / 2]
    };
    {  // how far along the trail the picture reaches to either side: where the corners of what the eye sees
       // lie
      const I = this.common.uInvVP, e = cam.eye;
      let a = e[0], b = e[0];
      for (const u of [-1, 1])
        for (const v of [-1, 1]) {
          const q = [0, 1, 2, 3].map(k => I[k] * u + I[k + 4] * v + I[k + 8] + I[k + 12]), x = q[0] / q[3];
          a = Math.min(a, x);
          b = Math.max(b, x);
        }
      this.seen = [a - 1.2, b + 1.2];
    }
    this.choose(cam, V);
    const parts = this.parts();
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.disable(gl.BLEND);
    gl.disable(gl.CULL_FACE);

    // 1 shadows
    if (L.sun[0] >= .03) {  // without sun nothing asks for them
      gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowTo);
      gl.viewport(0, 0, this.shadowSize, this.shadowSize);
      gl.clear(gl.DEPTH_BUFFER_BIT);
      gl.enable(gl.POLYGON_OFFSET_FILL);
      gl.polygonOffset(1.5, 3);
      this.use('cast+', {uVP: SP});
      {
        const x = T.body.p[0] + .35;
        for (const r of this.rocksCast) this.stretch(r, x - 1.9, x + 1.9);
        for (const r of this.trunksCast) this.stretch(r, x - 2.4, x + 7);
      }
      {
        const p = this.use('cast', {uVP: SP, uModel: mat.identity()});
        for (const g of this.fixed.values()) draw(gl, g);
        for (const [g, m, more] of parts) {
          if (more.inside) continue;
          setAll(gl, p, {uModel: m});
          draw(gl, g);
        }
      }
      gl.disable(gl.POLYGON_OFFSET_FILL);
      gl.disable(gl.DEPTH_TEST);
      gl.viewport(0, 0, this.shadowSize / 8, this.shadowSize / 8);
      gl.bindVertexArray(this.none);
      gl.activeTexture(gl.TEXTURE15);
      this.spans.forEach((s, i) => {
        gl.bindFramebuffer(gl.FRAMEBUFFER, s.fb);
        gl.bindTexture(gl.TEXTURE_2D, i ? this.spans[0].tex : this.shadow);
        gl.bindSampler(15, i ? null : this.bare);
        this.use('span', {uA: 15, uWiden: i});
        gl.drawArrays(gl.TRIANGLES, 0, 3);
      });
      gl.activeTexture(gl.TEXTURE26);
      gl.bindTexture(gl.TEXTURE_2D, this.spans[1].tex);
      gl.activeTexture(gl.TEXTURE15);
      gl.enable(gl.DEPTH_TEST);
    }

    if (sky.now.rain > .001) {
      gl.disable(gl.DEPTH_TEST);
      gl.bindFramebuffer(gl.FRAMEBUFFER, this.rings.fb);
      gl.viewport(0, 0, 512, 512);
      this.use('drops');
      gl.bindVertexArray(this.none);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.activeTexture(gl.TEXTURE27);
      gl.bindTexture(gl.TEXTURE_2D, this.rings.tex);
      gl.generateMipmap(gl.TEXTURE_2D);
      gl.activeTexture(gl.TEXTURE15);
      gl.enable(gl.DEPTH_TEST);
    }
    // 2 what the water mirrors
    const mirrored = plane > -8;
    if (mirrored) {
      const y = plane, F = mat.identity();
      F[5] = -1;
      F[13] = 2 * y;
      const m = {
        uVP: mat.mul(VP, F),
        uInvVP: mat.invert(mat.mul(VP, F)),
        uEye: [cam.eye[0], 2 * y - cam.eye[1], cam.eye[2]]
      };
      gl.bindFramebuffer(gl.FRAMEBUFFER, t.mirror.fb);
      gl.viewport(0, 0, t.mirror.w, t.mirror.h);
      gl.clear(gl.DEPTH_BUFFER_BIT);
      gl.depthMask(false);
      this.use('back', m);
      gl.bindVertexArray(this.none);
      gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.depthMask(true);
      this.things(parts, m);
    }
    gl.activeTexture(gl.TEXTURE7);
    gl.bindTexture(gl.TEXTURE_2D, t.mirror.tex);
    if (mirrored) gl.generateMipmap(gl.TEXTURE_2D);
    gl.activeTexture(gl.TEXTURE15);

    // 3 the picture
    const c4 = W.cell * 4,
          sod0 = Math.round(
                     (clamp(T.body.p[0] - 1.35, W.x0 + W.cell * 2, W.x0 + W.w * W.cell - 280 * W.cell - .05) -
                      W.x0 - W.cell * 2) /
                     c4) *
            c4 +
        W.x0 + W.cell * 2;
    const sod = () => {
      const p = this.use('sod', {uShift: [sod0, 0]}), end = sod0 + 280 * W.cell;
      draw(gl, this.near);
      const m = W.x0 + W.cell * 2;
      setAll(gl, p, {uShift: [m, 0]});
      if (this.seen[0] < sod0) drawColumns(gl, this.mid, this.seen[0] - m, sod0 - .01 - m);
      if (this.seen[1] > end) drawColumns(gl, this.mid, end + .01 - m, this.seen[1] - m);
    };
    gl.colorMask(false, false, false, false);
    gl.activeTexture(gl.TEXTURE8);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.bindFramebuffer(gl.FRAMEBUFFER, t.full.fb);
    gl.viewport(0, 0, w, h);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    sod();
    gl.colorMask(true, true, true, true);
    gl.bindFramebuffer(gl.FRAMEBUFFER, t.ms.fb);
    gl.clear(gl.DEPTH_BUFFER_BIT | gl.STENCIL_BUFFER_BIT);
    this.things(parts);
    gl.enable(gl.STENCIL_TEST);
    gl.stencilOp(gl.KEEP, gl.KEEP, gl.REPLACE);
    gl.stencilFunc(gl.ALWAYS, 1, 255);
    gl.colorMask(false, false, false, false);
    sod();
    gl.colorMask(true, true, true, true);
    gl.stencilFunc(gl.ALWAYS, 0, 255);
    this.use('land', {});
    for (const g of this.far.values()) {
      if (g.x0 > this.seen[1] || g.x0 + PLOT.long < this.seen[0]) continue;
      const plain = Math.max(g.x0 - cam.eye[0], cam.eye[0] - g.x0 - PLOT.long) > 14;
      gl.bindVertexArray(g.vao);
      gl.drawElements(gl.TRIANGLES, plain ? g.plain : g.fine, gl.UNSIGNED_SHORT, plain ? g.fine * 2 : 0);
    }
    gl.stencilFunc(gl.EQUAL, 1, 255);
    gl.stencilOp(gl.KEEP, gl.KEEP, gl.KEEP);
    gl.disable(gl.DEPTH_TEST);
    gl.depthMask(false);
    gl.activeTexture(gl.TEXTURE8);
    gl.bindTexture(gl.TEXTURE_2D, t.z.tex);
    gl.activeTexture(gl.TEXTURE15);
    this.use('soil', {uZ: 8});
    gl.bindVertexArray(this.none);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.disable(gl.STENCIL_TEST);
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.activeTexture(gl.TEXTURE8);
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.activeTexture(gl.TEXTURE15);
    gl.enable(gl.SAMPLE_ALPHA_TO_COVERAGE);
    this.use('leaf');
    this.tall.draw();
    {
      const L = this.fallen, x = cam.eye[0], far = Math.min(8 * this.deep, 20),
            at = [x - far, x - 3, x + 3, x + far].map(v => L.before(clamp(v, this.seen[0], this.seen[1])));
      drawSome(gl, this.ground_, at[1], at[2] - at[1]);
      drawSome(gl, this.ground_, L.first, L.n - L.first);
      drawSome(gl, this.groundFar, at[0], at[1] - at[0]);
      drawSome(gl, this.groundFar, at[2], at[3] - at[2]);
    }
    if (fx.flying && fx.flying.length) {
      attachInstances(gl, this.loose ||= sheetModel(4, 3).upload(gl, new Float32Array(12)), fx.flying);
      draw(gl, this.loose);
    }
    gl.disable(gl.SAMPLE_ALPHA_TO_COVERAGE);
    gl.depthFunc(gl.LEQUAL);
    this.use('back');
    gl.bindVertexArray(this.none);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.depthFunc(gl.LESS);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    {
      const wp = this.use('water');
      gl.bindVertexArray(this.none);
      W.pools.forEach((q, i) => {
        if (q.x[1] < T.body.p[0] - 2.5 || q.x[0] > T.body.p[0] + 9) return;
        setAll(gl, wp, {
          uRect: [...q.x, q.z[0] - (q.bed[2] ? 7.5 : 0), q.z[1] + (q.bed[2] ? 7.5 : 0)],
          uBed: q.bed,
          uKind_: [q.at, q.murk, q.deep, q.across[1]],
          uY: levels[i],
          uWaveAt: q === pool ? [q.x[0], q.z[0], q.x[1] - q.x[0], q.z[1] - q.z[0]] : [99, 99, 1, 1]
        });
        gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
      });
    }
    gl.depthMask(false);
    this.use('glass', {uModel: M, uDirt: [fx.mud, fx.wet, fx.snow, 0]});
    gl.bindVertexArray(this.panes.vao);
    gl.drawElements(gl.TRIANGLES, this.panes.count, gl.UNSIGNED_INT, 0);
    if (fx.bits.length) {
      attachInstances(gl, this.quad, fx.bits);
      this.use('bits');
      draw(gl, this.quad);
    }
    gl.bindVertexArray(this.none);
    const n = sky.now, ahead = vec.mul([-V[2], 0, -V[10]], 1.1), air = {uAhead: ahead, uPixel: px};
    {
      const drip = clamp(sky.drip - n.rain) * .05, much = n.rain + drip;
      if (much > .004) {
        const strong = Math.max(n.rain, Math.min(1, drip * 40));
        this.use('splash', {uMuch: strong, uAt: [T.body.p[0] + .3, 0, T.body.p[2]]});
        gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, Math.round(1500 * much));
        this.use('fall', {...air, uKind: 0, uMuch: strong, uBox: [3.4, 2.0, 3.4]});
        gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, Math.round(5200 * much));
      }
    }  // after rain, and under melting snow, the crowns go on dripping
    if (n.snow > .02) {
      this.use('fall', {...air, uKind: 1, uMuch: Math.min(1, n.snow * 1.5), uBox: [3.4, 1.8, 3.4]});
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, Math.round(8000 * n.snow));
    }
    if (n.sun > .3) {
      gl.blendFunc(gl.ONE, gl.ONE);
      this.use('fall', {...air, uKind: 2, uMuch: n.sun * .5, uBox: [2.6, 1.2, 2.6]});
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, 420);
    }
    if (n.night > .3) {
      gl.blendFunc(gl.ONE, gl.ONE);
      this.use('fall', {...air, uKind: 3, uMuch: n.night, uSunCol: [.9, 1.25, .22], uBox: [3.2, .9, 3.2]});
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, 34);
    }  // glow-worms
    gl.disable(gl.BLEND);
    gl.disable(gl.DEPTH_TEST);
    gl.bindVertexArray(this.none);

    // 4 join the samples, then the lens
    gl.bindFramebuffer(gl.READ_FRAMEBUFFER, t.ms.fb);
    gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, t.full.fb);
    gl.blitFramebuffer(0, 0, w, h, 0, 0, w, h, gl.COLOR_BUFFER_BIT, gl.NEAREST);
    gl.blitFramebuffer(0, 0, w, h, 0, 0, w, h, gl.DEPTH_BUFFER_BIT, gl.NEAREST);
    gl.invalidateFramebuffer(gl.READ_FRAMEBUFFER, [gl.COLOR_ATTACHMENT0, gl.DEPTH_STENCIL_ATTACHMENT]);
    gl.activeTexture(gl.TEXTURE15);
    gl.bindTexture(gl.TEXTURE_2D, null);
    const pass = (name, to, tex, more = {}) => {
      gl.bindFramebuffer(gl.FRAMEBUFFER, to ? to.fb : null);
      gl.viewport(0, 0, to ? to.w : w, to ? to.h : h);
      let i = 8;
      const u = {};
      for (const k in tex) {
        gl.activeTexture(gl.TEXTURE0 + i);
        gl.bindTexture(gl.TEXTURE_2D, tex[k]);
        u[k] = i++;
      }
      gl.activeTexture(gl.TEXTURE15);
      this.use(name, {uSize: to ? [to.w, to.h] : [w, h], ...u, ...more});
      gl.drawArrays(gl.TRIANGLES, 0, 3);
    };
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.depthFunc(gl.ALWAYS);
    pass('halve', t.zh, {uZ: t.z.tex});
    gl.depthFunc(gl.LESS);
    gl.disable(gl.DEPTH_TEST);
    const I = this.common.uInvVP, ray = (x, y) => {
      const q = [0, 1, 2, 3].map(k => I[k] * x + I[k + 4] * y + I[k + 8] + I[k + 12]);
      return [0, 1, 2].map(k => (q[k] / q[3] - cam.eye[k]) / far);
    }, r0 = ray(-1, -1);
    const shaft = vec.mul(L.sun, .0048);
    pass(
        'aux', t.aux, {uZ: t.zh.tex},
        {uRay: [...r0, ...vec.sub(ray(1, -1), r0), ...vec.sub(ray(-1, 1), r0)]});
    pass('soften', t.soft, {uA: t.aux.tex});
    pass('pre', t.pre, {uA: t.full.tex, uZ: t.z.tex, uB: t.soft.tex}, {...lens, uShaft: shaft});
    pass('tile', t.tile, {uA: t.pre.tex});
    pass('wide', t.wide, {uA: t.tile.tex});
    pass('lens', t.lens, {uA: t.pre.tex, uB: t.wide.tex});
    pass('fill', t.fill, {uA: t.lens.tex, uB: t.pre.tex, uC: t.wide.tex});
    t.glow.forEach((g, i) => {
      const from = i ? t.glow[i - 1] : t.fill;
      pass('down', g, {uA: from.tex}, {uSize: [from.w, from.h], uFirst: i ? 0 : 1});
    });
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE);
    for (let i = t.glow.length - 1; i > 0; i--)
      pass('up', t.glow[i - 1], {uA: t.glow[i].tex}, {uSize: [t.glow[i].w, t.glow[i].h]});
    gl.disable(gl.BLEND);
    pass(
        'post', null, {
          uA: t.full.tex,
          uB: t.soft.tex,
          uZ: t.z.tex,
          uSoft_: t.fill.tex,
          uBloom: t.glow[0].tex,
          uPre: t.pre.tex
        },
        {
          ...lens,
          uShaft: shaft,
          uExposure: L.expo *
              (1 - .55 * sky.cover * clamp(L.sun[1] / 3 - .2)),  // the eye shuts down for sun on snow
          uTint: L.tint,
          uSat: L.sat,
          uDrops: fx.drops,
          uFade: fx.fade,
          uDim: fx.dim
        });
  }
}
