"""Title-screen and opening music from ACE-Step 1.5 (MIT code and weights, runs offline).

Run AFTER Tools/Score/compose.ps1: the opening keeps the composer's braam from 44 s on, where the title card hits.
Re-running is safe: the braam tail is read back from the same file.

    uv run --project C:/Users/thanv/Desktop/ACE-Step-1.5 python Tools/Score/make_ace_music.py C:/Users/thanv/Desktop/ACE-Step-1.5

Models: ACE-Step/Ace-Step1.5 from Hugging Face into <ace>/checkpoints (vae, Qwen3-Embedding-0.6B, acestep-v15-turbo;
the 5Hz LM is not needed). Fixed seeds, so the same models give the same music. Then import with Tools/import_audio.py.
"""
import os, sys, tempfile
import numpy as np, soundfile as sf, torch, torchaudio

ACE = sys.argv[1]
AUDIO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Audio")
RATE = 44100
TITLE_AT = 44.0  # DLIntro TitleCardAt: the braam

CUES = {
    # name: (caption, seconds to generate, bpm, seed, target rms dBFS, peak ceiling dBFS)
    "MUS_Menu": ("1940s film noir jazz ballad, muted trumpet, smoky piano, brushed snare, upright bass, rain at night, "
                 "slow and melancholy, minor key, instrumental", 50, 66, 4113, -24.0, -3.0),
    "MUS_Intro": ("dark film noir orchestral overture, low strings, ticking clock, muted brass, slow menacing build "
                  "that keeps rising, minor key, cinematic, instrumental", 47, 80, 4471, -21.0, -1.5),
}


def generate(handler, caption, seconds, bpm, seed):
    from acestep.inference import GenerationParams, GenerationConfig, generate_music
    p = GenerationParams(caption=caption, lyrics="[Instrumental]", instrumental=True, duration=seconds, bpm=bpm,
                         keyscale="D minor", timesignature="4", seed=seed, thinking=False)
    c = GenerationConfig(batch_size=1, use_random_seed=False, seeds=[seed], audio_format="wav")
    r = generate_music(handler, None, p, c, save_dir=tempfile.mkdtemp())
    if not r.success: sys.exit("ACE-Step failed: %s" % r.error)
    x, sr = sf.read(r.audios[0]["path"], dtype="float32", always_2d=True)
    x = torchaudio.functional.resample(torch.from_numpy(x.T.copy()), sr, RATE).numpy().T
    return x if x.shape[1] == 2 else np.repeat(x[:, :1], 2, axis=1)


def ramp(n, up=True):
    r = np.sin(np.linspace(0, np.pi / 2, n)) ** 2  # equal-power-ish, no click
    return (r if up else r[::-1])[:, None]


def loop(x, fade=4.0):
    # Lay the last `fade` seconds over the start, so the end runs into the beginning with no seam.
    n = int(fade * RATE)
    head = x[:n] * ramp(n) + x[-n:] * ramp(n, False)
    return np.concatenate([head, x[n:-n]])


def level(x, rms_db, peak_db):
    rms = np.sqrt(np.mean(x ** 2))
    g = min(10 ** (rms_db / 20) / rms, 10 ** (peak_db / 20) / np.abs(x).max())
    return x * g


def main():
    sys.path.insert(0, ACE)
    from acestep.handler import AceStepHandler
    import acestep.core.generation.handler.init_service_downloads as downloads
    # ACE-Step counts its 5Hz LM (3.5 GB) as part of the main model and fetches it if missing. With thinking off it is
    # never used, so don't let start-up download it.
    downloads.check_main_model_exists = lambda *_: True
    # On a 4 GB card the DiT and text encoder fill it, so ACE-Step decodes the audio on the CPU, which stalls for
    # hours. Park them in system RAM while the VAE decodes on the GPU.
    decode = AceStepHandler._decode_generate_music_pred_latents
    def decode_on_gpu(self, *a, **k):
        parked = [m for m in (getattr(self, "model", None), getattr(self, "text_encoder", None)) if isinstance(m, torch.nn.Module)]
        for m in parked: m.to("cpu")
        torch.cuda.empty_cache()
        try:
            return decode(self, *a, **k)
        finally:
            for m in parked: m.to("cuda")
    AceStepHandler._decode_generate_music_pred_latents = decode_on_gpu
    h = AceStepHandler()
    msg, ok = h.initialize_service(project_root=ACE, config_path="acestep-v15-turbo", device="auto", offload_to_cpu=True)
    if not ok: sys.exit(msg)
    for name, (caption, seconds, bpm, seed, rms_db, peak_db) in CUES.items():
        x = generate(h, caption, seconds, bpm, seed)
        path = os.path.join(AUDIO, name + ".wav")
        if name == "MUS_Menu":
            x = loop(x)
        else:
            tail, sr = sf.read(path, dtype="float32", always_2d=True)
            assert sr == RATE, sr
            tail = tail[int(TITLE_AT * RATE):]
            body = x[:int(TITLE_AT * RATE)]
            n = int(0.5 * RATE)
            body[-n:] *= ramp(n, False)  # out just before the braam, so the hit lands clean
            tail = level(tail, rms_db + 3, peak_db)  # the braam sits a little above the build
            x = np.concatenate([level(body, rms_db, peak_db), tail])
        x = level(x, rms_db, peak_db)
        sf.write(path, x, RATE, subtype="PCM_16")
        print("%-10s %.2fs  rms %.1f dBFS  peak %.1f dBFS" % (name, len(x) / RATE, 20 * np.log10(np.sqrt(np.mean(x ** 2))),
                                                          20 * np.log10(np.abs(x).max())))


if __name__ == "__main__":
    main()
