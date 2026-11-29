// ============================================================================
//  cava.js -- the audio visualiser.
//
//  You asked for: "cava which will let you select a app (screenshare) and it
//  will show a visualizer from the audio from that app".
//
//  That is doable, but not the way it sounds, and the difference matters:
//
//    * A web page cannot capture another application's audio silently.  The
//      only door is getDisplayMedia({audio:true}), which shows a picker and
//      requires you to tick "share tab audio" for a tab (Chrome/Edge).  Firefox
//      can share a whole screen's audio; Safari and most phones cannot share
//      audio at all.
//    * So "select an app" is really "pick a tab or screen in the browser's own
//      picker".  There is no list of running apps I can offer, because I am
//      not allowed to see one.
//
//  What this module therefore does:
//    - cava live  -> opens the picker, and says plainly if audio did not come
//                    with the share (a video-only stream is common),
//    - cava demo  -> a real WebAudio source built here (a few detuned
//                    oscillators through a filter), so the visualiser can be
//                    seen working even when the picker refuses audio,
//    - cava stop  -> closes the stream and the audio context.
//
//  The analyser is real: an AnalyserNode -> getByteFrequencyData -> bars.
//  If the numbers are flat, the bars are flat.  Nothing is invented.
// ============================================================================

const CAVA = {
  on: false,
  demo: false,
  stream: null,
  audioCtx: null,
  analyser: null,
  data: null,
  bars: new Array(32).fill(0),
  peak: new Array(32).fill(0),
  peakAt: new Array(32).fill(0),
  note: "not started",
  source: "none",
  startedAt: 0,
};

const CAVA_BANDS = 32;

async function cavaStart(mode) {
  cavaStop(true);
  CAVA.note = "";
  if (mode === "demo") {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) { CAVA.note = "this browser has no WebAudio"; return false; }
    const ac = new AC();
    const osc = [];
    const master = ac.createGain();
    master.gain.value = 0.0001;                 // audible only via the analyser
    const filter = ac.createBiquadFilter();
    filter.type = "lowpass";
    filter.frequency.value = 1400;
    // a fake "song": a bass line, a pad, and a pulse.  The analyser sees it
    // exactly as it would see a shared tab, so the visualiser is not special-
    // cased for the demo.
    for (const [f, g] of [[55, 0.5], [110, 0.25], [164.8, 0.15], [220, 0.1], [329.6, 0.08]]) {
      const o = ac.createOscillator();
      o.type = f < 120 ? "sawtooth" : "sine";
      o.frequency.value = f;
      const gg = ac.createGain();
      gg.gain.value = g;
      o.connect(gg); gg.connect(filter);
      o.start();
      osc.push(o);
    }
    // a slow LFO so the spectrum actually moves
    const lfo = ac.createOscillator();
    lfo.frequency.value = 1.7;
    const lfoGain = ac.createGain();
    lfoGain.gain.value = 700;
    lfo.connect(lfoGain); lfoGain.connect(filter.frequency);
    lfo.start();
    filter.connect(master);
    master.connect(ac.destination);
    const analyser = ac.createAnalyser();
    analyser.fftSize = 256;
    analyser.smoothingTimeConstant = 0.75;
    master.connect(analyser);
    CAVA.audioCtx = ac;
    CAVA.analyser = analyser;
    CAVA.data = new Uint8Array(analyser.frequencyBinCount);
    CAVA.on = true; CAVA.demo = true;
    CAVA.source = "demo";
    CAVA.oscs = osc;
    CAVA.note = "demo source: synthesised here, not your app";
    CAVA.startedAt = performance.now();
    return true;
  }

  // live: the picker.  This must be called from a click or a key handler.
  if (!navigator.mediaDevices || !navigator.mediaDevices.getDisplayMedia) {
    CAVA.note = "getDisplayMedia missing: needs https and a desktop browser";
    return false;
  }
  let stream;
  try {
    stream = await navigator.mediaDevices.getDisplayMedia({ video: true, audio: true });
  } catch (err) {
    CAVA.note = "picker cancelled or refused (" + err.name + ")";
    return false;
  }
  const audio = stream.getAudioTracks();
  if (!audio.length) {
    // very common: the user shared a window/screen but not its audio
    stream.getTracks().forEach(t => t.stop());
    CAVA.note = "no audio in that share -- tick \"share tab audio\" and retry";
    CAVA.source = "none";
    return false;
  }
  const AC = window.AudioContext || window.webkitAudioContext;
  const ac = new AC();
  const src = ac.createMediaStreamSource(stream);
  const analyser = ac.createAnalyser();
  analyser.fftSize = 256;
  analyser.smoothingTimeConstant = 0.8;
  src.connect(analyser);
  CAVA.audioCtx = ac;
  CAVA.analyser = analyser;
  CAVA.data = new Uint8Array(analyser.frequencyBinCount);
  CAVA.stream = stream;
  CAVA.on = true; CAVA.demo = false;
  CAVA.source = audio[0].label || "shared tab";
  CAVA.note = "live: " + CAVA.source;
  CAVA.startedAt = performance.now();
  // if the user stops sharing from the browser's own bar, notice and stop
  stream.getVideoTracks().forEach(t => {
    t.onended = () => { CAVA.note = "the share was stopped"; cavaStop(true); };
  });
  return true;
}

