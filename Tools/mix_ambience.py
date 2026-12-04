"""Mixes the Essential Ambience recordings (SourceArt/EssentialAmbience) into the game's four looping beds in Audio/.
  py Tools/mix_ambience.py      (needs numpy and scipy), then Tools/import_audio.py in Unreal
"""
import os, warnings
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfiltfilt

warnings.simplefilter("ignore")  # the pack's WAVs carry extra chunks
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RATE = 48000


def take(name):
    rate, x = wavfile.read(f"{ROOT}/SourceArt/EssentialAmbience/Ambience_{name}.wav")
    assert rate == RATE and x.dtype == np.int16, name
    x = x / 32768.0
    return x / x.std()  # every take starts equally loud


def seamless(x, seconds, fade=3.0):
    """Repeats x with equal-power crossfades to exactly `seconds`, ending where it begins."""
    n, f = int(seconds * RATE), int(fade * RATE)
    hop = len(x) - f
    reps = max(1, round(n / hop))
    up = np.sin(np.linspace(0, np.pi / 2, f))[:, None]
    x = np.concatenate([x[:f] * up, x[f:-f], x[-f:] * up[::-1]])
    out = np.zeros((n, 2))
    for i in range(reps):
        at = (np.arange(len(x)) + int(i * n / reps)) % n  # wraps round, so there is no seam
        np.add.at(out, at, x)
    return out


def once(x, seconds, at):
    out, n = np.zeros((int(seconds * RATE), 2)), len(x)
    f = int(1.5 * RATE)
    w = np.ones((n, 1)); w[:f, 0], w[-f:, 0] = np.linspace(0, 1, f), np.linspace(1, 0, f)
    out[int(at * RATE):int(at * RATE) + n] = x * w
    return out


def low(x, hz):
    p = RATE  # wrap the ends round so the filter sees a loop, not an edge
    y = sosfiltfilt(butter(2, hz, fs=RATE, output="sos"), np.concatenate([x[-p:], x, x[:p]]), axis=0)
    return y[p:-p]


def write(name, x, rms_db, mono=False):
    x = x.mean(axis=1, keepdims=True) if mono else x
    x = x * 10 ** (rms_db / 20) / np.sqrt((x ** 2).mean())
    peak = abs(x).max()
    # No seam: the jump from the last sample to the first is no bigger than any other step.
    seam, step = abs(x[0] - x[-1]).max(), abs(np.diff(x, axis=0)).max()
    assert peak < 0.7 and seam <= step, (name, peak, seam, step)
    wavfile.write(f"{ROOT}/Audio/{name}.wav", RATE, (x * 32767).astype(np.int16))
    print(f"{name:14} {len(x) / RATE:5.1f} s  rms {rms_db} dBFS  peak {20 * np.log10(peak):.1f} dBFS  seam {seam:.4f} (largest step {step:.4f})")


L = 60.0
far = lambda n, at, hz, g: g * low(once(take(n), L, at), hz)  # heard across the water: the top is gone
write("AMB_Harbour", low(seamless(take("Skyline_1"), L), 2500) + 0.45 * low(seamless(take("Waves_1"), L), 3000)
      + far("Skyline_3_Siren", 12, 900, 0.55) + far("Skyline_2_Car_Horn", 38, 1200, 0.30), -30)
write("AMB_Water", low(seamless(take("Seaside_Calm_2_without Animal"), 22), 5000), -26, mono=True)
write("AMB_Club", low(seamless(take("Restaurant_3_Walla"), 24), 600), -22, mono=True)  # through a closed door
write("AMB_Warehouse", low(seamless(take("Basement_2_Hum"), 24), 800), -26, mono=True)
