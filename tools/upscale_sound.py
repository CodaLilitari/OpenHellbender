#!/usr/bin/env python3
"""Build a private, optional 48 kHz sound POD from the player's own archives.

See docs/sound.md. Only the offline builder needs Python DSP libraries. A
separately installed FlashSR can supply candidate high frequencies. It never
replaces the original speech or effects. No downloads, game writes or uploads.
"""
import argparse
import hashlib
import io
import math
from pathlib import Path
import re
import struct
import sys
import wave

import numpy as np
import pyloudnorm as pyln
from scipy import ndimage, signal
import soxr

RATE = 48000
LOOPS = {"engine4.wav", "m-lock7.wav"}
# CD speech table (speech.c, 0x505C20). On this STARTUP.POD every WAV except
# these 52 occurs in that table. Leave levels alone on other editions.
STARTUP = "1eb4b3ad86137ba3dcffe69314ed1cd08523fa394d79d4ca543db4f3b74d67a4"
FX = {s + ".wav" for s in """
beep blast4 blast7 buzz cloak-b dest30 electric engine4 exp1 exp2 exp3 exp4 exp5
flyby56 flyby60 flyby80 flyby81 ground intro knock laser laser2 laser3 laser4
laser5 laser6 laser7 laser8 lghtng m-gun-r m-lock7 mines-x8 missile missl-1
missl-2 missl-3 missl-4 pause power-1 scrape scream1 scream2 scream3 scrn2d
scrn2u shut-dn7 switch-a text-2 thun-c uncloak2 warning whiz3
""".split()}
METER = pyln.Meter(RATE)
CEILING = 10 ** (-0.45 / 20)


def archives(game):
    for sub in ("", "system", "SYSTEM", "data", "DATA"):
        files = [game / sub / (name + ".POD") for name in ("GAME", "STARTUP")]
        files = [p if p.exists() else p.with_name(p.name.lower()) for p in files]
        if all(p.is_file() for p in files):
            return files
    raise ValueError("Cannot find GAME.POD and STARTUP.POD together")


def sources(game):
    """Match the player's lookup order, including the shared switch.wav."""
    seen = set()
    for path in archives(game):
        with path.open("rb") as f:
            is_cd = path.stem.upper() == "STARTUP" and hashlib.file_digest(f, "sha256").hexdigest() == STARTUP
            f.seek(0)
            count, = struct.unpack("<I", f.read(4))
            if count > 65536:
                raise ValueError("Bad POD index")
            f.seek(84)
            index = f.read(40 * count)
            if len(index) != 40 * count:
                raise ValueError("Short POD index")
            for key, size, pos in struct.iter_unpack("<32sII", index):
                key = key.split(b"\0")[0].replace(b"\\", b"/").lower()
                if not key.startswith(b"sound/") or not key.endswith(b".wav"):
                    continue
                name = key[6:].decode("ascii")
                if not re.fullmatch(r"[a-z0-9_-]{1,11}\.wav", name) or size > 8 << 20:
                    raise ValueError("Bad sound entry " + name)
                if name in seen:
                    continue
                seen.add(name)
                f.seek(pos)
                with wave.open(io.BytesIO(f.read(size))) as w:
                    rate = w.getframerate()
                    if w.getnchannels() != 1 or w.getsampwidth() != 1 or not 8000 <= rate <= RATE:
                        raise ValueError("Expected CD mono 8-bit PCM for " + name)
                    pcm = w.readframes(w.getnframes())
                if not 0 < len(pcm) <= rate * 60:
                    raise ValueError("Bad duration for " + name)
                # One spoken line is also in GAME.POD and wins that lookup.
                shared = (name == "switch.wav" and rate == 11025 and
                          hashlib.sha256(pcm).hexdigest() == "161b2ca43ce055aa5420dfe277bbb4904fd9c2f49c7644ae2082b034ac5953ba")
                yield name, rate, pcm, shared or (is_cd and name not in FX)


