"""Speaks every line in DLStory.cpp and DLIntro.cpp into Audio/Voice/VO_*.wav. Runs offline on the CPU.

  python make_voices.py <folder with kokoro-v1.0.onnx and voices-v1.0.bin> [only keys containing one of these, comma-separated]

Needs numpy, scipy and kokoro-onnx (MIT). The voices are Kokoro-82M v1.0 (Apache 2.0): nobody real is imitated.
Model files: https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0
On Python 3.14: pip install onnxruntime espeakng-loader phonemizer scipy, then pip install --no-deps --ignore-requires-python kokoro-onnx
Afterwards run Tools/import_audio.py.
"""
import os, re, sys
import numpy as np
from scipy import signal
from scipy.io import wavfile
from scipy.ndimage import maximum_filter1d, uniform_filter1d

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT = os.path.join(ROOT, "Audio", "Voice")
SR = 24000
TARGET = -19.0  # LUFS of every recording, so nobody has to reach for the volume

# who: (mix of voices, speed, accent, bass dB, presence dB)
WHO = {
    "ashby":   ({"bm_george": 0.75, "bm_lewis": 0.25}, 0.90, "en-gb", 2.5, 1.0),   # warm, patient: the killer
    "narrator": ({"bm_george": 0.75, "bm_lewis": 0.25}, 0.84, "en-gb", 4.0, 1.5),  # Ashby, writing it down
    "locke":   ({"am_michael": 0.6, "am_fenrir": 0.4}, 0.93, "en-us", 2.0, 1.5),
    "locke_slim": ({"af_kore": 0.5, "af_sarah": 0.5}, 0.93, "en-us", 1.0, 1.0),
    "cole":    ({"am_onyx": 0.7, "am_fenrir": 0.3}, 1.02, "en-us", 2.0, 2.0),
    "marla":   ({"af_bella": 0.8, "af_nicole": 0.2}, 0.95, "en-us", 1.5, 1.0),
    "eddie":   ({"bm_fable": 0.6, "bm_daniel": 0.4}, 1.0, "en-gb", 1.0, 1.0),
    "inez":    ({"bf_emma": 0.7, "bf_isabella": 0.3}, 0.95, "en-gb", 1.0, 1.0),
    "pell":    ({"am_adam": 0.6, "bm_daniel": 0.4}, 0.9, "en-gb", 2.0, 0.5),       # the coroner: dry, tired
    "victor":  ({"bm_daniel": 0.6, "am_echo": 0.4}, 0.92, "en-gb", 0.0, 0.0),
    "dispatch": ({"af_kore": 0.5, "af_aoede": 0.5}, 1.1, "en-us", 0.0, 2.0),
    "cop1":    ({"am_puck": 1.0}, 1.12, "en-us", 0.0, 3.0),
    "cop2":    ({"am_fenrir": 1.0}, 1.12, "en-us", 0.0, 3.0),
    "cop3":    ({"am_eric": 1.0}, 1.12, "en-us", 0.0, 3.0),
}
# where: (seconds of echo, its level in dB, first bounce in s)
ROOM = {"warehouse": (1.5, -15, 0.035), "street": (0.45, -24, 0.07), "works": (0.9, -19, 0.05), "hill": (1.3, -23, 0.06), "open": (0.3, -32, 0.05), "book": (0.5, -25, 0.012)}
PLACE = {"talk_ashby_1": "warehouse", "talk_ashby_5": "hill", "talk_ashby_7": "open", "talk_cole_works": "works"}

STR = r'"((?:[^"\\]|\\.)*)"'
unq = lambda s: s.replace('\\"', '"').replace("\\n", "\n")


