using System;
using System.Collections.Generic;
using System.IO;

// Dead Ledger: original score and sound effects, synthesized from scratch (no samples, no
// third-party audio). Run Tools/Score/compose.ps1; writes 44.1 kHz 16-bit WAVs to Audio/.
// C# 5 on purpose: Windows PowerShell's Add-Type compiles it with no SDK installed.
//
// Harmony: a D pedal under Dm | Bb | Eb | A. The Eb major chord over D (Neapolitan) is the
// "dead ledger" colour; the piano motif D-F-Eb leans on the same flat second.
// Tempo 90 BPM; every music loop is 16 bars = 128/3 s = exactly 1,881,600 samples, so the
// explore, tension and chase layers stay sample-locked when started together.
public static class Composer
{
    public const int SR = 44100;
    public const double BEAT = 60.0 / 90.0, BAR = BEAT * 4, SIX = BEAT / 4, LOOP = BAR * 16;
    static Random rng = new Random(914);
    static string Out;
    public static List<string> Report = new List<string>();

    // ------------------------------------------------------------------ buffers and DSP

    public class Buf
    {
        public float[] L, R, WL, WR; // dry and reverb send
        public Buf(double sec) { int n = (int)Math.Ceiling(sec * SR) + 1; L = new float[n]; R = new float[n]; WL = new float[n]; WR = new float[n]; }
        public void Add(int i, double v, double gl, double gr, double send)
        {
            if (i < 0 || i >= L.Length) return;
            L[i] += (float)(v * gl); R[i] += (float)(v * gr);
            WL[i] += (float)(v * gl * send); WR[i] += (float)(v * gr * send);
        }
        public void AddLR(int i, double l, double r, double send)
        {
            if (i < 0 || i >= L.Length) return;
            L[i] += (float)l; R[i] += (float)r; WL[i] += (float)(l * send); WR[i] += (float)(r * send);
        }
    }

