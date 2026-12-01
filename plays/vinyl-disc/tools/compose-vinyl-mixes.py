from functools import lru_cache
from pathlib import Path
import argparse
import math
import struct
import subprocess
import wave
import numpy as np

RATE = 44100
PI2 = 2 * np.pi
TRACKS = (
    ("the-best", 100), ("plastic-sky", 114), ("late-cafe", 123),
    ("silver-moon", 78), ("after-hours", 74), ("sunday-tape", 106),
)
SPEAKER_MIX = False
# Bass reinforcement, bass high-pass, kick gain, room gain, room limit, output EQ.
SPEAKER_PROFILES = {
    "the-best": (.24, 90, .90, .80, .23, [(230, 1.2), (1350, 1.0), (3600, -.7)]),
    "plastic-sky": (.19, 92, .95, .87, .30, [(210, .9), (1750, 1.7), (4250, -1.1)]),
    "late-cafe": (.18, 82, .96, .95, .31, [(200, 1.3), (1000, 1.45), (4500, -.9)]),
    "silver-moon": (.25, 88, .87, .82, .27, [(235, 1.3), (1450, .8), (4200, -.8)]),
    "after-hours": (.23, 94, .90, .86, .23, [(210, 1.5), (1050, 1.15), (4100, -1.6)]),
    "sunday-tape": (.27, 102, .83, .86, .24, [(245, .85), (1750, 1.6), (4450, -.8)]),
}


def unpack(fmt, data, offset=0):
    return struct.unpack_from("<" + fmt, data, offset)


def chunks(data):
    at = 0
    while at + 8 <= len(data):
        tag, length = unpack("4sI", data, at)
        value = data[at + 8:at + 8 + length]
        yield (value[:4], value[4:]) if tag == b"LIST" else (tag, value)
        at += 8 + length + (length & 1)


def time_index(t):
    return round(t * RATE)


