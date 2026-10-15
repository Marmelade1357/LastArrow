"""
Erzeugt die Sounds des Sturmgewehrs (Schuss, Magazin raus und rein, Verschluss, Hülse) als WAV-Dateien: SW_LA_<Name>.wav.
Der Editor-Befehl LAImportTripo -Sounds importiert sie nach /Game/LastArrow/Audio.

Aufruf:  python -I make_gun_sounds.py
"""
import math
import os
import random
import struct
import wave

RATE = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
random.seed(11)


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


def finish(samples, peak, fade_in=0.001, fade_out=0.01):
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
    path = os.path.join(HERE, 'SW_LA_%s.wav' % name)
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1.0, min(1.0, s)) * 32767)) for s in samples))
    print(name, len(samples) / RATE, 's')


sounds = {}


def gun_shot():
    lp = Lowpass(2500)
    def f(t):
        crack = noise() * decay(t, 90) * 1.0
        thump = sine(120.0 - 70.0 * min(t / 0.12, 1.0), t) * decay(t, 20) * 1.1
        tail = lp(noise(), 3000.0 * decay(t, 7) + 250.0) * decay(t, 9) * 0.6
        return crack + thump + tail
    return render(0.4, f)
sounds['GunShot'] = (gun_shot(), 0.9)


def click(t, t0, freq, length=0.03, vol=1.0):
    d = t - t0
    if d < 0:
        return 0.0
    return (sine(freq, d) * 0.5 + noise() * 0.5) * decay(d, 1.0 / length * 3.0) * vol


def mag_out():
    return render(0.22, lambda t: click(t, 0.0, 1700, 0.02, 0.8) + click(t, 0.06, 900, 0.05, 0.6) + noise() * decay(max(t - 0.05, 0), 25) * 0.15 * (1 if t > 0.05 else 0))
sounds['MagOut'] = (mag_out(), 0.6)


def mag_in():
    def f(t):
        thunk = sine(150.0, max(t - 0.04, 0)) * decay(max(t - 0.04, 0), 28) * (1.0 if t > 0.04 else 0.0)
        return click(t, 0.0, 1200, 0.025, 0.6) + thunk * 1.0 + click(t, 0.075, 2200, 0.02, 0.7)
    return render(0.26, f)
sounds['MagIn'] = (mag_in(), 0.65)


def bolt():
    return render(0.3, lambda t: click(t, 0.0, 800, 0.03, 0.9) + click(t, 0.09, 1500, 0.025, 0.9) + click(t, 0.2, 600, 0.04, 0.5))
sounds['Bolt'] = (bolt(), 0.55)


def shell():
    return render(0.18, lambda t: (sine(3300.0, t) * 0.6 + sine(5100.0, t) * 0.3 + sine(7300.0, t) * 0.15) * decay(t, 38) * 0.5)
sounds['Shell'] = (shell(), 0.35)

for name, (samples, peak) in sounds.items():
    save(name, finish(samples, peak))
print('fertig:', len(sounds), 'Sounds')
