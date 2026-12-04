"""Locke's car: a late-forties straight six, as two seamless loops in Audio/.
  py Tools/make_engine.py      (needs numpy), then Tools/import_audio.py in Unreal

SFX_EngineIdle is the engine ticking over at 650 rpm, SFX_EngineDrive pulling at 1800 rpm. ADLCar plays both,
pitches them to the engine speed and fades between them on the throttle.

How it's made: a six fires three times a turn. Each firing is a pulse of gas down the exhaust, and every
cylinder is a little different, so the pattern repeats once every two turns (that unevenness is what makes an
engine sound like an engine and not a buzz). The pulse train is shaped by the pipe and silencer, which ring at a
few low notes, and some combustion hiss rides on each pulse. All filtering is done round the whole loop at once
(FFT), so the end runs straight into the start.
"""
import os, wave
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RATE = 48000
SECONDS = 2.0
R = np.random.default_rng(1948)


def resonance(f, centre, width, gain):
    """A ringing note (two-pole band-pass) as a frequency response."""
    return gain / (1 + 1j * (f / centre - centre / np.maximum(f, 1e-3)) * centre / width)


def engine(rpm, load):
    n = int(SECONDS * RATE)
    fire = rpm / 60 * 3                                   # firings a second
    count = round(fire * SECONDS)                          # whole firings in the loop, so it closes
    fire = count / SECONDS
    cyl = 1 + R.normal(0, 0.10 + 0.08 * load, 6)           # how hard each cylinder fires
    pulses = np.zeros(n)
    env = np.zeros(n)
    tau = int(RATE * (0.006 - 0.002 * load))
    shape = np.exp(-np.arange(tau * 6) / tau)
    for k in range(count):
        at = (k / fire + R.normal(0, 0.00025)) * RATE      # a little uneven in time
        a = cyl[k % 6] * (1 + R.normal(0, 0.05))
        i = int(at) % n
        pulses[i] += a * (1 - (at - int(at)))
        pulses[(i + 1) % n] += a * (at - int(at))
        idx = (np.arange(len(shape)) + i) % n
        env[idx] += a * shape

    f = np.fft.rfftfreq(n, 1 / RATE)
    pipe = (resonance(f, 85, 60, 1.0) + resonance(f, 190, 90, 0.7) + resonance(f, 410 + 120 * load, 220, 0.45 + 0.3 * load)
            + resonance(f, 1100, 900, 0.08 + 0.12 * load))
    pipe *= 1 / (1 + (f / (1400 + 1600 * load)) ** 4)       # the silencer takes the top off
    pipe *= f / np.sqrt(f ** 2 + 30 ** 2)                    # nothing below hearing
    thump = np.fft.irfft(np.fft.rfft(pulses) * pipe, n)

    hiss = np.fft.irfft(np.fft.rfft(R.normal(0, 1, n)) * resonance(f, 900, 1400, 1.0) / (1 + (f / 3500) ** 4), n)
    hiss *= env / env.max()

    whine = np.fft.irfft(np.fft.rfft(R.normal(0, 1, n)) * resonance(f, rpm / 60 * 7, 40, 1.0), n)  # gears and fan, faint

    x = thump / np.abs(thump).max() + (0.10 + 0.22 * load) * hiss / np.abs(hiss).max() + 0.03 * whine / np.abs(whine).max()
    x = np.tanh(x * (1.2 + 1.3 * load)) / np.tanh(1.2 + 1.3 * load)  # a rougher edge when it's working
    x -= x.mean()
    return x / np.abs(x).max() * 0.7                         # about -3 dBFS


def save(name, x):
    with wave.open(os.path.join(ROOT, "Audio", name + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    print(name, f"{len(x) / RATE:.1f} s")


if __name__ == "__main__":
    idle, drive = engine(650, 0.0), engine(1800, 1.0)
    for x in (idle, drive):  # check: the loop closes without a click
        assert abs(x[0] - x[-1]) < 0.2, "seam"
    save("SFX_EngineIdle", idle)
    save("SFX_EngineDrive", drive)
