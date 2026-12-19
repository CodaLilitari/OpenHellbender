"""A controller which only pauses and reads pictures must preserve the trace."""
import argparse
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile

if __package__:
    from .ohb_agent import COMMAND, MODES, SPAN_COUNTS, STATE
    from .private_game import stage
    from .trace_compare import compare_frames
else:
    from ohb_agent import COMMAND, MODES, SPAN_COUNTS, STATE
    from private_game import stage
    from trace_compare import compare_frames


def read(sock, size):
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise RuntimeError("Short agent response")
        data.extend(chunk)
    return data


def run(options, folder, action):
    stage(options.game, options.ini or options.game / "system/HELLBEND.INI", folder / "game")
    cmd = [options.host.resolve(), "--run", "--headless", "--no-pad", "--mute",
           "--start", "new", "--key", "0x0D@3", "--watchdog", "8", "--replay",
           "--frame-log", "trace.frames", *MODES[options.mode]]
    if options.mode != "software":
        cmd.extend(("--d3d-log", "batches.log"))
    env = os.environ.copy()
    for name in ("OHB_LIFTED", "OHB_TEST_POLYGON_PIPE", "OHB_TEST_SPAN_PIPE"):
        env.pop(name, None)
    if action == "passive":
        result = subprocess.run(cmd, cwd=folder, timeout=180, env=env,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        assert result.returncode == 4
        return
    controller, peer = socket.socketpair()
    with controller, peer:
        controller.settimeout(180)
        proc = subprocess.Popen([*cmd, "--agent-fd", str(peer.fileno())], cwd=folder, env=env,
                                pass_fds=(peer.fileno(),), stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL)
        peer.close()
        try:
            first = STATE.unpack(read(controller, STATE.size))
            assert first[0] == 1
            if action == "observe":
                controller.sendall(COMMAND.pack(6000, 0, 0))
                state = STATE.unpack(read(controller, STATE.size))
                assert state[1] >= first[1] + 6000000 and state[2] > 0
                for attempt in range(2):
                    controller.sendall(COMMAND.pack(0, 0, 2))
                    counts = SPAN_COUNTS.unpack(read(controller, SPAN_COUNTS.size))
                    if options.mode == "software":
                        assert counts[0] > 0 and counts[1] == 0
                    if attempt:
                        assert previous_counts == counts
                    previous_counts = counts
                    controller.sendall(COMMAND.pack(0, 0, 1))
                    w, h, source = COMMAND.unpack(read(controller, COMMAND.size))
                    assert 1 <= w <= 4096 and 1 <= h <= 2160 and source <= 2
                    if options.mode == "wide":
                        assert source == 2 and (w, h) == (960, 540)
                    image = read(controller, 3 * w * h)
                    if attempt == 0:
                        previous = image
                    else:
                        assert previous == image
                controller.sendall(COMMAND.pack(3000, 0, 0))
                status = proc.wait(timeout=90)
                assert status == 4
            else:
                if action == "bad_mask":
                    controller.sendall(COMMAND.pack(1, 0, 0x200))
                if action == "truncated":
                    controller.sendall(b"x")
                controller.shutdown(socket.SHUT_WR)
                status = proc.wait(timeout=5)
                assert status == (0 if action == "disconnect" else 1)
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait(timeout=5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--ini", type=Path)
    parser.add_argument("--mode", choices=MODES, default="software")
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="ohb-control-test-") as temp:
        root = Path(temp)
        for action in ("disconnect", "truncated", "bad_mask", "passive", "observe"):
            run(options, root / action, action)
            print(action, "passed")
        if compare_frames(root / "passive/trace.frames", root / "observe/trace.frames", sys.stdout):
            raise RuntimeError("Observing changed the replay")
        if options.mode != "software":
            baseline = (root / "passive/batches.log").read_bytes()
            if not baseline or baseline != (root / "observe/batches.log").read_bytes():
                raise RuntimeError("Missing or differing Direct3D batches")


if __name__ == "__main__":
    main()
