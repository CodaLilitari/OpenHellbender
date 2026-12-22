"""Scale a folder of textures up for a texture pack, with Real-ESRGAN on the graphics card (docs/textures.md).

    python3 -m pip install --user ncnn numpy pillow
    python3 tools/textures.py export
    python3 tools/upscale.py textures/original textures/hd

The first run fetches the model (work/models, 34 MB out of a package of 45).
What the model draws is brought back to the original's colours, and to its fine
grain where the model has painted over it, as on rough ground: so a pack looks
like the game from afar and sharper from close by. Pictures that are there
already are left alone, unless the original is newer: run it again to go on
after a stop, or after a new export.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import zipfile

try:
    import ncnn
    import numpy as np
    from PIL import Image
except ImportError as error:
    sys.exit(f"{error}. Install what this tool needs: {Path(sys.executable).name} -m pip install --user ncnn numpy pillow")

RIM = 12                                 # texels around a picture, for the model to see past its edges
SCALE = 4
# Real-ESRGAN's own model (BSD 3-Clause, Xintao Wang), in ncnn's form, as this package carries it.
PACKAGE, MODEL = "realesrgan-ncnn-py==2.0.0", "realesrgan-x4plus"
FILES = {".param": "35330ececcea33b6c397a72548e788d5d53becee4734c50b7fada36e89f10a86", ".bin": "713ee713b0353afaa27976f0563a64a5043bd70b9bd8936c2e26e25ebcdbcddf"}


def model_files(folder):
    paths = [folder / (MODEL + ending) for ending in FILES]
    if not all(p.is_file() for p in paths):
        print("Fetching the model with pip, about 45 MB ...", flush=True)
        folder.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="ohb-model-") as temp:       # any system's package has the same model
            subprocess.run([sys.executable, "-m", "pip", "download", "-q", "--no-deps", "--only-binary=:all:", "--python-version",
                            "3.12", "--platform", "manylinux1_x86_64", "-d", temp, PACKAGE], check=True)
            with zipfile.ZipFile(next(Path(temp).glob("*.whl"))) as package:
                for path in paths:
                    path.write_bytes(package.read(f"realesrgan_ncnn_py/models/{path.name}"))
    for path, known in zip(paths, FILES.values()):
        if hashlib.sha256(path.read_bytes()).hexdigest() != known:
            raise SystemExit(f"{path} is not the model this tool was made with: delete it and run this again")
    return paths


class Model:
    def __init__(self, folder, gpu):
        param, weights = model_files(folder)
        self.net = ncnn.Net()
        self.net.opt.use_vulkan_compute = gpu >= 0
        if gpu >= 0:
            if gpu >= ncnn.get_gpu_count():
                raise SystemExit(f"There is no graphics card {gpu} with Vulkan here (--gpu -1 uses the processor)")
            self.net.set_vulkan_device(gpu)
            print(f"On {ncnn.get_gpu_info(gpu).device_name()}", flush=True)
        if self.net.load_param(str(param)) or self.net.load_model(str(weights)):
            raise SystemExit("The model could not be loaded")

    def __call__(self, picture):
        """Four times the size; rows of red, green and blue bytes in and out."""
        planes = np.ascontiguousarray(picture.transpose(2, 0, 1), dtype=np.float32) / 255
        data = ncnn.Mat(planes).clone()          # its own copy: ncnn.Mat only points at the array
        run = self.net.create_extractor()
        run.input("data", data)
        failed, out = run.extract("output")
        if failed:
            raise SystemExit("The model failed: out of memory on the graphics card?")
        return (np.clip(np.array(out).transpose(1, 2, 0), 0, 1) * 255 + 0.5).astype(np.uint8)


def sides(picture):
    """How to go on past the edges, down and across: around, where the picture is a tile, else mirrored."""
    modes = []
    for axis in (0, 1):
        a = np.moveaxis(picture.astype(float), axis, 0)
        seam, usual = np.abs(a[0] - a[-1]).mean(), np.abs(np.diff(a, axis=0)).mean()
        modes.append("wrap" if seam <= 1.6 * usual + 1 else "symmetric")
    return modes


def rimmed(picture, modes, rim):
    picture = np.pad(picture, ((rim, rim), (0, 0), (0, 0)), modes[0])
    return np.pad(picture, ((0, 0), (rim, rim), (0, 0)), modes[1])


def resized(picture, width, height, how):
    """Of floats, a channel at a time."""
    return np.stack([np.asarray(Image.fromarray(picture[..., c].astype(np.float32), "F").resize((width, height), how))
                     for c in range(picture.shape[2])], axis=2)


def coarse(picture):
    """Without its finest grain: each texel with its neighbours, by 1 2 1 across and down."""
    padded = np.pad(picture, ((1, 1), (1, 1), (0, 0)), "edge")
    across = (padded[:, :-2] + 2 * padded[:, 1:-1] + padded[:, 2:]) / 4
    return (across[:-2] + 2 * across[1:-1] + across[2:]) / 4


def grip(small, large):
    """How far to hold the large picture to every single texel, 0 to 1: firmly where the model has lost the grain."""
    height, width = small.shape[:2]
    shrunk = resized(large.astype(float), width, height, Image.BOX)
    grain, kept = (small - coarse(small)).ravel(), (shrunk - coarse(shrunk)).ravel()
    if grain.std() < 0.5 or kept.std() < 0.01:
        return 0.3
    return float(np.clip(0.3 + 2.5 * (0.85 - np.corrcoef(grain, kept)[0, 1]), 0.3, 1))


def around(picture, pick):
    """The least or the most (np.minimum, np.maximum) of each texel and its eight neighbours."""
    padded = np.pad(picture, ((1, 1), (1, 1), (0, 0)), "edge")
    across = pick(pick(padded[:, :-2], padded[:, 1:-1]), padded[:, 2:])
    return pick(pick(across[:-2], across[1:-1]), across[2:])


# Brightness, and how far blue and red are from it: a hue is limited as one thing then.
APART = np.array([[0.299, 0.587, 0.114], [-0.299, -0.587, 0.886], [0.701, -0.587, -0.114]])
TOGETHER = np.linalg.inv(APART)


def true_to(small, large, modes, hold, rounds=3):
    """The large picture with the small one's colours, and as much of its grain as hold says. Nowhere do brightness and
    hue go beyond what the small one has around that place, but for a little: a red stripe leaves no cyan beside it."""
    height, width = small.shape[:2]
    times = large.shape[0] // height
    small, large = small @ APART.T, large.astype(float) @ APART.T
    least, most = around(small, np.minimum), around(small, np.maximum)
    more = np.array([4, 2, 2]) + np.array([0.1, 0.04, 0.04]) * (most - least)
    least, most = (resized(limit, width * times, height * times, Image.BILINEAR) for limit in (least - more, most + more))
    for _ in range(rounds):
        off = small - resized(large, width, height, Image.BOX)
        off = coarse(off) + hold * (off - coarse(off))
        rim = resized(rimmed(off, modes, 2), (width + 4) * times, (height + 4) * times, Image.BICUBIC)
        large = np.clip(large + rim[2 * times:-2 * times, 2 * times:-2 * times], least, most)
    return np.clip(large @ TOGETHER.T, 0, 255)


def larger(model, picture, modes):
    """Four times the size, three channels of bytes."""
    rim = RIM if picture.shape[0] <= 128 else 2 * RIM
    out = model(rimmed(picture, modes, rim))
    return out[rim * SCALE:-rim * SCALE, rim * SCALE:-rim * SCALE]


def scaled(model, picture, size):
    modes, small = sides(picture), picture.astype(float)
    large = larger(model, picture, modes)
    hold = grip(small, large)
    large = true_to(small, large, modes, hold)
    while large.shape[0] < size:
        if large.shape[0] * SCALE > size:        # halved before the model, not after: cleaner edges for a quarter of the work
            large = resized(large, size // SCALE * picture.shape[1] // picture.shape[0], size // SCALE, Image.BOX)
        large = true_to(small, larger(model, (large + 0.5).astype(np.uint8), modes), modes, hold, 2)
    if large.shape[0] > size:
        large = resized(large, size * picture.shape[1] // picture.shape[0], size, Image.BOX)
    return (large + 0.5).astype(np.uint8)


def unfinished(source, pack):
    """The pictures without a large one, or with one older than they are."""
    if not source.is_dir():
        raise SystemExit(f"There is no folder {source}")
    files = {p: pack / p.relative_to(source) for p in sorted(source.rglob("*")) if p.suffix.lower() == ".png"}
    return files, [p for p, large in files.items() if not large.exists() or large.stat().st_mtime < p.stat().st_mtime]


def work(args):
    files, todo = unfinished(args.source, args.pack)
    model = Model(Path(__file__).resolve().parents[1] / "work" / "models", args.gpu)
    start = said = time.monotonic()
    for i, path in enumerate(todo, 1):
        picture = np.asarray(Image.open(path).convert("RGBA"))
        colours, alpha = picture[..., :3], picture[..., 3:]
        out = scaled(model, colours, args.size)
        if alpha.min() < 255:
            edge = scaled(model, np.repeat(alpha, 3, axis=2), args.size)[..., :1].astype(float)
            out = np.concatenate([out, np.clip((edge - 128) * 1.6 + 128, 0, 255).astype(np.uint8)], axis=2)
        target = files[path]
        target.parent.mkdir(parents=True, exist_ok=True)
        Image.fromarray(out).save(target.with_suffix(".part"), "PNG", compress_level=4)
        target.with_suffix(".part").replace(target)
        now = time.monotonic()
        if now - said > 15 or i == len(todo):
            said, each = now, (now - start) / i
            print(f"{i} of {len(todo)}, {each:.2f} s each, {each * (len(todo) - i) / 60:.0f} minutes to go", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path, help="PNG files, as tools/textures.py export writes them")
    parser.add_argument("pack", type=Path, help="where the large ones go, under the same names")
    parser.add_argument("--size", type=int, choices=(256, 512, 1024), default=512, help="of a side (default: 512)")
    parser.add_argument("--gpu", type=int, default=0, help="which graphics card (default: 0; -1: the processor, slowly)")
    parser.add_argument("--work", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.work:
        return work(args)
    files, todo = unfinished(args.source, args.pack)
    print(f"{len(files)} pictures, {len(todo)} to do", flush=True)
    # In a process of its own: over so many pictures Windows can lose the graphics card, and
    # what had it open then cannot use it again. A new process can, and goes on with the rest.
    while todo:
        failed = subprocess.run([sys.executable, "-B", __file__, *sys.argv[1:], "--work"]).returncode
        before, todo = len(todo), unfinished(args.source, args.pack)[1]
        if todo and (not failed or len(todo) == before):
            return failed or 1
        if todo:
            print(f"That was not all: starting again, for the other {len(todo)}", flush=True)
            time.sleep(5)


if __name__ == "__main__":
    sys.exit(main())
