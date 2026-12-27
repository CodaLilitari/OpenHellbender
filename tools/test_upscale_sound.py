#!/usr/bin/env python3
"""Offline sound pack checks. Use the builder's Python environment. No game or model needed."""
import contextlib
import io
from pathlib import Path
import struct
import tempfile
import unittest
from unittest import mock
import wave

import numpy as np

import upscale_sound as hd


def pcm(x):
    return np.clip(np.rint(x * 128 + 128), 0, 255).astype("u1").tobytes()


def archive(path, name, data):
    audio = io.BytesIO()
    with wave.open(audio, "wb") as w:
        w.setparams((1, 1, 11025, 0, "NONE", ""))
        w.writeframes(data)
    body = audio.getvalue()
    path.write_bytes(struct.pack("<I80s32sII", 1, b"test", b"SOUND\\" + name, len(body), 124) + body)


class SoundPack(unittest.TestCase):
    def test_bank_and_duplicate(self):
        data = pcm(0.75 * np.sin(np.arange(1000)))
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for name in ("GAME.POD", "STARTUP.POD"):
                archive(folder / name, b"SWITCH.WAV", data)
            bank = folder / "hd.pod"
            with contextlib.redirect_stdout(io.StringIO()):
                hd.build(folder, bank, None)
            raw = bank.read_bytes()
            count, comment, name, size, offset = struct.unpack_from("<I80s32sII", raw)
            self.assertEqual((count, comment.rstrip(b"\0"), offset), (1, b"OpenHellbender HD Sound 1", 124))
            self.assertEqual(size, len(raw) - offset)
            key = name.rstrip(b"\0")
            self.assertEqual(key, hd.key_for("switch.wav", 11025, data))
            self.assertNotEqual(key, hd.key_for("switch.wav", 11025, data[::-1]))
            self.assertNotEqual(key, hd.key_for("switch.wav", 22050, data))
            with wave.open(io.BytesIO(raw[offset:])) as w:
                self.assertEqual(w.getparams()[:4], (1, 2, 48000, round(1000 * 48000 / 11025)))
            with self.assertRaises(FileExistsError):
                hd.build(folder, bank, None)
            self.assertEqual(bank.read_bytes(), raw)
            failed = folder / "fail.pod"
            with self.assertRaises(ValueError):
                hd.build(folder, failed, lambda x, rate: np.full_like(x, np.nan))
            self.assertFalse(failed.exists())
            (folder / ".git").mkdir()
            with mock.patch("sys.argv", ["builder", str(folder), str(failed)]), contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit):
                    hd.main()
            self.assertFalse(failed.exists())

    def test_loop_pause_and_duration(self):
        silence = hd.enhance("pause.wav", 11025, bytes([128]) * 17, False, self.fail)
        self.assertFalse(silence.any())
        for rate in (8287, 11025, 22050):
            x = pcm(0.8 * np.sin(2 * np.pi * 25 * np.arange(1003) / 1003) + 0.07)
            y = hd.enhance("engine4.wav", rate, x, False, self.fail).astype(float) / 32768
            self.assertLessEqual(abs(len(y) - len(x) * hd.RATE / rate), 0.5)
            self.assertLess(abs(y.mean()), 0.00002)
            self.assertLessEqual(abs(y[0] - y[-1]), 1.1 * max(abs(np.diff(y))))
            self.assertLess(max(hd.peaks(y, True)), 0.96)

    def test_optional_estimate(self):
        t = np.arange(hd.RATE) * (2 * np.pi / hd.RATE)
        x = 0.5 * np.sin(400 * t) + 0.15 * np.sin(3000 * t)
        x[:4800] = 0
        # The model tries to introduce an unrelated low tone and much too
        # much treble, even in a silent lead-in.
        pred = np.sin(800 * t) + np.sin(9000 * t)
        y = hd.detail(x, 11025, pred, True)
        self.assertTrue(np.any(y))
        self.assertEqual(max(abs(y[:4000])), 0)
        self.assertLessEqual(hd.loudness(x + y) - hd.loudness(x), 0.6)
        s = abs(np.fft.rfft(y))
        self.assertLess(s[800], 0.001 * s[9000])
        self.assertFalse(hd.detail(x, 11025, None, True).any())

    def test_speech_and_peaks(self):
        t = np.arange(11025) * (2 * np.pi / 11025)
        for vol in (0.18, 0.8):
            data = pcm(vol * np.sin(500 * t))
            y = hd.enhance("voice.wav", 11025, data, True, None).astype(float) / 32768
            self.assertTrue(-15.1 < hd.loudness(y) < -12.9)
        data = pcm(1.5 * np.sin(3100 * t))
        y = hd.enhance("crash.wav", 11025, data, False, None).astype(float) / 32768
        self.assertLess(max(hd.peaks(y, False)), 0.96)


if __name__ == "__main__":
    unittest.main()
