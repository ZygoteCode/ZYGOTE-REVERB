"""Designs the stereo noise of the woven tail (docs/WEAVE_THEORY.md section 2) and writes it as a C++ source.

    python design_weave.py [--rounds 30] [--seconds 60] [--seed 1] [--npy work.npy [--resume]]
                           [--out ../../Source/DSP/Reverb/Weave/WeaveSequence.cpp]

Needs PyTorch (a few minutes on a small graphics card, best in pieces with --npy and --resume). The sequence is one
period of two channels, white on average; the tail begins at its first sample.

First stage. Two steps take turns, each a gentle correction of what the other one has disturbed:

- slices of time: the signal is divided into bands, and in every band the slow part of the 2 x 2 matrix of the powers
  and the cross products of the channels is brought back to a multiple of the identity. So the level of the band stays
  put in either channel and in every mix of the two, and the channels stay uncorrelated at every moment. This is done
  for bands as wide as those of the ear and, faster, for whole octaves;
- slices of frequency: in overlapping windows of time the spectrum, smoothed to what the lags up to 100 ms can show, is
  brought back to a constant, again as a 2 x 2 matrix: nothing comes back within that time, neither in its own channel
  nor in the other one.

Second stage. All goals at once, by gradient (L-BFGS). Each term is a share of what plain noise has:
- level: the slow part of the level per band, of the sum of the channels and of their matrix, as above; the first
  tenths of a second, which are heard most, count more, and single deviations more than many small ones;
- repetition: the correlations up to 100 ms within windows of half a second;
- notes: how much |H(f)|^2 of the decayed sequence, seen as finely as a held note sees it, differs from one
  frequency to the next, for decay times from 0.6 to 4.8 s. The powers of the two channels add up to nearly the same
  value at every frequency, so every held note gets the same reverberation; for noise they scatter by 3.5 dB;
- channels: difference of the levels of the channels and correlation between them, octave by octave, and the same for
  every shift within 1 ms; of the decayed sequence as a whole and after its first 80 ms.
"""
from __future__ import annotations

import argparse
import math
import pathlib
import time

import numpy as np
import torch

FS = 48000
LENGTH = 4096 + 72 * 1792  # the beginning of the tail and the partitions of the memory, in samples


def inverse_power(a, d, b, power, lo=0.08, hi=12.0):
    """Hermitian [[a, b], [b*, d]] ^ -power for real a, d and complex b, with bounded eigenvalues."""
    tr = a + d
    disc = torch.sqrt((a - d) ** 2 / 4 + b.real ** 2 + b.imag ** 2)
    l1, l2 = tr / 2 + disc, tr / 2 - disc
    f1, f2 = l1.clamp(lo, hi) ** -power, l2.clamp(lo, hi) ** -power
    gap = 2 * disc
    beta = torch.where(gap > 1e-5, (f1 - f2) / gap.clamp(min=1e-5), torch.zeros_like(gap))
    alpha = f1 - beta * l1
    return alpha + beta * a, alpha + beta * d, beta * b


class Bands:
    """Raised-cosine bands on a warped frequency axis that add up to one."""

    def __init__(self, f, warp, step, speed_sum, speed_matrix):
        x = warp(f) / step
        count = int(math.ceil(float(x[-1]))) + 1
        self.items = []
        for k in range(count):
            d = torch.abs(x - k)
            w = torch.where(d < 1, 0.5 + 0.5 * torch.cos(math.pi * d), torch.zeros_like(d))
            if k == 0:
                w = torch.where(x < 0, torch.ones_like(w), w)
            if k == count - 1:
                w = torch.where(x > k, torch.ones_like(w), w)
            at = torch.nonzero(w > 0).flatten()
            if at.numel() < 8:
                continue
            lo, hi = int(at[0]), int(at[-1]) + 1
            self.items.append((lo, hi, w[lo:hi], float((w ** 2).sum()) * float(f[1])))
        self.speed_sum, self.speed_matrix = speed_sum, speed_matrix


