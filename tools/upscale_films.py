#!/usr/bin/env python3
"""Make 4x, original-cadence picture packs from the player's own SMK2 films.

See docs/films.md for the local model, use, and limits. No network, audio
encoding, game writes, or intermediate frame folders. One film at a time.
"""
import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

import cv2
import numpy as np
from PIL import Image

SIZE, HD = (320, 240), (1280, 960)
MAGIC, HEADER, ENTRY = b'OHBMOV1\0', struct.Struct('<8s6I'), struct.Struct('<2I')
MAX_FRAMES, MAX_PICTURE = 4096, 4 << 20
MODEL = 'realesr-animevideov3-x4'
# Xintao Wang's Real-ESRGAN v0.2.5.0, models/ in the 20220424 ncnn release.
WEIGHTS = {'.param': '850a248e7c14c27e5bd8cf7265113a9441036a7db63963bb8aa5169d788a435e',
           '.bin': '548a36f9c3f4ab8da56cd3b13badf23968bee207b396dad14d04b830e5f2ab2d'}
GRID = np.indices(SIZE[::-1], np.float32)[::-1].transpose(1, 2, 0).copy()
HD_GRID = np.indices(HD[::-1], np.float32)[::-1].transpose(1, 2, 0).copy()


class Upscaler:
    def __init__(self, folder, gpu, threads):
        import ncnn
        paths = []
        for ext, expected in WEIGHTS.items():
            path = folder / (MODEL + ext)
            if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
                raise ValueError(f'{path} is not the expected {MODEL} model')
            paths.append(str(path))
        self.ncnn = ncnn
        self.net = ncnn.Net()
        self.gpu = gpu
        try:
            self.net.opt.num_threads = threads
            self.net.opt.use_vulkan_compute = gpu >= 0
            if gpu >= 0:
                if gpu >= ncnn.get_gpu_count():
                    raise ValueError(f'No Vulkan device {gpu}. Use --gpu -1 for CPU.')
                self.net.opt.use_fp16_packed = False
                self.net.opt.use_fp16_storage = False
                self.net.opt.use_fp16_arithmetic = False
                self.net.set_vulkan_device(gpu)
            if self.net.load_param(paths[0]) or self.net.load_model(paths[1]):
                raise ValueError('Cannot load the 4x model')
        except BaseException:
            self.close()
            raise

    def close(self):
        # On Windows leaving the Vulkan instance to interpreter shutdown can
        # fail after the very last verified picture. Release the net first.
        self.net.clear()
        self.net = None
        if self.gpu >= 0:
            self.ncnn.destroy_gpu_instance()

    def __call__(self, native):
        # Reflect the very outside instead of giving the model a black frame.
        padded = cv2.copyMakeBorder(native, 8, 8, 8, 8, cv2.BORDER_REFLECT)
        planes = np.ascontiguousarray(padded.transpose(2, 0, 1), dtype=np.float32) / 255
        run = self.net.create_extractor()
        if run.input('data', self.ncnn.Mat(planes).clone()):
            raise ValueError('Model rejected the input frame')
        error, out = run.extract('output')
        if error:
            raise ValueError('Model failed on this frame')
        rgb = np.asarray(out)[:, 32:-32, 32:-32].transpose(1, 2, 0)
        return np.ascontiguousarray(np.clip(rgb * 255 + 0.5, 0, 255), dtype=np.uint8)


def protect(frame, name):
    """Source weight 0..1. Never ask the model to spell briefing text."""
    r, g, b = cv2.split(frame)
    gray = cv2.cvtColor(frame, cv2.COLOR_RGB2GRAY)
    around = cv2.dilate(gray, np.array([[1, 1, 1], [1, 0, 1], [1, 1, 1]], np.uint8))
    # A single star or a small bright lamp, especially in a dark sky.
    points = (gray.astype(np.float32) - around - 7) / 26
    mask = cv2.GaussianBlur(cv2.dilate(np.clip(points, 0, 1), None), (5, 5), 0.6)
    if name == 'CREDITS':
        # Cyan ink over the stars and logos. Keep a border around each letter.
        cyan = np.minimum(g, b).astype(np.int16) > r.astype(np.int16) + 8
        mask = np.maximum(mask, cv2.dilate(cyan.astype(np.float32), np.ones((5, 5), np.uint8)))
    if name == 'MORBOS1':
        # The camera and map share their type colour with their border.
        # Hue alone would select the explosion behind the camera label.
        red, green, blue = (int(v) for v in frame[1, 5])
        if red > 112 and green > 58 and red > green+32 and green > 2*blue:
            ink = (r == red) & (g == green) & (b == blue)
            if ink[1].sum() >= 260:
                mask = np.maximum(mask, cv2.dilate(ink.astype(np.float32), np.ones((5, 5), np.uint8)))
    if name.endswith('BRF'):
        mask[:3] = mask[162:] = mask[:, :3] = mask[:, 242:] = 1
    if name in ('EYRIE1', 'IOWAH1'):
        for y in (slice(0, 46), slice(194, None)):
            mask[y, :52] = mask[y, 268:] = 1
    return mask


