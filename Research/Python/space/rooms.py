"""Training material of the ear of "Take the space" (docs/SPACE.md section 5), made on the graphics card as it is needed: dry recordings
through synthetic rooms whose decay, level, colour, width and first reflections are drawn at random.

A room is stereo noise in ten octave bands, each with its own decay time and level, after a pre-delay, plus scattered first reflections. That
is all the ear needs: it hears energies per band, never the fine structure."""
from __future__ import annotations

import json
import math
import pathlib

import numpy as np
import torch

FS = 48000
OCTAVES = torch.tensor([31.25 * 2 ** k for k in range(10)])
DEVICE = "cuda" if torch.cuda.is_available() else "cpu"


def quick_size(n):
    """The next length a Fourier transform is quick at: 2^a 3^b 5^c."""
    best, a = 2 ** math.ceil(math.log2(n)), 1
    while a < best:
        b = a
        while b < best:
            size = b * 2 ** max(0, math.ceil(math.log2(n / b)))
            best = min(best, size) if size >= n and size % 2 == 0 else best
            b *= 5
        a *= 3
    return best


class Dry:
    """Dry recordings kept on the graphics card, 16-bit mono at 48 kHz: `hours` of them, drawn evenly from every kind, are read from the disk
    once; after that a batch costs nothing but the card's own work. `vary`: share of them that are played faster or slower, up to a sixth:
    other voices, other instruments."""

    def __init__(self, folder, kinds, part, seed, hours=3.0, longest=12.0, vary=0.0):
        self.vary = vary
        rng = np.random.default_rng(seed)
        total, pieces, self.kind, self.names = sum(kinds.values()), [], [], list(kinds)
        for number, (kind, weight) in enumerate(kinds.items()):
            f = pathlib.Path(folder) / f"{kind}.{part}.npy"
            starts = np.asarray(json.loads(f.with_suffix(".json").read_text(encoding="utf-8"))["starts"])
            x, want, have = np.load(f, mmap_mode="r").reshape(-1), hours * 3600 * FS * weight / total, 0
            lengths = np.diff(np.append(starts, x.size))
            chance = np.minimum(lengths, longest * FS) / np.minimum(lengths, longest * FS).sum()
            tries = 0
            while have < want and tries < 200000:
                tries += 1
                i = int(rng.choice(len(lengths), p=chance))
                a, n = int(starts[i]), int(lengths[i])
                take = min(n, int(rng.uniform(2.0, longest) * FS))
                y = np.array(x[a + int(rng.integers(0, n - take + 1)):][:take])
                level = np.sqrt((y.astype(np.float32) ** 2).mean())
                if y.size < 0.3 * FS or level < 30:
                    continue
                pieces.append(y)
                self.kind.append(number)
                have += y.size
        self.lengths = torch.tensor([p.size for p in pieces], device=DEVICE)
        self.starts = torch.cumsum(self.lengths, 0) - self.lengths
        self.kind = torch.tensor(self.kind, device=DEVICE)
        self.x = torch.from_numpy(np.concatenate(pieces)).to(DEVICE)
        self.g = torch.Generator(device=DEVICE).manual_seed(seed)
        self.level = torch.stack([self.x[a:a + n].float().square().mean().sqrt() for a, n in zip(self.starts.tolist(), self.lengths.tolist())])
        self.count_of = torch.stack([(self.kind == k).sum() for k in range(len(kinds))])  # (the kinds lie one after the other)
        self.first_of = torch.cumsum(self.count_of, 0) - self.count_of
        self.share = torch.tensor([kinds[k] / total for k in self.names], device=DEVICE)

    def batch(self, count, seconds, most=5):
        """(kind, samples [count, n]): recordings of one kind one after the other, with pauses, level about 0.1"""
        n, g = int(seconds * FS), self.g
        kind = torch.multinomial(self.share, count, True, generator=g)
        out = torch.zeros(count, n + 1, device=DEVICE)
        t = torch.arange(n, device=DEVICE)[None]
        at = torch.zeros(count, dtype=torch.long, device=DEVICE)
        for _ in range(most):
            if bool((at >= n).all()):
                break
            pick = self.first_of[kind] + (torch.rand(count, generator=g, device=DEVICE) * self.count_of[kind]).long()
            length, start = self.lengths[pick], self.starts[pick]
            inside = t - at[:, None]
            if self.vary > 0:
                speed = torch.exp((torch.rand(count, generator=g, device=DEVICE) - 0.5) * 2 * math.log(7 / 6)) ** (torch.rand(count, generator=g, device=DEVICE) < self.vary)
                length = (length / speed).long() - 2
                here = (inside >= 0) & (inside < length[:, None])
                place = torch.where(here, inside, torch.zeros_like(inside)).double() * speed[:, None]
                whole = place.long()
                first = start[:, None] + whole
                y = torch.lerp(self.x[first].float(), self.x[first + 1].float(), (place - whole).float()) / (self.level[pick][:, None] + 1.0)
            else:
                here = (inside >= 0) & (inside < length[:, None])
                y = self.x[torch.where(here, start[:, None] + inside, torch.zeros_like(inside))].float() / (self.level[pick][:, None] + 1.0)
            fade = torch.clamp(torch.minimum(inside + 1, length[:, None] - inside).float() / 480.0, 0, 1)
            out[:, :n] += torch.where(here, y * fade, torch.zeros_like(y)) * 10 ** (4 * (2 * torch.rand(count, 1, generator=g, device=DEVICE) - 1) / 20)
            gap = -torch.log(torch.rand(count, generator=g, device=DEVICE) + 1e-6) * 0.25 * (torch.rand(count, generator=g, device=DEVICE) < 0.7)
            at = at + length + (gap * FS).long()
        return kind, 0.1 * out[:, :n]