class Bank:
    def __init__(self, path):
        data = path.read_bytes()
        root = dict(chunks(data[12:]))
        table_size, count = unpack("II", root[b"ptbl"])
        pointers = unpack("I" * count, root[b"ptbl"], table_size)
        self.wave_pool = root[b"wvpl"]
        self.pointers = pointers
        self.programs = {}
        for _, item in chunks(root[b"lins"]):
            instrument = dict(chunks(item))
            _, bank, program = unpack("III", instrument[b"insh"])
            if bank not in (0, 0x80000000):
                continue
            regions = []
            for _, raw in chunks(instrument[b"lrgn"]):
                region = dict(chunks(raw))
                low, high, vel_lo, vel_hi = unpack("HHHH", region[b"rgnh"])
                number = unpack("HHII", region[b"wlnk"])[-1]
                regions.append((low, high, vel_lo, vel_hi, number, region.get(b"wsmp")))
            self.programs[(bool(bank), program)] = regions

    @lru_cache(maxsize=None)
    def waveform(self, number):
        pos = self.pointers[number]
        tag, length = unpack("4sI", self.wave_pool, pos)
        assert tag == b"LIST" and self.wave_pool[pos+8:pos+12] == b"wave"
        fields = dict(chunks(self.wave_pool[pos+12:pos+8+length]))
        fmt, channels, rate, _, _, bits = unpack("HHIIHH", fields[b"fmt "])
        assert fmt == 1 and bits == 16
        raw = np.frombuffer(fields[b"data"], dtype="<i2").reshape(-1, channels).mean(axis=1) / 32768
        return raw, rate, fields.get(b"wsmp")

    @lru_cache(maxsize=350)
    def sound(self, program, pitch, velocity, drum, seconds, shift):
        regions = self.programs[(drum, program)]
        selected = next((r for r in regions if r[0] <= pitch <= r[1] and r[2] <= velocity <= r[3]), None)
        if not selected:
            return np.zeros(1)
        _, _, _, _, slot, parameters = selected
        raw, rate, defaults = self.waveform(slot)
        parameters = parameters or defaults
        header, key, cents, _, _, loops = unpack("IHhiII", parameters) if parameters else (20, pitch, 0, 0, 0, 0)
        # Drum zones are mapped to a note and played at their recorded pitch.
        semitones = (0 if drum else pitch - key + cents * .01) + shift
        factor = rate / RATE * 2 ** (semitones / 12)
        if drum:
            n = min(time_index(seconds), round(len(raw) / factor))
            release = min(n // 3, time_index(.019))
        else:
            n = time_index(seconds + .085)
            release = time_index(.082)
        if n < 2:
            return np.zeros(1)
        positions = np.arange(n) * factor
        if not drum and loops and len(parameters) >= header + 16:
            _, _, start, length = unpack("IIII", parameters, header)
            if length >= 2 and start + length < len(raw):
                positions = np.where(positions >= start + length, start + (positions - start) % length, positions)
        result = np.interp(positions, np.arange(len(raw)), raw, right=0)
        peak = max(float(np.max(np.abs(raw))), .15)
        result /= peak
        attack = min(n // 3, time_index(.001 if drum else .006))
        result[:attack] *= np.linspace(0, 1, attack, endpoint=False)
        if release:
            result[-release:] *= np.linspace(1, 0, release)
        result *= (velocity / 100) ** 1.4
        return result


def color(signal, lowpass):
    spectrum = np.fft.rfft(signal)
    f = np.fft.rfftfreq(len(signal), 1 / RATE)
    spectrum *= 1 / np.sqrt(1 + (f / lowpass) ** 6)
    return np.fft.irfft(spectrum, len(signal))


def highpass(signal, cutoff):
    spectrum = np.fft.rfft(signal)
    f = np.fft.rfftfreq(len(signal), 1 / RATE)
    response = f**2 / np.sqrt(f**4 + cutoff**4)
    return np.fft.irfft(spectrum * response, len(signal))


def speaker_eq(signal, bands, rate):
    spectrum = np.fft.rfft(signal)
    f = np.fft.rfftfreq(len(signal), 1 / rate)
    db = np.zeros_like(f)
    for center, gain in bands:
        distance = np.log2(np.maximum(f, 1) / center)
        db += gain * np.exp(-.5 * (distance / .52)**2)
    return np.fft.irfft(spectrum * np.power(10, db / 20), len(signal))


class Mix:
    def __init__(self, bpm, seed, name):
        self.bpm = bpm
        self.beat = 60 / bpm
        self.seconds = 32 * self.beat
        self.size = time_index(self.seconds)
        self.dry = np.zeros((self.size, 2))
        self.wet = np.zeros_like(self.dry)
        self.rng = np.random.default_rng(seed)
        self.speaker = SPEAKER_PROFILES[name] if SPEAKER_MIX else None

    def add(self, signal, at, gain, pan, reverb):
        start = time_index(at * self.beat) % self.size
        weights = math.sqrt((1 - pan) / 2), math.sqrt((1 + pan) / 2)
        output = signal[:, None] * np.asarray(weights) * gain
        size = min(len(output), self.size - start)
        self.dry[start:start+size] += output[:size]
        self.dry[:len(output)-size] += output[size:]
        if reverb:
            self.wet[start:start+size] += output[:size] * reverb
            self.wet[:len(output)-size] += output[size:] * reverb

    def note(self, program, pitch, at, duration, velocity=75, *, gain=.22, pan=0, room=.12, detune=0, cutoff=0):
        s = BANK.sound(program, pitch, velocity, False, round(self.beat*duration, 3), detune)
        if cutoff:
            s = color(s, cutoff)
        self.add(s, at, gain, pan, room)

    def chord(self, program, voicing, at, duration, *, gain=.17, pan=0, room=.16, vel=72, spread=.027, cutoff=0):
        for i, pitch in enumerate(voicing):
            self.note(program, pitch, at + spread*i, duration, vel + (i%3)*3,
                      gain=gain, pan=pan + (i-(len(voicing)-1)/2)*.045, room=room, cutoff=cutoff)

    def drum(self, kit, key, at, vel, *, gain=.3, pan=0, room=.065, shift=0, cutoff=0):
        sound = BANK.sound(kit, key, vel, True, 1.03, shift)
        if cutoff:
            sound = color(sound, cutoff)
        if self.speaker and key in (35, 36):
            # Remove sub-bass energy the badge cannot reproduce, leaving the kick transient.
            sound = highpass(sound, 76)
            gain *= self.speaker[2]
        self.add(sound, at, gain, pan, room)

    def bass(self, program, pitch, at, duration, vel=92, *, gain=.31, slide=0):
        s = BANK.sound(program, pitch, vel, False, round(self.beat*duration, 3), 0)
        if slide and len(s)>1:
            x = np.arange(len(s))
            bend = (2 ** (slide / 12) - 1) * RATE * .069 * (1 - np.exp(-x/(RATE*.069)))
            s = np.interp(np.maximum(0, x + bend), x, s, right=0)
        # The octave component carries the bass line on small speakers.
        t = np.arange(len(s)) / RATE
        phase = PI2 * 440 * 2 ** ((pitch-69)/12) * t
        body = np.sin(phase * 2) * np.minimum(1, t/.009) * np.exp(-t*8)
        if self.speaker:
            level, cutoff = self.speaker[:2]
            third = np.sin(phase * 3) * np.minimum(1, t/.007) * np.exp(-t*11)
            s = highpass(s, cutoff) + level * (body + .31 * third)
        else:
            s = s + body * .085
        self.add(s, at, gain, 0, 0)

    def room(self, amount):
        if not amount:
            return
        taps = [( .025, .23), (.037, -.14), (.054, .19), (.069, .14), (.086, -.11),
                (.109, .13), (.128, .11), (.151, -.09), (.183, .10), (.214, .07),
                (.265, -.06), (.32, .05), (.38, .036), (.45, -.022)]
        for i,(delay,weight) in enumerate(taps):
            if self.speaker:
                if delay > self.speaker[4]:
                    continue
                weight *= self.speaker[3]
            source = self.wet[:,::-1] if i%3!=0 else self.wet
            self.dry += np.roll(source, time_index(delay), axis=0) * weight * amount

    def write(self, name, *, room=1, cutoff=0, tape=0):
        self.room(room)
        audio = self.dry
        if cutoff:
            audio = np.column_stack([color(audio[:,c], cutoff) for c in range(2)])
        if tape:
            audio = np.tanh(audio * tape) / tape
        audio -= audio.mean(axis=0)
        audio *= .122 / np.sqrt(np.mean(audio**2))
        audio = np.tanh(audio * 1.04) * .93
        data = np.asarray(np.round(audio * 32767),dtype="<i2")
        with wave.open(str(DEST/(name+".wav")),"wb") as f:
            f.setnchannels(2); f.setsampwidth(2); f.setframerate(RATE); f.writeframes(data.tobytes())
        print(name, self.bpm, len(data)/RATE, 'rms', float(np.sqrt(np.mean(audio**2))),
              'peak', float(np.max(np.abs(audio))), flush=True)


def phrase(mix, instrument, b, events, *, gain=.22, pan=0, room=.21, cutoff=0):
    for i, (start, pitch, length) in enumerate(events):
        vel = [84,74,79,72][i%4]
        mix.note(instrument, pitch, b*4+start, length, vel, gain=gain, pan=pan,room=room, cutoff=cutoff)


def funk():
    name, bpm = TRACKS[0]
    mix = Mix(bpm, 120, name)
    # Root, fifth, approach note, and chord for each bar.
    harmony = [
        (45, 40, 44, (57, 61, 64, 66)), (42, 49, 49, (57, 61, 64, 66)),
        (38, 45, 39, (57, 61, 62, 66)), (40, 47, 44, (56, 59, 62, 66)),
        (45, 40, 37, (57, 61, 64, 66)), (37, 44, 37, (56, 59, 61, 64)),
        (38, 45, 39, (57, 61, 62, 66)), (40, 47, 44, (56, 59, 62, 64)),
    ]
    call = [(0, 69, .36), (.5, 73, .36), (1, 76, .68), (2, 78, .38), (2.5, 76, .36), (3, 73, .58)]
    lines = [
        call,
        [(.5, 69, .36), (1, 73, .40), (1.5, 76, .92), (3, 73, .42), (3.5, 69, .34)],
        call,
        [(0, 71, .38), (.5, 74, .37), (1, 76, .78), (2.5, 74, .36), (3, 71, .64)],
        call,
        [(.5, 68, .36), (1, 71, .40), (1.5, 76, .92), (3, 71, .42), (3.5, 68, .34)],
        [(0, 69, .36), (.5, 73, .36), (1, 76, .68), (2, 81, .38), (2.5, 78, .36), (3, 76, .58)],
        [(0, 74, .37), (.5, 71, .39), (1, 68, .76), (2.5, 71, .36), (3, 68, .56)],
    ]
    for bar, (root, fifth, approach, chord) in enumerate(harmony):
        start = bar * 4
        for beat, pitch, length, velocity in (
            (0, root, .68, 93), (1.5, fifth, .32, 77), (2, root, .58, 92),
            (2.75, root + 12, .19, 73), (3.5, approach, .29, 75),
        ):
            mix.bass(34, pitch, start + beat, length, velocity, gain=.31)
        for beat in (.5, 1.5, 2.5, 3.5):
            mix.chord(28, chord, start + beat, .14, gain=.113, pan=.29,
                      room=.07, vel=74, spread=.017)
        for beat in (0, 2):
            mix.chord(7, chord[1:], start + beat, .29, gain=.11, pan=-.31,
                      room=.08, vel=67, spread=.012)
        phrase(mix, 17, bar, lines[bar], gain=.213, pan=-.07, room=.13, cutoff=6200)
        for beat, velocity in ((0, 100), (2, 95)):
            mix.drum(0, 36, start + beat, velocity, gain=.33, room=.04)
        if bar % 2:
            mix.drum(0, 36, start + 2.75, 68, gain=.19, room=.04)
        for beat in (1, 3):
            mix.drum(0, 38, start + beat, 89, gain=.28, room=.09, cutoff=6200)
        for step in range(8):
            mix.drum(0, 42, start + step / 2, 61 if step % 2 else 49,
                     gain=.105, pan=.24, room=.06, cutoff=6900)
    mix.write(name, room=.82)


def jazz():
    m=Mix(123,240,'late-cafe')
    chords=[[48,51,55,58,62],[53,57,60,63,67],[58,62,65,69,72],[51,55,58,62,65],
            [45,48,51,55,58],[50,54,57,60,63],[43,46,50,53,57],[48,51,55,58,62]]
    ending=[53,57,60,63,67]
    walk=[[36,39,43,42],[41,45,48,46],[46,45,43,42],[39,43,46,44],
          [45,48,51,49],[38,42,45,42],[43,46,50,49],[48,46,41,37]]
    sax=[
      [(.67,67,.28),(1,70,.52),(1.67,72,.23),(2,74,1.02),(3.67,70,.26)],
      [(.00,69,.53),(.67,67,.28),(1,65,.72),(2.67,63,.29),(3,65,.53)],
      [(.67,65,.30),(1,69,.44),(1.67,72,.23),(2,74,.56),(2.67,77,.26),(3,76,.35)],
      [(.0,74,.71),(1,70,.45),(1.67,67,.28),(2,65,.92)],
      [(.66,72,.29),(1,75,.45),(1.66,77,.28),(2,78,1.04)],
      [(.0,78,.52),(.67,75,.27),(1,72,.59),(2,66,.62),(3.67,65,.24)],
      [(.0,67,.41),(.67,70,.29),(1,74,.59),(2,77,.62),(2.67,79,.26),(3,77,.34)],
      [(.0,75,.55),(.67,72,.26),(1,70,.55),(2.0,69,.46),(2.67,67,.3),(3,65,.74)]]
    for b in range(8):
        a=b*4
        for i,n in enumerate(walk[b]):
            m.bass(32,n,a+i+[.006,.009,.002,.013][i],.78,[96,86,93,88][i],gain=.32)
        comps=([.68,2.04] if b%2==0 else [1.03,2.68])
        for s in comps:
            m.chord(0,chords[b][1:],a+s,.46,gain=.13,pan=-.28,vel=66,spread=.012)
        if b==7:
            m.chord(0,ending[1:],a+2.67,.66,gain=.15,pan=-.28,vel=75)
        phrase(m,66,b,sax[b],gain=.25,pan=.13,room=.19,cutoff=6300)
        for i,s in enumerate([0,1,1.665,2,3,3.665]):
            m.drum(32,51,a+s,[71,78,55,68,78,57][i],gain=.22,pan=.36,room=.14,cutoff=6600)
        for i,s in enumerate([1.015,3.018]):
            m.drum(40,38,a+s,62+i*4,gain=.20,pan=-.13,room=.14)
            m.drum(32,44,a+s,60,gain=.13,pan=.32)
        m.drum(32,36,a,66,gain=.22)
        if b%2:
            m.drum(40,38,a+2.67,51,gain=.13,pan=-.15)
    m.write('late-cafe',room=1.0)


def afro():
    m=Mix(106,521,'sunday-tape')
    chords=[[45,48,52,55],[41,45,48,52],[48,52,55,59],[43,47,50,52],
            [45,48,52,55],[41,45,48,52],[50,53,57,60],[43,47,50,52]]
    riffs=[[69,72,76,72],[69,72,77,72],[67,72,76,79],[67,71,76,74],
           [69,72,76,79],[72,77,81,77],[69,72,77,74],[67,71,74,76]]
    bass=[[45,40,43],[41,48,40],[36,43,47],[43,38,44],[45,52,43],[41,48,40],[38,45,42],[43,38,44]]
    for b,(notes,hook,low) in enumerate(zip(chords,riffs,bass)):
        a=b*4
        for s,n,d in [(0,low[0],.65),(.76,low[1],.29),(1.52,low[0],.39),(2.53,low[0],.34),(3.31,low[2],.37)]:
            m.bass(33,n,a+s,d,89,gain=.30)
        for s,i in [(0.29,0),(0.78,1),(1.27,2),(2.045,3),(2.77,1),(3.31,2)]:
            m.note(27,hook[i],a+s,.20,77+(i%2)*8,gain=.22,pan=-.25,room=.16)
        if b not in (3,6):
            for s,i in [(.55,1),(1.80,2),(2.52,1),(3.56,3)]:
                m.note(24,notes[i]+12,a+s,.14,72,gain=.17,pan=.33,room=.16)
        if b in (1,2,4,5,7):
            phrase(m,12,b,[(.03,hook[2],.30),(1.07,hook[1],.38),(1.56,hook[0],.28),(3.05,hook[3],.58)],
                   gain=.22,pan=.10,room=.16)
        for s,v in [(0,100),(.75,81),(1.51,91),(2.50,93),(3.28,84)]:
            m.drum(24,36,a+s,v,gain=.31,shift=-1)
        for s,k,v in [(.53,63,75),(.99,37,73),(1.25,64,85),(1.78,62,89),(2.22,63,78),
                      (2.99,39,82),(3.24,64,74),(3.74,62,82)]:
            m.drum(0,k,a+s,v,gain=.27,pan=.21 if k>=62 else -.12)
        for i,s in enumerate([.26,.51,.77,1.26,1.52,1.78,2.29,2.54,2.78,3.27,3.53,3.76]):
            m.drum(0,82,a+s,[46,64,54][i%3],gain=.16,pan=-.37,cutoff=6500)
        if b in (3,7):
            for i in range(3): m.drum(0,63-i%2,a+3.61+i*.125,77+i*4,gain=.23,pan=.30)
    m.write('sunday-tape',room=.94)


def city():
    m=Mix(114,611,'plastic-sky')
    chords=[[50,54,57,61,64],[49,52,56,59,64],[42,49,52,56,57],[47,50,54,57,61],
            [52,56,59,62,66],[45,49,52,56,59],[44,47,50,54,57],[49,53,56,59,62]]
    hook=[
        [(0,81,.39),(.50,78,.32),(1.0,76,.82),(2.5,78,.32),(3.,81,.7)],
        [(.0,83,.41),(.50,81,.36),(1.0,80,.57),(2.0,76,.4),(3.5,76,.34)],
        [(0,78,.39),(.50,81,.39),(1.,85,.85),(2.5,83,.46),(3.1,81,.72)],
        [(0,78,.43),(.5,76,.39),(1.45,74,.44),(2.,73,.39),(3.,76,.89)],
        [(0,80,.37),(.5,83,.45),(1.0,86,.73),(2.5,83,.43),(3.,80,.7)],
        [(0,81,.70),(1.,85,.44),(1.5,83,.43),(2.,81,.36),(3.,76,.8)],
        [(0,78,.38),(.50,81,.39),(1.,86,.7),(2.46,83,.52),(3.,78,.67)],
        [(0,77,.59),(.75,80,.21),(1.0,83,.77),(2.55,80,.38),(3.0,76,.72)]]
    for b,notes in enumerate(chords):
        a=b*4
        base=notes[0] - (12 if notes[0]>=49 else 0)
        for i,(s,o) in enumerate([(0,0),(.52,12),(1.19,7),(1.70,12),(2,0),(2.53,12),(3.03,7),(3.53,12)]):
            m.bass(36,base+o,a+s,.39,[93,81,85,82][i%4],gain=.27)
        for s in [.51,1.53,2.51,3.51]:
            m.chord(28,notes[1:],a+s,.24,gain=.183,pan=.36,vel=78,spread=.016)
        for s in [0,2.04]:
            m.chord(5,notes[1:],a+s,.78,gain=.123,pan=-.30,vel=69)
        if b in (0,3,4,7):
            for s in [1.76,3.02]:
                m.chord(61,[notes[2]+12,notes[3]+12],a+s,.24,gain=.14,pan=-.22,vel=83)
        phrase(m,81,b,hook[b],gain=.20,pan=-.09,room=.21,cutoff=6800)
        for s,v in [(0,98),(.75,76),(2.,96),(2.7,82),(3.49,84)]:
            m.drum(16,36,a+s,v,gain=.29)
        for s in [1,3]:
            m.drum(16,38,a+s,95,gain=.31,room=.14)
            m.drum(16,39,a+s+.018,67,gain=.12,pan=-.17)
        for i,s in enumerate(np.arange(0,4,.5)):
            m.drum(16,46 if i in (3,7) else 42,a+s,68+i%2*13,gain=.17,pan=.29,cutoff=6800)
        if b in (3,7):
            for s,k in [(3.25,50),(3.51,47),(3.75,45)]: m.drum(16,k,a+s,80,gain=.23,pan=-.24)
    m.write('plastic-sky',room=1.11)


def neo_soul():
    name, bpm = TRACKS[3]
    mix = Mix(bpm, 714, name)
    # C#m9, Amaj9, Emaj9/G#, F#m9. The last bar turns back through G#7(b13).
    chords = [
        (56, 59, 64, 75), (57, 59, 64, 68, 73), (54, 59, 64, 75), (57, 61, 64, 68),
    ]
    basslines = [
        [(0, 37, 1.26), (1.53, 44, .34), (2, 37, 1.21), (3.52, 47, .30)],
        [(0, 45, 1.22), (1.56, 40, .32), (2, 45, 1.16), (3.52, 47, .32)],
        [(0, 44, 1.30), (1.59, 47, .28), (2, 44, 1.12), (3.51, 42, .32)],
        [(0, 42, 1.42), (2, 42, 1.03), (3.26, 49, .31), (3.68, 44, .20)],
    ]
    turn = [(1.62, 71, .25), (1.94, 73, .24), (2.21, 76, .44)]
    fills = [
        turn,
        [(2.83, 78, .35), (3.25, 76, .29), (3.57, 73, .31)],
        [(1.69, 75, .39), (2.11, 71, .54)],
        [(3.28, 68, .22), (3.54, 69, .38)],
        turn,
        [(1.59, 73, .20), (1.85, 76, .29), (2.18, 78, .44)],
        [(2.82, 80, .40), (3.29, 78, .25), (3.60, 75, .26)],
        [(1.60, 76, .25), (1.92, 73, .33), (3.23, 72, .30)],
    ]
    for bar, fill in enumerate(fills):
        start = bar * 4
        chord = chords[bar % len(chords)]
        bassline = basslines[bar % len(basslines)]
        mix.chord(4, chord, start + .015, 1.68, gain=.171, pan=-.19,
                  room=.25, vel=70, spread=.023, cutoff=5250)
        answer = (56, 60, 66, 76) if bar == 7 else chord[1:]
        mix.chord(4, answer, start + 2.275, 1.08, gain=.145, pan=-.11,
                  room=.24, vel=65, spread=.029, cutoff=5000)
        if bar == 7:
            bassline = [(0, 42, 1.51), (2.275, 44, 1.16), (3.54, 44, .32)]
        for i, (beat, pitch, length) in enumerate(bassline):
            mix.bass(33, pitch, start + beat, length, 89 if i in (0, 2) else 75, gain=.305)
        phrase(mix, 4, bar, fill, gain=.158, pan=-.07, room=.25, cutoff=5500)
        for beat, velocity in ((0, 97), (2, 90)):
            mix.drum(25, 36, start + beat, velocity, gain=.30, room=.04, cutoff=5200)
        for beat in (1.008, 3.012):
            mix.drum(0, 37, start + beat, 79, gain=.24, room=.12, cutoff=6100)
            mix.drum(25, 39, start + beat + .005, 61, gain=.09, room=.22, cutoff=5200)
        for step in range(8):
            beat = step / 2 + (.035 if step % 2 else 0)
            mix.drum(0, 42, start + beat, 59 if step % 2 else 42,
                     gain=.104, pan=.25, room=.07, cutoff=6600)
    mix.write(name, room=1.13, cutoff=8700)


def lofi():
    m=Mix(74,919,'after-hours')
    chords=[[52,55,59,62,66],[45,49,55,59,66],[50,54,57,61,64],[47,50,54,57,61],
            [52,55,59,62,66],[45,49,55,59,64],[50,54,57,61,66],[47,50,54,57,61]]
    hooks=[[(.71,71,.55),(1.65,74,.31),(2.06,78,.40)],[(1.08,76,.51),(2.73,73,.38)],
           [(.70,74,.44),(1.58,69,.37),(2.62,66,.71)],[(.30,66,.41),(1.89,69,.42),(3.09,71,.48)],
           [(.78,71,.55),(1.62,74,.45),(2.23,78,.43)],[(1.15,76,.58),(2.76,73,.44)],
           [(.72,74,.52),(1.58,81,.35),(2.65,78,.53)],[(.3,74,.5),(2.05,69,.42),(3.16,71,.51)]]
    for b,notes in enumerate(chords):
        a=b*4
        root=notes[0]-12
        for s,n,d in [(0,root,1.10),(1.81,root+7,.40),(2.58,root,.69),(3.68,root+2,.22)]:
            m.bass(32,n,a+s,d,84,gain=.30)
        m.chord(4,notes,a+.075,1.42,gain=.18,pan=-.21,vel=72,cutoff=2400)
        if b!=4:
            m.chord(4,notes[1:],a+2.57,.75,gain=.13,pan=.02,vel=64,cutoff=2350)
        phrase(m,11,b,hooks[b],gain=.128,pan=.25,room=.23,cutoff=3550)
        for s,v in [(0,100),(.83,76),(2.17,99),(3.54,73)]:
            m.drum(8,36,a+s,v,gain=.35,shift=-2.4,cutoff=2600)
        for s,v in [(1.083,91),(3.096,94)]:
            m.drum(8,38,a+s,v,gain=.30,shift=-2.1,cutoff=3450)
            m.drum(0,37,a+s+.016,65,gain=.10,pan=-.19,cutoff=3100)
        for i,s in enumerate([.60,.84,1.58,2.02,2.64,3.54,3.86]):
            m.drum(0,42,a+s,[67,44,57,46,70,56,45][i],gain=.148,pan=.34,cutoff=4100)
    m.write('after-hours',room=.84,cutoff=4900,tape=1.55)


def pack_firmware(masters, assets, speaker=False):
    pcm, sizes = [], []
    for name, bpm in TRACKS:
        master = masters / (name + ".wav")
        with wave.open(str(master), "rb") as wav:
            expected = round(32 * wav.getframerate() * 60 / bpm)
            if wav.getnchannels() != 2 or abs(wav.getnframes() - expected) > 1:
                raise ValueError(f"{name} does not match its eight-bar stereo score")

        result = subprocess.run(
            ["ffmpeg", "-hide_banner", "-loglevel", "error", "-i", str(master),
             "-af", "pan=mono|c0=0.5*c0+0.5*c1,aresample=16000:filter_size=64:cutoff=0.94",
             "-f", "f32le", "-"],
            check=True, stdout=subprocess.PIPE,
        )
        audio = np.frombuffer(result.stdout, dtype="<f4")
        count = round(32 * 16000 * 60 / bpm)
        if abs(len(audio) - count) > 1:
            raise ValueError(f"{name} resampled to an unexpected loop length")
        if len(audio) < count:
            audio = np.append(audio, audio[:count - len(audio)])
        mono = audio[:count]
        if speaker:
            mono = speaker_eq(mono, SPEAKER_PROFILES[name][5], 16000)
            rms = np.sqrt(np.mean(mono**2))
            peak = np.max(np.abs(mono))
            mono *= min(.088 / rms, .70 / peak)
        else:
            # One common gain preserves the relative levels in the audition.
            mono = mono * .62
        if not np.all(np.isfinite(mono)) or np.max(np.abs(mono)) >= 1:
            raise ValueError(f"{name} contains invalid or clipped samples")
        if min(np.sqrt(np.mean(bar**2)) for bar in np.array_split(mono, 8)) < .015:
            raise ValueError(f"{name} contains an unexpectedly quiet bar")
        pcm.append(np.round(mono * 32767).astype("<i2").tobytes())
        sizes.append(count)
        print(f"{name}: 8 bars, {bpm} BPM, {count / 16000:.2f}s, peak {np.max(np.abs(mono)):.3f}")

    header = assets / "vinyl_albums.h"
    cover_section = "static const uint32_t vinyl_colors[]"
    artwork = header.read_text(encoding="utf-8").split(cover_section, 1)[1]
    lines, offset = [], 0
    for count in sizes:
        lines.append(f"    {{ {offset}, {count} }},")
        offset += count
    text = "/* Generated by tools/compose-vinyl-mixes.py. */\n"
    text += f"#define VINYL_ALBUM_COUNT {len(sizes)}\n#define VINYL_MAX_SAMPLES {max(sizes)}\n"
    text += "static const struct { uint32_t offset; uint32_t count; } vinyl_loops[] = {\n"
    text += "\n".join(lines) + "\n};\n" + cover_section + artwork
    (assets / "vinyl_pcm.bin").write_bytes(b"".join(pcm))
    header.write_text(text, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description="Render the six vinyl masters and optionally pack firmware audio.")
    parser.add_argument("--output", type=Path, required=True, help="Directory for the stereo WAV masters")
    parser.add_argument("--bank", type=Path, default=Path(r"C:\Windows\System32\drivers\gm.dls"))
    parser.add_argument("--firmware-assets", type=Path)
    parser.add_argument("--speaker-mix", action="store_true", help="Render and level the badge speaker mixes")
    parser.add_argument("--reuse-masters", action="store_true", help="Pack existing WAVs instead of rendering again")
    args = parser.parse_args()
    global BANK, DEST, SPEAKER_MIX
    DEST = args.output
    SPEAKER_MIX = args.speaker_mix
    if SPEAKER_MIX and args.reuse_masters:
        parser.error("--speaker-mix renders from the score and cannot reuse audition masters")
    if not args.reuse_masters:
        BANK = Bank(args.bank)
        DEST.mkdir(parents=True, exist_ok=True)
        for style in (funk, city, jazz, neo_soul, lofi, afro):
            style()
    if args.firmware_assets:
        pack_firmware(DEST, args.firmware_assets, speaker=SPEAKER_MIX)


if __name__ == "__main__":
    main()
