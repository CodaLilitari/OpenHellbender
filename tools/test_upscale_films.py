#!/usr/bin/env python3
"""Offline movie builder tests. Use the builder's Python environment, no game, model or GPU."""
import contextlib
import io
from pathlib import Path
import struct
import tempfile
import unittest
from unittest import mock

import cv2
import numpy as np

import upscale_films as hd


class FilmTests(unittest.TestCase):
    def setUp(self):
        cv2.setNumThreads(1)
        cv2.ocl.setUseOpenCL(False)
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.src, self.dest = self.root / 'test.SMK', self.root / 'TEST.ohm'
        self.src.write_bytes(struct.pack('<4sIIIiI', b'SMK2', 320, 240, 2, -6666, 0))
        self.signature = hd.original(self.src)
        self.blank = np.zeros((240, 320, 3), np.uint8)

    def test_protected(self):
        def model(inp):
            return np.full((inp.shape[0]*4, inp.shape[1]*4, 3), 255, np.uint8)
        a = self.blank.copy()
        a[30, 40] = 255
        a[180:210, 25:80, 1] = 235
        a[80:100, 274:289, 2] = 196
        natural = cv2.resize(a, hd.HD, interpolation=cv2.INTER_CUBIC)
        frame = hd.enlarged(a, 'MORBBRF', model)
        self.assertTrue(np.array_equal(natural[660:], frame[660:]))
        self.assertTrue(np.array_equal(natural[:, 984:], frame[:, 984:]))
        a[65:72, 81:104, 1:] = 232
        credit = hd.enlarged(a, 'CREDITS', model)
        expected = cv2.resize(a, hd.HD, interpolation=cv2.INTER_CUBIC)
        self.assertTrue(np.array_equal(credit[256:292, 321:420], expected[256:292, 321:420]))
        self.assertGreater(hd.protect(a, 'MORBIN')[30, 40], 0.9)

    def test_camera_over_fire(self):
        scene = self.blank.copy()
        scene[70:190] = (245, 135, 6)
        scene[:3] = scene[11:21, 23:25] = (182, 105, 8)
        mask = hd.protect(scene, 'MORBOS1')
        self.assertEqual(mask[15, 23], 1)
        self.assertEqual(mask[115, 140], 0)

    def test_motion(self):
        a = self.blank.copy()
        a[60:120, 100:200] = 160
        self.assertIsNone(hd.correspondence(a, 255-a))
        self.assertIsNone(hd.correspondence(a, a.copy()))
        zero = np.zeros_like(hd.GRID)
        right = zero.copy()
        right[..., 0] = 2
        b = np.roll(a, 2, axis=1)
        self.assertIsNone(hd.support(a, b, right, right))
        sure, mapping = hd.support(a, b, right, -right)
        self.assertEqual(sure[300, 425], 1)
        self.assertEqual(tuple(mapping[300, 425]), (433, 300))
        now = cv2.resize(a, hd.HD, interpolation=cv2.INTER_NEAREST)
        later = np.roll(now, 8, axis=1) + 10
        pair = ((b, later), (right, -right))
        result = hd.combine((a, now), 'TEST', [pair, pair])
        self.assertGreater(result[300, 425, 1], now[300, 425, 1])
        self.assertLessEqual(int(cv2.absdiff(result, now).max()), 4)
        self.assertTrue(np.array_equal(now, hd.combine((a, now), 'TEST', [((b, 255-later), (right, -right))])))

    def build(self):
        with mock.patch.object(hd, 'decode', return_value=(x for x in [self.blank, self.blank+255])):
            with contextlib.redirect_stdout(io.StringIO()):
                hd.build(self.src, self.dest, self.signature, None, None, 0)

    def test_container(self):
        self.build()
        hd.verify(self.dest, self.signature)
        blob = self.dest.read_bytes()
        self.assertEqual(blob[:8], b'OHBMOV1\0')
        self.assertEqual(struct.unpack_from('<5I', blob, 8), (*hd.HD, *self.signature))
        for cut in (0, 31, 44, len(blob)-1):
            self.dest.write_bytes(blob[:cut])
            with self.assertRaises(ValueError):
                hd.verify(self.dest, self.signature)
        for offset in (0, 12, 24, 32, len(blob)-1):
            damaged = bytearray(blob)
            damaged[offset] ^= 1
            self.dest.write_bytes(damaged)
            with self.assertRaises(ValueError):
                hd.verify(self.dest, self.signature)
        self.dest.write_bytes(blob)
        self.src.write_bytes(self.src.read_bytes() + b'x')
        with self.assertRaises(ValueError):
            hd.verify(self.dest, hd.original(self.src))

    def test_failed_conversion_leaves_previous_alone(self):
        self.dest.write_bytes(b'previous')
        with mock.patch.object(hd, 'encoded', side_effect=OSError('full')), self.assertRaises(OSError):
            self.build()
        self.assertEqual(self.dest.read_bytes(), b'previous')
        self.assertEqual(list(self.root.glob('*.part')), [])
        self.assertEqual(hd.original(self.src), self.signature)

    def test_reserve_between_progress_updates(self):
        # Another program uses the free space after frame one. Catch this
        # even for films shorter than the 30-picture progress interval.
        self.dest.write_bytes(b'previous')
        free = mock.Mock(free=hd.MAX_PICTURE*2)
        low = mock.Mock(free=1)
        with mock.patch.object(hd.shutil, 'disk_usage', side_effect=[free, free, low]):
            with self.assertRaisesRegex(ValueError, 'reserve'):
                self.build()
        self.assertEqual(self.dest.read_bytes(), b'previous')
        self.assertEqual(list(self.root.glob('*.part')), [])

    def test_names(self):
        self.assertEqual(hd.selection(self.root, ['TeSt']), [('TEST', self.src)])
        with self.assertRaises(ValueError):
            hd.selection(self.root, ['absent'])
        (self.root / 'a name.smk').touch()
        with self.assertRaises(ValueError):
            hd.selection(self.root, [])


if __name__ == '__main__':
    unittest.main()