def bands_of(f):
    """Ten octave bands that add up to one, straight lines on a logarithmic axis: [10, len (f)]"""
    place = torch.clamp(torch.log2(torch.clamp(f, min=1.0) / 31.25), 0, 9)
    return torch.clamp(1 - torch.abs(place[None] - torch.arange(10, device=f.device)[:, None]), 0, 1)


class Rooms:
    """`natural`: the share of rooms as they are where people speak and play, heard by a microphone: 0.2 to 2.2 s, no gap after the direct
    sound, first reflections as the decay of the tail carried back gives them or a little stronger. The others are those of effects."""

    def __init__(self, seed, longest=6.0, natural=0.0):
        self.g = torch.Generator(device=DEVICE).manual_seed(seed)
        self.longest, self.natural = longest, natural

    def u(self, *shape, lo=0.0, hi=1.0):
        return lo + (hi - lo) * torch.rand(*shape, generator=self.g, device=DEVICE)

    def draw(self, count):
        """decay times and levels per octave, pre-delay, first reflections"""
        k = torch.arange(10, device=DEVICE, dtype=torch.float32)
        mid = torch.exp(self.u(count, 1, lo=math.log(0.15), hi=math.log(9.0)))
        low, high = self.u(count, 1, lo=0.6, hi=1.8), torch.exp(self.u(count, 1, lo=math.log(0.15), hi=math.log(1.15)))
        knee_low, knee_high = self.u(count, 1, lo=1.5, hi=4.5), self.u(count, 1, lo=5.5, hi=8.5)
        curve = 1 + (low - 1) * torch.sigmoid(-(k - knee_low) * 1.5) + (high - 1) * torch.sigmoid((k - knee_high) * 1.2)
        t60 = torch.clamp(mid * curve * torch.exp(0.12 * torch.randn(count, 10, generator=self.g, device=DEVICE)), 0.08, 14.0)
        level = self.u(count, 1, lo=-26, hi=5) + self.u(count, 1, lo=-1.5, hi=1.5) * (k - 5) + 1.0 * torch.randn(count, 10, generator=self.g, device=DEVICE)
        cut = self.u(count, 1, lo=5.5, hi=11.0)
        level = level - 9 * torch.clamp(k - cut, min=0) - 9 * torch.clamp(self.u(count, 1, lo=-1.0, hi=3.0) - k, min=0)
        r = dict(t60=t60, level=level, predelay=self.u(count) ** 2 * 0.12, early=self.u(count, lo=-14, hi=3), early_length=self.u(count, lo=0.015, hi=0.09),
                 reflections=self.u(count, lo=0, hi=30).long(), width=self.u(count, lo=0.0, hi=1.4) * (self.u(count) > 0.12), stereo=self.u(count) < 0.6)
        n = r["natural"] = self.u(count) < self.natural
        if self.natural > 0:
            mid = torch.exp(self.u(count, 1, lo=math.log(0.2), hi=math.log(2.2)))
            r["t60"] = torch.where(n[:, None], torch.clamp(mid * curve * torch.exp(0.12 * torch.randn(count, 10, generator=self.g, device=DEVICE)), 0.08, 6.0), r["t60"])
            for key, value in dict(predelay=self.u(count, lo=0.0005, hi=0.006), early=self.u(count, lo=-14, hi=1), early_length=self.u(count, lo=0.015, hi=0.05),
                                   reflections=self.u(count, lo=6, hi=30).long(), stereo=self.u(count) < 0.35).items():
                r[key] = torch.where(n, value, r[key])
        return r

    def responses(self, r):
        """[count, 2, n] without the direct sound; energy of band k = 10^(level / 10) times that of the direct sound in the band"""
        count, n = r["t60"].shape[0], int(self.longest * FS)
        t = torch.arange(n, device=DEVICE) / FS
        size = n + n % 2  # (noise may well come round)
        weights = bands_of(torch.fft.rfftfreq(size, 1 / FS).to(DEVICE))
        noise = torch.fft.rfft(torch.randn(count, 2, n, generator=self.g, device=DEVICE), size)
        h = torch.zeros(count, 2, n, device=DEVICE)
        late = t[None] - r["predelay"][:, None]
        onset = torch.clamp(late / 0.004, 0, 1)
        for k in range(10):
            rate = 3 * math.log(10) / r["t60"][:, k]                       # of the amplitude
            unit = torch.sqrt(2 * rate / FS) * 10 ** (r["level"][:, k] / 20)  # energy 1 for white noise times this decay
            h += torch.fft.irfft(noise * weights[k], size)[..., :n] * (onset * torch.exp(-rate[:, None] * torch.clamp(late, min=0)) * unit[:, None])[:, None]
        # First reflections: pulses in the colour of the room, scattered over a few hundredths of a second.
        most = 30
        length = r["early_length"][:, None, None]
        at = r["predelay"][:, None, None] * self.u(count, 1, most, lo=0.2, hi=1.0) + length * self.u(count, 2, most) ** 1.5
        gain = torch.randn(count, 2, most, generator=self.g, device=DEVICE) * torch.exp(-2.0 * at / length) * (torch.arange(most, device=DEVICE) < r["reflections"][:, None, None])
        p = torch.zeros(count, 2, 8192, device=DEVICE).scatter_add_(2, (at * FS).long().clamp(48, 8191), gain)
        colour = torch.fft.rfftfreq(16384, 1 / FS).to(DEVICE)
        shape = 10 ** (torch.einsum("ck,kf->cf", r["level"], bands_of(colour)) / 20)
        e = torch.fft.irfft(torch.fft.rfft(p, 16384) * shape[:, None], 16384)[..., :8192]
        energy = e.square().sum((1, 2), keepdim=True) / 2 + 1e-12
        tail = h.square().sum((1, 2), keepdim=True) / 2
        e = e * torch.sqrt(tail / energy) * 10 ** (r["early"][:, None, None] / 20) * (r["reflections"] > 0)[:, None, None]
        h[..., :8192] += e
        middle, side = (h[:, :1] + h[:, 1:]) / 2, (h[:, :1] - h[:, 1:]) / 2
        w = r["width"][:, None, None]
        middle, side = middle * torch.sqrt(2 / (1 + w ** 2)), side * w * torch.sqrt(2 / (1 + w ** 2))
        return torch.cat([middle + side, middle - side], 1)


