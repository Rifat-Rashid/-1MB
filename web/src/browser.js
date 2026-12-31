// The other side of browser.h: what the C++ asks of the browser, and what the browser tells the C++.
// Emscripten puts these into the program (--js-library). What starts with $ stays on this side.
addToLibrary({
  $Page: {
    canvas: null,
    workers: [],
    ears: null,
    sound: null,
    pens: [],
    held: new Set(),
    KEYS: [
      'ArrowUp', 'ArrowDown', 'ArrowLeft',  'ArrowRight', 'KeyW',   'KeyA',   'KeyS',
      'KeyD',    'ShiftLeft', 'ShiftRight', 'Digit1',     'Digit2', 'Digit3', 'Digit4',
      'Digit5',  'Digit6',    'KeyM',       'KeyR',       'Escape', 'Enter',  'Space'
    ],
    CURSORS: ['', 'pointer', 'ns-resize', 'grab', 'grabbing'],
    FONT:
        'Bahnschrift, "DIN Alternate", "Roboto Condensed", "Franklin Gothic Medium", "Arial Narrow", sans-serif',

    /** Everything the page listens to, and the clock. */
    open() {
      const c = Page.canvas = document.querySelector('canvas'),
            q = new URLSearchParams(location.search), is = s => matchMedia(s).matches,
            weather = ['sun', 'rain', 'snow', 'mist', 'night'].indexOf(q.get('weather'));
      _page_start(
          +q.get('seed') || 0, +q.get('x') || 0, +q.get('demo') || 0, Math.max(0, weather),
          q.get('way') === 'right', is('(pointer: coarse)'), is('(prefers-reduced-motion: reduce)'),
          Math.min(4, Math.max(2, (navigator.hardwareConcurrency || 4) - 2)));

      const touch = (what, e) =>
                _page_touch(what, e.pointerId, e.clientX, e.clientY, e.pointerType === 'mouse'),
            hand = e => {
              if (e.pointerType === 'mouse')
                c.style.cursor = Page.CURSORS[_page_cursor(e.clientX, e.clientY)];
            };
      c.addEventListener('pointerdown', e => {
        if (e.button) return;
        try {
          c.setPointerCapture(e.pointerId);
        } catch { /* it is gone already */
        }
        Page.held.add(e.pointerId);
        touch(0, e);
        hand(e);
      });
      c.addEventListener('pointermove', e => {
        if (Page.held.has(e.pointerId)) touch(1, e);
        hand(e);
      });
      for (const kind of ['pointerup', 'pointercancel'])
        c.addEventListener(kind, e => {
          if (Page.held.delete(e.pointerId)) touch(kind === 'pointerup' ? 2 : 3, e);
          hand(e);
        });
      c.addEventListener('wheel', e => {
        e.preventDefault();
        _page_wheel(-e.deltaY / 120);
      }, {passive: false});
      c.addEventListener('contextmenu', e => e.preventDefault());

      const key = (e, down) => {
        const k = Page.KEYS.indexOf(e.code);
        if (k < 0 || (down && (e.ctrlKey || e.altKey || e.metaKey))) return;
        if (!/Shift/.test(e.code)) e.preventDefault();
        _page_key(k, down, e.repeat);
      };
      addEventListener('keydown', e => key(e, true));
      addEventListener('keyup', e => key(e, false));

      const away = () => {
        Page.held.clear();
        _page_away();
      };
      addEventListener('blur', away);
      document.addEventListener('visibilitychange', () => {
        if (document.hidden) away();
        Page.sound?.[document.hidden ? 'suspend' : 'resume']();
      });

      let lost = false;
      c.addEventListener('webglcontextlost', e => {
        e.preventDefault();
        lost = true;
      });
      c.addEventListener('webglcontextrestored', () => {
        lost = false;
        _page_restored();
      });

      let size = '';
      const frame = t => {
        requestAnimationFrame(frame);
        if (lost) return;
        const d = Math.max(1, devicePixelRatio || 1), now = [innerWidth, innerHeight, d].join();
        if (now !== size && innerWidth && innerHeight) {
          size = now;
          const s = getComputedStyle(document.body), edge = side => parseFloat(s['padding' + side]) || 0;
          c.width = Math.round(innerWidth * d);
          c.height = Math.round(innerHeight * d);
          _page_size(c.width, c.height, d, edge('Top'), edge('Left'), edge('Right'), edge('Bottom'));
        }
        Page.pad();
        _page_frame(t);
      };
      requestAnimationFrame(frame);
    },

    /**
       A game pad: right and left trigger drive, the left stick steers, A starts, Y sets the truck upright.
     */
    pad() {
      const p = navigator.getGamepads?.().find?.(Boolean);
      if (!p) return;
      const value = i => p.buttons[i]?.value || 0;
      _page_pad(value(7) - value(6), p.axes[0] || 0);
      for (const [button, k] of [[0, 'Enter'], [9, 'Enter'], [3, 'KeyR']]) {
        const down = !!p.buttons[button]?.pressed, id = 'pad' + button;
        if (down === Page.held.has(id)) continue;
        Page.held[down ? 'add' : 'delete'](id);
        _page_key(Page.KEYS.indexOf(k), down, false);
      }
    },
  },

  /** Runs in a worker, and where sound is made: a second copy of the program that needs nothing of a page. */
  $copy: function(module) {
    let memory;
    const imports = {};
    for (const {module: from, name} of WebAssembly.Module.imports(module)) {
      (imports[from] ??= {})[name] = /resize_heap/.test(name) ? size => {
        try {
          memory.grow(Math.ceil(((size >>> 0) - memory.buffer.byteLength) / 65536));
          return 1;
        } catch {
          return 0;
        }
      } : () => 0;
    }
    const {exports} = new WebAssembly.Instance(module, imports);
    memory = exports.memory;
    exports.__wasm_call_ctors?.();
    return exports;
  },

  page_gl__deps: ['$Page', '$GL', '$GLctx'],
  page_gl() {
    if (GL.currentContext) {
      GL.currentContext.initExtensionsDone = false;
      GL.initExtensions(GL.currentContext);
    } else {
      const to = GL.createContext(Page.canvas, {
        majorVersion: 2,
        minorVersion: 0,
        alpha: false,
        antialias: false,
        depth: false,
        stencil: false,
        powerPreference: 'high-performance',
        enableExtensionsByDefault: true,
      });
      if (!to) throw Error('This game needs WebGL 2, which this browser does not offer.');
      GL.makeContextCurrent(to);
    }
    if (!GLctx.getExtension('EXT_color_buffer_float') && !GLctx.getExtension('EXT_color_buffer_half_float'))
      throw Error('This graphics chip cannot draw in high range, which the game needs.');
  },

  crew_open__deps: ['$Page', '$copy'],
  crew_open(hands) {
    const work = `const copy = ${copy}; let it;
onmessage = ({data: d}) => {
  if (!it) { it = copy(d); return; }
  const at = it.lay(d.what, d.seed, d.c), all = new Uint8Array(it.memory.buffer).slice(at, at + it.laid());
  postMessage(all, [all.buffer]);
};`;
    try {
      const url = URL.createObjectURL(new Blob([work], {type: 'text/javascript'}));
      for (let i = 0; i < hands; i++) {
        const w = new Worker(url);
        w.postMessage(Module['wasm']);
        w.onmessage = ({data}) => {
          const to = _page_room(data.length);
          HEAPU8.set(data, to);
          _page_parcel(i, to, data.length);
        };
        w.onerror = e => { throw Error('A worker has stopped: ' + e.message); };
        Page.workers.push(w);
      }
    } catch (e) {
      console.warn('No workers here, so the trail is laid between the pictures.', e);
    }
    return Page.workers.length;
  },

  crew_send__deps: ['$Page'],
  crew_send(hand, what, seed, c) {
    Page.workers[hand].postMessage({what, seed, c});
  },

  ears_open__deps: ['$Page', '$copy'],
  ears_open() {
    if (Page.sound) {
      if (Page.sound.state !== 'running' && !document.hidden) Page.sound.resume();
      return;
    }
    const Sound = window.AudioContext || window.webkitAudioContext;
    if (!Sound) return;
    const to = Page.sound = new Sound({latencyHint: 'interactive'});
    to.resume();
    if (!to.audioWorklet) return;  // only pages that came over https, or from this computer, may do this
    const work = `const copy = ${copy};
registerProcessor('ears', class extends AudioWorkletProcessor {
  constructor(o) {
    super();
    this.it = copy(o.processorOptions.wasm);
    this.it.ears_build(sampleRate);
    this.port.onmessage = ({data: [dials, voices]}) => {
      const {memory, ears_room, ears_hear} = this.it, at = ears_room(dials.length + voices.length),
            m = new Uint8Array(memory.buffer);
      m.set(dials, at);
      m.set(voices, at + dials.length);
      ears_hear(at, dials.length, voices.length);
    };
  }
  process(_, [out]) {
    const n = out[0].length, at = this.it.ears_feed(n) / 4;
    if (this.f?.buffer !== this.it.memory.buffer) this.f = new Float32Array(this.it.memory.buffer);
    for (let i = 0; i < n; i++) {
      out[0][i] = this.f[at + i * 2];
      if (out[1]) out[1][i] = this.f[at + i * 2 + 1];
    }
    return true;
  }
});`;
    to.audioWorklet.addModule(URL.createObjectURL(new Blob([work], {type: 'text/javascript'})))
        .then(() => {
          const node = new AudioWorkletNode(to, 'ears', {
            numberOfInputs: 0,
            outputChannelCount: [2],
            processorOptions: {wasm: Module['wasm']},
          });
          node.connect(to.destination);
          Page.ears = node.port;
        })
        .catch(e => console.warn('No sound:', e));
  },

  ears_ready__deps: ['$Page'],
  ears_ready: () => +!!Page.ears,

  ears_post__deps: ['$Page'],
  ears_post(dials, n, voices, m) {
    if (Page.sound.state === 'running')
      Page.ears.postMessage([HEAPU8.slice(dials, dials + n), HEAPU8.slice(voices, voices + m)]);
  },

  page_read__deps: ['$stringToUTF8'],
  page_read(to, most) {
    try {
      stringToUTF8(localStorage.getItem('small-haul') || '', to, most);
    } catch { /* this page may not remember anything */
    }
  },

  page_keep__deps: ['$UTF8ToString'],
  page_keep(text) {
    try {
      localStorage.setItem('small-haul', UTF8ToString(text));
    } catch { /* then not */
    }
  },

  pen_new__deps: ['$Page'],
  pen_new(w, h) {
    const c = document.createElement('canvas');
    c.width = w;
    c.height = h;
    return Page.pens.push(c.getContext('2d', {willReadFrequently: true})) - 1;
  },
  pen_drop: id => { Page.pens[id] = null; },
  pen_save: id => Page.pens[id].save(),
  pen_restore: id => Page.pens[id].restore(),
  pen_clip(id, x, y, w, h) {
    const g = Page.pens[id];
    g.beginPath();
    g.rect(x, y, w, h);
    g.clip();
  },
  pen_move: (id, x, y) => Page.pens[id].translate(x, y),
  pen_turn: (id, a) => Page.pens[id].rotate(a),
  pen_grow: (id, x, y) => Page.pens[id].scale(x, y),
  pen_begin: id => Page.pens[id].beginPath(),
  pen_to: (id, x, y) => Page.pens[id].moveTo(x, y),
  pen_line: (id, x, y) => Page.pens[id].lineTo(x, y),
  pen_bend: (id, a, b, x, y) => Page.pens[id].quadraticCurveTo(a, b, x, y),
  pen_curve: (id, a, b, c, d, x, y) => Page.pens[id].bezierCurveTo(a, b, c, d, x, y),
  pen_ring(id, x, y, r) {
    const g = Page.pens[id];
    g.moveTo(x + r, y);
    g.arc(x, y, r, 0, 2 * Math.PI);
  },
  pen_close: id => Page.pens[id].closePath(),
  pen_colour(id, r, g, b, a) {
    const p = Page.pens[id];
    p.fillStyle = p.strokeStyle = `rgba(${r},${g},${b},${a})`;
  },
  pen_nib(id, width, round) {
    const g = Page.pens[id];
    g.lineWidth = width;
    g.lineCap = round ? 'round' : 'butt';
    g.lineJoin = round ? 'round' : 'miter';
  },
  $paint: (g, atop, what) => {
    g.globalCompositeOperation = atop ? 'source-atop' : 'source-over';
    g[what]();
  },
  pen_fill__deps: ['$paint'],
  pen_fill: (id, atop) => paint(Page.pens[id], atop, 'fill'),
  pen_stroke__deps: ['$paint'],
  pen_stroke: (id, atop) => paint(Page.pens[id], atop, 'stroke'),
  pen_font(id, size, bold) {
    Page.pens[id].font = `${bold ? 600 : 400} ${size}px ${Page.FONT}`;
  },
  pen_wide__deps: ['$UTF8ToString'],
  pen_wide: (id, text) => Page.pens[id].measureText(UTF8ToString(text)).width,
  pen_write__deps: ['$UTF8ToString'],
  pen_write: (id, text, x, y) => Page.pens[id].fillText(UTF8ToString(text), x, y),
  pen_pixels(id, to) {
    const g = Page.pens[id];
    HEAPU8.set(g.getImageData(0, 0, g.canvas.width, g.canvas.height).data, to);
  },
});
