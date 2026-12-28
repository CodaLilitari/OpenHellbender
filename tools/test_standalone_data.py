#!/usr/bin/env python3
"""Check the standalone engine's data discovery. Requires no retail data or GPU.

    python tools/test_standalone_data.py PATH_TO_OPENHELLBENDER
"""
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import wave
import zlib

from test_own_campaign import LEVELS


def pod(entries):
    # Directory with one made-up byte per entry. For --check-game only.
    start = 84 + len(entries) * 40
    table = b''.join(struct.pack('<32sII', name.encode('ascii'), 1, start + i)
                     for i, name in enumerate(entries))
    return struct.pack('<I80s', len(entries), b'test') + table + bytes(len(entries))


def data(where, levels=LEVELS):
    where.mkdir(parents=True, exist_ok=True)
    (where / 'GAME.POD').write_bytes(pod(['LEVELS\\' + name.upper() + '.LVL' for name in levels]))
    (where / 'STARTUP.POD').write_bytes(pod(['UI\\SPLASH.BMP']))


def silent_movie(frames=2):
    # 50 ms frames of blank 8x8 video. Four empty Smacker trees, no sound track.
    header = bytearray(104)
    struct.pack_into('<4s4I', header, 0, b'SMK2', 8, 8, frames, 50)
    struct.pack_into('<I', header, 52, 1)
    return header + struct.pack('<I', 4)*frames + bytes(5*frames + 1)


class StandaloneTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)
        base = self.work / 'Test flight Ω'
        base.mkdir()
        self.game = base / 'game'
        self.exe = base / ENGINE.name
        shutil.copy2(ENGINE, self.exe)

    def check(self, *options, ok=True):
        env = dict(os.environ, SDL_VIDEO_DRIVER='no-such-driver', SDL_AUDIO_DRIVER='no-such-driver')
        p = subprocess.run([self.exe, '--check-game', *options], cwd=self.work, env=env,
                           capture_output=True, text=True, errors='replace', timeout=30)
        self.assertEqual(p.returncode == 0, ok, p.stderr + p.stdout)
        self.assertEqual('23/23 campaign levels' in p.stdout, ok)

    def test_help_without_data(self):
        p = subprocess.run([self.exe, '--help'], cwd=self.work, timeout=10,
                           capture_output=True, check=True, text=True)
        for term in ('GAME.POD', 'STARTUP.POD', '--check-game'):
            self.assertIn(term, p.stdout)

    def test_offscreen_movie(self):
        # An absolute folder with non-ANSI characters takes the same path as --game.
        game = self.work / 'Vols 雪' / 'game'
        story = game / 'system' / 'Story'
        data(game / 'system')
        story.mkdir()
        env = dict(os.environ, SDL_VIDEO_DRIVER='no-such-driver', SDL_AUDIO_DRIVER='no-such-driver')

        def play(*more):
            return subprocess.run([self.exe, '--game', game, '--film', 'clip', *more],
                                  cwd=self.work, env=env, timeout=20, capture_output=True)

        clip = story / 'CLIP.SMK'
        sound = game / 'silent.wav'
        picture = game / 'first.png'
        self.assertNotEqual(play('--run', '1').returncode, 0)
        sound.write_bytes(b'prior recording')
        self.assertNotEqual(play('--wav', sound).returncode, 0)
        self.assertEqual(sound.read_bytes(), b'prior recording')
        clip.write_bytes(silent_movie()[:-1])
        self.assertNotEqual(play('--run', '1', '--wav', sound).returncode, 0)
        self.assertEqual(sound.read_bytes(), b'prior recording')
        self.assertFalse(list(game.glob('*.part')))
        clip.write_bytes(silent_movie())
        p = play('--wav', sound)
        self.assertEqual(p.returncode, 0, p.stderr)
        with wave.open(str(sound), 'rb') as f:
            self.assertEqual((f.getnframes(), f.getframerate(), f.getnchannels()), (4800, 48000, 2))
            self.assertEqual(f.readframes(4800), bytes(4800 * 4))
        p = play('--size', '80x64', '--shot', picture)
        self.assertEqual(p.returncode, 0, p.stderr)
        self.assertEqual(picture.read_bytes()[:8], b'\x89PNG\r\n\x1a\n')
        self.assertEqual(struct.unpack('>II', picture.read_bytes()[16:24]), (80, 64))
        self.assertNotEqual(play('--wav', self.work / 'no folder' / 'out.wav').returncode, 0)
        self.assertNotEqual(play('--shot', game).returncode, 0)
        self.assertFalse(list(game.parent.glob('*.part')))
        (game / 'system').rename(game / 'data')
        self.assertEqual(play('--run', '.05').returncode, 0)

    def test_movie_pack(self):
        # Two independent solid-colour lossless WebPs, made with libwebp.
        # Black SMK frames must still be available on every failed read.
        help_text = subprocess.check_output([self.exe, '--help'], cwd=self.work, timeout=10)
        if b'--film-pack' not in help_text:
            self.skipTest('built without libwebp')
        red = bytes.fromhex('5249464656000000574542505650384c490000002fffc4ef000710fd8ffe07042449ffff9311fdcf'
                            'f8cf7ffef39ffffce73ffff9cf7ffef39ffffce73ffff9cf7ffef39ffffce73ffff9cf7ffef39ffffce73ffff9cf7ffef39fff8f0000')
        blue = red.replace(bytes.fromhex('fd8f'), bytes.fromhex('d1ff'))
        tiny = bytes.fromhex('524946461c000000574542505650384c0f0000002f1fc007000750c088fe0722a2ff0100')
        original = bytearray(silent_movie())
        struct.pack_into('<II', original, 4, 320, 240)
        data(self.game / 'system')
        story = self.game / 'system' / 'Story'
        story.mkdir()
        film = story / 'clip.smk'
        film.write_bytes(original)
        folder = self.exe.parent / 'cinematics'
        folder.mkdir()
        pack = folder / 'CLIP.ohm'
        shot = self.work / 'frame.png'

        def companion(first=red, second=blue, *rest):
            frames = (first, second, *rest)
            index = b''.join(struct.pack('<II', len(frame), zlib.crc32(frame)) for frame in frames)
            head = struct.pack('<8s6I', b'OHBMOV1\0', 1280, 960, len(frames), len(original),
                               zlib.crc32(original), zlib.crc32(index))
            return head + index + b''.join(frames)

        def show(*options):
            shot.unlink(missing_ok=True)
            env = dict(os.environ, SDL_VIDEO_DRIVER='no-such-driver', SDL_AUDIO_DRIVER='no-such-driver')
            env.pop('OHB_FILM_PACK', None)
            p = subprocess.run([self.exe, '--game', self.game, '--film', 'clip', '--size', '96x72',
                                '--shot', shot, *options], cwd=self.work, timeout=20, capture_output=True, env=env)
            self.assertEqual(p.returncode, 0, p.stderr)
            png = shot.read_bytes()
            # PNG's first RGB triple has zero predictors under every filter.
            self.assertIn(png[25], (2, 6))
            pos, compressed = 8, bytearray()
            while pos < len(png):
                n, kind = struct.unpack_from('>I4s', png, pos)
                if kind == b'IDAT':
                    compressed += png[pos+8:pos+8+n]
                pos += n + 12
            return tuple(zlib.decompress(compressed)[1:4])

        remaster = ('--cinematics', 'remastered')
        last = (*remaster, '--run', '.05')
        black = (0, 0, 0)
        self.assertEqual(show(*remaster), black)
        good = companion()
        pack.write_bytes(good)
        self.assertEqual(show(), black)
        self.assertEqual(show('--cinematics', 'enhanced'), black)
        self.assertEqual(show(*remaster), (255, 0, 0))
        self.assertEqual(show(*last), (0, 0, 255))
        other = self.work / 'Alternate 雪'
        other.mkdir()
        pack.rename(other / pack.name)
        self.assertEqual(show('--film-pack', other), (255, 0, 0))
        self.assertEqual(show(*last), black)
        pack.write_bytes(good[:-1] + bytes([good[-1] ^ 1]))
        self.assertEqual(show(*remaster), (255, 0, 0))
        self.assertEqual(show(*last), black)
        for bad in (b'', good[:-1], good + b'x', good[:32] + b'\xff'*8 + good[40:],
                    companion(tiny), companion(bytes(len(red)))):
            pack.write_bytes(bad)
            self.assertEqual(show(*remaster), black)
        pack.write_bytes(good)
        film.write_bytes(original[:16] + struct.pack('<i', 51) + original[20:])
        self.assertEqual(show(*remaster), black)

        # One picture per 2 MiB group. Reuse a slot with a different colour,
        # stop while the reader is busy, then fail on the final picture.
        def padded(frame):
            size = 1 << 20
            body = frame[8:] + struct.pack('<4sI', b'JUNK', size) + bytes(size)
            return b'RIFF' + struct.pack('<I', len(body)) + body

        original = bytearray(silent_movie(7))
        struct.pack_into('<II', original, 4, 320, 240)
        film.write_bytes(original)
        a, b = padded(red), padded(blue)
        pack.write_bytes(companion(a, a, a, b, b, b, b))
        self.assertEqual(show(*remaster), (255, 0, 0))
        self.assertEqual(show(*remaster, '--run', '.31'), (0, 0, 255))
        with pack.open('r+b') as f:
            f.seek(-1, os.SEEK_END)
            f.write(b'\x01')
        self.assertEqual(show(*remaster, '--run', '.26'), (0, 0, 255))
        self.assertEqual(show(*remaster, '--run', '.31'), black)
        self.assertFalse((self.exe.parent / 'openhellbender.ini').exists())

    def test_invalid_capture(self):
        for args in (('--run', 'bad'), ('--run', '2s'), ('--run', '-1'), ('--run', '0'),
                     ('--cinematics', 'made-up'), ('--film-pack', ''),
                     ('--film-pack', 'movies', '--cinematics', 'original'),
                     ('--film-pack', 'movies', '--cinematics', 'enhanced'),
                     ('--wav', 'a.wav'), ('--frames', 'test.raw'),
                     ('--film', 'clip', '--run', '1', '--frames', 'test.raw')):
            with self.subTest(args=args):
                p = subprocess.run([self.exe, *args], cwd=self.work, capture_output=True, timeout=10)
                self.assertEqual(p.returncode, 2, p.stderr)
        self.assertFalse((self.work / 'test.raw').exists())
        self.assertFalse((self.work / 'a.wav').exists())

    def test_paths(self):
        data(self.game / 'SYSTEM')
        self.check()
        self.check('--game', self.game)
        self.check('--game', self.game / 'SYSTEM')
        self.check('--game', self.work / 'absent', ok=False)
        self.assertFalse((self.exe.parent / 'openhellbender.ini').exists())

    def test_incomplete_current_folder(self):
        data(self.work)
        (self.work / 'STARTUP.POD').unlink()
        self.check(ok=False)
        data(self.game)
        self.check()
        self.check('--game', self.work, ok=False)

    def test_directory_validation(self):
        data(self.game, LEVELS[:-1])
        self.check(ok=False)
        data(self.game)
        (self.game / 'STARTUP.POD').write_bytes(pod(['OTHER.BMP']))
        self.check(ok=False)
        (self.game / 'STARTUP.POD').write_bytes(pod(['SPLASH.BMP'])[:-1])
        self.check(ok=False)
        data(self.game)
        (self.game / 'GAME.POD').write_bytes(b'')
        self.check(ok=False)


if __name__ == '__main__':
    ENGINE = Path(sys.argv.pop(1)).resolve()
    unittest.main(verbosity=2)