class Design:
    def __init__(self, n, seed, device, zone_s, window_s, fine, wide):
        g = torch.Generator(device=device).manual_seed(seed)
        self.n, self.device = n, device
        self.x = torch.randn(2, n, device=device, generator=g)
        self.g = g
        f = torch.fft.rfftfreq(n, 1 / FS).to(device)
        ear = lambda v: 21.4 * torch.log10(1 + 0.00437 * v)
        octave = lambda v: torch.log2(torch.clamp(v, min=1.0) / 62.5)
        self.systems = [Bands(f, ear, 1.0, *fine), Bands(f, octave, 1.0, *wide)]
        self.zone, self.window = zone_s, window_s

    def slow(self, e, rate, cutoff):
        nu = torch.abs(torch.fft.fftfreq(e.shape[-1], 1 / rate)).to(self.device)
        h = torch.clamp((1.4 * cutoff - nu) / (0.8 * cutoff), 0, 1)
        r = torch.fft.ifft(torch.fft.fft(e) * (h * h * (3 - 2 * h)))
        return r if e.is_complex() else r.real

    def time_slices(self, bands, mu):
        X = torch.fft.rfft(self.x)
        out = torch.zeros_like(X)
        for lo, hi, w, width in bands.items:
            m = 1
            while m < 2 * (hi - lo):
                m *= 2
            m = min(m, self.n)
            rate = FS * m / self.n
            part = torch.zeros(2, m, dtype=X.dtype, device=self.device)
            part[:, :hi - lo] = X[:, lo:hi] * w
            z = torch.fft.ifft(part) * m
            power = lambda v: (v[0].abs() ** 2, v[1].abs() ** 2, v[0] * v[1].conj())
            a, d, b = power(z)
            mean = (a.mean() + d.mean()) / 2
            if bands.speed_sum > 0:
                z = z * self.slow((a + d) / (2 * mean), rate, bands.speed_sum * width).clamp(min=0.02) ** (-0.5 * mu)
                a, d, b = power(z)
            if bands.speed_matrix > 0:
                la, ld, lb = (self.slow(v / mean, rate, bands.speed_matrix * width) for v in (a, d, b))
                pa, pd, pb = inverse_power(la.clamp(min=0.02), ld.clamp(min=0.02), lb, 0.5 * mu)
                z = torch.stack([pa * z[0] + pb * z[1], pb.conj() * z[0] + pd * z[1]])
            level = torch.sqrt(2 * mean / (z.abs() ** 2).mean(dim=1).sum())
            out[:, lo:hi] += (torch.fft.fft(z * level) / m)[:, :hi - lo]
        out[:, 0] = 0
        self.x = torch.fft.irfft(out, self.n)

    def frequency_slices(self, mu):
        n = self.n
        hop = n // max(4, round(n / (self.window * 1.34 * FS / 4)))  # the frames close the circle
        L = 4 * hop
        win = (0.5 - 0.5 * torch.cos(2 * math.pi * (torch.arange(L, device=self.device) + 0.5) / L)) / 2
        starts = torch.arange(0, n, hop, device=self.device) + int(torch.randint(0, hop, (1,), generator=self.g, device=self.device))
        Z = torch.fft.rfft(self.x[:, (starts[:, None] + torch.arange(L, device=self.device)) % n] * win, 2 * L)
        a, d, b = Z[0].abs() ** 2, Z[1].abs() ** 2, Z[0] * Z[1].conj()
        ref = (a.mean() + d.mean()) / 2
        lag = torch.arange(2 * L, device=self.device)
        lag = torch.minimum(lag, 2 * L - lag) / FS
        keep = torch.clamp((1.15 * self.zone - lag) / (0.15 * self.zone), 0, 1)

        def smooth(p):
            mirror = p[:, 1:-1].flip(1)
            r = torch.fft.fft(torch.fft.ifft(torch.cat([p, mirror.conj() if p.is_complex() else mirror], dim=1)) * keep)[:, :L + 1]
            return r if p.is_complex() else r.real

        a, d, b = smooth(a / ref), smooth(d / ref), smooth(b / ref)
        pa, pd, pb = inverse_power(a.clamp(min=0.02), d.clamp(min=0.02), b, 0.5 * mu)
        y = torch.fft.irfft(torch.stack([pa * Z[0] + pb * Z[1], pb.conj() * Z[0] + pd * Z[1]]), 2 * L)
        place = torch.arange(2 * L, device=self.device)  # zero phase: what lies before the frame sits at the end
        at = (starts[:, None] + torch.where(place < L + L // 2, place, place - 2 * L)) % n
        out = torch.zeros(2, n, device=self.device)
        for c in range(2):
            out[c].index_add_(0, at.flatten(), y[c].flatten())
        self.x = out

    def run(self, rounds, mu=0.8):
        for k in range(rounds):
            m = mu * (1.0 if k < rounds // 2 else 1.0 - 0.8 * (k - rounds // 2) / max(1, rounds - rounds // 2))
            self.frequency_slices(m)
            for bands in reversed(self.systems):
                self.time_slices(bands, m)
        self.x /= self.x.pow(2).mean().sqrt()


class Goals:
    """The terms of the second stage and their gradient."""

    def __init__(self, n, device, fine, wide, zone_s, window_s, times, octaves=2.0):
        self.n, self.device, self.times = n, device, times
        f = torch.fft.rfftfreq(n, 1 / FS).to(device)
        ear = lambda v: 21.4 * torch.log10(1 + 0.00437 * v)
        octave = lambda v: torch.log2(torch.clamp(v, min=1.0) / 62.5)
        groups = {}
        for bands, share in ((Bands(f, ear, 1.0, *fine), 1.0), (Bands(f, octave, 1.0, *wide), octaves)):
            for lo, hi, w, width in bands.items:
                m = 1
                while m < 2 * (hi - lo):
                    m *= 2
                nu = torch.abs(torch.fft.fftfreq(m, n / (FS * m))).to(device)

                def slow(speed):
                    h = torch.clamp((1.4 * speed * width - nu) / (0.8 * speed * width), 0, 1)
                    h = h * h * (3 - 2 * h)
                    h[0] = 0
                    return h
                groups.setdefault(m, []).append((lo, hi, w, slow(bands.speed_sum), slow(bands.speed_matrix), float((w ** 2).sum()), share))
        self.packed = []
        for m, items in groups.items():
            widest = max(i[1] - i[0] for i in items)
            W, at = torch.zeros(len(items), widest, device=device), torch.zeros(len(items), widest, dtype=torch.long, device=device)
            for k, (lo, hi, w, *_) in enumerate(items):
                W[k, :hi - lo], at[k, :hi - lo] = w, torch.arange(lo, hi, device=device)
            column = lambda j: torch.tensor([i[j] for i in items], device=device)
            self.packed.append((m, at, W, torch.stack([i[3] for i in items]), torch.stack([i[4] for i in items]), column(5), column(6)))
        self.shares = torch.cat([p[6] for p in self.packed])
        self.length = int(window_s * FS)
        lag = torch.arange(2 * self.length, device=device)
        lag = torch.minimum(lag, 2 * self.length - lag) / FS
        self.lags = torch.clamp((1.4 * zone_s - lag) / (0.4 * zone_s), 0, 1) * (lag > 0.0004)
        self.window = torch.sin(math.pi * (torch.arange(self.length, device=device) + 0.5) / self.length)
        g = torch.fft.rfftfreq(2 * n, 1 / FS).to(device)
        w = torch.where((g > 45) & (g < 7000), 1 / torch.clamp(g, min=1), torch.zeros_like(g))  # every octave counts the same
        self.notes = w / w.sum()
        edges = [44.0 * 2 ** k for k in range(9)] + [24000.0]
        self.octaves = torch.stack([((g >= a) & (g < b)).float() for a, b in zip(edges[:-1], edges[1:])])
        self.octave_width = self.octaves.sum(1) / self.octaves.sum(1).mean()  # (noise: the wider, the less correlated)
        self.decays = [torch.exp(-3 * math.log(10) * torch.arange(n, device=device) / FS / t) for t in times]
        self.noise = None
        with torch.no_grad():
            sums = [0, 0, 0, 0, 0]
            for k in range(6):
                r = torch.randn(2, n, device=device, generator=torch.Generator(device=device).manual_seed(1000 + k))
                sums = [a + b / 6 for a, b in zip(sums, self.terms(r))]
            self.noise = sums

    def terms(self, x):
        n = self.n
        X = torch.fft.rfft(x) / n * math.sqrt(2)
        level, mean = [], []

        def uneven(v, m):  # v: bands x m, real or complex, a slow deviation
            t = torch.arange(m, device=self.device) * (n / FS / m)
            w = 1 + 5 * torch.exp(-t / 0.15)
            q = (v.abs() ** 2) * (w / w.mean())
            return q.mean(1) + 0.5 * torch.sqrt((q ** 2).mean(1) + 1e-12)
        for m, at, W, fast, slow, power, _ in self.packed:
            z = torch.fft.ifft(X[:, at] * W, m) * m
            unit = (power * 2 / n)[:, None]
            a, d, b = z[0].abs() ** 2 / unit, z[1].abs() ** 2 / unit, z[0] * z[1].conj() / unit
            A, D, B, E = (torch.fft.fft(v) / m for v in (a, d, b, (a + d) / 2))
            back = lambda V, h: torch.fft.ifft(V * h) * m
            keep = slow.clone()
            keep[:, 0] = 1  # (no lasting correlation either)
            level.append(torch.stack([uneven(back(E, fast), m), uneven(back(A, slow), m) + uneven(back(D, slow), m) + 2 * uneven(back(B, keep), m)]))
            mean.append((A[:, 0].real - 1) ** 2 + (D[:, 0].real - 1) ** 2)
        starts = torch.arange(24, device=self.device) * (n // 24)
        L = self.length
        Z = torch.fft.rfft(x[:, (starts[:, None] + torch.arange(L, device=self.device)) % n] * self.window, 2 * L)
        e = (Z.abs() ** 2).mean(dim=(0, 2))[:, None]
        r = [torch.fft.irfft(v / e, 2 * L) for v in (Z[0].abs() ** 2, Z[1].abs() ** 2, Z[0] * Z[1].conj())]
        repetition = ((r[0] ** 2 + r[1] ** 2 + 2 * r[2] ** 2) * self.lags).sum(1).mean()
        notes, channels = [], []
        for decay in self.decays:
            Y = torch.fft.rfft(x * decay, 2 * n)
            mean_power = ((Y.abs() ** 2).mean(0) @ self.octaves.T / self.octaves.sum(1)) @ self.octaves + 1e-9
            P, Q = Y.abs() ** 2 / mean_power - 1, Y[0] * Y[1].conj() / mean_power  # (against a fixed value, less would seem better)
            both, apart = (P[0] + P[1]) / 2, (P[0] - P[1]) / 2  # (the movement keeps the sum: it counts most)
            notes.append(((8 * both ** 2 + apart ** 2 + Q.abs() ** 2) * self.notes).sum())
            for first in (0, int(0.08 * FS)):
                if first > 0:
                    late = decay.clone()
                    late[:first] = 0
                    Y = torch.fft.rfft(x * late, 2 * n)
                e = (Y[0].abs() ** 2 + Y[1].abs() ** 2) @ self.octaves.T
                between = (Y[0] * Y[1].conj()) @ self.octaves.T.to(Y.dtype)
                apart = (Y[0].abs() ** 2 - Y[1].abs() ** 2) @ self.octaves.T
                channels.append(((4 * between.abs() ** 2 + apart ** 2) / e ** 2 * self.octave_width).mean())
                r = torch.fft.irfft(torch.stack([2 * Y[0] * Y[1].conj(), (Y[0].abs() ** 2 - Y[1].abs() ** 2).to(Y.dtype)]))
                near = int(0.001 * FS)
                channels.append((r[:, -near:].square().sum() + r[:, :near + 1].square().sum()) / torch.fft.irfft((Y[0].abs() ** 2 + Y[1].abs() ** 2).to(Y.dtype))[0] ** 2)
        return torch.cat(level, 1), torch.cat(mean), repetition, torch.stack(notes), torch.stack(channels)

    def __call__(self, x, weights, text=False):
        level, mean, repetition, notes, channels = (a / b for a, b in zip(self.terms(x), self.noise))
        level = (level * self.shares).sum(1) / self.shares.sum()
        total = weights[0] * level[0] + weights[1] * level[1] + weights[2] * repetition + weights[3] * notes.mean() + 0.02 * mean.mean() + 0.2 * channels.mean()
        if text:
            share = lambda v: f"{math.sqrt(float(v)):.2f}"
            return f"share of noise: level {share(level[0])}, matrix {share(level[1])}, repetition {share(repetition)}, notes " + " ".join(share(v) for v in notes) + f", channels {share(channels.mean())}"
        return total


def flatten(x, seconds=0.25):
    """Every octave at the same level from the beginning to the end (what is slower than `seconds`)."""
    n = x.shape[-1]
    f = torch.fft.rfftfreq(n, 1 / FS).to(x.device)
    place = torch.clamp(torch.log2(torch.clamp(f, min=1.0) / 62.5), 0, 8)
    nu = torch.abs(torch.fft.fftfreq(n, 1 / FS)).to(x.device)
    slow = torch.exp(-0.5 * (nu * seconds * 2) ** 2)
    out = torch.zeros_like(x)
    X = torch.fft.rfft(x)
    for k in range(9):
        share = torch.clamp(1 - torch.abs(place - k), 0, 1)
        band = torch.fft.irfft(X * share, n)
        level = torch.fft.ifft(torch.fft.fft((band ** 2).sum(0)) * slow).real
        out = out + band / torch.sqrt(level / level.mean())
    return out


def write_source(x, path):
    """16-bit numbers, left then right, four per 64-bit word (little endian)."""
    x = np.asarray(x, dtype=np.float64)
    step = np.abs(x).max() / 32700.0
    words = np.frombuffer(np.round(x / step).astype("<i2").tobytes(), dtype="<u8")
    lines = ["// Written by Research/Python/design_weave.py: do not edit. The designed stereo noise of the woven tail (docs/WEAVE_THEORY.md):",
             "// two channels one after the other, 16-bit numbers, four per word, periodic.",
             '#include "DSP/Reverb/Weave/WeaveTables.h"', "", "namespace zygote::reverb::weave", "{",
             f"extern const int kSequenceLength = {x.shape[1]};",
             f"extern const float kSequenceStep = {step:.9e}f; // of the numbers; the sequence has a mean square of 1",
             f"extern const std::uint64_t kSequenceData[{words.size}] = {{"]
    lines += ["    " + ", ".join(f"0x{w:x}u" for w in words[i:i + 8]) + "," for i in range(0, words.size, 8)]
    lines += ["};", "} // namespace zygote::reverb::weave", ""]
    pathlib.Path(path).write_text("\n".join(lines), encoding="ascii", newline="\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rounds", type=int, default=60)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--zone", type=float, default=0.1, help="seconds without repetition")
    ap.add_argument("--window", type=float, default=0.5, help="seconds within which that holds")
    ap.add_argument("--fine", type=float, nargs=2, default=(0.25, 0.125), help="speed of the level in bands of the ear, of their width: sum, matrix")
    ap.add_argument("--wide", type=float, nargs=2, default=(0.3, 0.1), help="the same in octaves")
    ap.add_argument("--seconds", type=float, default=60, help="time for the second stage")
    ap.add_argument("--weights", type=float, nargs=4, default=(1.0, 0.5, 1.0, 1.2), help="level, matrix, repetition, notes")
    ap.add_argument("--times", type=float, nargs="+", default=(0.6, 1.2, 2.4, 4.8), help="decay times of the held notes")
    ap.add_argument("--npy", help="keep the sequence as a NumPy file")
    ap.add_argument("--resume", action="store_true", help="go on from that file")
    ap.add_argument("--out")
    a = ap.parse_args()
    device = "cuda" if torch.cuda.is_available() else "cpu"
    t = time.time()
    if a.resume:
        x = torch.tensor(np.load(a.npy), device=device)
    else:
        with torch.no_grad():
            d = Design(LENGTH, a.seed, device, a.zone, a.window, a.fine, a.wide)
            d.run(a.rounds)
            x = d.x
        print(f"{a.rounds} rounds in {time.time() - t:.1f} s", flush=True)
    if a.seconds > 0:
        with torch.no_grad():
            x = flatten(x)
        goals = Goals(LENGTH, device, a.fine, a.wide, a.zone, a.window, a.times)
        x = x.clone().requires_grad_(True)
        search = torch.optim.LBFGS([x], lr=1, max_iter=20, history_size=12, line_search_fn="strong_wolfe")

        def closure():
            search.zero_grad()
            v = goals(x, a.weights)
            v.backward()
            return v

        t = time.time()
        while time.time() - t < a.seconds:
            search.step(closure)
        with torch.no_grad():
            print(goals(x, a.weights, True), flush=True)
        x = x.detach()
        x = x / x.pow(2).mean().sqrt()
    x = x.cpu().numpy()
    if a.npy:
        np.save(a.npy, x.astype(np.float32))
    if a.out:
        write_source(x, a.out)


if __name__ == "__main__":
    main()
