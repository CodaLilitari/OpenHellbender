"""Check a timed late join and rejoin on a private Linux loopback network.

    python3 -B tools/test_own_join.py PROGRAM GAME

See docs/release-checks.md for the required isolated network. The two standalone
processes need a Vulkan device and your own game data. No router is needed.
"""
import argparse
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time
import wave

from test_own_playback import audio, require


def check(program, game, work):
    # A host listens on all interfaces. Never start it on a normal network.
    require(sys.platform.startswith("linux") and [n for _, n in socket.if_nameindex()] == ["lo"],
            "run this test in a private Linux network namespace with only loopback")
    port = "28754"
    cmd = [program, "--game", game, "--size", "128x80", "--antialias", "1"]
    session = [*cmd, "--host", "Test", "--name", "Host", "--level", "MORBOS",
               "--port", port, "--together", "--autopilot", "--bots", "1", "--run", "30"]
    log = work / "host.txt"
    with log.open("wb") as output:
        host = subprocess.Popen(session, cwd=work, stdout=output, stderr=subprocess.STDOUT)
    try:
        until = time.monotonic() + 20
        while b"Morbos" not in log.read_bytes():
            require(host.poll() is None and time.monotonic() < until,
                    f"host did not start the first mission: {log.read_text(errors='replace')}")
            time.sleep(0.1)
        # Both joins must start later than the length of the requested capture.
        time.sleep(4.5)
        previous = 180
        for visit in (1, 2):
            frames = work / f"visit{visit}.raw"
            sound = work / f"visit{visit}.wav"
            client = [*cmd, "--join", "127.0.0.1:" + port, "--name", "Guest",
                      "--run", "3", "--hold", "faster@400:1700", "--frames", frames, "--wav", sound]
            result = subprocess.run(client, cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                    encoding="utf-8", errors="replace", timeout=20)
            require(result.returncode == 0, result.stdout)
            require(frames.stat().st_size == 128 * 80 * 4 * 90,
                    f"visit {visit} did not capture three seconds of video: {result.stdout}")
            audio(sound, 180)
            status = re.search(r"sum ([0-9a-f]{8}) of step (\d+), 0 times not the same", result.stdout)
            require(status and int(status[2]) > previous and "Guest:" in result.stdout,
                    f"guest did not fly with the host: {result.stdout}")
            previous = int(status[2])
            print(f"Visit {visit} at step {previous}, 90 pictures and 144000 stereo sample frames.")
            time.sleep(0.8)
        require(host.wait(timeout=40) == 0, "host failed")
        report = log.read_text(errors="replace")
        require(report.count("Guest is here") == report.count("Guest has gone") == 2, report)
        print("Host saw both arrivals and departures.")
    finally:
        if host.poll() is None:
            host.terminate()
            try:
                host.wait(timeout=5)
            except subprocess.TimeoutExpired:
                host.kill()
                host.wait(timeout=5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=Path)
    parser.add_argument("game", type=Path)
    args = parser.parse_args()
    try:
        with tempfile.TemporaryDirectory(prefix="ohb-join-") as temp:
            check(args.program.resolve(), args.game.resolve(), Path(temp))
    except (OSError, ValueError, subprocess.SubprocessError, wave.Error, EOFError) as error:
        sys.exit(f"late join test failed: {error}")


if __name__ == "__main__":
    main()
