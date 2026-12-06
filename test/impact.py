"""Rank every Rift bend by how much it changes the sound.

For each bend: render 8 values spread across its shipped range, in three
knob contexts and with two test signals, and measure the distance from the
stock (all-bends-default) render as the mean absolute difference in dB across
a 40-band log-frequency spectrogram (L and R). Writes impact.json + prints table.
"""
import ctypes, json, sys
import numpy as np

lib = ctypes.CDLL("./librift.so")
lib.tr_new.restype = ctypes.c_void_p
lib.tr_new.argtypes = [ctypes.c_double]
lib.tr_free.argtypes = [ctypes.c_void_p]
lib.tr_bend.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_float]
for f in ("tr_label", "tr_name"):
    getattr(lib, f).restype = ctypes.c_char_p
for f in ("tr_min", "tr_max", "tr_def"):
    getattr(lib, f).restype = ctypes.c_float
lib.tr_knobs.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_float)]
lib.tr_process.argtypes = [ctypes.c_void_p] + [ctypes.POINTER(ctypes.c_float)] * 3 + [ctypes.c_int]

SR = 48000
N = int(SR * 4)
NB = lib.tr_num_bends()
fp = lambda a: a.ctypes.data_as(ctypes.POINTER(ctypes.c_float))

def signals():
    rng = np.random.default_rng(5)
    burst = np.zeros(N, np.float32)
    burst[: int(0.2 * SR)] = rng.uniform(-0.5, 0.5, int(0.2 * SR))
    plucks = np.zeros(N, np.float32)
    t = np.arange(int(0.6 * SR)) / SR
    for i, f0 in enumerate([110, 165, 220, 330]):  # simple decaying harmonic tones
        s0 = int(i * 0.35 * SR)
        tone = sum(np.sin(2 * np.pi * f0 * h * t) / h for h in range(1, 7)) * np.exp(-t * 7) * 0.25
        plucks[s0 : s0 + len(t)] += tone.astype(np.float32)
    return {"burst": burst, "plucks": plucks}

#            size decay diff speed depth shape hi  lo  tuned pre
CONTEXTS = {
    "default": [0.5, 0.54995, 10, 0.0, 0.5, 0.5, 10, 10, 0, 0],
    "lush":    [0.8, 0.85, 10, 0.3, 4.0, 0.5, 8, 10, 0, 0.02],
    "tight":   [0.3, 0.4, 7, 0.1, 1.0, 0.5, 10, 9, 0, 0],
}

def render(ctx, sig, bends):
    r = lib.tr_new(SR)
    for i, v in bends.items():
        lib.tr_bend(r, i, v)
    k = np.array(CONTEXTS[ctx], np.float32)
    lib.tr_knobs(r, fp(k))
    L = np.zeros(N, np.float32); R = np.zeros(N, np.float32)
    lib.tr_process(r, fp(sig), fp(L), fp(R), N)
    lib.tr_free(r)
    return L, R

# 40 log-spaced bands, 40 Hz .. 16 kHz
NFFT, HOP = 4096, 1024
freqs = np.fft.rfftfreq(NFFT, 1 / SR)
edges = np.geomspace(40, 16000, 41)
band_idx = [np.where((freqs >= edges[i]) & (freqs < edges[i + 1]))[0] for i in range(40)]
band_idx = [ix if len(ix) else np.array([np.argmin(np.abs(freqs - np.sqrt(edges[i] * edges[i + 1])))]) for i, ix in enumerate(band_idx)]
win = np.hanning(NFFT).astype(np.float32)

def bandspec(x):
    frames = np.lib.stride_tricks.sliding_window_view(x, NFFT)[::HOP] * win
    P = np.abs(np.fft.rfft(frames, axis=1)) ** 2
    B = np.stack([P[:, ix].mean(axis=1) for ix in band_idx], axis=1)
    return 10 * np.log10(B + 1e-12)

def distance(ref, test):
    d = []
    for a, b in zip(ref, test):
        A, Bm = bandspec(a), bandspec(b)
        top = max(A.max(), Bm.max())
        A = np.maximum(A, top - 70); Bm = np.maximum(Bm, top - 70)  # 70 dB window
        mask = (A > top - 60) | (Bm > top - 60)
        d.append(np.abs(A - Bm)[mask].mean())
    return float(np.mean(d))

def main():
    sigs = signals()
    stock = {(c, s): render(c, sig, {}) for c in CONTEXTS for s, sig in sigs.items()}
    out = []
    for i in range(NB):
        lo, hi, df = lib.tr_min(i), lib.tr_max(i), lib.tr_def(i)
        vals = [v for v in np.linspace(lo, hi, 9) if abs(v - df) > 1e-3 * (hi - lo)][:8]
        per_val = []
        for v in vals:
            ds = [distance(stock[(c, s)], render(c, sig, {i: float(v)}))
                  for c in CONTEXTS for s, sig in sigs.items()]
            per_val.append(float(np.mean(ds)))
        out.append({"id": i, "label": lib.tr_label(i).decode(), "name": lib.tr_name(i).decode(),
                    "mean_db": float(np.mean(per_val)), "max_db": float(np.max(per_val)),
                    "values": [float(v) for v in vals], "per_value_db": per_val})
        print(f"{out[-1]['label']:7s} mean {out[-1]['mean_db']:5.2f} dB  max {out[-1]['max_db']:5.2f} dB", flush=True)
    out.sort(key=lambda r: -r["mean_db"])
    json.dump(out, open("impact.json", "w"), indent=1)
    print("\nRANKED:")
    for k, r in enumerate(out):
        print(f"{k+1:2d}. {r['label']:7s} {r['mean_db']:5.2f} dB avg  (peak {r['max_db']:5.2f})  {r['name']}")

if __name__ == "__main__":
    main()
