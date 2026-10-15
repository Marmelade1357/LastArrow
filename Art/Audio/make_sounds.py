"""
Erzeugt die Soundeffekte des Bogens und der Kobolde als WAV-Dateien (synthetisch, ohne Fremddateien).
Der Editor-Befehl DDBuildBowFx importiert sie nach /Game/DuckDefense/Audio (SW_DD_<Name>).

Aufruf:  python -I make_sounds.py
"""
import math
import os
import random
import struct
import wave

RATE = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
random.seed(7)


def n(duration):
    return int(RATE * duration)


class Lowpass:
    def __init__(self, cutoff):
        self.a = 1.0 - math.exp(-2.0 * math.pi * cutoff / RATE)
        self.y = 0.0

    def __call__(self, x, cutoff=None):
        if cutoff is not None:
            self.a = 1.0 - math.exp(-2.0 * math.pi * cutoff / RATE)
        self.y += self.a * (x - self.y)
        return self.y


def noise():
    return random.uniform(-1.0, 1.0)


def decay(t, rate):
    return math.exp(-t * rate)


def sine(freq, t, phase=0.0):
    return math.sin(2.0 * math.pi * freq * t + phase)


def render(duration, fn):
    return [fn(i / RATE) for i in range(n(duration))]


def finish(samples, peak, fade_in=0.002, fade_out=0.01):
    # weich begrenzen, auf Spitzenwert normieren, Ein- und Ausblenden gegen Knackser
    soft = [math.tanh(1.6 * s) for s in samples]
    top = max(max(abs(s) for s in soft), 1e-6)
    soft = [s / top * peak for s in soft]
    fi, fo = n(fade_in), n(fade_out)
    for i in range(min(fi, len(soft))):
        soft[i] *= i / max(fi, 1)
    for i in range(min(fo, len(soft))):
        soft[len(soft) - 1 - i] *= i / max(fo, 1)
    return soft


def save(name, samples):
    path = os.path.join(HERE, 'SW_DD_%s.wav' % name)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))
    print(name, len(samples) / RATE, 's')


sounds = {}

# Spannen: knarzendes Holz und Sehne, die Tonhöhe steigt mit der Spannung
def draw():
    lp = Lowpass(380)
    lp2 = Lowpass(2200)
    def f(t):
        d = 0.9
        rise = t / d
        stick = 0.5 + 0.5 * sine(18.0 + 14.0 * rise, t)             # Haften und Rutschen
        creak = sine(95.0 + 120.0 * rise * rise, t) * 0.35 + sine(190.0 + 240.0 * rise * rise, t) * 0.18
        grit = lp(noise()) * 2.2 * stick + lp2(noise()) * 0.25 * stick
        env = min(t / 0.08, 1.0) * (0.55 + 0.45 * rise) * (1.0 if t < d - 0.08 else (d - t) / 0.08)
        return (creak * stick + grit) * env
    return render(0.9, f)
sounds['Draw'] = (draw(), 0.55)


def nock():
    lp = Lowpass(5000)
    return render(0.09, lambda t: (lp(noise()) * decay(t, 90) + sine(1300, t) * decay(t, 70) * 0.5 + sine(540, t) * decay(t, 50) * 0.4))
sounds['Nock'] = (nock(), 0.5)


def stage_tick():
    return render(0.07, lambda t: sine(820, t) * decay(t, 85) + sine(1640, t) * decay(t, 110) * 0.4 + noise() * decay(t, 300) * 0.3)
sounds['StageTick'] = (stage_tick(), 0.45)


def stage_full():
    def f(t):
        env = min(t / 0.01, 1.0) * decay(t, 7)
        return (sine(880, t) * 0.6 + sine(1320, t) * 0.5 + sine(1760, t) * 0.25) * env
    return render(0.4, f)
sounds['StageFull'] = (stage_full(), 0.5)


def release(base, length, thump):
    lp = Lowpass(3500)
    def f(t):
        bend = 1.0 + 0.07 * decay(t, 25)
        tone = sum(sine(base * k * bend, t) * (1.0 / k) * decay(t, 9 + 5 * k) for k in (1, 2, 3, 4))
        whip = lp(noise()) * decay(t, 70) * 1.4
        low = sine(70.0 * (1.0 + decay(t, 30)), t) * decay(t, 25) * thump
        return tone * 0.7 + whip + low
    return render(length, f)
sounds['ReleaseLight'] = (release(230, 0.4, 0.2), 0.7)
sounds['ReleaseFull'] = (release(150, 0.6, 0.7), 0.85)


def whoosh():
    lp = Lowpass(1500)
    d = 0.45
    def f(t):
        env = math.sin(math.pi * min(t / d, 1.0)) ** 1.6
        return lp(noise(), 1800.0 * (1.0 - t / d) + 350.0) * env * 2.0
    return render(d, f)
sounds['Whoosh'] = (whoosh(), 0.4)


def hit_flesh():
    lp = Lowpass(900)
    def f(t):
        sweep = 150.0 - 90.0 * min(t / 0.12, 1.0)
        return sine(sweep, t) * decay(t, 24) + lp(noise()) * decay(t, 38) * 1.1
    return render(0.2, f)
