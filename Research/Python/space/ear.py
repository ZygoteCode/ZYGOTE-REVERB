"""The ear of "Take the space" (docs/SPACE.md section 5): a small network that says, for every moment and band, how much of the energy is
direct sound. The law of decay does the rest (room.py): the network never sees a decay time and need not know what one is.

    python ear.py --dry <folder of the dry arrays> --out ear.pt --minutes 8

Quick, because the sound is made once and used many times. The network hears energies. Those of a sound d in a room, r, whose level is g are
    |d + g r|^2 = |d|^2 + g^2 |r|^2 + 2 g Re (d r*) ,
summed over a band: three numbers per moment, kept on the card, give the example at every level, in every colour and at every width of the
room, exactly. A step costs what the network costs; meanwhile new recordings in new rooms replace the oldest ones.
"""
from __future__ import annotations

import argparse
import math
import threading
import time

import torch
from torch import nn
from torch.nn import functional as F

from muon import Muon
from rooms import DEVICE, FS, Dry, Measured, Rooms, echoes, quick_size

SIZE, HOP = 2048, 512
# 44 - 88 Hz, then thirds of the octaves around 125 Hz ... 16 kHz
EDGES = [44.2] + [88.4 * 2 ** (k / 3) for k in range(25)]
BANDS = 25
OCTAVE = [0] + [1 + k // 3 for k in range(24)]


def band_matrix():
    m = torch.zeros(SIZE // 2 + 1, BANDS)
    for b in range(BANDS):
        lo, hi = math.ceil(EDGES[b] * SIZE / FS), math.ceil(EDGES[b + 1] * SIZE / FS)
        m[lo:max(hi, lo + 1), b] = 1
    return m


class Ears(nn.Module):
    """Energies per band of middle and side: [count, 2, BANDS, frames]"""

    def __init__(self):
        super().__init__()
        self.register_buffer("window", torch.hann_window(SIZE) / math.sqrt(0.375 * SIZE), persistent=False)
        self.register_buffer("bands", band_matrix(), persistent=False)

    def spectra(self, y):
        z = torch.stack([y[:, 0] + y[:, 1], y[:, 0] - y[:, 1]], 1) / math.sqrt(2)
        return torch.stft(z.flatten(0, 1), SIZE, HOP, SIZE, self.window, center=False, return_complex=True).unflatten(0, z.shape[:2])

    def together(self, X, Y):
        """Re sum X Y* per band"""
        return (X.real * Y.real + X.imag * Y.imag).transpose(2, 3).matmul(self.bands).transpose(2, 3)

    def forward(self, y):
        X = self.spectra(y)
        return self.together(X, X)


def expect(D, t60, level, rough=True, generator=None):
    """Energy the room adds at every moment by the law of decay, from the direct sound D [count, BANDS, frames] and decay time and level per
    octave [count, 10] (31 Hz ... 16 kHz); `rough`: from numbers as wrong as a first fit's."""
    n, dev = D.shape[-1], D.device
    octave = torch.tensor(OCTAVE, device=dev) + 1
    if rough:
        e = torch.randn(*t60.shape, 2, generator=generator, device=dev)
        shared = torch.randn(t60.shape[0], 1, 2, generator=generator, device=dev)
        t60, level = t60 * torch.exp(0.12 * e[..., 0] + 0.15 * shared[..., 0]), level + 1.2 * e[..., 1] + 1.8 * shared[..., 1]
    a = 10 ** (-6 * HOP / FS / t60[:, octave])
    k = torch.arange(n, device=dev)
    kernel = 10 ** (level[:, octave, None] / 10) * (1 - a[..., None]) * a[..., None] ** (k - 1).clamp(min=0) * (k > 0)
    return torch.fft.irfft(torch.fft.rfft(D, 2 * n) * torch.fft.rfft(kernel, 2 * n), 2 * n)[..., :n].clamp(min=0)


class Block(nn.Module):
    def __init__(self, width, dilation, kernel=5, grow=1.5):
        super().__init__()
        inner = int(width * grow)
        self.pad = dilation * (kernel // 2)
        self.time = nn.Conv1d(width, width, kernel, dilation=dilation, groups=width)
        self.up, self.down = nn.Conv1d(width, 2 * inner, 1), nn.Conv1d(inner, width, 1)
        self.gain = nn.Parameter(torch.full((1, width, 1), 0.1))

    def forward(self, x):
        y = x / (x.square().mean(1, keepdim=True) + 1e-5).sqrt()
        a, b = self.up(self.time(F.pad(y, (self.pad, self.pad)))).chunk(2, 1)
        return x + self.gain * self.down(a * torch.sigmoid(b))


DILATIONS = (1, 2, 4, 8, 16, 1, 4, 16)


class Ear(nn.Module):
    """features [count, 3 BANDS, frames] -> logit of the direct share [count, BANDS, frames]. It takes `pace` frames at a time: half the work, and
    twice as much time in sight."""

    def __init__(self, width=224, dilations=DILATIONS, pace=4):
        super().__init__()
        self.pace = pace
        self.enter = nn.Conv1d(3 * BANDS * pace, width, 1)
        self.blocks = nn.ModuleList(Block(width, d) for d in dilations)
        self.leave = nn.Conv1d(width, BANDS * pace, 1)

    def forward(self, f):
        n = f.shape[-1]
        if self.pace > 1:
            f = F.pad(f, (0, -n % self.pace), mode="replicate")
            f = f.unflatten(2, (-1, self.pace)).permute(0, 1, 3, 2).flatten(1, 2)
        x = self.enter(f)
        for b in self.blocks:
            x = b(x)
        y = self.leave(x)
        if self.pace > 1:
            y = y.unflatten(1, (BANDS, self.pace)).permute(0, 1, 3, 2).flatten(2)[..., :n]
        return y


def features(E, reverb=None):
    """E: energies of middle and side; reverb: what the law of decay expects from the past (or nothing yet)"""
    total = E.sum(1)
    floor = 1e-8 * total.amax((1, 2), keepdim=True) + 1e-14
    level = torch.log(total + floor)
    level = (level - level.mean(2, keepdim=True)) / 3
    side = torch.log(E[:, 1] / (total + floor) + 1e-3) / 3
    past = torch.zeros_like(level) - 1.5 if reverb is None else torch.clamp(torch.log((reverb + floor) / (total + floor)), -4.5, 3) / 3
    return torch.cat([level, side, past], 1)


def weights_of(E):
    """what can be heard counts: frames less than 60 dB below the loudest of their band"""
    total = E.sum(1)
    return (total > 1e-6 * total.amax(2, keepdim=True)).float()


def loss_of(logit, direct, E):
    """distance of both shares, direct and reverberant, on a logarithmic scale"""
    w, share = weights_of(E), direct / (E.sum(1) + 1e-20)
    share = share.clamp(0, 1)
    a, b = torch.sigmoid(logit), torch.sigmoid(-logit)
    e = 0.01
    d = (torch.log(a + e) - torch.log(share + e)).abs() + (torch.log(b + e) - torch.log(1 - share + e)).abs()
    # and all of the reverberation of a band together: the median of what may be is not its mean, and the level hangs on the mean
    total = E.sum(1) * w
    wet, wanted = (b * total).sum(2), ((1 - share) * total).sum(2)
    floor = 1e-3 * total.sum(2) + 1e-14
    return (w * d).sum() / w.sum() + 0.3 * (torch.log(wet + floor) - torch.log(wanted + floor)).abs().mean()


class Bank:
    """Examples on the graphics card, taken apart: what their energies are made of."""

    KINDS = dict(speech=1.2, books=0.8, singing=1.3, tones=1.3, music=1.4)

    def __init__(self, dry_folder, seed, hours, size, seconds=11.0, part="train", natural=0.0, noisy=0.0, pressed=0.0, vary=0.0, measured=0.0):
        """Shares of examples. measured: in rooms that were measured, not computed; noisy: with the noise of real places, the others have a little hiss; pressed: through a compressor, as finished
        recordings are; vary: with sources at another speed."""
        self.source, self.noisy, self.pressed, self.vary = (dry_folder, part, hours, seed), noisy, pressed, vary
        self.dry = Dry(dry_folder, self.KINDS, part, seed, hours=hours, vary=vary)
        self.reader, self.pools = None, 1
        self.measured, self.places = measured, Measured(dry_folder, seed + 3, part) if measured > 0 else None
        self.seconds, self.ears, self.rooms = seconds, Ears().to(DEVICE), Rooms(seed + 2, natural=natural)
        self.g = torch.Generator(device=DEVICE).manual_seed(seed + 1)
        frames, half = (int(seconds * FS) - SIZE) // HOP + 1, dict(device=DEVICE, dtype=torch.float16)
        self.direct, self.room, self.cross = (torch.zeros(size, 2, BANDS, frames, **half) for _ in range(3))  # roots of the energies of middle and side; Re (d r*) over their product
        self.t60, self.level = torch.zeros(size, 10, device=DEVICE), torch.zeros(size, 10, device=DEVICE)
        self.wide, self.natural = torch.ones(size, device=DEVICE), torch.zeros(size, dtype=torch.bool, device=DEVICE)
        self.width_of_bands = self.ears.bands.sum(0)
        self.octaves_up = torch.tensor([math.log2(math.sqrt(EDGES[b] * EDGES[b + 1]) / 1000) for b in range(BANDS)], device=DEVICE)
        self.size, self.next, self.made = size, 0, 0
        while self.made < size:
            self.renew()

    def u(self, *shape):
        return torch.rand(*shape, generator=self.g, device=DEVICE)

    def read_on(self):
        """Other dry recordings, read by a thread of their own while the training goes on."""
        def read(seed):
            folder, part, hours, _ = self.source
            self.waiting = Dry(folder, self.KINDS, part, seed, hours=hours, vary=self.vary)

        if self.reader is not None:
            if self.reader.is_alive():
                return
            self.dry, self.waiting = self.waiting, None
            self.pools += 1
        self.reader = threading.Thread(target=read, args=(self.source[3] + 1000 * self.pools + 1,), daemon=True)
        self.reader.start()

    @torch.no_grad()
    def renew(self, count=8):
        """New recordings in new rooms in place of the oldest."""
        u = self.u
        _, x = self.dry.batch(count, self.seconds)
        r = self.rooms.draw(count)
        h = self.rooms.responses(r)
        there = torch.nonzero(u(count) < self.measured)[:, 0] if self.measured > 0 else []
        if len(there):
            rest, r["t60"][there], r["level"][there] = self.places.draw(len(there))
            h[there] = 0
            h[there, :, :rest.shape[-1]] = rest[:, None]
            r["stereo"][there], r["natural"][there] = False, True
        mono = ~r["stereo"]
        h = torch.where(mono[:, None, None], h[:, :1].expand(-1, 2, -1), h)
        # the source: in the middle, to one side, or two different sounds
        angle = (u(count) - 0.5) * 1.2 * (u(count) < 0.4) * ~mono
        gains = torch.stack([torch.cos(angle + math.pi / 4), torch.sin(angle + math.pi / 4)], 1) * math.sqrt(2)
        d = x[:, None] * gains[:, :, None]
        other = (u(count) < 0.15) & ~mono
        d = torch.where(other[:, None, None], 0.7 * d + 0.7 * d.roll(1, 0).flip(1), d)
        size = quick_size(x.shape[-1] + h.shape[-1])
        wet = torch.fft.irfft(torch.fft.rfft(d, size) * torch.fft.rfft(h, size), size)[..., :x.shape[-1]]
        # An echo beside the room, taken off with the engine run backwards, leaves the room with repeats of its own (docs/SPACE.md section 5).
        some = torch.nonzero(u(count) < 0.25)[:, 0]
        if len(some):
            own = echoes(wet[some], u)
            wet[some] = wet[some] - torch.where(mono[some, None, None], own.mean(1, keepdim=True).expand(-1, 2, -1), own)
        X, W = self.ears.spectra(d), self.ears.spectra(wet)
        D, R = self.ears.together(X, X), self.ears.together(W, W)
        at = torch.arange(self.next, self.next + count, device=DEVICE) % self.size
        self.direct[at], self.room[at] = D.sqrt().half(), R.sqrt().half()
        self.cross[at] = (self.ears.together(X, W) / (D * R + 1e-20).sqrt()).clamp(-1, 1).half()
        self.t60[at], self.level[at], self.wide[at], self.natural[at] = r["t60"], r["level"], (~mono).float(), r["natural"]
        self.next, self.made = (self.next + count) % self.size, self.made + count

    def noise(self, shape):
        """Energies of what is on a recording besides the sound, [count, 2, BANDS, frames]. A little hiss; or the tone of a place: louder towards
        the lows, uneven, breathing slowly, and with hum of the mains in some."""
        u, count, W = self.u, shape[0], self.width_of_bands[None, None, :, None]
        db = lambda x: 10 ** (x / 10)
        scatter = lambda: (1 + torch.randn(shape, generator=self.g, device=DEVICE) / (W + 1).sqrt()).clamp(min=0.1)
        hiss = db(-(45 + 50 * u(count, 1, 1, 1))) * 0.01 * W * scatter()
        level, tilt = -(45 + 50 * u(count, 1, 1, 1)), -2 + 9 * u(count, 1, 1, 1)
        slow = F.interpolate(torch.randn(count, 1, 12, generator=self.g, device=DEVICE), shape[-1], mode="linear", align_corners=True)[:, :, None] * 2.5 * u(count, 1, 1, 1)
        place = level - tilt * self.octaves_up[None, None, :, None] + 6 * u(count, 1, BANDS, 1) - 3 + slow
        place = db(place.clamp(max=-12)) * 0.01 * W * scatter()
        lines = (level + 10 + 35 * u(count, 1, 1, 1) - 18 * u(count, 1, BANDS, 1)).clamp(max=-15)  # mains and what hangs on it: steady, below 800 Hz
        hum = db(lines) * 0.01 * W * (self.octaves_up < -0.3)[None, None, :, None] * (u(count, 1, 1, 1) < 0.35)
        return torch.where(u(count, 1, 1, 1) < self.noisy, place + hum, hiss)

    def press(self, E):
        """A compressor on the finished recording, as gains of energy [count, 1, 1, frames]: what is loud is turned down and comes back slowly, so
        tails seem longer than they are. The shares stay what they were."""
        u, count, n = self.u, E.shape[0], E.shape[-1]
        level = 10 * torch.log10(E.sum((1, 2)) + 1e-12)
        over = (level - level.amax(1, keepdim=True) + 6 + 24 * u(count, 1)).clamp(min=0)
        slow = torch.exp(math.log(4) + math.log(12) * u(count, 1))  # 40 ms ... half a second
        kernel = torch.exp(-torch.arange(n, device=DEVICE) / slow)
        held = torch.fft.irfft(torch.fft.rfft(over, 2 * n) * torch.fft.rfft(kernel / kernel.sum(1, keepdim=True), 2 * n), 2 * n)[:, :n]
        gain = -(1 - 1 / (1.5 + 4.5 * u(count, 1) ** 2)) * held * (u(count, 1) < self.pressed)
        return (10 ** (gain / 10))[:, None, None]

    @torch.no_grad()
    def batch(self, count):
        """energies of middle and side, energy of the direct sound, decay times and levels per octave"""
        u, g = self.u, self.g
        k = torch.randint(self.size, (count,), generator=g, device=DEVICE)
        d, r, c = self.direct[k].float(), self.room[k].float(), self.cross[k].float()
        octave = torch.arange(10, device=DEVICE)
        level = torch.where(self.natural[k][:, None], -14 + 22 * u(count, 1), -28 + 33 * u(count, 1)) + (3 * u(count, 1) - 1.5) * (octave - 5) + torch.randn(count, 10, generator=g, device=DEVICE)
        kept = (self.level[k] - self.level[k][:, 3:9].mean(1, keepdim=True)).clamp(-12, 12)  # half of the rooms keep the colour they were born with
        level = torch.where(u(count, 1) < 0.5, level.mean(1, keepdim=True) + kept, level)
        level = torch.where(u(count, 1) < 0.08, torch.full_like(level, -90.0), level)  # some without any room
        gain = 10 ** ((level - self.level[k]) / 20)[:, [o + 1 for o in OCTAVE]]
        side = torch.where(self.wide[k] > 0, 0.4 + 1.0 * u(count), torch.ones(count, device=DEVICE))
        r = r * gain[:, None, :, None] * torch.stack([torch.ones_like(side), side], 1)[:, :, None, None]
        n = self.noise(d.shape)
        n = n * torch.stack([torch.ones_like(side), self.wide[k]], 1)[:, :, None, None]
        E = (d * d + r * r + 2 * c * d * r).clamp(min=0) + n
        D, R = (d * d).sum(1), (r * r + n).sum(1)
        if self.pressed > 0:
            E = E * self.press(E)
        return E, D / (D + R + 1e-20) * E.sum(1), self.t60[k], level


def example_loss(net, data, count, step, scaled=False):
    """The ear listens twice: first with nothing to go by, then knowing what a first fit expects of the room."""
    E, D, t60, level = data.batch(count)
    half = count // 2
    with torch.no_grad():
        first = D[half:]
        if step % 2:
            with torch.autocast("cuda", torch.float16, enabled=scaled):
                guess = net(features(E[half:]))
            first = torch.sigmoid(guess.float()) * E[half:].sum(1)
        past = expect(first, t60[half:], level[half:], generator=data.g)
        f = torch.cat([features(E[:half]), features(E[half:], past)])
    with torch.autocast("cuda", torch.float16, enabled=scaled):
        out = net(f)
    return loss_of(out.float(), D, E)


def train(a):
    torch.manual_seed(a.seed)
    torch.backends.cudnn.benchmark = True
    t0 = time.time()
    data, check = Bank(a.dry, a.seed, a.hours, a.bank, natural=a.natural, noisy=a.noisy, pressed=a.pressed, vary=a.vary, measured=a.measured), Bank(a.dry, 1000, 0.5, 256, part="valid")
    torch.cuda.synchronize()
    print(f"{a.bank} examples ready in {time.time() - t0:.0f} s, {torch.cuda.memory_allocated() / 1e9:.2f} GB", flush=True)
    dilations = [int(d) for d in a.dilations.split(",")]
    net, best = (Ear(a.width, dilations, a.pace).to(DEVICE) for _ in range(2))
    best.load_state_dict(net.state_dict())
    print(f"{sum(p.numel() for p in net.parameters())} weights", flush=True)
    matrices = [(n, p) for n, p in net.named_parameters() if p.dim() == 3 and p.shape[2] == 1 and min(p.shape[:2]) > 1 and n.startswith("blocks") and p.shape[1] > 1 and "gain" not in n]
    rest = [p for n, p in net.named_parameters() if all(p is not q for _, q in matrices)]
    steps = [Muon(matrices, a.rate, weight_decay=0.01), torch.optim.AdamW(rest, lr=a.rate, betas=(0.9, 0.98), weight_decay=0.01)]
    scaler = torch.amp.GradScaler("cuda")

    @torch.no_grad()
    def held_back():
        """on recordings nobody has heard: with a little hiss; with the noise of real places and a compressor"""
        state, v = check.g.get_state(), []
        for check.noisy in (0.0, 1.0):
            check.pressed = check.noisy
            check.g.manual_seed(7)
            v.append(sum(float(example_loss(best, check, 64, k)) for k in range(12)) / 12)
        check.g.set_state(state)
        return f"{v[0]:.4f}, as people have them {v[1]:.4f}"

    def keep():
        torch.save(dict(net=best.state_dict(), width=a.width, dilations=dilations, pace=a.pace, twice=True), a.out)

    start, step, total, seen, renewed, turned, kept = time.time(), 0, 60 * a.minutes, 0.0, 0, time.time(), time.time()
    while True:
        spent = (time.time() - start) / total
        if spent >= 1:
            break
        for o in steps:
            for q in o.param_groups:
                q["lr"] = a.rate * min(1.0, step / 300) * 0.5 * (1 + math.cos(math.pi * spent))
        l = example_loss(net, data, a.batch, step, scaled=True)
        for o in steps:
            o.zero_grad(set_to_none=True)
        scaler.scale(l).backward()
        for o in steps:
            scaler.unscale_(o)
        nn.utils.clip_grad_norm_(net.parameters(), 1.0)
        for o in steps:
            scaler.step(o)
        scaler.update()
        with torch.no_grad():
            k = min(0.999, (step + 1) / (step + 20))
            torch._foreach_lerp_(list(best.parameters()), list(net.parameters()), 1 - k)
        if step % a.fresh == a.fresh - 1:
            data.renew()
            renewed += 8
            if a.turn and time.time() - turned > a.turn and total - (time.time() - start) > a.turn:
                data.read_on()
                turned = time.time()
        step += 1
        if step % 500 == 0:
            seen = float(l.detach())
            print(f"step {step} ({time.time() - start:.0f} s): {seen:.4f}, held back {held_back()}", flush=True)
            if time.time() - kept > 300:
                keep()
                kept = time.time()
    keep()
    print(f"{step} steps, {step * a.batch * data.seconds / 3600:.0f} h of sound heard, {renewed} new examples, {data.pools * a.hours:.0f} h of dry recordings, held back {held_back()}")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--dry", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--minutes", type=float, default=8)
    p.add_argument("--batch", type=int, default=32)
    p.add_argument("--width", type=int, default=224)
    p.add_argument("--rate", type=float, default=8e-3)
    p.add_argument("--pace", type=int, default=4, help="frames taken at a time")
    p.add_argument("--dilations", default=",".join(str(d) for d in DILATIONS))
    p.add_argument("--hours", type=float, default=2.5)
    p.add_argument("--bank", type=int, default=3000, help="examples kept on the card")
    p.add_argument("--fresh", type=int, default=4, help="steps between eight new ones")
    p.add_argument("--turn", type=float, default=60, help="seconds after which other dry recordings take the place of those in memory; 0: never")
    p.add_argument("--natural", type=float, default=0.35, help="share of rooms as they are where people speak and play, heard by a microphone")
    p.add_argument("--measured", type=float, default=0.25, help="share of examples in rooms that were measured")
    p.add_argument("--noisy", type=float, default=0.6, help="share of examples with the noise of real places")
    p.add_argument("--pressed", type=float, default=0.35, help="share of examples through a compressor")
    p.add_argument("--vary", type=float, default=0.6, help="share of dry recordings played faster or slower")
    p.add_argument("--seed", type=int, default=1)
    train(p.parse_args())