def key_for(name, rate, pcm):
    # FNV-1a over rate then decoded little-endian PCM16. See wave.c.
    h = 14695981039346656037
    native = (np.frombuffer(pcm, "u1").astype("<i2") - 128) * 256
    for b in struct.pack("<I", rate) + native.astype("<i2").tobytes():
        h = ((h ^ b) * 1099511628211) & 0xffffffffffffffff
    return f"{h:016x}\\{name}".encode("ascii")


def wav_bytes(pcm):
    raw = io.BytesIO()
    with wave.open(raw, "wb") as w:
        w.setparams((1, 2, RATE, 0, "NONE", ""))
        w.writeframes(pcm.astype("<i2").tobytes())
    return raw.getvalue()


def loudness(x):
    return METER.integrated_loudness(np.pad(x, (0, max(0, RATE * 2 // 5 - len(x)))))


def resample(x, rate, loop):
    n = (len(x) * RATE + rate // 2) // rate
    if loop:
        # One integer-length cycle, filtered with its own tail and head for context.
        return soxr.resample(np.tile(x, 3), len(x), n, "VHQ")[n:2*n]
    y = soxr.resample(x, rate, RATE, "VHQ")
    return np.pad(y[:n], (0, max(0, n - len(y))))


def envelope(x):
    power = ndimage.uniform_filter1d(x*x, RATE // 80, mode="constant")
    return np.sqrt(np.maximum(power, 0))


def detail(x, rate, pred, speech):
    """The original up to its bandwidth. Only accept quiet, supported highs."""
    edge = rate * 0.5
    high = 13500 if speech else 17000
    if pred is None or edge + 160 >= high:
        return np.zeros_like(x)
    if pred.shape != x.shape or not np.isfinite(pred).all():
        raise ValueError("Invalid prediction")

    def band(y, low, high):
        fir = signal.firwin(257, [low, high], fs=RATE, pass_zero=False, window=("kaiser", 8))
        return signal.oaconvolve(y, fir, mode="same")

    upper = band(pred, edge + 160, high)
    near = band(x, 0.46 * edge, 0.92 * edge)
    # Don't brighten quiet gaps or add fizz to an alarm with no high partials.
    level = envelope(x)
    budget = np.minimum(level * (0.092 if speech else 0.15),
                        envelope(near) * (0.50 if speech else 0.65))
    gain = np.minimum(1, budget / (envelope(upper) + 1.e-5))
    upper *= ndimage.uniform_filter1d(gain, RATE // 200, mode="constant") * np.minimum(level / 0.025, 1)**2
    # K-weighted bound in addition to the short-window bound.
    reference = loudness(x)
    for _ in range(5):
        if loudness(x + upper) <= reference + 0.6:
            return upper
        upper *= 0.68
    return np.zeros_like(x)


def peaks(x, loop):
    """Interpolated peak for each frame. Include the loop seam."""
    y = np.pad(x, 192, "wrap" if loop else "constant")
    return np.abs(soxr.resample(y, RATE, 4 * RATE, "VHQ")).reshape(-1, 4).max(axis=1)[192:-192]


def limit(x, loop, speech):
    if not speech:
        # Many 8-bit effects already hit the rails for long stretches. Don't
        # turn down a whole explosion for one intersample peak. Bend just the
        # excursions at 4x, filter back, then check the resulting peaks.
        for _ in range(3):
            u = soxr.resample(np.pad(x, 192, "wrap" if loop else "constant"), RATE, RATE*4, "VHQ")
            if np.max(np.abs(u)) <= CEILING:
                return x
            a = np.abs(u)
            u = np.sign(u) * (np.minimum(a, 0.913) + 0.039 * np.tanh(np.maximum(a-0.913, 0) / 0.039))
            x = soxr.resample(u, RATE*4, RATE, "VHQ")[192:-192]
        return x * min(1., CEILING / peaks(x, loop).max())

    # Speech uses gain and a look-ahead limiter. Preserve the game's
    # median. Give a very quiet line a little more room if an isolated
    # peak sets the level for the whole sentence.
    lu = loudness(x)
    if lu < -18 and len(x) > 12:
        # A very low plosive can set the peak for an entire quiet line.
        # Leave it alone unless we gain 2 dB while losing under half a LU.
        clean = signal.sosfiltfilt(signal.butter(2, 65, "high", fs=RATE, output="sos"), x)
        if (np.max(np.abs(clean)) < 0.79 * np.max(np.abs(x)) and
                abs(loudness(clean) - lu) < 0.5):
            x, lu = clean, loudness(clean)
    peak = peaks(x, False)
    # Normally limit by at most 4 dB. Only the top 0.5 percent of
    # input peaks on quiet recordings can call for up to 6 dB.
    maximum = 6 if lu < -17 else 4
    cap = min(10**(7.5/20), CEILING * 10**(maximum/20) / peak.max())
    if maximum > 4:
        cap = min(cap, CEILING * 10**(4/20) / max(1.e-9, np.percentile(peak, 99.5)))
    gain = min(cap, 10 ** ((np.clip(lu, -14.90, -13.05) - lu) / 20))
    for _ in range(8):
        reduction = np.maximum(0, 1 - CEILING / np.maximum(peak * gain, 1.e-9))
        if reduction.max() > 0:
            # Extend the worst peak 2 ms left and 16 ms right before smoothing.
            reduction = ndimage.maximum_filter1d(reduction, 865, origin=336, mode="constant")
            reduction = ndimage.uniform_filter1d(reduction, 191, mode="constant")
        y = x * gain * (1 - reduction)
        # Check the actual gated reading after limiting.
        actual = loudness(y)
        if actual >= -15 or gain >= cap:
            break
        gain = min(cap, gain * 10 ** ((-14.90 - actual) / 20))
    return y * min(1., CEILING / peaks(y, False).max())


def body(native, rate, loop):
    # A centred estimate of the DC offset preserves bass phase. A loop
    # instead uses a single mean over exactly one period.
    if loop:
        return resample(native - native.mean(), rate, True)
    window = signal.windows.hann(int(0.072 * rate) * 2 + 1)
    offset = signal.oaconvolve(native, window / window.sum(), mode="same")
    return resample(native - offset, rate, False)


def enhance(name, rate, pcm, speech, model):
    loop = name in LOOPS
    native = (np.frombuffer(pcm, "u1").astype(float) - 128) / 128
    if not native.any():
        return np.zeros((len(native)*RATE + rate//2)//rate, dtype="<i2")
    x = body(native, rate, loop)
    if not np.any(x):
        return np.zeros(len(x), dtype="<i2")
    # The turbo and missile alarm repeat continuously. Keep their own
    # harmonic balance and the exact circular context of both ends.
    prediction = model(x, rate) if model and not loop else None
    top = detail(x, rate, prediction, speech)
    y = limit(x + top, loop, speech)
    if loop:
        y -= y.mean()
        y *= min(1., CEILING / peaks(y, True).max())
    else:
        # Never add a breath before the first active native frame.
        active = np.flatnonzero(np.abs(native) > 2/128)
        if len(active):
            first = round(active[0] * RATE / rate)
            n = min(first, RATE // 1000)
            y[:first-n] = 0
            y[first-n:first] *= np.sin(np.arange(n) * np.pi / (2 * max(1, n)))**2
    if not np.isfinite(y).all() or np.abs(y).max() >= 0.99:
        raise ValueError("Unsafe result for " + name)
    rng = np.random.default_rng(int(hashlib.sha256(pcm).hexdigest()[:16], 16))
    noise = (rng.random(len(y)) - rng.random(len(y))) * (y != 0)
    return np.rint(y * 32768 + noise).astype("<i2")


def predict(model, device):
    """One 5.12 s window at a time. Give long sounds context on both sides."""
    import torch
    window, pad, overlap = 245760, 12000, 24000
    stride = window - 2 * pad - overlap
    ramp = np.sin(np.arange(overlap) * (np.pi / (2 * overlap)))**2

    def run(x, rate):
        n = len(x)
        data = np.pad(x.astype("f"), (pad, window))
        data *= 0.65 / max(0.05, np.max(np.abs(data)))
        result = np.zeros(n)
        seed = int(hashlib.sha256(data[pad:pad+n].tobytes()).hexdigest()[:8], 16)
        for i in range(0, n, stride):
            torch.manual_seed(seed + i)
            block = torch.from_numpy(data[i:i+window]).to(device)[None]
            with torch.inference_mode():
                out = model(block, lowpass_input=True, lowpass_cutoff_freq=round(rate * 0.46))
            count = min(window - 2 * pad, n - i)
            y = out[0, pad:pad+count].float().cpu().numpy()
            if i:
                j = min(overlap, count)
                y[:j] = y[:j] * ramp[:j] + result[i:i+j] * (1-ramp[:j])
            result[i:i+count] = y
            if i + count == n:
                break
        return result
    return run


def load_model(source, weights, device):
    import functools
    # Torch's profiler imports the standard library profile, which can be
    # shadowed by this project's tools/profile.py when running as a script.
    paths = sys.path[:]
    try:
        sys.path[:] = [p for p in paths if Path(p).resolve() != Path(__file__).resolve().parent]
        sys.path.insert(0, str(source.resolve()))
        import torch
        from FlashSR.FlashSR import FlashSR
    finally:
        sys.path[:] = paths
    paths = [str(weights / (f + ".pth")) for f in ("student_ldm", "sr_vocoder", "vae")]
    load = torch.load
    try:
        torch.load = functools.partial(load, map_location="cpu", weights_only=True, mmap=True)
        model = FlashSR(*paths).eval().to(device)
    finally:
        torch.load = load
    return predict(model, device)


def build(game, output, model):
    # No loose files, no replacement of an existing archive. Standard POD
    # index of standard mono WAVs keyed to their matching original.
    sounds = []
    total = 0
    for name, rate, pcm, speech in sources(game):
        # Keep within the same bounds as sound_pack() in audio.c.
        total += 44 + 2 * ((len(pcm) * RATE + rate // 2) // rate)
        if len(sounds) >= 512 or total > 96 << 20:
            raise ValueError("Sound pack would exceed player limits")
        sounds.append((name, rate, pcm, speech))
    if not sounds:
        raise ValueError("Unexpected sound count")
    entries = []
    with output.open("xb") as f:
        try:
            f.seek(84 + 40 * len(sounds))
            for i, (name, rate, pcm, speech) in enumerate(sounds, 1):
                key = key_for(name, rate, pcm)
                result = enhance(name, rate, pcm, speech, model)
                data = wav_bytes(result)
                entries.append(struct.pack("<32sII", key, len(data), f.tell()))
                f.write(data)
                print(f"{i}/{len(sounds)}  {name:16} {len(result)}", flush=True)
            f.seek(0)
            f.write(struct.pack("<I80s", len(entries), b"OpenHellbender HD Sound 1"))
            f.writelines(entries)
            f.flush()
        except BaseException:
            f.close()
            output.unlink()
            raise


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("game", type=Path)
    p.add_argument("output", type=Path, help="new .pod file outside the source tree")
    p.add_argument("--flashsr", type=Path, help="trusted local FlashSR_Inference checkout")
    p.add_argument("--weights", type=Path)
    p.add_argument("--device", default="cuda")
    a = p.parse_args()
    if bool(a.flashsr) != bool(a.weights):
        p.error("supply both --flashsr and --weights, or neither")
    output = a.output.resolve()
    if output.suffix.lower() != ".pod" or output.name.lower() in {"game.pod", "startup.pod"}:
        p.error("choose a new POD for sound only")
    if (output.is_relative_to(Path(__file__).resolve().parents[1]) or output.exists()
            or a.output.is_symlink() or any((parent / ".git").exists() for parent in output.parents)):
        p.error("choose a new file outside any source checkout")
    output.parent.mkdir(parents=True, exist_ok=True)
    model = load_model(a.flashsr, a.weights, a.device) if a.flashsr else None
    build(a.game, output, model)


if __name__ == "__main__":
    main()