function cavaStop(quiet) {
  if (CAVA.stream) { CAVA.stream.getTracks().forEach(t => { try { t.stop(); } catch (e) {} }); CAVA.stream = null; }
  if (CAVA.oscs) { CAVA.oscs.forEach(o => { try { o.stop(); } catch (e) {} }); CAVA.oscs = null; }
  if (CAVA.audioCtx) { try { CAVA.audioCtx.close(); } catch (e) {} CAVA.audioCtx = null; }
  CAVA.analyser = null;
  CAVA.on = false; CAVA.demo = false;
  CAVA.source = "none";
  CAVA.bars.fill(0); CAVA.peak.fill(0);
  if (!quiet) CAVA.note = "stopped";
}

// One frame of bars.  Reads the real analyser; if there is none, the bars stay
// at zero and the pane says so rather than animating a fiction.
function cavaTick(now) {
  if (!CAVA.on || !CAVA.analyser) return;
  const a = CAVA.analyser;
  a.getByteFrequencyData(CAVA.data);
  const bins = CAVA.data.length;
  for (let i = 0; i < CAVA_BANDS; i++) {
    // log-ish band edges: low frequencies get the room they deserve
    const f0 = Math.floor(Math.pow(bins - 1, i / CAVA_BANDS));
    const f1 = Math.max(f0 + 1, Math.floor(Math.pow(bins - 1, (i + 1) / CAVA_BANDS)));
    let sum = 0, n = 0;
    for (let b = f0; b < f1 && b < bins; b++) { sum += CAVA.data[b]; n++; }
    const v = n ? sum / n / 255 : 0;
    const eased = Math.max(v, CAVA.bars[i] * 0.72);      // instant attack, slow decay
    CAVA.bars[i] = eased;
    if (eased >= CAVA.peak[i]) { CAVA.peak[i] = eased; CAVA.peakAt[i] = now; }
    else if (now - CAVA.peakAt[i] > 500) CAVA.peak[i] = Math.max(eased, CAVA.peak[i] - 0.02);
  }
}

// Draw bars into a rectangle.  `style` picks the glyph ramp.
function cavaDraw(r, now) {
  const cols = CAVA_BANDS;
  const cw = Math.max(2, Math.floor(r.w / cols));
  const base = r.y + r.h - CH;
  const maxRows = Math.max(3, Math.floor((r.h - CH) / CH));
  // glyph ramp, sparse -> dense, so a bar of cells has a visible profile
  const RAMP = " .:-=+*#%@";
  drawText(r.x, r.y + r.h - CH, CAVA.on
    ? (CAVA.demo ? "cava  demo source (synthesised)" : "cava  " + CAVA.source.slice(0, 30))
    : "cava  off -- press c to demo, C for a shared tab", CAVA.on ? GREEN : LTGRAY, -1);
  for (let i = 0; i < cols; i++) {
    const v = CAVA.bars[i];
    const hRows = Math.round(v * maxRows);
    for (let k = 0; k < hRows; k++) {
      const level = k / Math.max(1, maxRows);
      const ch = RAMP[Math.min(RAMP.length - 1, 1 + Math.floor(level * (RAMP.length - 2)))];
      const fg = level > 0.75 ? LTRED : level > 0.45 ? YELLOW : level > 0.2 ? GREEN : LTCYAN;
      drawChar(r.x + i * cw, base - (k + 1) * CH, ch.charCodeAt(0), fg, -1);
    }
    // peak cap
    const pr = Math.round(CAVA.peak[i] * maxRows);
    if (pr > hRows) drawChar(r.x + i * cw, base - pr * CH, "_".charCodeAt(0), WHITE, -1);
    if (!hRows) drawChar(r.x + i * cw, base - CH, ".".charCodeAt(0), DKGRAY, -1);
  }
}
