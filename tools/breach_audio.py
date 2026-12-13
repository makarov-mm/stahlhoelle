"""Synthesize containment-pod glass shatter / fluid gush audio and biomechanical specimen A-07 / A-08 voices."""

from __future__ import annotations

import argparse
import math
import pathlib
import wave

import numpy as np

RATE = 44100


def bandpass_noise(rng: np.random.Generator, n: int, lo_hz: float, hi_hz: float) -> np.ndarray:
    freqs = np.fft.rfftfreq(n, 1.0 / RATE)
    spec = np.fft.rfft(rng.normal(size=n))
    filt = 1.0 / np.sqrt((1.0 + (lo_hz / np.maximum(freqs, 0.5)) ** 4) * (1.0 + (freqs / max(hi_hz, lo_hz + 10.0)) ** 4))
    spec *= filt
    spec[0] = 0.0
    out = np.fft.irfft(spec, n)
    std = float(np.std(out))
    return (out / max(std, 1e-8)).astype(np.float64)


def save_wav(path: pathlib.Path, samples: np.ndarray, peak: float = 0.92) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    # Soft saturation + peak normalization so glass transients punch cleanly without digital clipping
    m = float(np.max(np.abs(samples)))
    if m > 1e-8:
        samples = samples / m
    samples = np.tanh(samples * 1.35)
    samples = samples / max(float(np.max(np.abs(samples))), 1e-8) * peak
    pcm = np.clip(np.round(samples * 32767.0), -32767, 32767).astype("<i2")
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(RATE)
        wf.writeframes(pcm.tobytes())
    print(f"Wrote {path.name} ({len(pcm) / RATE:.2f}s)")


