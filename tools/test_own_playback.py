"""Check a short standalone flight, its controls, sound and captures.

    python -B tools/test_own_playback.py PROGRAM GAME

Use the standalone launcher or executable and your own archive folder. A Vulkan
device is required. No speakers, network, live input or retail executable are
needed. All captures stay in a temporary folder and are removed on exit.
"""
import argparse
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import wave


def require(ok, message):
    if not ok:
        raise ValueError(message)


def audio(path, steps):
    with wave.open(str(path), "rb") as f:
        require((f.getframerate(), f.getnchannels(), f.getsampwidth()) == (48000, 2, 2),
                "expected 48 kHz stereo PCM")
        require(f.getnframes() == steps * 800, "sound and flight durations disagree")
        data = f.readframes(f.getnframes())
        require(len(data) == steps * 3200 and any(data), "missing or silent audio")
        return hashlib.sha256(data).digest()


def picture(path):
    data = path.read_bytes()
    require(data[:8] == b"\x89PNG\r\n\x1a\n" and data[16:24] == struct.pack(">II", 320, 200),
            "missing or incorrectly sized picture")


def check(program, game, work):
    def fly(*args, ok=True):
        p = subprocess.run([program, "--game", game, "--size", "320x200", *args], cwd=work,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=90,
                           encoding="utf-8", errors="replace")
        require(p.returncode == 0 if ok else p.returncode == 1, f"exit {p.returncode} {args} {p.stdout}")
        return p.stdout

    sound, frames, shot = (work / file for file in ("flight.wav", "frames.bgra", "view.png"))
    for file in (sound, frames):
        file.write_bytes(b"previous capture")
    fly("--level", "NOTALEVEL", "--run", "1", "--wav", sound, "--frames", frames, ok=False)
    for file in (sound, frames):
        require(file.read_bytes() == b"previous capture", f"lost an earlier {file.name}")
    fly("--level", "MORBOS", "--run", "1", "--frames", work / "absent" / "frames", ok=False)
    print("Failed captures preserved previous files.")

    flight = ["--level", "MORBOS", "--run", "3", "--wav", sound]
    fly(*flight)
    quiet = audio(sound, 180)
    fly(*flight, "--hold", "fire@300:1700", "--frames", frames)
    require(quiet != audio(sound, 180), "firing made no difference to the mix")
    frame = 320 * 200 * 4
    require(frames.stat().st_size == 90 * frame, "expected 90 BGRA frames")
    with frames.open("rb") as f:
        require(len({hashlib.sha256(f.read(frame)).digest() for _ in range(90)}) > 1,
                "the flight never moved")
    print("Three seconds of flight, 90 frames and two distinct sound mixes.")

    # Both enhancements are independent of the simulation and each other.
    run = [*flight, "--hold", "fire@300:1700", "--shot", shot, "--view", "cockpit", "--display"]
    fly(*run)
    original, view = audio(sound, 180), shot.read_bytes()
    fly(*run, "--audio", "hd", "--picture", "original")
    require(audio(sound, 180) != original and shot.read_bytes() == view,
            "HD sound should change the recording alone")
    fly(*run, "--picture", "clear", "--audio", "original")
    picture(shot)
    require(audio(sound, 180) == original and shot.read_bytes() != view,
            "Clear should change the picture alone")
    clear = shot.read_bytes()
    result = fly(*run, "--picture", "lifted", "--audio", "original")
    picture(shot)
    require(audio(sound, 180) == original and shot.read_bytes() not in (view, clear)
            and "Using Clear without" not in result, "the shadow lift did not run independently")
    fly(*run, "--audio", "original", "--picture", "original")
    require(audio(sound, 180) == original and shot.read_bytes() == view,
            "the enhancements must both be opt-in")
    fly(*flight, "--sound-pack", work / "missing.pod", ok=False)
    require(audio(sound, 180) == original, "bad pack destroyed a previous recording")
    print("Picture and audio switches are independent. Missing pack preserved the recording.")

    result = fly(*flight, "--scene", "arrives", "--shot", shot)
    match = re.search(r"step (\d+): at ", result)
    require(match and 0 < int(match[1]) <= 180, f"missing arrival scene {result}")
    audio(sound, int(match[1]))
    picture(shot)
    print(f"Arrival scene and sound agree at step {match[1]}.")

    # With a private host and no port, the engine takes the first step itself.
    shot.unlink()
    fly("--host", "Practice", "--level", "NETLVL1", "--bots", "1", "--shot", shot)
    picture(shot)
    require(not list(work.glob("*.part")), "incomplete output left behind")
    print("Private arena picture written without a timed run.")
    fly("--host", "Practice", "--level", "NETLVL1", "--bots", "1",
        "--run", "1", "--frames", frames, "--wav", sound)
    audio(sound, 60)
    require(frames.stat().st_size == 30 * frame, "expected 30 private arena frames")
    print("One second of private arena audio and 30 frames.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=Path)
    parser.add_argument("game", type=Path)
    args = parser.parse_args()
    try:
        with tempfile.TemporaryDirectory(prefix="ohb-playback-") as temp:
            check(args.program.resolve(), args.game.resolve(), Path(temp))
    except (OSError, ValueError, subprocess.SubprocessError, wave.Error, EOFError) as error:
        sys.exit(f"playback test failed: {error}")


if __name__ == "__main__":
    main()