class Measured:
    """Rooms as they are: responses that were measured with one microphone, in the archive of ZYGOTE REPAIR (spaces.<part>.npy: direct sound at
    sample 48, 1.4 s). Every room comes up as often as any other, however many responses it has, a little larger or smaller than it is. Only what
    follows the direct sound is taken: 2.5 ms of a measured one hold no lows, and an ear that learned from them would call all lows reverberation.

    Those of TH Koeln and Arni are left out: the exams are held there and in the rooms of ACE, which that archive does not hold."""
    APART, LEAD, DIRECT = ("thk", "arni", "computed"), 48, 120  # collections left out; samples before the direct sound, and of it

    def __init__(self, folder, seed, part="train"):
        f = pathlib.Path(folder) / f"spaces.{part}.npy"
        names = json.loads(f.with_suffix(".json").read_text(encoding="utf-8"))["names"]
        keep = [i for i, n in enumerate(names) if n.split(":")[0] not in self.APART]
        self.h = torch.from_numpy(np.load(f, mmap_mode="r")[keep].astype(np.float32))
        rooms = sorted({names[i] for i in keep})
        self.of = [np.array([j for j, i in enumerate(keep) if names[i] == r]) for r in rooms]
        self.rng = np.random.default_rng(seed)
        self.t60, self.level = (torch.cat(v) for v in zip(*(self.measure(b.to(DEVICE)) for b in self.h.split(64))))

    def rest(self, h):
        """what the room adds"""
        r = h[:, self.LEAD:].clone()
        r[:, :self.DIRECT] = 0
        return r

    def measure(self, h):
        """decay time (from 5 to 25 dB down) and energy over that of a click of height 1, in the ten octaves"""
        rest = self.rest(h)
        n = rest.shape[-1]
        size, t = quick_size(2 * n), torch.arange(n, device=DEVICE) / FS
        weights = bands_of(torch.fft.rfftfreq(size, 1 / FS).to(DEVICE))
        X, t60, level = torch.fft.rfft(rest, size), [], []
        for w in weights:
            e = torch.fft.irfft(X * w, size)[:, :n].double().square()
            left = 10 * torch.log10(e.flip(1).cumsum(1).flip(1) + 1e-30)
            left = left - left[:, :1]
            m = ((left < -5) & (left > -25)).double()
            count = m.sum(1) + 1e-9
            mt, ml = (m * t).sum(1) / count, (m * left).sum(1) / count
            slope = (m * (t - mt[:, None]) * (left - ml[:, None])).sum(1) / ((m * (t - mt[:, None]) ** 2).sum(1) + 1e-12)
            t60.append((-60 / slope.clamp(max=-5)).clamp(0.08, 9.0).float())
            level.append(10 * torch.log10((X * w).abs().square().sum(1) / w.square().sum() + 1e-9))
        return torch.stack(t60, 1), torch.stack(level, 1)

    def draw(self, count):
        """what the room adds [count, n], decay times and levels per octave"""
        k = np.array([self.rng.choice(self.of[self.rng.integers(len(self.of))]) for _ in range(count)])
        rest = self.rest(self.h[k].to(DEVICE))
        scale = np.exp(self.rng.uniform(-0.2, 0.2, count))
        n = int(rest.shape[-1] * math.exp(0.2)) + 1
        larger = [torch.nn.functional.interpolate(r[None, None], size=int(r.numel() * s), mode="linear")[0, 0] / math.sqrt(s) for r, s in zip(rest, scale)]
        rest = torch.stack([torch.nn.functional.pad(r, (0, n - r.numel())) for r in larger])
        return rest, self.t60[k] * torch.tensor(scale, device=DEVICE, dtype=torch.float32)[:, None], self.level[k]