def enlarged(native, name, model):
    """A proposal for one frame. Keep the source palette and point detail."""
    source = cv2.resize(native, HD, interpolation=cv2.INTER_CUBIC)
    if int(native.max()) - int(native.min()) < 3:
        return source
    if name.endswith('BRF'):
        # Only the moving window. Include the inset's edges for context.
        large = source.copy()
        large[:672, :992] = model(native[:168, :248])
    else:
        large = model(native)
    # Back-project the colour error at the camera's resolution. Return more
    # of the low frequencies than of the original compression pattern.
    delta = native.astype(np.float32) - cv2.resize(large, SIZE, interpolation=cv2.INTER_AREA)
    correction = cv2.addWeighted(delta, 0.34, cv2.GaussianBlur(delta, (5, 5), 1.1), 0.60, 0)
    restored = cv2.add(large, cv2.resize(correction, HD), dtype=cv2.CV_8U)
    mask = protect(native, name)
    if name in ('MSLOGO', 'TRI', 'HELL', 'CREDITS'):
        mask = np.maximum(mask, 0.45)
    weight = cv2.resize(np.maximum(mask, 0.12), HD)
    return cv2.blendLinear(source, restored, weight, 1-weight)


def warp(pixels, field):
    return cv2.remap(pixels, field, None, cv2.INTER_LINEAR, borderMode=cv2.BORDER_REPLICATE)


def correspondence(a, b):
    """Motion in both directions, with no path across a cut."""
    if a is None or b is None or cv2.absdiff(a, b).mean() > 24:
        return None
    if np.array_equal(a, b):
        return None
    gray = [cv2.cvtColor(f, cv2.COLOR_RGB2GRAY) for f in (a, b)]
    flow = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM)
    return flow.calc(*gray, None), flow.calc(*gray[::-1], None)


def difference(a, b):
    r, g, b = cv2.split(cv2.absdiff(a, b))
    return cv2.max(cv2.max(r, g), b).astype(np.float32)


def support(center, near, forward, backward):
    """Accept neighbours only when their motion and colours agree both ways."""
    pos = GRID + forward
    error = np.square(forward + warp(backward, pos)).sum(axis=2)
    diff = difference(center, warp(near, pos))
    match = np.clip(1 - error / 0.64, 0, 1) * np.clip(1 - diff / 23, 0, 1)
    match *= np.clip(1 - cv2.blur(diff, (5, 5)) / 15, 0, 1)
    inside = (pos[..., 0] >= 1) & (pos[..., 0] <= 318) & (pos[..., 1] >= 1) & (pos[..., 1] <= 238)
    match *= inside
    if (match > 0.2).mean() < 0.18:
        return None
    return cv2.resize(match, HD), cv2.resize(forward * 4, HD) + HD_GRID


def combine(current, name, neighbours):
    """Symmetric three-frame reconstruction. Never feed a blend to the next."""
    native, large = current
    acc = None
    for other, move in neighbours:
        if move is None:
            continue
        where = support(native, other[0], *move)
        if where is None:
            continue
        sure, mapping = where
        aligned = warp(other[1], mapping)
        diff = difference(aligned, large)
        # Preserve newly revealed fine edges even when the coarse match passed.
        trust = sure * np.clip(1 - diff/36, 0, 1)
        if acc is None:
            acc = np.zeros_like(large, dtype=np.float32)
        diff_rgb = cv2.subtract(aligned, large, dtype=cv2.CV_32F)
        cv2.multiply(diff_rgb, cv2.merge([trust]*3), diff_rgb)
        cv2.scaleAdd(diff_rgb, 0.22, acc, acc)
    if acc is None:
        return large
    weight = cv2.resize(1-protect(native, name), HD)
    cv2.multiply(acc, cv2.merge([weight]*3), acc)
    return cv2.add(large, acc, dtype=cv2.CV_8U)


