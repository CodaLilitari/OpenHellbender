#!/usr/bin/env python3
"""Exercise the shipping setup and launcher unattended, with synthetic PODs.

    py -3 -B tools/test_package_windows.py PATH_TO_PACKAGE_DIRECTORY

No game assets, GPU, registry changes, shortcuts, or interactive windows.
"""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

from package_windows import ENGINE, HASHES, PLAYER, PORTABLE, SETUP
from test_standalone_data import data, silent_movie

RECEIPT = 'OpenHellbender.files'
LICENSES = {'licenses/' + name + '.txt' for name in (
    'Barlow-OFL', 'Michroma-OFL', 'SDL', 'SDL_ttf', 'HIDAPI', 'yuv2rgb', 'FreeType',
    'libwebp', 'libwebp-patents', 'FreeType-BDF', 'FreeType-PCF', 'zlib', 'HarfBuzz', 'FreeType-hash')}
FILES = LICENSES | {ENGINE, PLAYER, 'Read me.txt', 'LICENSE', 'LICENSE-MIT', 'LICENSE-ADDENDUM.md', 'NOTICE'}
GAME = {'game/system/GAME.POD', 'game/system/STARTUP.POD'}
SAVE, SAVE_BYTES = 'game/data/Ace 1.HEL', 1342616   # src/engine/data/hel.h


def hashes(folder):
    return {file.relative_to(folder).as_posix(): hashlib.sha256(file.read_bytes()).hexdigest()
            for file in folder.rglob('*') if file.is_file()}


def receipt(blob):
    return {line[66:]: line[:64] for line in blob.decode('ascii').splitlines()}


class PackageTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.cd = self.root / 'CD'
        self.source = self.cd / 'HELLBEND/system'
        self.target = self.root / 'Pilots Ω 机' / 'OpenHellbender'
        data(self.source)
        # Only the two named archives and the known movies should be imported.
        (self.cd / 'HELLBEND.EXE').write_bytes(b'unused')
        (self.source / 'UNUSED.POD').write_bytes(b'unused')
        (self.source / 'Story').mkdir()
        (self.source / 'Story/Intro.smk').write_bytes(silent_movie())
        (self.source / 'Story/OTHER.SMK').write_bytes(b'unused')
        # The original's saves lie beside its system folder. All are as long.
        self.saves = self.cd / 'HELLBEND/DATA'
        self.saves.mkdir()
        (self.saves / 'Ace 1.HEL').write_bytes(bytes(SAVE_BYTES))
        (self.saves / 'SHORT.HEL').write_bytes(bytes(SAVE_BYTES - 1))
        (self.saves / 'NOTES.HELP').write_bytes(bytes(SAVE_BYTES))

    def command(self, program, *args, ok=True):
        system = Path(os.environ['SystemRoot'])
        env = dict(os.environ, PATH=os.pathsep.join(map(str, (system / 'System32', system))),
                   SDL_VIDEO_DRIVER='no-such-driver', SDL_AUDIO_DRIVER='no-such-driver')
        p = subprocess.run([program, *args], cwd=self.root, env=env, timeout=45, capture_output=True,
                           encoding='utf-8', errors='replace', creationflags=subprocess.CREATE_NO_WINDOW)
        self.assertEqual(p.returncode == 0, ok, f'{p.returncode} {p.stderr} {p.stdout}')
        return p.stdout if ok else p.stderr

    def install(self, *args, ok=True):
        return self.command(PACKAGE / SETUP, '--quiet', '--install-dir', self.target, *args, ok=ok)

    def test_package(self):
        for name, digest in receipt((PACKAGE / HASHES).read_bytes()).items():
            self.assertEqual(64, len(digest))
            self.assertEqual(hashlib.sha256((PACKAGE / name).read_bytes()).hexdigest(), digest)
        self.assertEqual(set(receipt((PACKAGE / HASHES).read_bytes())), {SETUP, PORTABLE})
        with zipfile.ZipFile(PACKAGE / PORTABLE) as z:
            self.assertEqual(set(z.namelist()), FILES | {RECEIPT})
            self.assertEqual(len(z.namelist()), len(FILES) + 1)
            expected = receipt(z.read(RECEIPT))
            self.assertEqual(set(expected), FILES)
            for name in FILES:
                self.assertEqual(expected[name], hashlib.sha256(z.read(name)).hexdigest())
            self.assertIn(b'--check-game', z.read(ENGINE))

    def test_clean_disc_and_launcher(self):
        original = hashes(self.cd)
        # Windows can expand an 8.3 TEMP component, e.g. RUNNER~1, on the way out.
        # Exercise path normalization even on volumes without short names.
        self.target = self.cd / '..' / self.target.relative_to(self.root)
        lines = self.install('--game-dir', self.cd).splitlines()
        ready = [line[len('Ready: '):] for line in lines if line.startswith('Ready: ')]
        self.assertEqual(len(ready), 1, lines)
        self.assertTrue(Path(ready[0]).samefile(self.target / PLAYER), ready[0])
        self.assertEqual(hashes(self.cd), original)
        actual = hashes(self.target)
        self.assertEqual(set(actual), FILES | GAME | {RECEIPT, SAVE, 'game/system/Story/INTRO.SMK'})
        with zipfile.ZipFile(PACKAGE / PORTABLE) as z:
            for key in z.namelist():
                self.assertEqual(actual[key], hashlib.sha256(z.read(key)).hexdigest())
        self.assertIn('23/23', self.command(self.target / PLAYER, '--check-game'))
        self.assertIn('23/23', self.command(self.target / PLAYER, '--check-game', '--game',
                                           str(self.target / 'game') + '\\'))
        self.assertEqual(hashes(self.target), actual)

    def test_split_install(self):
        small = self.root / 'Small install'
        small.mkdir()
        (self.source / 'STARTUP.POD').rename(small / 'startup.pod')
        self.assertIn('GAME.POD', self.install('--game-dir', small, ok=False))
        self.assertFalse(self.target.exists())
        self.install('--game-dir', small, '--disc-dir', self.cd, '--no-movies')
        self.assertEqual(set(hashes(self.target)), FILES | GAME | {RECEIPT, SAVE})

    def test_invalid_or_incomplete(self):
        (self.source / 'GAME.POD').write_bytes(b'broken')
        self.assertIn('verify', self.install('--game-dir', self.source, ok=False))
        self.assertFalse(hashes(self.target))
        data(self.source)
        for movie in (b'broken', b'SMK4' + silent_movie()[4:], b'SMK2' + bytes(100), silent_movie()[:-1]):
            (self.source / 'Story/Intro.smk').write_bytes(movie)
            self.assertIn('movie', self.install('--game-dir', self.source, ok=False))
            self.assertFalse(hashes(self.target))
        self.install('--game-dir', self.source, '--no-movies')

    def test_portable(self):
        with zipfile.ZipFile(PACKAGE / PORTABLE) as z:
            z.extractall(self.target)
        self.command(self.target / PLAYER, '--check-game', ok=False)
        self.command(self.target / PLAYER, '--setup', '--quiet', '--game-dir', self.source)
        self.assertIn('23/23', self.command(self.target / PLAYER, '--check-game'))
        self.assertNotIn('HELLBEND.EXE', hashes(self.target))

    def test_portable_extract_requires_manifest_for_import(self):
        with zipfile.ZipFile(PACKAGE / PORTABLE) as z:
            for file in (PLAYER, ENGINE):
                z.extract(file, self.target)
        before = hashes(self.target)
        error = self.command(self.target / PLAYER, '--setup', '--quiet', '--game-dir', self.source, ok=False)
        self.assertIn(RECEIPT, error)
        self.assertEqual(before, hashes(self.target))

    def test_add_movies_and_refuse_different_data(self):
        self.install('--game-dir', self.source, '--no-movies')
        self.assertFalse((self.target / 'game/system/Story').exists())
        self.command(self.target / PLAYER, '--setup', '--quiet', '--disc-dir', self.cd)
        before = hashes(self.target)
        self.assertIn('game/system/Story/INTRO.SMK', before)
        # Even a different copy with a valid index must not replace the player's archives.
        with (self.source / 'GAME.POD').open('ab') as f:
            f.write(b'different')
        self.assertIn('differs', self.install('--game-dir', self.source, ok=False))
        self.assertEqual(before, hashes(self.target))

    def test_saves_of_the_original(self):
        # Its system folder alone is chosen. A save that is here already stays.
        self.install('--game-dir', self.source, '--no-movies')
        kept = self.target / SAVE
        self.assertEqual(kept.stat().st_size, SAVE_BYTES)
        kept.write_bytes(b'kept')
        (self.saves / 'Later.hel').write_bytes(b'x' * SAVE_BYTES)
        self.install('--game-dir', self.source, '--no-movies')
        self.assertEqual(kept.read_bytes(), b'kept')
        self.assertEqual((self.target / 'game/data/Later.hel').read_bytes(), b'x' * SAVE_BYTES)
        before = hashes(self.target)
        self.install()
        self.assertEqual(before, hashes(self.target))

    def test_unrelated_folder_and_modified_files(self):
        self.target.mkdir(parents=True)
        other = self.target / ENGINE
        other.write_bytes(b'belongs to someone else')
        self.install('--game-dir', self.source, ok=False)
        self.assertEqual(other.read_bytes(), b'belongs to someone else')
        other.unlink()
        self.install('--game-dir', self.source)
        other.write_bytes(b'locally changed')
        before = hashes(self.target)
        self.assertIn('differs', self.install(ok=False))
        self.assertEqual(before, hashes(self.target))

    def test_upgrade_and_rollback(self):
        self.install('--game-dir', self.cd)
        expected = hashes(self.target)
        # Model an older managed build. Lock the second file during the switch.
        listing = (self.target / RECEIPT).read_bytes()
        for name in [ENGINE, 'Read me.txt']:
            older = b'previous build of ' + name.encode('ascii')
            (self.target / name).write_bytes(older)
            listing = listing.replace(expected[name].encode(), hashlib.sha256(older).hexdigest().encode())
        (self.target / RECEIPT).write_bytes(listing)
        for extra in ['saves/Pilot.ohb', 'textures/mod/probe', 'sounds/hd.pod', 'cinematics/INTRO.ohm', 'openhellbender.ini', 'notes.txt']:
            file = self.target / extra
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(b'keep this file')
            expected[extra] = hashlib.sha256(file.read_bytes()).hexdigest()
        before = hashes(self.target)
        with (self.target / 'Read me.txt').open('rb'):
            self.install(ok=False)
        self.assertEqual(before, hashes(self.target))
        self.install()
        self.assertEqual(expected, hashes(self.target))
        self.install()
        self.assertEqual(expected, hashes(self.target))
        self.assertFalse(list(self.target.glob('.ohb-*')))


if __name__ == '__main__':
    PACKAGE = Path(sys.argv.pop(1)).resolve()
    unittest.main(verbosity=2)
