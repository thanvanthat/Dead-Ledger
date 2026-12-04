"""The car's crash and the traffic's horn, made from scratch into Audio/ (no recordings, no licences).
  py Tools/make_car_sounds.py      (needs numpy), then Tools/import_audio.py in Unreal

SFX_Crunch: a car hitting something solid. A low thump (the body's mass), then the sheet steel buckling in a few
quick folds (each one rings at many unrelated notes, which is what makes metal sound like metal and not a bell),
a scatter of glass from a lamp, and grit settling. ADLCar plays it louder the harder you hit.
SFX_Horn: a 1930s electric horn. A steel diaphragm buzzed by a magnet: a rough square-ish tone on two notes a
third apart (most cars of the day had a pair), shaped by the trumpet, which rings at a couple of high notes.
"""
import os, wave
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RATE = 48000
R = np.random.default_rng(1937)


def band(x, lo, hi):
    """Keep lo..hi Hz (soft edges), by FFT."""
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    gain = 1 / (1 + (lo / np.maximum(f, 1)) ** 4) / (1 + (f / hi) ** 4)
    return np.fft.irfft(np.fft.rfft(x) * gain, len(x))


def ring(n, at, freqs, decays, amps):
    """Partials struck at sample `at`, each dying away."""
    t = np.arange(n - at) / RATE
    out = np.zeros(n)
    for f, d, a in zip(freqs, decays, amps):
        out[at:] += a * np.sin(2 * np.pi * f * t + R.uniform(0, 2 * np.pi)) * np.exp(-t / d)
    return out


def crunch():
    n = int(1.3 * RATE)
    t = np.arange(n) / RATE
    x = 0.9 * np.sin(2 * np.pi * 62 * t) * np.exp(-t / 0.09) * (1 - np.exp(-t / 0.002))         # thump
    x += 0.6 * band(R.normal(0, 1, n), 80, 900) * np.exp(-t / 0.05)                               # the blow
    for k, at in enumerate(np.sort(R.uniform(0, 0.16, 5))):                                       # the folds
        s = int(at * RATE)
        m = 24
        x += (0.5 / (1 + 0.4 * k)) * ring(n, s, R.uniform(180, 3200, m), R.uniform(0.05, 0.35, m), R.uniform(0.2, 1.0, m)) / m * 3
        x[s:] += 0.25 * band(R.normal(0, 1, n - s), 1500, 7000) * np.exp(-np.arange(n - s) / RATE / 0.025)
    for at in R.uniform(0.03, 0.55, 16):                                                          # glass
        s = int(at * RATE)
        x += 0.08 * ring(n, s, R.uniform(3000, 8500, 3), R.uniform(0.015, 0.06, 3), R.uniform(0.5, 1, 3))
    grit = band(R.normal(0, 1, n), 2000, 9000) * (R.random(n) < 0.004)                            # settling
    x += 0.5 * grit * np.exp(-t / 0.4)
    x = np.tanh(x * 1.6)                                                                          # crushed, not clean
    x *= np.minimum(1, (n - np.arange(n)) / (0.15 * RATE))                                        # fade the tail
    return x / np.abs(x).max() * 0.89


def horn():
    n = int(0.75 * RATE)
    t = np.arange(n) / RATE
    x = np.zeros(n)
    for f in (370.0, 466.0):                                                                      # F#4 and A#4
        wob = 1 + 0.004 * np.sin(2 * np.pi * 9 * t)                                               # the diaphragm isn't steady
        phase = 2 * np.cumsum(np.pi * f * wob / RATE)
        x += np.tanh(4 * np.sin(phase))                                                           # buzzy square
    x += 0.3 * band(R.normal(0, 1, n), 2000, 6000) * np.abs(np.sin(np.pi * 370 * t))              # rasp on each buzz
    f = np.fft.rfftfreq(n, 1 / RATE)
    trumpet = 0.3 + 1 / (1 + ((f - 1300) / 350) ** 2) + 0.6 / (1 + ((f - 2600) / 500) ** 2)
    x = np.fft.irfft(np.fft.rfft(x) * trumpet / (1 + (f / 5000) ** 4), n)
    env = np.minimum(1, t / 0.02) * np.minimum(1, (0.75 - t) / 0.06)
    x *= env
    return x / np.abs(x).max() * 0.85


def save(name, x):
    with wave.open(os.path.join(ROOT, "Audio", name + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    print(name, f"{len(x) / RATE:.2f} s")


if __name__ == "__main__":
    for name, x in (("SFX_Crunch", crunch()), ("SFX_Horn", horn())):
        assert np.abs(x).max() < 0.9 and abs(x[-1]) < 0.01, name    # headroom, and no click at the end
        save(name, x)