def remaster(sequence, name, model):
    def frames():
        for raw in sequence:
            yield raw, enlarged(raw, name, model)
    stream = frames()
    prev, current, back = None, next(stream, None), None
    while current is not None:
        after = next(stream, None)
        move = correspondence(current[0], after[0]) if after else None
        yield combine(current, name, [(prev, back), (after, move)])
        prev, current, back = current, after, move[::-1] if move else None


def original(path):
    crc = length = 0
    with path.open('rb') as f:
        header = f.read(24)
        if len(header) != 24:
            raise ValueError(f'{path}: incomplete film')
        magic, width, height, frames, delay, flags = struct.unpack('<4sIIIiI', header)
        if (magic != b'SMK2' or (width, height) != SIZE or flags & 6
                or not 1 <= frames <= MAX_FRAMES or not delay):
            raise ValueError(f'{path}: expected a 320 by 240 SMK2 film')
        f.seek(0)
        for block in iter(lambda: f.read(1 << 20), b''):
            crc = zlib.crc32(block, crc)
            length += len(block)
            if length >= 1 << 31:
                raise ValueError(f'{path}: original too large')
    return frames, length, crc


def decode(path, frames, ffmpeg):
    command = [ffmpeg, '-nostdin', '-v', 'error', '-xerror', '-threads', '1', '-i', str(path),
               '-map', '0:v:0', '-an', '-filter_threads', '1', '-fps_mode', 'passthrough',
               '-threads', '1', '-pix_fmt', 'rgb24', '-f', 'rawvideo', 'pipe:1']
    with subprocess.Popen(command, stdout=subprocess.PIPE) as proc:
        try:
            for number in range(frames):
                expected = SIZE[0] * SIZE[1] * 3
                data = proc.stdout.read(expected)
                if len(data) != expected:
                    raise ValueError(f'{path}: missing frame {number + 1}')
                yield np.frombuffer(data, np.uint8).reshape(*SIZE[::-1], 3)
            if proc.stdout.read(1) or proc.wait():
                raise ValueError(f'{path}: unexpected end or extra frames')
        finally:
            if proc.poll() is None:
                proc.kill()


def encoded(picture):
    out = io.BytesIO()
    Image.fromarray(picture).save(out, 'WEBP', quality=92, method=2)
    return out.getvalue()


def verify(path, signature):
    frames = signature[0]
    with path.open('rb') as f:
        head, index = f.read(HEADER.size), f.read(ENTRY.size*frames)
        if head != HEADER.pack(MAGIC, *HD, *signature, zlib.crc32(index)) or len(index) != ENTRY.size*frames:
            raise ValueError(f'{path}: header or film mismatch')
        for i, (size, crc) in enumerate(ENTRY.iter_unpack(index)):
            if size < 20 or size > MAX_PICTURE:
                raise ValueError(f'{path}: invalid size for picture {i+1}')
            data = f.read(size)
            if len(data) != size or zlib.crc32(data) != crc:
                raise ValueError(f'{path}: damaged picture {i+1}')
            with Image.open(io.BytesIO(data), formats=['WEBP']) as image:
                if image.size != HD or image.is_animated or image.mode != 'RGB':
                    raise ValueError(f'{path}: invalid picture {i+1}')
                image.load()
        if f.read(1):
            raise ValueError(f'{path}: extra bytes')


