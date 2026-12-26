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
