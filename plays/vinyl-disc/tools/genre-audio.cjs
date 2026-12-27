// Offline instruments for the six genre-focused eight-bar records.
const RATE = 16000;
const TAU = Math.PI * 2;
const bpmByAlbum = { 'velvet-pop': 82, 'midnight-tokyo': 114, 'blue-note': 96,
  'mint-dream': 88, 'lilac-soul': 74, 'peach-breeze': 106 };
const hz = note => 440 * 2 ** ((note - 69) / 12);

function renderGenre(album, bars) {
  const bpm = bpmByAlbum[album.id];
  if (!bpm) return null;
  const measure = Math.round(RATE * 240 / bpm);
  const track = new Float32Array(bars.length * measure);
  let seed = 17017 + bpm;
  const noise = () => ((seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 2147483648 - 1);
  const rnb = album.id === 'velvet-pop';
  const jazz = album.id === 'blue-note';
  const city = album.id === 'midnight-tokyo';
  const dream = album.id === 'mint-dream';
  const lofi = album.id === 'lilac-soul';

  function add(step, seconds, sample) {
    const first = Math.round(step * measure / 16);
    const count = Math.round(seconds * RATE);
    for (let i = 0; i < count; i++) {
      const t = i / RATE;
      const edge = Math.min(1, t / .005, (count - i - 1) / (RATE * .020));
      track[(first + i) % track.length] += edge * sample(t);
    }
  }

  function bass(step, note, level, slideFrom = note) {
    const freq = hz(note);
    const bend = .043 * (hz(slideFrom) - freq);
    add(step, jazz ? .36 : .47, t => {
      const phase = TAU * (freq * t + bend * (1 - Math.exp(-t / .043)));
      const overtones = jazz ? .44 * Math.sin(2 * phase) + .23 * Math.sin(3 * phase) : .31 * Math.sin(2 * phase);
      return level * Math.exp(-t * (jazz ? 7 : 3.9)) * (Math.sin(phase) + overtones * Math.exp(-t * 7));
    });
  }

  function keys(step, note, volume) {
    const freq = hz(note);
    const duration = rnb ? .79 : jazz ? .54 : .31;
    add(step, duration, t => {
      const wave = TAU * freq * t;
      if (rnb) {
        const tine = .94 * Math.exp(-7 * t) * Math.sin(2.002 * wave);
        return volume * Math.exp(-3.0 * t) * (Math.sin(wave + tine) + .09 * Math.sin(3 * wave));
      }
      if (jazz) {
        return volume * Math.exp(-4.4 * t) * (Math.sin(wave) + .48 * Math.exp(-6 * t) * Math.sin(2.002 * wave)
          + .16 * Math.exp(-14 * t) * Math.sin(3.012 * wave));
      }
      return volume * Math.exp(-9.8 * t) *
        (.74 * Math.sin(wave) + .62 * Math.sin(2 * wave) + .25 * Math.exp(-10 * t) * Math.sin(3 * wave));
    });
  }

  function cityKeys(step, note, level, short) {
    const freq = hz(note);
    add(step, short ? .26 : .57, t => {
      const phase = TAU * freq * t;
      const bright = Math.exp(-6 * t) * (.47 * Math.sin(2 * phase) + .23 * Math.sin(3 * phase));
      return level * Math.exp(-t * (short ? 10.7 : 4.3)) *
        (.72 * Math.sin(phase) + .25 * Math.sin(phase * 1.0035) + bright);
    });
  }

  function dreamKeys(step, note, level, bell) {
    const freq = hz(note);
    add(step, bell ? .84 : 1.17, t => {
      const phase = TAU * freq * t;
      if (bell) return level * Math.exp(-4.6 * t) *
        (Math.sin(phase) + .28 * Math.exp(-12 * t) * Math.sin(3.01 * phase));
      return level * Math.min(1, t / .22) * Math.exp(-1.4 * t) *
        (.48 * Math.sin(phase * .997) + .48 * Math.sin(phase * 1.003) + .12 * Math.sin(2 * phase));
    });
  }

  function lofiKeys(step, note, level) {
    const freq = hz(note);
    add(step, .52, t => {
      const phase = TAU * freq * t + .20 * Math.sin(TAU * 4.1 * t);
      const tine = .25 * Math.sin(2.002 * phase) * Math.exp(-8 * t);
      return level * Math.exp(-4.3 * t) * (Math.sin(phase + tine) + .08 * Math.sin(2 * phase));
    });
  }

  function kick(step, level) {
    add(step, .22, t => level * Math.exp(-21 * t) *
      Math.sin(TAU * (54 * t + 2.5 * (1 - Math.exp(-40 * t)))));
  }

  function rim(step, level, pitch, decay) {
    add(step, .17, t => level * Math.exp(-decay * t) *
      (Math.sin(TAU * pitch * t) + .34 * Math.sin(TAU * pitch * 1.44 * t)));
  }

  function brush(step, level, length) {
    let smooth = 0;
    add(step, length, t => {
      smooth += .20 * (noise() - smooth);
      const metal = Math.sin(TAU * 3011 * t) * Math.sin(TAU * 743 * t);
      return level * Math.exp(-4.5 * t / length) * (.65 * smooth + .16 * metal);
    });
  }

  function cityBar(bar, start, breakdown, index) {
    const roots = bar.chords.map(([, notes]) => notes[0] - 12);
    for (const [step, position, octave] of [[0,0,0],[2,0,12],[3.5,0,0],[4,1,0],[6,1,12],
      [8,2,0],[10,2,12],[11.5,2,0],[12,3,0],[14,3,12]]) {
      if (!breakdown || octave === 0) bass(start + step, roots[position] + octave, octave ? .106 : .169);
    }
    for (const [step, notes] of bar.chords) {
      for (const skip of breakdown ? [.62] : [.52, 2.55]) {
        notes.slice(1).forEach((note, i) => cityKeys(start + step + skip + i * .022, note, .072, true));
      }
    }
    for (const step of breakdown ? [0, 8] : [0, 3.5, 8, 10, 14]) kick(start + step, .225);
    for (const step of [4, 12]) {
      rim(start + step, .14, 216, 27);
      brush(start + step + .10, .19, .12);
    }
    for (let step = 0; step < 16; step += 2) brush(start + step, step % 4 ? .145 : .087, step === 14 ? .10 : .042);
    if (index === 3 || index === 7) {
      rim(start + 14.5, .12, 174, 26);
      rim(start + 15.3, .10, 143, 25);
    }
    for (const [step, note] of bar.melody) cityKeys(start + step + .05, note, .139, false);
  }

  function dreamBar(bar, start, breakdown, index) {
    for (const [step, notes] of bar.chords) {
      bass(start + step, notes[0] - 12, .11);
      notes.forEach((note, i) => dreamKeys(start + step + i * .065, note, .048, false));
    }
    for (const step of breakdown ? [0] : [0, 6.6, 10]) kick(start + step, .135);
    if (!breakdown) {
      rim(start + 8.1, .094, 170, 24);
      rim(start + 8.75, .027, 170, 31);
      brush(start + 8.1, .072, .14);
    }
    for (const step of [3, 7, 11, 15]) brush(start + step, .064, .094);
    for (const [i, [step, note]] of bar.melody.entries()) {
      if (i % 3 === 1 && index !== 6 && index !== 7) continue;
      dreamKeys(start + step + .11, note, .116, true);
      if (step < 13) dreamKeys(start + step + 2.9, note, .031, true);
    }
  }

  function lofiBar(bar, start, breakdown) {
    const roots = bar.chords.map(([, notes]) => notes[0] - 12);
    for (const [step, position] of [[0,0],[3.3,0],[5,1],[8,2],[11.3,2],[13,3]]) {
      if (!breakdown || step % 4 === 0) bass(start + step, roots[position], .18);
    }
    for (const [step, notes] of bar.chords) {
      notes.forEach((note, i) => lofiKeys(start + step + .27 + i * .055, note, .062));
    }
    for (const step of breakdown ? [0, 9.25] : [0, 5.42, 9.25, 13.65]) kick(start + step, .27);
    for (const step of [4.42, 12.57]) {
      rim(start + step, .16, 133, 25);
      brush(start + step, .102, .082);
    }
    if (!breakdown) for (const [i, step] of [2.43, 4.99, 7.45, 10.22, 12.93, 14.55, 15.62].entries()) {
      brush(start + step, i % 2 ? .048 : .095, .045);
    }
    for (const [i, [step, note]] of bar.melody.entries()) {
      if (i % 3 === 1) continue;
      lofiKeys(start + step + .28, note - (i === 1 ? 12 : 0), .124);
    }
  }

  bars.forEach((bar, index) => {
    const start = index * 16;
    const breakdown = index === 4;
    const finalBar = index === bars.length - 1;
    if (city) return cityBar(bar, start, breakdown, index);
    if (dream) return dreamBar(bar, start, breakdown, index);
    if (lofi) return lofiBar(bar, start, breakdown);
    if (rnb) {
      for (const [step, notes] of bar.chords) {
        notes.forEach((note, i) => keys(start + step + .12 + i * .045, note, .052));
      }
      const roots = bar.chords.map(([, notes]) => notes[0] - 12);
      for (const [step, position, level] of [[0,0,.20],[3,0,.11],[6,1,.18],[8,2,.20],[11,2,.12],[14,3,.16]]) {
        if (!breakdown || step % 4 === 0) bass(start + step, roots[position], level, roots[position] - (step % 4 ? 2 : 0));
      }
      for (const step of breakdown ? [0, 9] : [0, 5.8, 9, 14.5]) kick(start + step, .23);
      if (!breakdown) for (const step of [4.24, 12.28]) {
        rim(start + step, .12, 183, 32);
        brush(start + step, .092, .095);
      }
      for (const [i, step] of [2, 5, 7.6, 10, 13.5, 15.6].entries()) brush(start + step, i % 2 ? .07 : .11, .047);
    } else if (jazz) {
      const roots = bar.chords.map(([, notes]) => notes[0] - 12);
      const next = bars[(index + 1) % bars.length].chords[0][1][0] - 12;
      roots.forEach((root, beat) => {
        bass(start + beat * 4, root, .19);
        if (beat % 2 === 1) bass(start + beat * 4 + 2.63, (roots[beat + 1] ?? next) - 1, .082);
      });
      for (const [step, notes] of bar.chords) {
        const offset = step === 4 || step === 12 ? 1.05 : .13;
        notes.forEach((note, i) => keys(start + step + offset + i * .038, note, .049));
      }
      for (const step of [0, 8]) kick(start + step, .10);
      for (const step of [0, 4, 6.62, 8, 12, 14.62]) brush(start + step, .130, .145);
      if (!breakdown) for (const step of [4, 12]) brush(start + step, .12, .09);
    } else {
      const roots = bar.chords.map(([, notes]) => notes[0] - 12);
      for (const [step, position] of [[0,0],[3,0],[6.1,1],[9.5,2],[12,3],[14.95,3]]) {
        if (!breakdown || step !== 6.1) bass(start + step, roots[position], step % 4 === 0 ? .205 : .145);
      }
      for (const [step, notes] of bar.chords) {
        notes.slice(1).forEach((note, i) => keys(start + step + .63 + i * .062, note, .069));
        if (!breakdown) keys(start + step + 2.4, notes.at(-1), .066);
      }
      for (const step of breakdown ? [0, 10] : [0, 3, 7, 10, 14]) kick(start + step, .21);
      for (const [step, pitch, gain] of [[1.5,416,.095],[4.1,628,.135],[6.35,320,.12],[9,440,.10],
        [11.6,520,.095],[12.15,636,.13],[15.25,305,.10]]) rim(start + step, gain, pitch, 37);
      for (const step of [1,2,5,6,9,10,13,14,15.5]) brush(start + step, .088, .045);
    }
    for (const [i, [step, note]] of bar.melody.entries()) {
      if ((breakdown && i % 3 === 1) || (rnb && i % 5 === 3)) continue;
      const timing = jazz && step % 2 ? .26 : rnb ? .18 : .045;
      keys(start + step + timing, note, rnb ? .104 : jazz ? .132 : .128);
      if (!jazz && i % 3 === 1 && step <= 12 && !finalBar) keys(start + step + 1.45, note, .035);
    }
  });

  let peak = 0;
  let squares = 0;
  for (const sample of track) {
    peak = Math.max(peak, Math.abs(sample));
    squares += sample * sample;
  }
  const gain = Math.min(27500 / peak, 2100 / Math.sqrt(squares / track.length));
  const pcm = Buffer.allocUnsafe(track.length * 2);
  for (let i = 0; i < track.length; ++i) pcm.writeInt16LE(Math.round(track[i] * gain), i * 2);
  return pcm;
}

module.exports = { renderGenre };