    public class Biquad
    {
        double b0, b1, b2, a1, a2, x1, x2, y1, y2;
        void Set(double nb0, double nb1, double nb2, double a0, double na1, double na2) { b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0; }
        public Biquad LP(double f, double q) { double w = 2 * Math.PI * Math.Min(f, SR * 0.45) / SR, c = Math.Cos(w), al = Math.Sin(w) / (2 * q); Set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); return this; }
        public Biquad HP(double f, double q) { double w = 2 * Math.PI * Math.Min(f, SR * 0.45) / SR, c = Math.Cos(w), al = Math.Sin(w) / (2 * q); Set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); return this; }
        public Biquad BP(double f, double q) { double w = 2 * Math.PI * Math.Min(f, SR * 0.45) / SR, c = Math.Cos(w), al = Math.Sin(w) / (2 * q); Set(al, 0, -al, 1 + al, -2 * c, 1 - al); return this; }
        public double P(double x) { double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
    }

    static double Mtof(double m) { return 440.0 * Math.Pow(2.0, (m - 69.0) / 12.0); }
    static double Noise() { return rng.NextDouble() * 2.0 - 1.0; }
    static void Pan(double p, out double gl, out double gr) { gl = Math.Sqrt(0.5 * (1 - p)); gr = Math.Sqrt(0.5 * (1 + p)); }
    static double Blep(double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1; }
        if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
        return 0;
    }
    static double Saw(ref double ph, double dt) { double v = 2 * ph - 1 - Blep(ph, dt); ph += dt; if (ph >= 1) ph -= 1; return v; }
    static double Smooth(double x) { x = Math.Max(0, Math.Min(1, x)); return x * x * (3 - 2 * x); }
    static double Env(double tt, double dur, double att, double rel)
    {
        double e = att > 0 ? Math.Min(1, tt / att) : 1;
        if (tt > dur) e *= Math.Max(0, 1 - (tt - dur) / rel);
        return Smooth(e);
    }

    // Freeverb-style hall: 8 damped combs into 4 allpasses per side, 25 ms pre-delay.
    static float[] Hall(float[] x, int spread, double feedback, double damp)
    {
        int[] cd = { 1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116 };
        int[] ad = { 556, 441, 341, 225 };
        int pre = (int)(0.025 * SR), n = x.Length;
        float[] y = new float[n];
        float[][] cb = new float[8][]; int[] ci = new int[8]; double[] cf = new double[8];
        for (int k = 0; k < 8; k++) cb[k] = new float[(int)(cd[k] * 1.3) + spread];
        float[][] ab = new float[4][]; int[] ai = new int[4];
        for (int k = 0; k < 4; k++) ab[k] = new float[ad[k] + spread];
        for (int i = 0; i < n; i++)
        {
            double inp = i >= pre ? x[i - pre] * 0.015 : 0, o = 0;
            for (int k = 0; k < 8; k++)
            {
                float[] B = cb[k]; double v = B[ci[k]];
                cf[k] = v * (1 - damp) + cf[k] * damp;
                B[ci[k]] = (float)(inp + cf[k] * feedback);
                if (++ci[k] >= B.Length) ci[k] = 0;
                o += v;
            }
            for (int k = 0; k < 4; k++)
            {
                float[] B = ab[k]; double v = B[ai[k]];
                B[ai[k]] = (float)(o + v * 0.5);
                o = v - o;
                if (++ai[k] >= B.Length) ai[k] = 0;
            }
            y[i] = (float)o;
        }
        return y;
    }

    // ------------------------------------------------------------------ instruments

    public static void Piano(Buf b, double t, double m, double gain, double pan, double send)
    {
        double f = Mtof(m), gl, gr; Pan(pan, out gl, out gr);
        int s0 = (int)(t * SR), n = (int)(5.5 * SR), K = 7;
        double[] w = new double[K], d = new double[K], e = new double[K];
        for (int k = 0; k < K; k++)
        {
            int h = k + 1;
            w[k] = 2 * Math.PI * f * h * Math.Sqrt(1 + 0.0004 * h * h) / SR; // slight inharmonicity
            d[k] = Math.Exp(-(0.7 + 0.8 * h + f / 700.0) / SR);
            e[k] = 1.0 / (0.6 * h * h + 0.4);
        }
        Biquad hammer = new Biquad().BP(f * 3, 1.0);
        for (int i = 0; i < n; i++)
        {
            double v = 0;
            for (int k = 0; k < K; k++) { v += Math.Sin(w[k] * i) * e[k]; e[k] *= d[k]; }
            double att = i < 150 ? i / 150.0 : 1.0;
            if (i < 800) v += hammer.P(Noise()) * Math.Exp(-i / 120.0) * 0.4;
            b.Add(s0 + i, v * att * gain, gl, gr, send);
        }
    }

    // String section: three detuned saws per note, slow bow, soft vibrato.
    public static void Pad(Buf b, double t, double dur, int[] notes, double gain, double att, double rel, double cutoff, double send)
    {
        int s0 = (int)(t * SR), n = (int)((dur + rel) * SR);
        foreach (int m in notes)
            for (int v = 0; v < 3; v++)
            {
                double f = Mtof(m + (v - 1) * 0.09), dt = f / SR, ph = rng.NextDouble(), gl, gr, rate = 4.6 + v * 0.35;
                Pan((v - 1) * 0.7, out gl, out gr);
                Biquad lp = new Biquad().LP(cutoff, 0.6), lp2 = new Biquad().LP(cutoff * 1.5, 0.6);
                for (int i = 0; i < n; i++)
                {
                    double tt = (double)i / SR;
                    double s = Saw(ref ph, dt * (1 + 0.0016 * Math.Sin(2 * Math.PI * rate * tt + v)));
                    b.Add(s0 + i, lp2.P(lp.P(s)) * Env(tt, dur, att, rel) * gain, gl, gr, send);
                }
            }
    }

    // Short bowed note (spiccato) for the ticking ostinato.
    public static void Spic(Buf b, double t, double m, double gain, double pan, double send, double len)
    {
        double f = Mtof(m), gl, gr; Pan(pan, out gl, out gr);
        int s0 = (int)(t * SR), n = (int)(len * 3 * SR);
        double p1 = rng.NextDouble(), p2 = rng.NextDouble(), d1 = f * 1.0035 / SR, d2 = f * 0.9965 / SR;
        Biquad lp = new Biquad().LP(Math.Min(f * 5, 5000), 0.8);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR, env = (i < 180 ? i / 180.0 : 1) * Math.Exp(-tt / len * 1.5);
            b.Add(s0 + i, lp.P(Saw(ref p1, d1) + Saw(ref p2, d2)) * 0.5 * env * gain, gl, gr, send);
        }
    }

    // Low pedal: sine + octave + filtered saw, breathing slowly.
    public static void Drone(Buf b, double t, double dur, double m, double gain, double att, double rel, double send)
    {
        double f = Mtof(m), p1 = 0, p2 = 0, p3 = 0;
        int s0 = (int)(t * SR), n = (int)((dur + rel) * SR);
        Biquad lp = new Biquad().LP(f * 6, 0.7);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            p1 += 2 * Math.PI * f / SR; p2 += 2 * Math.PI * f * 2.003 / SR;
            double v = Math.Sin(p1) + 0.45 * Math.Sin(p2) + 0.35 * lp.P(Saw(ref p3, f * 1.004 / SR));
            v *= 0.85 + 0.15 * Math.Sin(2 * Math.PI * 0.11 * tt);
            b.Add(s0 + i, v * Env(tt, dur, att, rel) * gain, 0.707, 0.707, send);
        }
    }

    // The braam: low brass cluster through a sweeping filter, driven hard.
    public static void Braam(Buf b, double t, double r, double dur, double gain, double send)
    {
        double[] ms = { r - 12, r, r + 7, r + 12 }, amp = { 1.0, 0.9, 0.55, 0.45 };
        double[] pl = new double[4], pr = new double[4], fr = new double[4];
        for (int k = 0; k < 4; k++) { pl[k] = rng.NextDouble(); pr[k] = rng.NextDouble(); fr[k] = Mtof(ms[k]); }
        Biquad l1 = new Biquad(), l2 = new Biquad(), r1 = new Biquad(), r2 = new Biquad();
        int s0 = (int)(t * SR), n = (int)((dur + 1.6) * SR);
        double sub = 0, fsub = Mtof(r - 12);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            if (i % 32 == 0)
            {
                double fc = 140 + 1700 * (1 - Math.Exp(-tt / 0.12)) * Math.Exp(-tt / (dur * 0.9));
                l1.LP(fc, 0.9); l2.LP(fc, 0.7); r1.LP(fc, 0.9); r2.LP(fc, 0.7);
            }
            double vl = 0, vr = 0;
            for (int k = 0; k < 4; k++)
            {
                vl += amp[k] * Saw(ref pl[k], fr[k] * 1.007 / SR);
                vr += amp[k] * Saw(ref pr[k], fr[k] * 0.993 / SR);
            }
            sub += 2 * Math.PI * fsub / SR;
            double env = Env(tt, dur, 0.05, 1.6);
            double s = Math.Sin(sub) * 0.8;
            b.AddLR(s0 + i, (Math.Tanh(l2.P(l1.P(vl)) * 1.8) + s) * env * gain, (Math.Tanh(r2.P(r1.P(vr)) * 1.8) + s) * env * gain, send);
        }
    }

    public static void Taiko(Buf b, double t, double gain, double pan, double send, double pitch)
    {
        double gl, gr, ph = 0; Pan(pan, out gl, out gr);
        int s0 = (int)(t * SR), n = (int)(1.1 * SR);
        Biquad lp = new Biquad().LP(900 * pitch, 0.7);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            ph += 2 * Math.PI * (48 + 115 * Math.Exp(-tt * 28)) * pitch / SR;
            double v = Math.Sin(ph) * Math.Exp(-tt * 4.2) + lp.P(Noise()) * Math.Exp(-tt * 40) * 0.9;
            b.Add(s0 + i, v * gain, gl, gr, send);
        }
    }

    // Clock tick (tock = lower, for the off-beat).
    public static void Tick(Buf b, double t, double gain, double pan, double send, bool tock)
    {
        double gl, gr; Pan(pan, out gl, out gr);
        int s0 = (int)(t * SR), n = (int)(0.06 * SR);
        double f = tock ? 1700 : 2500;
        Biquad hp = new Biquad().HP(3000, 0.7);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            double v = Math.Sin(2 * Math.PI * f * tt) * Math.Exp(-tt * 250) * 0.7 + hp.P(Noise()) * Math.Exp(-tt * 700);
            b.Add(s0 + i, v * gain, gl, gr, send);
        }
    }

    // Shepard tone: octave-spaced sines gliding forever (up if octPerSec > 0) under a fixed bell curve.
    public static void Shepard(Buf b, double t, double dur, double gain, double octPerSec, double send)
    {
        const int K = 8;
        double[] ph = new double[K];
        int s0 = (int)(t * SR), n = (int)(dur * SR);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR, v = 0;
            for (int k = 0; k < K; k++)
            {
                double o = ((k + octPerSec * tt) % K + K) % K;
                ph[k] += 2 * Math.PI * 30 * Math.Pow(2, o) / SR;
                v += Math.Exp(-(o - K / 2.0) * (o - K / 2.0) / (2 * 1.3 * 1.3)) * Math.Sin(ph[k]);
            }
            double env = Math.Min(1, tt / 1.5) * (0.25 + 0.75 * tt / dur) * Math.Min(1, (dur - tt) / 0.05);
            double trem = 0.8 + 0.2 * Math.Sin(2 * Math.PI * (4 + 9 * tt / dur) * tt);
            b.Add(s0 + i, v * env * trem * gain, 0.707, 0.707, send);
        }
    }

    public static void Shimmer(Buf b, double t, double dur, double gain, double send)
    {
        int[] pent = { 86, 88, 90, 93, 95, 98 };
        for (int j = 0; j < 9; j++)
        {
            double tj = t + rng.NextDouble() * dur * 0.6, f = Mtof(pent[rng.Next(pent.Length)]), gl, gr;
            Pan(Noise() * 0.8, out gl, out gr);
            int s0 = (int)(tj * SR), n = (int)(2.0 * SR);
            for (int i = 0; i < n; i++)
            {
                double tt = (double)i / SR;
                b.Add(s0 + i, Math.Sin(2 * Math.PI * f * tt) * Math.Min(1, tt / 0.02) * Math.Exp(-tt * 2.2) * gain, gl, gr, send);
            }
        }
    }

    static void Thump(Buf b, double t, double g)
    {
        int s0 = (int)(t * SR), n = (int)(0.35 * SR); double ph = 0;
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            ph += 2 * Math.PI * (38 + 60 * Math.Exp(-tt * 6)) / SR;
            b.Add(s0 + i, Math.Sin(ph) * Math.Exp(-tt * 14) * (1 - Math.Exp(-tt * 400)) * g, 0.707, 0.707, 0.05);
        }
    }
    public static void Heart(Buf b, double t, double gain) { Thump(b, t, gain); Thump(b, t + 0.28, gain * 0.7); }

    // AM-radio static with crackles.
    public static void Static(Buf b, double t, double dur, double gain, double pan, double send, double fade)
    {
        double gl, gr, crackle = 0; Pan(pan, out gl, out gr);
        Biquad hp = new Biquad().HP(500, 0.7), lp = new Biquad().LP(4000, 0.7);
        int s0 = (int)(t * SR), n = (int)(dur * SR);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            double fl = 0.6 + 0.4 * Math.Sin(2 * Math.PI * 6.3 * tt + 2 * Math.Sin(2 * Math.PI * 0.37 * tt));
            if (rng.NextDouble() < 0.0006) crackle = 1.0;
            double v = lp.P(hp.P(Noise())) * fl + crackle * Noise();
            crackle *= 0.97;
            double env = Math.Min(1, Math.Min(tt / fade, (dur - tt) / fade));
            b.Add(s0 + i, v * env * gain, gl, gr, send);
        }
    }

    // A voice under the static: a buzz through drifting vowel formants, band-limited like AM.
    // Deliberately unintelligible; the words are in the subtitles.
    public static void Ghost(Buf b, double t, double dur, double gain, double pan, double send)
    {
        double[][] V = { new double[] { 730, 1090, 2440 }, new double[] { 270, 2290, 3010 }, new double[] { 300, 870, 2240 },
                         new double[] { 530, 1840, 2480 }, new double[] { 570, 840, 2410 }, new double[] { 440, 1020, 2240 } };
        double gl, gr, ph = 0; Pan(pan, out gl, out gr);
        double[] cur = { 500, 1500, 2500 }, tgt = V[0];
        Biquad f1 = new Biquad(), f2 = new Biquad(), f3 = new Biquad(), hp = new Biquad().HP(350, 0.7), lp = new Biquad().LP(3200, 0.7);
        int s0 = (int)(t * SR), n = (int)(dur * SR);
        double sylLen = 0.2, sylT = 0; bool voiced = true;
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            sylT += 1.0 / SR;
            if (sylT > sylLen)
            {
                sylT = 0; sylLen = 0.12 + rng.NextDouble() * 0.2;
                tgt = V[rng.Next(V.Length)];
                voiced = rng.NextDouble() > 0.18; // gaps between words
            }
            if (i % 32 == 0)
            {
                for (int k = 0; k < 3; k++) cur[k] += (tgt[k] - cur[k]) * 0.08;
                f1.BP(cur[0], 6); f2.BP(cur[1], 8); f3.BP(cur[2], 10);
            }
            double f0 = 112 + 18 * Math.Sin(2 * Math.PI * 0.6 * tt) + 6 * Math.Sin(2 * Math.PI * 5.5 * tt);
            double src = Saw(ref ph, f0 / SR) + Noise() * 0.08;
            double syl = voiced ? Math.Sin(Math.PI * sylT / sylLen) : 0;
            double v = (f1.P(src) + 0.6 * f2.P(src) + 0.3 * f3.P(src)) * syl;
            v = Math.Tanh(lp.P(hp.P(v)) * 3) * Math.Min(1, Math.Min(tt / 0.3, (dur - tt) / 0.3));
            b.Add(s0 + i, v * gain, gl, gr, send);
        }
    }

    // ------------------------------------------------------------------ the score

    static readonly int[][] Chords = { new[] { 50, 57, 62, 65 }, new[] { 46, 53, 62, 65 }, new[] { 51, 55, 58, 63 }, new[] { 45, 52, 57, 61 } };
    // Piano motif per chord: (beat, midi) pairs. D-F-Eb is the theme; the Eb is the wound.
    static readonly double[][] Motif = {
        new double[] { 0, 74, 2, 77, 4, 75, 8, 74 },
        new double[] { 0, 74, 2, 77, 4, 74, 8, 70 },
        new double[] { 0, 75, 2, 79, 4, 77, 8, 74 },
        new double[] { 0, 73, 2, 76, 4, 74, 8, 69 },
    };
    static readonly int[] Ost = { 0, 3, 2, 3, 1, 3, 2, 3, 0, 3, 2, 3, 1, 2, 3, 2 };
    static readonly int[] Bass8 = { 0, 0, 12, 0, 0, 12, 0, 7 };

    static void PlayMotif(Buf b, double t, int c, double gain, double transpose)
    {
        double[] mo = Motif[c];
        for (int k = 0; k < mo.Length; k += 2) Piano(b, t + mo[k] * BEAT, mo[k + 1] + transpose, gain, 0.2, 0.6);
    }

    static void Ostinato(Buf b, double t, int c, double gain, double octave)
    {
        int[] tones = Chords[c];
        for (int s = 0; s < 16; s++)
        {
            double accent = s % 4 == 0 ? 1.0 : 0.6;
            Spic(b, t + s * SIX, tones[Ost[s]] + 12 + octave, gain * accent, s % 2 == 0 ? -0.35 : 0.35, 0.35, 0.16);
        }
    }

    // Layer 1, always on while investigating: pedal, strings, a sparse piano.
    static void ExploreBase(Buf b, double o)
    {
        for (int c = 0; c < 4; c++)
        {
            double t = o + c * 4 * BAR;
            Pad(b, t, 4 * BAR, Chords[c], 0.05, 2.0, 2.5, 900, 0.5);
            Drone(b, t, 4 * BAR, 26, 0.22, 1.5, 2.0, 0.2);
            if (c == 0 || c == 2) PlayMotif(b, t, c, 0.16, 0);
            Piano(b, t + 8 * BEAT, Chords[c][0] - 12, 0.1, -0.2, 0.5);
        }
    }

    // Layer 2, heat or a broadcast: the clock ostinato and a heartbeat pulse.
    static void ExploreTension(Buf b, double o)
    {
        for (int bar = 0; bar < 16; bar++)
        {
            int c = bar / 4;
            double t = o + bar * BAR, build = 0.75 + 0.25 * (bar % 4) / 3.0;
            Ostinato(b, t, c, 0.09 * build, 0);
            for (int s = 0; s < 16; s++) Tick(b, t + s * SIX, s % 4 == 0 ? 0.12 : 0.04, 0.5, 0.2, s % 8 == 4);
            Taiko(b, t, 0.28, 0, 0.3, 0.6);
            Taiko(b, t + 2 * BEAT, 0.18, 0, 0.3, 0.6);
        }
    }

    // Layer 3, wanted: drums, driving bass, braams on every chord change.
    static void ExploreChase(Buf b, double o)
    {
        int[] hits = { 0, 3, 6, 8, 10, 11, 14 };
        for (int bar = 0; bar < 16; bar++)
        {
            int c = bar / 4, root = Chords[c][0] - 12;
            double t = o + bar * BAR;
            foreach (int h in hits) Taiko(b, t + h * SIX, h % 8 == 0 ? 0.6 : 0.33, h % 2 == 0 ? -0.2 : 0.2, 0.35, h % 8 == 0 ? 0.85 : 1.1);
            for (int e = 0; e < 8; e++) Spic(b, t + e * 2 * SIX, root + Bass8[e], 0.16, 0, 0.2, 0.12);
            for (int s = 0; s < 32; s++) Spic(b, t + s * SIX / 2, Chords[c][3] + 12, 0.025, 0.5, 0.5, 0.05);
            if (bar % 4 == 0) Braam(b, t, root, 2.2, 0.32, 0.5);
        }
    }

    static void Menu(Buf b, double o)
    {
        for (int c = 0; c < 4; c++)
        {
            double t = o + c * 4 * BAR;
            Pad(b, t, 4 * BAR, Chords[c], 0.04, 2.5, 3.0, 700, 0.6);
            Drone(b, t, 4 * BAR, 38, 0.08, 2.0, 2.5, 0.3);
            PlayMotif(b, t, c, 0.22, 0);
            PlayMotif(b, t + 2 * BAR, c, 0.08, 12); // the answer, an octave up, quieter
            Piano(b, t, Chords[c][0] - 12, 0.12, -0.3, 0.6);
            for (int q = 0; q < 16; q++) Tick(b, t + q * BEAT, 0.05, -0.3, 0.3, q % 2 == 1);
            if (c == 2) Braam(b, t, 38, 3.0, 0.1, 0.9); // far away
        }
    }

    // MUS_Intro follows OPENING.md's shot list second by second.
    static void Intro(Buf b)
    {
        for (double t = 0.3; t < 44.0; t += BEAT) Tick(b, t, 0.08, -0.2, 0.3, ((int)(t / BEAT)) % 2 == 1);
        Drone(b, 2.0, 42.0, 26, 0.25, 7.0, 0.3, 0.3);
        // chord timeline: Dm 9, Bb 17, Eb 24, A 30, Dm 38-44
        double[] at = { 9, 17, 24, 30, 38, 44 };
        int[] ch = { 0, 1, 2, 3, 0 };
        for (int k = 0; k < 5; k++) Pad(b, at[k], at[k + 1] - at[k], Chords[ch[k]], 0.04 + 0.012 * k, 1.5, 1.0, 700 + 300 * k, 0.5);
        PlayMotif(b, 10.0, 0, 0.22, 0);
        PlayMotif(b, 17.3, 1, 0.18, 0);
        // the ostinato enters at 17 and grows; doubles at the octave from 30
        for (double t = 17.0; t < 44.0 - 0.01; t += BAR)
        {
            int k = 0; while (k < 4 && t >= at[k + 1]) k++;
            double g = 0.03 + 0.07 * (t - 17) / 27.0;
            Ostinato(b, t, ch[k], g, 0);
            if (t >= 30) Ostinato(b, t, ch[k], g * 0.6, 12);
        }
        Braam(b, 24.0, 38, 2.4, 0.3, 0.6);
        Static(b, 27.0, 9.5, 0.05, 0.4, 0.3, 1.0);
        Ghost(b, 28.0, 7.5, 0.07, 0.4, 0.4);
        Shepard(b, 30.0, 14.0, 0.09, 0.22, 0.4);
        for (double t = 36.0; t < 40.0; t += BEAT / 2) Taiko(b, t, 0.2 + 0.1 * (t - 36) / 4, 0, 0.3, 1.0);
        for (double t = 40.0; t < 43.9; t += SIX) Taiko(b, t, 0.25 + 0.2 * (t - 40) / 4, Noise() * 0.3, 0.3, 1.1);
        Braam(b, 44.0, 38, 2.0, 0.6, 0.7);
        Taiko(b, 44.0, 0.9, 0, 0.5, 0.8);
        Piano(b, 46.5, 62, 0.3, 0, 0.8);
        Piano(b, 46.5, 50, 0.15, 0, 0.8);
    }

    // ------------------------------------------------------------------ sound effects

    public static void Gunshot(Buf b)
    {
        Biquad crackHp = new Biquad().HP(1200, 0.7), mid = new Biquad().BP(600, 1.2), tail = new Biquad().LP(900, 0.7);
        double ph = 0; int n = (int)(1.6 * SR);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            ph += 2 * Math.PI * (50 + 60 * Math.Exp(-tt * 30)) / SR;
            double v = crackHp.P(Noise()) * Math.Exp(-tt * 90) * 1.2
                     + Math.Sin(ph) * Math.Exp(-tt * 9) * 0.9
                     + mid.P(Noise()) * Math.Exp(-tt * 22) * 1.5;
            double echo = 0; // slapback off the warehouses
            if (tt > 0.18) echo += Math.Exp(-(tt - 0.18) * 7) * 0.35;
            if (tt > 0.41) echo += Math.Exp(-(tt - 0.41) * 6) * 0.2;
            v += tail.P(Noise()) * (Math.Exp(-tt * 3.5) * 0.4 + echo);
            b.Add(i, Math.Tanh(v * 1.5), 0.707, 0.707, 0);
        }
    }

    public static void Footstep(Buf b, int seed)
    {
        Random r = new Random(seed);
        Biquad lp = new Biquad().LP(700 + r.Next(300), 0.7), splash = new Biquad().BP(3000 + r.Next(1500), 1.5);
        double ph = 0; int n = (int)(0.3 * SR);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR;
            ph += 2 * Math.PI * (95 + r.Next(30)) / SR;
            double v = lp.P(Noise()) * Math.Exp(-tt * 70) + Math.Sin(ph) * Math.Exp(-tt * 45) * 0.6;
            if (tt > 0.012) v += splash.P(Noise()) * Math.Exp(-(tt - 0.012) * 35) * 0.5; // wet street
            b.Add(i, v, 0.707, 0.707, 0);
        }
    }

    static void Blip(Buf b, double t, double f, double len, double gain)
    {
        int s0 = (int)(t * SR), n = (int)(len * SR);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR, env = Math.Min(1, tt / 0.003) * Math.Exp(-tt / len * 4);
            b.Add(s0 + i, (Math.Sin(2 * Math.PI * f * tt) + 0.3 * Math.Sin(4 * Math.PI * f * tt)) * env * gain, 0.707, 0.707, 0.2);
        }
    }

    public static void Typewriter(Buf b)
    {
        Biquad hp = new Biquad().HP(2500, 0.7), body = new Biquad().BP(1800, 4);
        int n = (int)(0.08 * SR);
        for (int i = 0; i < n; i++)
        {
            double tt = (double)i / SR, x = Noise();
            b.Add(i, hp.P(x) * Math.Exp(-tt * 600) + body.P(x) * Math.Exp(-tt * 90) * 2, 0.707, 0.707, 0);
        }
    }

    public static void Cuffs(Buf b)
    {
        for (int c = 0; c < 7; c++)
        {
            Biquad bp = new Biquad().BP(3800 + rng.Next(800), 6);
            int s0 = (int)((0.05 + c * 0.032) * SR), n = (int)(0.03 * SR);
            for (int i = 0; i < n; i++) b.Add(s0 + i, bp.P(Noise()) * Math.Exp(-i / (0.004 * SR)) * 3, 0.707, 0.707, 0.2);
        }
        int s1 = (int)(0.32 * SR), m = (int)(0.6 * SR); // the lock closing
        for (int i = 0; i < m; i++)
        {
            double tt = (double)i / SR, v = 0;
            v += Math.Sin(2 * Math.PI * 3150 * tt) * Math.Exp(-tt * 9) + 0.7 * Math.Sin(2 * Math.PI * 4730 * tt) * Math.Exp(-tt * 12) + 0.4 * Math.Sin(2 * Math.PI * 6210 * tt) * Math.Exp(-tt * 15);
            v += Noise() * Math.Exp(-tt * 300);
            b.Add(s1 + i, v * 0.5, 0.707, 0.707, 0.2);
        }
    }

    // Harbour at night: rain, drips, lapping water, wind, two distant foghorns. Stereo, loops.
    static void Harbour(Buf b, double o, double len)
    {
        Biquad rl = new Biquad().HP(900, 0.7), rr = new Biquad().HP(900, 0.7), rl2 = new Biquad().LP(7000, 0.7), rr2 = new Biquad().LP(7000, 0.7);
        Biquad wl = new Biquad().LP(380, 0.7), wr = new Biquad().LP(380, 0.7), wind = new Biquad();
        int s0 = (int)(o * SR), n = (int)(len * SR);
        for (int i = 0; i < n; i++)
        {
            double tt = o + (double)i / SR;
            double rain = 0.22;
            double lapL = Math.Pow(Math.Abs(Math.Sin(2 * Math.PI * 0.17 * tt)), 3), lapR = Math.Pow(Math.Abs(Math.Sin(2 * Math.PI * 0.13 * tt + 1)), 3);
            if (i % 64 == 0) wind.BP(420 + 220 * Math.Sin(2 * Math.PI * 0.05 * tt), 1.2);
            double w = wind.P(Noise()) * (0.25 + 0.15 * Math.Sin(2 * Math.PI * 0.031 * tt));
            b.AddLR(s0 + i, rl2.P(rl.P(Noise())) * rain + wl.P(Noise()) * lapL * 0.9 + w,
                            rr2.P(rr.P(Noise())) * rain + wr.P(Noise()) * lapR * 0.9 + w, 0.15);
        }
        for (int d = 0; d < (int)(len * 18); d++) // drips on tin and puddles
        {
            Biquad bp = new Biquad().BP(1800 + rng.Next(4500), 12);
            double gl, gr; Pan(Noise(), out gl, out gr);
            int st = s0 + rng.Next(n), m = (int)(0.04 * SR);
            double g = 0.15 + rng.NextDouble() * 0.35;
            for (int i = 0; i < m; i++) b.Add(st + i, bp.P(i < 40 ? Noise() : 0) * g * 4, gl, gr, 0.2);
        }
        foreach (double at in new[] { 9.0, 29.0 }) // foghorn far out in the bay
        {
            double p1 = 0, p2 = 0; Biquad lp = new Biquad().LP(500, 0.7);
            int st = s0 + (int)(at * SR), m = (int)(5.5 * SR);
            for (int i = 0; i < m; i++)
            {
                double tt = (double)i / SR;
                double v = lp.P(Saw(ref p1, 73.4 / SR) + Saw(ref p2, 87.3 / SR)) * Env(tt, 3.5, 0.8, 2.0) * 0.12;
                b.Add(st + i, v, 0.6, 0.8, 1.0);
            }
        }
    }

    // ------------------------------------------------------------------ output

    static void Write(string name, Buf b, double wet, double rmsDb, double peakDb, bool mono, int start, int len)
    {
        if (wet > 0)
        {
            float[] hl = Hall(b.WL, 0, 0.9, 0.3), hr = Hall(b.WR, 23, 0.9, 0.3);
            for (int i = 0; i < b.L.Length; i++) { b.L[i] += (float)(hl[i] * wet); b.R[i] += (float)(hr[i] * wet); }
        }
        len = Math.Min(len, b.L.Length - start);
        double sum = 0, peak = 1e-9;
        for (int i = start; i < start + len; i++)
        {
            double l = b.L[i], r = b.R[i];
            if (mono) { l = r = (l + r) * 0.5; }
            sum += l * l + r * r; peak = Math.Max(peak, Math.Max(Math.Abs(l), Math.Abs(r)));
        }
        double rms = Math.Sqrt(sum / (2.0 * len)) + 1e-12;
        double g = Math.Pow(10, peakDb / 20) / peak;
        if (!double.IsNaN(rmsDb)) g = Math.Min(g, Math.Pow(10, rmsDb / 20) / rms);

        string path = Path.Combine(Out, name + ".wav");
        int ch = mono ? 1 : 2, bytes = len * ch * 2;
        using (BinaryWriter w = new BinaryWriter(File.Create(path)))
        {
            w.Write("RIFF".ToCharArray()); w.Write(36 + bytes); w.Write("WAVEfmt ".ToCharArray());
            w.Write(16); w.Write((short)1); w.Write((short)ch); w.Write(SR); w.Write(SR * ch * 2); w.Write((short)(ch * 2)); w.Write((short)16);
            w.Write("data".ToCharArray()); w.Write(bytes);
            for (int i = start; i < start + len; i++)
            {
                if (mono) w.Write(Pcm((b.L[i] + b.R[i]) * 0.5 * g));
                else { w.Write(Pcm(b.L[i] * g)); w.Write(Pcm(b.R[i] * g)); }
            }
        }
        Report.Add(string.Format("{0,-22} {1,6:0.00}s  {2}  rms {3,6:0.0} dBFS  peak {4,5:0.0} dBFS", name, (double)len / SR,
            mono ? "mono  " : "stereo", 20 * Math.Log10(rms * g), 20 * Math.Log10(peak * g)));
    }

    static short Pcm(double x)
    {
        double d = (rng.NextDouble() - rng.NextDouble()) / 32768.0; // TPDF dither
        return (short)Math.Max(-32768, Math.Min(32767, Math.Round((x + d) * 32767)));
    }

    // Loops are rendered twice and the second pass kept, so reverb and release tails wrap
    // into the loop start and the seam is inaudible. Both passes reseed the RNG so their notes
    // are identical: the tail at the start then continues the waveform cut at the end.
    delegate void Part(Buf b, double offset);
    static void Loop(string name, double len, Part part, double wet, double rmsDb, double peakDb, bool mono)
    {
        Buf b = new Buf(len * 2);
        rng = new Random(name.Length * 131); part(b, 0);
        rng = new Random(name.Length * 131); part(b, len);
        Write(name, b, wet, rmsDb, peakDb, mono, (int)Math.Round(len * SR), (int)Math.Round(len * SR));
    }
    static void Shot(string name, double len, Action<Buf> part, double wet, double rmsDb, double peakDb, bool mono)
    {
        Buf b = new Buf(len);
        part(b);
        Write(name, b, wet, rmsDb, peakDb, mono, 0, (int)Math.Round(len * SR));
    }

    public static void Run(string outDir)
    {
        Out = outDir;
        Directory.CreateDirectory(outDir);
        const double N = double.NaN;

        // Music. Levels: each layer alone sits near -24 dB RMS; all three together about -20.
        Loop("MUS_Explore", LOOP, ExploreBase, 0.45, -25, -3, false);
        Loop("MUS_Tension", LOOP, ExploreTension, 0.35, -26, -3, false);
        Loop("MUS_Chase", LOOP, ExploreChase, 0.35, -24, -3, false);
        Loop("MUS_Menu", LOOP, Menu, 0.5, -24, -3, false);
        Shot("MUS_Intro", 52.0, Intro, 0.45, -21, -1.5, false);

        // Stingers (2D, over the music).
        Shot("STG_Clue", 4.5, delegate(Buf b) { Piano(b, 0.0, 81, 0.3, 0.2, 0.7); Piano(b, 0.35, 86, 0.25, -0.2, 0.7); Shimmer(b, 0.1, 2.0, 0.04, 0.8); Pad(b, 0, 2.5, new[] { 62, 69, 74 }, 0.02, 0.4, 1.5, 1200, 0.6); }, 0.5, -24, -2, false);
        Shot("STG_Broadcast", 6.5, delegate(Buf b) { Static(b, 0, 3.2, 0.12, 0, 0.3, 0.6); Ghost(b, 0.5, 2.6, 0.1, 0, 0.3); Braam(b, 1.8, 38, 2.0, 0.4, 0.5); Tick(b, 1.8, 0.2, 0, 0.3, false); }, 0.4, -21, -1.5, false);
        Shot("STG_Wanted", 4.5, delegate(Buf b) { Taiko(b, 0, 0.7, 0, 0.3, 0.9); Braam(b, 0, 39, 0.9, 0.4, 0.4); Taiko(b, 1.2, 0.8, 0, 0.3, 0.8); Braam(b, 1.2, 38, 1.4, 0.5, 0.5); }, 0.4, -20, -1.5, false);
        Shot("STG_Solved", 10.0, delegate(Buf b) { Pad(b, 0, 6.0, new[] { 50, 54, 57, 62, 66 }, 0.05, 1.5, 3.0, 1400, 0.6); Piano(b, 0.5, 74, 0.25, 0.2, 0.7); Piano(b, 1.83, 78, 0.22, 0.2, 0.7); Piano(b, 3.17, 81, 0.25, 0.2, 0.7); Shimmer(b, 3.0, 3.0, 0.03, 0.8); }, 0.5, -22, -2, false);
        Shot("STG_Failed", 8.0, delegate(Buf b) { Braam(b, 0, 38, 3.0, 0.45, 0.6); Shepard(b, 0.2, 6.0, 0.08, -0.35, 0.5); Heart(b, 3.0, 0.5); Heart(b, 4.2, 0.4); Heart(b, 5.8, 0.3); }, 0.45, -21, -1.5, false);

        // Sound effects. Mono ones are played in 3D.
        Shot("SFX_Gunshot", 1.6, Gunshot, 0, N, -1, true);
        for (int k = 1; k <= 3; k++) { int seed = k * 77; Shot("SFX_Footstep_" + k, 0.3, delegate(Buf b) { Footstep(b, seed); }, 0, N, -8, true); }
        Shot("SFX_Cuffs", 1.0, Cuffs, 0.2, N, -4, true);
        Shot("SFX_Record", 0.6, delegate(Buf b) { Blip(b, 0, 1046, 0.09, 1); Blip(b, 0.16, 1046, 0.09, 1); Tick(b, 0.32, 0.6, 0, 0, true); }, 0.2, N, -10, false);
        Shot("UI_Move", 0.12, delegate(Buf b) { Blip(b, 0, 880, 0.05, 1); }, 0.2, N, -16, false);
        Shot("UI_Accept", 0.3, delegate(Buf b) { Blip(b, 0, 1175, 0.06, 1); Blip(b, 0.07, 1760, 0.09, 1); }, 0.3, N, -12, false);
        Shot("UI_Back", 0.3, delegate(Buf b) { Blip(b, 0, 880, 0.06, 1); Blip(b, 0.07, 587, 0.09, 1); }, 0.3, N, -12, false);
        Shot("UI_Type", 0.08, Typewriter, 0, N, -14, false);
        Loop("SFX_Heartbeat", 60.0 / 70.0, delegate(Buf b, double o) { Heart(b, o, 1.0); }, 0, N, -6, true);

        // Ambience loops.
        // AMB_Harbour comes from real recordings: Tools/mix_ambience.py.
        Loop("AMB_Radio", 6.0, delegate(Buf b, double o) { Static(b, o, 6.0, 0.5, 0, 0, 0.001); Ghost(b, o + 0.4, 5.2, 0.6, 0, 0); }, 0, -20, -3, true);

        File.WriteAllLines(Path.Combine(outDir, "levels.txt"), Report.ToArray());
    }
}