def script():
    """Every spoken line: (key, who, where, words)."""
    src = lambda f: open(os.path.join(ROOT, "Source", "DeadLedger", "Private", f), encoding="utf-8").read()
    S, I = src("DLStory.cpp"), src("DLIntro.cpp")
    out = []
    body = S[S.index("Talks()"):S.index("Clues()")]
    for m in re.finditer(r'\{ "(talk_\w+)", "\w+", \d, \{(.*?)\} \} \}', body, re.S):
        for i, (who, line) in enumerate(re.findall(r'T\("(\w+)"\), T\(' + STR + r'\)', m[2] + "}")):
            where = PLACE.get(m[1], "street")
            out.append((f"{m[1]}_{i}", who, where, unq(line)))
            if who == "locke": out.append((f"{m[1]}_{i}_slim", "locke_slim", where, unq(line)))
    # Locke's choices after a talk (one per line in Asks()): his line, then the reply. Numbered in order per talk.
    body, count = S[S.index("const TArray<FDLAsk>& Asks()"):S.index("TArray<const FDLAsk*> AsksFor")], {}
    for row in body.splitlines():
        m = re.match(r'\s*\{ "(talk_\w+)", EDLAsk::\w+, (?:NAME_None|"\w+"), T\(' + STR + r'\)(.*)$', row)
        if not m: continue
        n = count[m[1]] = count.get(m[1], -1) + 1
        key, where = f"{m[1]}_ask{n}", PLACE.get(m[1], "street")
        out += [(f"{key}_0", "locke", where, unq(m[2])), (f"{key}_0_slim", "locke_slim", where, unq(m[2]))]
        for i, (who, line) in enumerate(re.findall(r'T\("(\w+)"\), T\(' + STR + r'\)', m[3]), 1):
            out.append((f"{key}_{i}", who, where, unq(line)))
    assert sum(k.endswith("_0_slim") and "_ask" in k for k, *_ in out) > 30, "the asks moved"
    body = S[S.index("Chapters()"):S.index("const TArray<FDLCast>")]
    chapters = re.findall(r'\{ T\(' + STR + r'\), T\(' + STR + r'\) \}', body)
    for c, pair in enumerate(chapters, 1):
        for i, line in enumerate(pair): out.append((f"chapter_{c}_{i}", "narrator", "book", unq(line)))
    intro = re.findall(r'false, TEXT\(' + STR + r'\)', I[I.index("GCaptions[]"):])
    for i, line in enumerate(intro): out.append((f"intro_{i}", "narrator", "book", unq(line)))
    for key, line in re.findall(r'\{ "(tape_\w+)", \d, T\("[^"]*"\), T\(' + STR + r'\)', S):
        out.append((key, "victor", "clean tape" if key == "tape_copy" else "tape", unq(line).split("\n")[0].strip('"')))
    assert len(chapters) == 7 and len(intro) == 5 and sum(k.startswith("talk_") for k, *_ in out) > 60, "the script moved"
    for who in ("ashby", "marla", "cole", "eddie", "inez", "pell"): out.append((f"nothing_{who}", who, "street", "You've got nothing, Detective."))
    out.append(("dispatch", "dispatch", "radio", "All units, the detective is armed and unstable. Bring the detective in."))
    shout = {"cop_stop": ["Police! Stop right there!", "There! That's the detective!", "Drop it! Hands where I can see them!", "I see them! Over here!"],
             "cop_lost": ["I've lost them.", "Where did they go?", "Spread out. They can't be far."]}
    for k, lines in shout.items():
        for i, line in enumerate(lines): out.append((f"{k}_{i + 1}", f"cop{i % 3 + 1}", "shout", line))
    return out


def spoken(t):
    t = t.replace("4471", "forty-four seventy-one").replace("Mrs.", "Missus").replace('"', "")
    return re.sub(r"\s+", " ", t).strip()


def trim(x):
    """Quiet ends off, with room for a soft first letter."""
    loud = np.flatnonzero(uniform_filter1d(np.abs(x), int(0.01 * SR)) > 0.004 * np.abs(x).max())
    return x[max(0, loud[0] - int(0.08 * SR)):loud[-1] + int(0.12 * SR)]


def shelf(x, hz, db, high=False):
    b, a = signal.butter(1, hz, "high" if high else "low", fs=SR)
    return x + (10 ** (db / 20) - 1) * signal.lfilter(b, a, x)


def loudness(x):
    """Integrated LUFS (BS.1770 K-weighting, 0.4 s blocks, both gates)."""
    def rbj(f0, q, db=None):
        w = 2 * np.pi * f0 / SR; c, al = np.cos(w), np.sin(w) / (2 * q)
        if db is None: return np.array([(1 + c) / 2, -(1 + c), (1 + c) / 2]), np.array([1 + al, -2 * c, 1 - al])
        A = 10 ** (db / 40); s = 2 * np.sqrt(A) * al
        return (np.array([A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s)]),
                np.array([(A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s]))
    x = np.atleast_2d(x.T).T
    p = 0
    for ch in range(x.shape[1]):
        y = x[:, ch]
        for b, a in (rbj(1681.97, 0.7072, 4.0), rbj(38.135, 0.5003)): y = signal.lfilter(b / a[0], a / a[0], y)
        n, h = int(0.4 * SR), int(0.1 * SR)
        y = np.pad(y, (0, max(0, n - len(y))))
        p = p + np.array([np.mean(y[i:i + n] ** 2) for i in range(0, len(y) - n + 1, h)])
    if x.shape[1] == 1: p = p * 2  # a mono file plays from both speakers
    lu = -0.691 + 10 * np.log10(p + 1e-12)
    k = p[lu > -70]
    k = k[-0.691 + 10 * np.log10(k) > -0.691 + 10 * np.log10(k.mean()) - 10]
    return -0.691 + 10 * np.log10(k.mean())


def compress(x, at=-24.0, ratio=3.0):
    env = np.sqrt(uniform_filter1d(x ** 2, int(0.02 * SR)) + 1e-12)
    over = np.maximum(0, 20 * np.log10(env) - at)
    gain = -over * (1 - 1 / ratio)
    return x * 10 ** (uniform_filter1d(gain, int(0.06 * SR)) / 20)


