"""
Erzeugt die Musik des Spiels als nahtlose WAV-Schleifen (synthetisch, ohne Fremddateien):
  SW_DD_Music_Menu  ruhig, Moll, im Hauptmenue
  SW_DD_Music_Prep  heiter, Dur, in den Pausen zwischen den Wellen
  SW_DD_Music_Wave  treibend, Moll mit Trommeln, waehrend einer Welle
Der Editor-Befehl DDBuildBowFx importiert sie nach /Game/DuckDefense/Audio und schaltet die Wiederholung ein.

Aufruf:  python -I make_music.py
"""
import math
import os
import random
import struct
import wave

RATE = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
random.seed(11)
TAU = 2.0 * math.pi


def freq(midi):
    return 440.0 * 2.0 ** ((midi - 69) / 12.0)


class Track:
    def __init__(self, seconds):
        self.length = int(seconds * RATE)
        self.tail = int(3.0 * RATE)          # Ausklang, wird vorn wieder eingemischt (nahtlose Schleife)
        self.buf = [0.0] * (self.length + self.tail)

    def add(self, start, samples, gain=1.0):
        start = int(start * RATE)
        end = min(start + len(samples), len(self.buf))
        buf = self.buf
        for i in range(start, end):
            buf[i] += samples[i - start] * gain

    def finish(self, peak):
        out = self.buf[: self.length]
        for i in range(self.tail):
            out[i % self.length] += self.buf[self.length + i]
        # zwei weiche Echos geben Raum
        delayed = out[:]
        for delay, gain in ((int(0.37 * RATE), 0.28), (int(0.74 * RATE), 0.14)):
            for i in range(self.length):
                delayed[i] += out[(i - delay) % self.length] * gain
        top = max(abs(x) for x in delayed) or 1.0
        return [x / top * peak for x in delayed]


def pluck(f, dur, bright=1.0):
    n = int(dur * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        s = 0.0
        for k in range(1, 6):
            s += math.sin(TAU * f * k * t) / (k ** 1.4) * math.exp(-t * (2.2 + 1.8 * k) / bright)
        attack = min(1.0, t * 400.0)
        out.append(s * attack)
    return out


def pad(f, dur):
    n = int(dur * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        s = 0.0
        for detune in (0.997, 1.0, 1.003):
            for k in range(1, 5):
                s += math.sin(TAU * f * detune * k * t + k) / (k * 1.6)
        env = min(1.0, t / 1.2) * min(1.0, (dur - t) / 1.2)
        out.append(s * env / 3.0)
    return out


def bass(f, dur):
    n = int(dur * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        s = math.sin(TAU * f * t) + 0.35 * math.sin(TAU * f * 2 * t)
        out.append(s * math.exp(-t * 6.0) * min(1.0, t * 300.0))
    return out


def kick():
    out = []
    for i in range(int(0.35 * RATE)):
        t = i / RATE
        out.append(math.sin(TAU * (48.0 * t + 14.0 * (1.0 - math.exp(-t * 28.0)))) * math.exp(-t * 8.5))
    return out


def snare():
    out = []
    lp = 0.0
    for i in range(int(0.3 * RATE)):
        t = i / RATE
        lp += 0.5 * (random.uniform(-1.0, 1.0) - lp)
        out.append((lp * 0.9 + 0.5 * math.sin(TAU * 190.0 * t)) * math.exp(-t * 16.0))
    return out


def tom(f):
    out = []
    for i in range(int(0.45 * RATE)):
        t = i / RATE
        out.append(math.sin(TAU * f * t * (1.0 + 0.4 * math.exp(-t * 18.0))) * math.exp(-t * 7.0))
    return out


def hat():
    out = []
    prev = 0.0
    for i in range(int(0.07 * RATE)):
        x = random.uniform(-1.0, 1.0)
        out.append((x - prev) * math.exp(-i / RATE * 60.0))
        prev = x
    return out


def chord(root, kind):
    third = 3 if kind == "m" else 4
    return [root, root + third, root + 7]


def render(name, bpm, bars, progression, kind_of, peak, drums=False, melody_scale=None, arp_every=0.5, pluck_gain=0.35):
    beat = 60.0 / bpm
    bar = 4 * beat
    track = Track(bars * bar)
    for b in range(bars):
        root, kind = progression[b % len(progression)]
        tones = chord(root, kind)
        start = b * bar
        # Flaeche
        for tone in tones:
            track.add(start, pad(freq(tone + 12), bar + 1.0), 0.16)
        track.add(start, bass(freq(root - 12), bar * 0.5), 0.5)
        track.add(start + bar * 0.5, bass(freq(root - 12 + (7 if kind == "m" else 7)), bar * 0.5), 0.35)
        # Arpeggio
        steps = int(4 / arp_every)
        pattern = [0, 1, 2, 1, 2, 1, 0, 1]
        for s in range(steps):
            tone = tones[pattern[s % len(pattern)]] + (12 if s % 4 == 3 else 24)
            track.add(start + s * beat * arp_every, pluck(freq(tone), 1.4), pluck_gain)
        # Melodie, sparsam
        if melody_scale and b % 2 == 0:
            for k in range(2):
                note = random.choice(melody_scale)
                track.add(start + (k * 2 + random.choice((0, 1))) * beat, pluck(freq(note + 36), 2.2, 1.6), 0.3)
        if drums:
            for step in range(8):
                t = start + step * beat * 0.5
                if step % 4 == 0:
                    track.add(t, kick(), 0.9)
                if step % 4 == 2:
                    track.add(t, snare(), 0.55)
                track.add(t, hat(), 0.18)
            if b % 4 == 3:
                for k, f in enumerate((140.0, 120.0, 100.0, 85.0)):
                    track.add(start + 3 * beat + k * beat * 0.25, tom(f), 0.55)
    samples = track.finish(peak)
    path = os.path.join(HERE, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, x)) * 32767)) for x in samples))
    print(name, "%.1f s" % (len(samples) / RATE))


A = 57
D = 62
render("SW_DD_Music_Menu", 60, 8, [(A, "m"), (A - 4, "M"), (A + 3, "M"), (A - 2, "M")], None, 0.55,
       melody_scale=[0, 3, 5, 7, 10, 12], arp_every=0.5, pluck_gain=0.32)
render("SW_DD_Music_Prep", 84, 8, [(D, "M"), (D - 5, "M"), (D - 3, "m"), (D - 7, "M")], None, 0.55,
       melody_scale=[0, 2, 4, 7, 9, 12], arp_every=0.5, pluck_gain=0.34)
render("SW_DD_Music_Wave", 132, 16, [(A, "m"), (A - 4, "M"), (A + 3, "M"), (A - 2, "M"), (A, "m"), (A - 4, "M"), (A - 5, "M"), (A - 5, "M")], None, 0.6,
       drums=True, melody_scale=[0, 3, 5, 7, 10], arp_every=0.25, pluck_gain=0.24)
