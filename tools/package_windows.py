#!/usr/bin/env python3
"""Make the Windows installer and portable ZIP from a standalone Release build.

Run on Windows. Only the allowlist below goes in the package. The original
game and every generated file from the recompiler stay out of it.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
GUI = ROOT / 'launcher/windows'
ENGINE = 'openhellbender.exe'
PLAYER = 'Play OpenHellbender.exe'
SETUP = 'OpenHellbender-Setup.exe'
PORTABLE = 'OpenHellbender-Windows-x64.zip'
HASHES = 'OpenHellbender.sha256'
DEFAULT_BUILD = ROOT.parent / 'build-standalone-windows'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, explanation):
    if not condition:
        raise ValueError(explanation)


def payload(build):
    cache = dict(re.findall(r'^(\w+):\w+=(.*)$', (build / 'CMakeCache.txt').read_text(encoding='utf8'), re.M))
    for key, value in [('OHB_STANDALONE', 'ON'), ('CMAKE_BUILD_TYPE', 'Release'),
                       ('SDLTTF_VENDORED', 'ON'), ('SDL_STATIC', 'ON'), ('OHB_WEBP', 'build')]:
        require(cache.get(key) == value, f'Expected {key}={value}. See docs/install.md for the packaging build.')
    exe = (build / ENGINE).read_bytes()
    require(exe[:2] == b'MZ' and exe[struct.unpack_from('<I', exe, 60)[0]:][:6] == b'PE\0\0\x64\x86'
            and b'OpenHellbender: GAME.POD and STARTUP.POD' in exe, 'Expected the standalone x64 engine.')
    sdl, ttf = Path(cache['SDL3_SOURCE_DIR']), Path(cache['SDL3_ttf_SOURCE_DIR'])
    ft, webp = ttf / 'external/freetype', Path(cache['WebP_SOURCE_DIR'])
    items = {ENGINE: exe, 'Read me.txt': (GUI / 'Read me.txt').read_bytes()}
    for name in ('LICENSE', 'LICENSE-MIT', 'LICENSE-ADDENDUM.md', 'NOTICE'):
        items[name] = (ROOT / name).read_bytes()
    for name, path in {
        'Barlow-OFL.txt': ROOT / 'assets/fonts/Barlow-OFL.txt',
        'Michroma-OFL.txt': ROOT / 'assets/fonts/Michroma-OFL.txt',
        'SDL.txt': sdl / 'LICENSE.txt',
        'SDL_ttf.txt': ttf / 'LICENSE.txt',
        'libwebp.txt': webp / 'COPYING',
        'libwebp-patents.txt': webp / 'PATENTS',
        'HIDAPI.txt': sdl / 'src/hidapi/LICENSE-bsd.txt',
        'yuv2rgb.txt': sdl / 'src/video/yuv2rgb/LICENSE',
        'FreeType.txt': ft / 'docs/FTL.TXT',
        'FreeType-BDF.txt': ft / 'src/bdf/README',
        'FreeType-PCF.txt': ft / 'src/pcf/README',
    }.items():
        items['licenses/' + name] = path.read_bytes()
    for name, file in [('zlib', 'gzip/zlib.h'), ('HarfBuzz', 'autofit/ft-hb.c'), ('FreeType-hash', 'base/fthash.c')]:
        header = (ft / 'src' / file).read_bytes()
        notice = next(block for block in re.findall(rb'/\*.*?\*/', header, re.S) if b'copyright' in block.lower())
        items['licenses/' + name + '.txt'] = notice + b'\n'
    return items


# An original wing and sun, drawn at native icon sizes. No art from the game.
def make_icon(path):
    def chunk(name, data):
        return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))

    def color(x, y):
        if (x - 72) ** 2 + (y - 22) ** 2 < 7 ** 2:
            return (255, 182, 97, 255)
        if abs(x - 50) < 39 and 17 + abs(x - 50) * 1.55 < y < 67 + abs(x - 50) * .285:
            return (218, 250, 247, 255) if x < 50 else (82, 219, 204, 255)
        if 71 < y < 87 - 1.3 * abs(x - 50):
            return (255, 182, 97, 255)
        if max(abs(x - 50) - 28, 0) ** 2 + max(abs(y - 50) - 28, 0) ** 2 < 20 ** 2:
            return (16, 47, 66, 255)
        return (0, 0, 0, 0)

    def png(size):
        grid = 3 if size <= 64 else 2
        data = bytearray()
        step = 100 / (size * grid)
        for row in range(0, size * grid, grid):
            data.append(0)
            for col in range(0, size * grid, grid):
                pixels = [color((col + x + .5) * step, (row + y + .5) * step)
                          for x in range(grid) for y in range(grid)]
                data.extend(sum(channel) // len(pixels) for channel in zip(*pixels))
        ihdr = struct.pack('>2I5B', size, size, 8, 6, 0, 0, 0)
        return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) + chunk(b'IDAT', zlib.compress(data)) + chunk(b'IEND', b'')

    sizes = [16, 24, 32, 48, 64, 128, 256]
    index = struct.pack('<3H', 0, 1, len(sizes))
    data = b''
    for size in sizes:
        image = png(size)
        index += struct.pack('<4B2H2I', size % 256, size % 256, 0, 0, 1, 32, len(image), 6 + 16 * len(sizes) + len(data))
        data += image
    path.write_bytes(index + data)


def package(build, output):
    for folder in (build, output):
        require(folder != ROOT and ROOT not in folder.parents, 'Keep builds and packages outside the source tree.')
    files = payload(build)
    compiler = Path(os.environ['WINDIR']) / 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    require(compiler.is_file(), 'Building setup needs the Windows .NET Framework C# compiler.')
    output.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work = Path(temp)
        make_icon(work / 'wing.ico')

        def compile_gui(target, *resources):
            subprocess.run([compiler, '/nologo', '/target:winexe', '/platform:x64', '/optimize+',
                            '/codepage:65001', '/win32icon:wing.ico', '/win32manifest:' + str(GUI / 'app.manifest'),
                            '/r:System.IO.Compression.dll', '/r:Microsoft.CSharp.dll', '/out:' + target,
                            *resources, *(GUI / f for f in ('Install.cs', 'Media.cs', 'Player.cs', 'SetupForm.cs'))],
                           cwd=work, check=True)

        compile_gui(PLAYER)
        files[PLAYER] = (work / PLAYER).read_bytes()
        files['OpenHellbender.files'] = ''.join(f'{sha(data)}  {name}\n' for name, data in files.items()).encode('ascii')
        with zipfile.ZipFile(work / PORTABLE, 'w') as archive:
            for name, data in files.items():
                archive.writestr(zipfile.ZipInfo(name), data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        with zipfile.ZipFile(work / PORTABLE) as archive:
            require(archive.namelist() == list(files) and archive.testzip() is None, 'Portable archive did not verify.')
        digest = sha((work / PORTABLE).read_bytes())
        (work / 'package.sha256').write_bytes(digest.encode('ascii'))
        compile_gui(SETUP, '/resource:' + PORTABLE + ',package.zip', '/resource:package.sha256,package.sha256')
        sums = f'{sha((work / SETUP).read_bytes())}  {SETUP}\n{digest}  {PORTABLE}\n'
        (work / HASHES).write_bytes(sums.encode('ascii'))
        for name in (PORTABLE, SETUP, HASHES):
            os.replace(work / name, output / name)
        print(output)
        print(sums, end='')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=DEFAULT_BUILD)
    parser.add_argument('--out', type=Path, help='output folder (default BUILD/package)')
    args = parser.parse_args()
    try:
        package(args.build.resolve(), (args.out or args.build / 'package').resolve())
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, 'Packaging failed. ' + str(error) + '\n')