def synth_pod_breach(rng: np.random.Generator) -> np.ndarray:
    dur = 1.75
    n = int(dur * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    y = np.zeros(n, dtype=np.float64)

    def add_slice(at_sec: float, length_sec: float, sig: np.ndarray) -> None:
        i0 = int(at_sec * RATE)
        if i0 >= n:
            return
        m = min(len(sig), n - i0)
        if m > 0:
            y[i0 : i0 + m] += sig[:m]

    # 1. Initial high-pressure glass stress crack (0.00 - 0.06s) followed by main cylinder rupture (0.045s)
    for crack_t, amp, base_f in ((0.002, 0.45, 2100.0), (0.024, 0.55, 2650.0)):
        cn = int(0.05 * RATE)
        ct = np.arange(cn) / RATE
        c_sig = amp * np.exp(-ct * 95.0) * (
            0.7 * bandpass_noise(rng, cn, 1600.0, 8500.0)
            + 0.4 * np.sin(math.tau * base_f * ct + 2.5 * np.sin(math.tau * 410.0 * ct))
        )
        add_slice(crack_t, 0.05, c_sig)

    # 2. Main pressurized tempered-glass explosion & low containment thump at t = 0.045s
    bn = int(1.45 * RATE)
    bt = np.arange(bn) / RATE
    thump_phase = math.tau * (128.0 * bt - 34.0 * bt * bt)
    thump = 0.88 * (1.0 - np.exp(-bt * 900.0)) * np.exp(-bt * 9.5) * np.sin(thump_phase)
    glass_blast = 1.05 * (1.0 - np.exp(-bt * 1600.0)) * np.exp(-bt * 11.5) * bandpass_noise(rng, bn, 1400.0, 11500.0)
    # Inharmonic resonant thick glass cylinder modes
    glass_modes = np.zeros(bn, dtype=np.float64)
    for freq, dec, w in (
        (1180.0, 11.0, 0.24),
        (1795.0, 13.5, 0.22),
        (2640.0, 16.0, 0.20),
        (3710.0, 19.0, 0.18),
        (5180.0, 23.0, 0.15),
        (6890.0, 28.0, 0.12),
    ):
        glass_modes += w * np.exp(-bt * dec) * np.sin(math.tau * freq * bt + rng.uniform(0, math.tau))
    add_slice(0.045, 1.45, thump + glass_blast + glass_modes)

    # 3. Cascading shower of individual crystalline glass shards tinkling & bouncing on steel deck (0.10 - 1.65s)
    for _ in range(54):
        st = float(rng.uniform(0.09, 1.48))
        sd = float(rng.uniform(0.055, 0.16))
        sn = int(sd * RATE)
        xt = np.arange(sn) / RATE
        f0 = float(rng.uniform(2400.0, 8800.0))
        amp = float(rng.uniform(0.06, 0.24)) * math.exp(-max(0.0, st - 0.12) * 1.35)
        shard = amp * (1.0 - np.exp(-xt * 1800.0)) * (
            0.55 * np.exp(-xt * 28.0) * np.sin(math.tau * f0 * xt)
            + 0.35 * np.exp(-xt * 36.0) * np.sin(math.tau * f0 * 1.537 * xt + 0.7)
            + 0.25 * np.exp(-xt * 44.0) * np.sin(math.tau * f0 * 2.31 * xt + 1.4)
            + 0.30 * np.exp(-xt * 140.0) * bandpass_noise(rng, sn, 3200.0, 12000.0)
        )
        add_slice(st, sd, shard)

    # 4. Heavy pressurized bio-fluid surge & wet splash sloshing across walkway (0.08 - 1.40s)
    fn = int(1.35 * RATE)
    ft = np.arange(fn) / RATE
    lfo = 0.55 + 0.45 * np.sin(math.tau * (9.5 * ft + 1.8 * np.sin(math.tau * 2.3 * ft)))
    gush_env = (1.0 - np.exp(-ft * 34.0)) * np.exp(-ft * 2.6)
    gush = 0.62 * gush_env * (
        0.65 * bandpass_noise(rng, fn, 240.0, 1450.0) * lfo
        + 0.45 * bandpass_noise(rng, fn, 1100.0, 4200.0) * (1.0 - 0.35 * lfo)
    )
    add_slice(0.08, 1.35, gush)

    # Bubble bursts / wet droplets hitting metal grating
    for _ in range(28):
        bt0 = float(rng.uniform(0.14, 1.30))
        bd = 0.045
        bn2 = int(bd * RATE)
        xt = np.arange(bn2) / RATE
        bf = float(rng.uniform(420.0, 1450.0))
        bloop = float(rng.uniform(0.04, 0.11)) * np.exp(-xt * 55.0) * np.sin(
            math.tau * (bf * xt + 480.0 * xt * xt)
        )
        add_slice(bt0, bd, bloop)

    # 5. Pressurized pneumatic seal hiss & brief containment alarm double-chirp
    hn = int(0.85 * RATE)
    ht = np.arange(hn) / RATE
    hiss = 0.24 * (1.0 - np.exp(-ht * 80.0)) * np.exp(-ht * 4.2) * bandpass_noise(rng, hn, 3800.0, 11000.0)
    add_slice(0.06, 0.85, hiss)

    for chirp_t in (0.18, 0.42):
        kn = int(0.16 * RATE)
        kt = np.arange(kn) / RATE
        klaxon = 0.14 * np.exp(-kt * 8.0) * (1.0 - np.exp(-kt * 120.0)) * (
            np.sin(math.tau * (940.0 * kt - 140.0 * kt * kt))
            + 0.45 * np.sin(math.tau * 2.0 * (940.0 * kt - 140.0 * kt * kt))
        )
        add_slice(chirp_t, 0.16, klaxon)

    return y


def synth_xenomorph_voice(
    rng: np.random.Generator,
    *,
    dur: float,
    f_start: float,
    f_peak: float,
    f_end: float,
    fm_ratio: float,
    fm_index: float,
    rasp_hz: float,
    hiss_gain: float,
    clicks: int = 0,
    bite_snap: bool = False,
) -> np.ndarray:
    n = int(dur * RATE)
    t = np.arange(n, dtype=np.float64) / RATE
    u = t / max(dur, 1e-4)

    # Pitch contour: sharp predatory rise to peak at u=0.22, then menacing downward shriek
    rise = np.clip(u / 0.22, 0.0, 1.0)
    fall = np.clip((u - 0.22) / 0.78, 0.0, 1.0)
    f0 = np.where(u < 0.22, f_start + (f_peak - f_start) * (rise ** 0.7), f_peak + (f_end - f_peak) * (fall ** 1.15))
    # Biomechanical vocal vibrato & pharyngeal flutter
    f0 *= 1.0 + 0.045 * np.sin(math.tau * rasp_hz * t) + 0.022 * np.sin(math.tau * (rasp_hz * 2.37) * t)

    phase0 = np.cumsum(math.tau * f0 / RATE)
    phase_mod = np.cumsum(math.tau * (f0 * fm_ratio) / RATE)
    env = (1.0 - np.exp(-t * 85.0)) * ((1.0 - u) ** 0.75) * np.exp(-u * 1.35)

    # Dual-formant FM metallic alien shriek + sub-harmonic growl
    carrier1 = np.sin(phase0 + fm_index * env * np.sin(phase_mod))
    carrier2 = 0.62 * np.sin(phase0 * 2.14 + (fm_index * 0.8) * np.sin(phase_mod * 1.41))
    sub_growl = 0.42 * np.sin(phase0 * 0.5 + 0.8 * np.sin(math.tau * rasp_hz * 0.5 * t))

    # Resonant aspirate hiss modulated by pharyngeal flutter
    flutter = 0.6 + 0.4 * np.sin(math.tau * rasp_hz * t)
    hiss = hiss_gain * flutter * bandpass_noise(rng, n, f_end * 1.4, min(11000.0, f_peak * 4.5))
    wet_throat = 0.30 * bandpass_noise(rng, n, 280.0, 1400.0) * (0.5 + 0.5 * np.sin(math.tau * (rasp_hz * 1.3) * t))

    y = env * (carrier1 + carrier2 + sub_growl + hiss + wet_throat)

    # Chitin mandible clicks
    for k in range(clicks):
        ct = float(rng.uniform(0.03, dur * 0.78))
        cn = int(0.022 * RATE)
        i0 = int(ct * RATE)
        if i0 + cn < n:
            xt = np.arange(cn) / RATE
            cf = float(rng.uniform(1400.0, 3400.0))
            y[i0 : i0 + cn] += 0.34 * np.exp(-xt * 190.0) * np.sin(math.tau * cf * xt)

    # Inner pharyngeal jaw pneumatic snap & flesh slash on attack
    if bite_snap:
        sn = int(0.09 * RATE)
        i0 = min(n - sn - 1, int(0.035 * RATE))
        if i0 >= 0 and sn > 0:
            xt = np.arange(sn) / RATE
            snap = 0.95 * (1.0 - np.exp(-xt * 2000.0)) * np.exp(-xt * 48.0) * (
                0.65 * bandpass_noise(rng, sn, 900.0, 7500.0)
                + 0.55 * np.sin(math.tau * (420.0 * xt - 1400.0 * xt * xt))
            )
            y[i0 : i0 + sn] += snap

    return y


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=pathlib.Path)
    out_dir = parser.parse_args().output
    rng = np.random.default_rng(20260708)

    save_wav(out_dir / "pod_breach.wav", synth_pod_breach(rng), peak=0.95)

    # Mature Biomechanical Xenomorph A-07 (deep, terrifying Giger metallic dual-chord shriek)
    save_wav(
        out_dir / "a07_sight.wav",
        synth_xenomorph_voice(
            rng, dur=1.05, f_start=420.0, f_peak=1180.0, f_end=340.0,
            fm_ratio=1.414, fm_index=3.1, rasp_hz=31.0, hiss_gain=0.65, clicks=5,
        ),
    )
    save_wav(
        out_dir / "a07_attack.wav",
        synth_xenomorph_voice(
            rng, dur=0.58, f_start=520.0, f_peak=1360.0, f_end=290.0,
            fm_ratio=1.53, fm_index=3.4, rasp_hz=38.0, hiss_gain=0.72, clicks=3, bite_snap=True,
        ),
    )
    save_wav(
        out_dir / "a07_pain.wav",
        synth_xenomorph_voice(
            rng, dur=0.52, f_start=780.0, f_peak=1480.0, f_end=460.0,
            fm_ratio=1.62, fm_index=3.6, rasp_hz=44.0, hiss_gain=0.80, clicks=2,
        ),
    )
    save_wav(
        out_dir / "a07_death.wav",
        synth_xenomorph_voice(
            rng, dur=1.22, f_start=920.0, f_peak=1260.0, f_end=155.0,
            fm_ratio=1.37, fm_index=3.8, rasp_hz=26.0, hiss_gain=0.78, clicks=6,
        ),
    )

    # Juvenile / Larval Chestburster Xenomorph A-08 (higher, vicious razor-sharp shriek & chitter)
    save_wav(
        out_dir / "a08_sight.wav",
        synth_xenomorph_voice(
            rng, dur=0.88, f_start=740.0, f_peak=1960.0, f_end=640.0,
            fm_ratio=1.47, fm_index=2.8, rasp_hz=48.0, hiss_gain=0.58, clicks=7,
        ),
    )
    save_wav(
        out_dir / "a08_attack.wav",
        synth_xenomorph_voice(
            rng, dur=0.48, f_start=880.0, f_peak=2150.0, f_end=580.0,
            fm_ratio=1.58, fm_index=3.0, rasp_hz=54.0, hiss_gain=0.62, clicks=4, bite_snap=True,
        ),
    )
    save_wav(
        out_dir / "a08_pain.wav",
        synth_xenomorph_voice(
            rng, dur=0.44, f_start=1120.0, f_peak=2350.0, f_end=780.0,
            fm_ratio=1.66, fm_index=3.2, rasp_hz=58.0, hiss_gain=0.68, clicks=3,
        ),
    )
    save_wav(
        out_dir / "a08_death.wav",
        synth_xenomorph_voice(
            rng, dur=0.98, f_start=1450.0, f_peak=1980.0, f_end=260.0,
            fm_ratio=1.43, fm_index=3.4, rasp_hz=35.0, hiss_gain=0.70, clicks=5,
        ),
    )


if __name__ == "__main__":
    main()