def build(src, dest, signature, model, ffmpeg, reserve):
    start = time.monotonic()
    index = bytearray()
    frames = signature[0]

    def check_space():
        if shutil.disk_usage(dest.parent).free < reserve + MAX_PICTURE:
            raise ValueError(f'{dest.parent}: below the free space reserve')

    check_space()
    with tempfile.NamedTemporaryFile('wb', prefix=dest.name + '.', suffix='.part',
                                     dir=dest.parent, delete=False) as out:
        temp = Path(out.name)
    try:
        with temp.open('wb') as f:
            f.write(bytes(HEADER.size + frames*ENTRY.size))
            source = decode(src, frames, ffmpeg)
            try:
                for n, picture in enumerate(remaster(source, src.stem.upper(), model), 1):
                    if n == 1 or n % 30 == 0:
                        print(f'{src.name}: {n}/{frames}, {time.monotonic()-start:.1f}s', flush=True)
                    data = encoded(picture)
                    if len(data) > MAX_PICTURE or f.tell() + len(data) >= 1 << 31:
                        raise ValueError(f'{src}: picture or film too large')
                    check_space()
                    index.extend(ENTRY.pack(len(data), zlib.crc32(data)))
                    f.write(data)
            finally:
                source.close()
            f.seek(0)
            f.write(HEADER.pack(MAGIC, *HD, *signature, zlib.crc32(index)))
            f.write(index)
        if signature != original(src):
            raise ValueError(f'{src}: source changed')
        verify(temp, signature)
        os.replace(temp, dest)
    finally:
        temp.unlink(missing_ok=True)


def selection(folder, names):
    wanted = {Path(n).stem.upper() for n in names}
    found = {}
    for f in folder.iterdir():
        key = f.stem.upper()
        if f.suffix.lower() != '.smk' or (wanted and key not in wanted) or not f.is_file():
            continue
        if key in found or not re.fullmatch('[A-Z0-9_]{1,16}', key):
            raise ValueError(f'{f}: ambiguous or unsupported film name')
        found[key] = f
    if wanted - found.keys() or not found:
        raise ValueError(f'{folder}: no matching SMK films for {sorted(wanted - found.keys()) or "this folder"}')
    return sorted(found.items())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('story', type=Path, help='Story folder with .SMK films')
    parser.add_argument('output', type=Path, help='private cinematics folder, outside Git and Story')
    parser.add_argument('--film', action='append', default=[], help='one name, e.g. MORBIN (repeatable, default all)')
    parser.add_argument('--models', type=Path, help='folder containing the two verified model files')
    parser.add_argument('--ffmpeg', help='FFmpeg program, default on PATH or from imageio-ffmpeg')
    parser.add_argument('--gpu', type=int, default=-1, help='Vulkan device number, default CPU')
    parser.add_argument('--threads', type=int, default=1, help='CPU threads for the model, default 1')
    parser.add_argument('--reserve-mib', type=int, default=512, help='leave this much free disk space')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--verify', action='store_true', help='read and decode every pack, write nothing')
    mode.add_argument('--replace', action='store_true', help='rebuild existing packs after successful conversion')
    args = parser.parse_args()
    if args.threads < 1 or args.reserve_mib < 0 or args.gpu < -1:
        parser.error('Invalid threads, reserve or GPU number')
    cv2.setNumThreads(1)
    cv2.ocl.setUseOpenCL(False)
    story, folder = args.story.resolve(strict=True), args.output.resolve()
    films = selection(story, args.film)
    if not args.verify:
        if folder == story or story in folder.parents or any((p/'.git').exists() for p in (folder, *folder.parents)):
            parser.error('Choose a private folder outside Story and Git')
        folder.mkdir(parents=True, exist_ok=True)
    ffmpeg = args.ffmpeg or shutil.which('ffmpeg')
    model = None
    try:
        for name, src in films:
            dest = folder / (name + '.ohm')
            signature = original(src)
            if dest.is_symlink():
                raise ValueError(f'Refusing a linked output: {dest}')
            if args.verify or (dest.exists() and not args.replace):
                verify(dest, signature)
            else:
                if not args.models:
                    parser.error('Building needs --models. See docs/films.md.')
                if not ffmpeg:
                    import imageio_ffmpeg
                    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
                if model is None:
                    model = Upscaler(args.models, args.gpu, args.threads)
                build(src, dest, signature, model, ffmpeg, args.reserve_mib * (1 << 20))
            print(f'{dest}: verified {signature[0]} pictures, {dest.stat().st_size} bytes', flush=True)
    finally:
        if model is not None:
            model.close()


if __name__ == '__main__':
    try:
        main()
    except (ImportError, OSError, ValueError, cv2.error) as exc:
        sys.exit(str(exc))