def limit(x, top=10 ** (-1.5 / 20)):
    peak = np.abs(x).max(axis=1) if x.ndim == 2 else np.abs(x)
    n = int(0.004 * SR)
    gain = np.minimum(1, top / np.maximum(maximum_filter1d(peak, 2 * n + 1), 1e-9))
    gain = uniform_filter1d(gain, n)
    return np.clip(x * (gain[:, None] if x.ndim == 2 else gain), -top, top)


def room(x, where, rng):
    secs, db, gap = ROOM[where]
    n = int((secs + 0.1) * SR)
    t = np.arange(n) / SR
    out = []
    dry = np.pad(x, (0, n))
    for _ in range(2):  # a different echo in each ear
        ir = rng.standard_normal(n) * 10 ** (-3 * t / secs)
        ir[:int(gap * SR)] = 0
        ir = signal.lfilter(*signal.butter(1, 4200, fs=SR), ir)
        ir = signal.lfilter(*signal.butter(1, 250, "high", fs=SR), ir)
        ir *= 10 ** (db / 20) / np.sqrt(np.sum(ir ** 2))
        out.append(dry + signal.fftconvolve(dry, ir)[:len(dry)])
    return np.stack(out, 1)


def radio(x, where, rng):
    """The dead man's voice, off tape and over the air. The fake is too clean, and the player can hear that."""
    if where == "clean tape":
        return signal.sosfilt(signal.butter(2, [180, 5200], "band", fs=SR, output="sos"), x)
    x = np.pad(x, (int(0.45 * SR), int(0.5 * SR)))
    t = np.arange(len(x)) / SR
    if where == "tape":  # a worn motor: slow drift and a little flutter
        x = np.interp(t + 0.0012 * np.sin(2 * np.pi * 0.7 * t) + 0.00012 * np.sin(2 * np.pi * 7.3 * t), t, x)
    x = np.tanh(x / (np.abs(x).max() + 1e-9) * 2.2)
    hiss = rng.standard_normal(len(x)) * (0.05 if where == "tape" else 0.03) * (1 + 0.4 * np.sin(2 * np.pi * 0.31 * t))
    crack = (rng.random(len(x)) > 0.9995) * rng.standard_normal(len(x)) * 0.8
    y = signal.sosfilt(signal.butter(4, [340, 3300], "band", fs=SR, output="sos"), x + hiss + crack)
    fade = int(0.05 * SR)
    y[:fade] *= np.linspace(0, 1, fade); y[-fade:] *= np.linspace(1, 0, fade)
    return y


def master(x, who, where, rng):
    _, _, _, bass, air = WHO[who]
    x = signal.sosfilt(signal.butter(2, 75, "high", fs=SR, output="sos"), x)
    x = compress(x / np.abs(x).max() * 0.5)
    x = shelf(shelf(x, 160, bass), 3000, air, True)
    if where in ("tape", "clean tape", "radio"): x = radio(x, where, rng)
    elif where == "shout": x = np.tanh(x / np.abs(x).max() * 1.8)  # mono: the game places it in the street
    else: x = room(x, where, rng)
    for _ in range(3): x = limit(x * 10 ** ((TARGET - loudness(x)) / 20))
    return x


def main():
    from kokoro_onnx import Kokoro
    model, only = sys.argv[1], [o for o in (sys.argv[2] if len(sys.argv) > 2 else "").split(",") if o]
    kokoro = Kokoro(os.path.join(model, "kokoro-v1.0.onnx"), os.path.join(model, "voices-v1.0.bin"))
    os.makedirs(OUT, exist_ok=True)
    bad, total = [], 0.0
    for n, (key, who, where, words) in enumerate(script()):
        if only and not any(o in key for o in only): continue
        mix, speed, lang, *_ = WHO[who]
        style = sum(w * kokoro.get_voice_style(v) for v, w in mix.items()).astype(np.float32)
        raw, sr = kokoro.create(spoken(words), voice=style, speed=speed, lang=lang, trim=False)
        raw = trim(np.asarray(raw, dtype=np.float64))
        assert sr == SR
        rng = np.random.default_rng(n)
        x = master(raw, who, where, rng)
        wavfile.write(os.path.join(OUT, f"VO_{key}.wav"), SR, np.round(x * 32767).astype(np.int16))
        rate = len(words) / (len(raw) / SR)
        lu, pk = loudness(x), 20 * np.log10(np.abs(x).max())
        ok = 5 < rate < 24 and abs(lu - TARGET) < 1.0 and pk < -1.0
        if not ok: bad.append(key)
        total += len(x) / SR
        print(f"{'  ' if ok else '! '}{key:24} {who:10} {len(x) / SR:5.1f} s  {rate:4.1f} letters/s  {lu:6.1f} LUFS  {pk:5.1f} dB", flush=True)
    print(f"{total:.0f} seconds of speech. Check: {bad or 'all good'}")


if __name__ == "__main__":
    main()
