"""The law of decay of "Take the space" (docs/SPACE.md section 5): from the energies of a recording and of its direct sound to the decay time
and the level of the room, octave by octave.

    y[n] = s[n] + sum_j p_j s[n - j] + r sum_k (1 - a) a^k s[n - E - 1 - k] + noise ,   a = 10^(-6 HOP / (FS T60))

p_j (j = 1 .. E): the first 85 ms as they are; then one exponential. The energies of a diffuse sound scatter like a chi-square, so the
distance is that of Itakura and Saito, y / m - ln (y / m) - 1, least when the model m is most likely."""
from __future__ import annotations

import math

import torch

from ear import BANDS, FS, HOP, OCTAVE

EARLY = 8
TIMES = torch.logspace(math.log10(0.1), math.log10(16.0), 48, dtype=torch.float64)


def fit(y, s, rounds=40, early=EARLY):
    """y, s [BANDS, frames] -> per octave (63 Hz ... 16 kHz): T60, level of the room over the direct sound (dB), error bar of ln T60, first
    85 ms p_j"""
    y, s = y.double(), torch.minimum(s.double(), y.double())
    n, dev = y.shape[1], y.device
    a = 10 ** (-6 * HOP / FS / TIMES.to(dev))
    k = torch.arange(n, device=dev)
    kernel = torch.zeros(len(a), n, dtype=torch.float64, device=dev)
    kernel[:, early + 1:] = (1 - a[:, None]) * a[:, None] ** k[None, :n - early - 1]
    tail = torch.fft.irfft(torch.fft.rfft(s, 2 * n)[:, None] * torch.fft.rfft(kernel, 2 * n)[None], 2 * n)[..., :n].clamp(min=0)
    past = torch.stack([torch.cat([torch.zeros(BANDS, j, dtype=torch.float64, device=dev), s[:, :n - j]], 1) for j in range(1, early + 1)], 1)
    noise = (torch.quantile(y, 0.02, 1) * 0.3 + y.amax(1) * 1e-9 + 1e-30)[:, None, None]
    octave, out = torch.tensor(OCTAVE, device=dev), []
    for o in range(max(OCTAVE) + 1):
        i = torch.nonzero(octave == o)[:, 0]
        Y, P, Q, M = y[i][:, None], past[i], tail[i], s[i][:, None] + noise[i]
        p = torch.full((len(a), early), 0.02, dtype=torch.float64, device=dev)
        r = torch.full((len(a),), 0.1, dtype=torch.float64, device=dev)
        for _ in range(rounds):
            m = M + torch.einsum("te,sef->stf", p, P) + r[None, :, None] * Q
            u, v = Y / m ** 2, 1 / m
            p = p * (torch.einsum("stf,sef->te", u, P) / (torch.einsum("stf,sef->te", v, P) + 1e-30)).sqrt()
            r = r * ((u * Q).sum((0, 2)) / ((v * Q).sum((0, 2)) + 1e-30)).sqrt()
        m = M + torch.einsum("te,sef->stf", p, P) + r[None, :, None] * Q
        q = Y / m + 1e-300
        e = (q - torch.log(q) - 1).sum((0, 2))
        w = torch.softmax(-(e - e.min()) * 0.5, 0)  # (frames overlap four times, a band holds a few degrees of freedom)
        lt = torch.log(TIMES.to(dev))
        mean = (w * lt).sum()
        bar = (w * (lt - mean) ** 2).sum().sqrt()
        level = 10 * torch.log10((w * (r + p.sum(1))).sum() + 1e-12)
        out.append((float(mean.exp()), float(level), float(bar), (w[:, None] * p).sum(0).cpu().numpy(), float((w * r).sum())))
    return out


def expected(s, out):
    """energy the room adds at every moment, from the fit"""
    n, dev = s.shape[1], s.device
    R = torch.zeros_like(s, dtype=torch.float64)
    for b in range(BANDS):
        t60, _, _, p, r = out[OCTAVE[b]]
        a = 10 ** (-6 * HOP / FS / t60)
        kernel = torch.zeros(n, dtype=torch.float64, device=dev)
        kernel[1:EARLY + 1] = torch.as_tensor(p, device=dev)
        kernel[EARLY + 1:] = r * (1 - a) * a ** torch.arange(n - EARLY - 1, device=dev, dtype=torch.float64)
        R[b] = torch.fft.irfft(torch.fft.rfft(s[b].double(), 2 * n) * torch.fft.rfft(kernel, 2 * n), 2 * n)[:n].clamp(min=0)
    return R.float()