sounds['HitFlesh'] = (hit_flesh(), 0.75)


def hit_head():
    lp = Lowpass(900)
    def f(t):
        ring = (sine(1250, t) * 0.6 + sine(1870, t) * 0.4 + sine(2490, t) * 0.18) * decay(t, 11)
        thump = sine(160.0 - 80.0 * min(t / 0.1, 1.0), t) * decay(t, 28)
        return ring * 0.7 + thump * 0.8 + lp(noise()) * decay(t, 50) * 0.5
    return render(0.4, f)
sounds['HitHead'] = (hit_head(), 0.7)


def hit_kill():
    lp = Lowpass(1400)
    def f(t):
        crunch = lp(noise()) * (decay(t, 20) + 0.7 * decay(max(t - 0.05, 0.0), 22) * (1 if t > 0.05 else 0) + 0.5 * decay(max(t - 0.11, 0.0), 24) * (1 if t > 0.11 else 0))
        thump = sine(110.0 - 50.0 * min(t / 0.2, 1.0), t) * decay(t, 12)
        return crunch * 1.1 + thump * 0.9
    return render(0.5, f)
sounds['HitKill'] = (hit_kill(), 0.8)


def hit_wood():
    lp = Lowpass(2600)
    def f(t):
        return (sine(210, t) * 0.8 + sine(330, t) * 0.5 + sine(470, t) * 0.25) * decay(t, 32) + lp(noise()) * decay(t, 90) * 0.7
    return render(0.28, f)
sounds['HitWood'] = (hit_wood(), 0.7)


def stick_ground():
    lp = Lowpass(520)
    return render(0.22, lambda t: sine(95.0 - 25.0 * min(t / 0.1, 1.0), t) * decay(t, 32) + lp(noise()) * decay(t, 55) * 1.1)
sounds['StickGround'] = (stick_ground(), 0.6)


def kobold_hurt():
    def f(t):
        d = 0.24
        x = t / d
        freq = 520.0 + 700.0 * math.sin(math.pi * min(x, 1.0) * 0.8) + 40.0 * sine(32, t)   # Hochquieken mit Zittern
        env = min(t / 0.015, 1.0) * decay(t, 7)
        return (sine(freq, t) * 0.7 + sine(freq * 2.01, t) * 0.25 + noise() * 0.05) * env
    return render(0.26, f)
sounds['KoboldHurt'] = (kobold_hurt(), 0.55)


def kobold_die():
    def f(t):
        x = min(t / 0.5, 1.0)
        freq = 950.0 - 700.0 * x + 55.0 * sine(24, t)
        env = min(t / 0.015, 1.0) * decay(t, 5.5)
        return (sine(freq, t) * 0.7 + sine(freq * 1.5, t) * 0.25 + noise() * 0.06) * env
    return render(0.55, f)
sounds['KoboldDie'] = (kobold_die(), 0.6)


def empty():
    lp = Lowpass(3500)
    return render(0.1, lambda t: lp(noise()) * decay(t, 120) + sine(420, t) * decay(t, 90) * 0.4)
sounds['Empty'] = (empty(), 0.4)


def fire_ignite():
    lp = Lowpass(900)
    pops = [random.uniform(0.05, 0.5) for _ in range(14)]
    def f(t):
        env = math.sin(math.pi * min(t / 0.6, 1.0)) ** 0.8
        body = lp(noise(), 400.0 + 1800.0 * min(t / 0.25, 1.0)) * env * 1.6
        crackle = sum(noise() * decay(t - p, 180) for p in pops if t >= p) * 0.9
        return body + crackle
    return render(0.65, f)
sounds['FireIgnite'] = (fire_ignite(), 0.6)


def ice_hit():
    freqs = [(2400, 0.0), (3150, 0.03), (3900, 0.06), (4800, 0.09), (2900, 0.12)]
    def f(t):
        out = 0.0
        for fr, start in freqs:
            if t >= start:
                out += sine(fr, t - start) * decay(t - start, 14) * 0.4
        return out + noise() * decay(t, 90) * 0.3
    return render(0.55, f)
sounds['IceHit'] = (ice_hit(), 0.5)


def explode():
    lp = Lowpass(700)
    def f(t):
        boom = sine(70.0 - 38.0 * min(t / 0.5, 1.0), t) * decay(t, 3.6) * 1.2
        rumble = lp(noise(), 900.0 * decay(t, 4) + 80.0) * decay(t, 3.2) * 2.2
        crack = noise() * decay(t, 45) * 0.8
        return boom + rumble + crack
    return render(1.1, f)
sounds['Explode'] = (explode(), 0.95)


def switch():
    return render(0.11, lambda t: sine(900.0 + 500.0 * min(t / 0.08, 1.0), t) * decay(t, 35) * 0.6 + noise() * decay(t, 200) * 0.25)
sounds['Switch'] = (switch(), 0.4)

for name, (samples, peak) in sounds.items():
    save(name, finish(samples, peak))
print('fertig:', len(sounds), 'Sounds')