def echoes(d, u):
    """The repeats of a delay or a ping-pong of sounds d [count, 2, n], drawn at random; u: uniform numbers of a given shape."""
    count, n = d.shape[0], d.shape[-1]
    size = quick_size(int(1.6 * n))
    f = torch.fft.rfftfreq(size, 1 / FS).to(DEVICE)
    X = torch.fft.rfft(d, size)
    pick = lambda lo, hi: torch.exp(math.log(lo) + (math.log(hi) - math.log(lo)) * u(count, 1))
    left, ratio = pick(0.045, 1.0), torch.tensor([0.5, 2 / 3, 0.75, 4 / 3, 1.5], device=DEVICE)[(5 * u(count)).long().clamp(max=4)][:, None]
    right = torch.where(u(count, 1) < 0.4, (left * ratio).clamp(0.045, 1.2), left)
    level, back = 10 ** ((-20 + 21 * u(count, 1)) / 20), 0.78 * u(count, 1)
    high, low = pick(1500.0, 18000.0), pick(15.0, 400.0)
    loop = back / torch.sqrt(1 + (f / high) ** 2) * torch.sqrt((f / low) ** 2 / (1 + (f / low) ** 2))
    turn = lambda t: torch.polar(torch.ones_like(t * f), -2 * math.pi * t * f)
    zl, zr = turn(left), turn(right)
    plain = torch.stack([zl / (1 - loop * zl), zr / (1 - loop * zr)], 1) * X
    first = zl / (1 - (loop * zl) ** 2) * X.mean(1)
    bounce = torch.stack([first, loop * zl * first], 1)
    bounce = torch.where((u(count) < 0.5)[:, None, None], bounce, bounce.flip(1))
    E = torch.where((u(count) < 0.25)[:, None, None], bounce, plain) * level[:, None]
    return torch.fft.irfft(E, size)[..., :n]


def through(x, h):
    """dry [count, n] through responses [count, 2, m]: [count, 2, n]"""
    size = quick_size(x.shape[-1] + h.shape[-1])
    return torch.fft.irfft(torch.fft.rfft(x, size)[:, None] * torch.fft.rfft(h, size), size)[..., :x.shape[-1]]
