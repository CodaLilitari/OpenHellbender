"""Local stdio MCP server. Only the operator configures executable and data paths."""
import argparse
from io import BytesIO
from pathlib import Path
from threading import Lock
from typing import Annotated, Literal

from mcp.server.fastmcp import FastMCP, Image
from PIL import Image as Pixels
from pydantic import Field

if __package__:
    from .ohb_agent import Game
else:
    from ohb_agent import Game

Button = Literal["left", "right", "up", "down", "accelerate", "decelerate",
                 "fire", "enter", "escape"]
Milliseconds = Annotated[int, Field(strict=True, ge=1, le=10000)]
Frames = Annotated[int, Field(strict=True, ge=0, le=1000)]


def serve(host, game, ini, span_drawer=None, span_replay=None):
    controls = ("Use a new software game and leave buttons empty for the fixed replay. "
                if span_replay else "Supply the whole held button set each step. ")
    server = FastMCP("OpenHellbender", instructions=(
        "Use ohb_start once, then ohb_view, ohb_state and ohb_step. "
        "Time stops between steps. " + controls + "Use ohb_stop to discard this private game."))
    lock = Lock()
    session = None

    def current():
        if session is None:
            raise ValueError("Call ohb_start first")
        return session

    @server.tool()
    def ohb_start(mode: Literal["software", "d3d", "wide"] = "software",
                  start: Literal["new", "demo"] = "new") -> dict:
        """Start one isolated game and pause after six virtual seconds. Stop before restarting."""
        nonlocal session
        with lock:
            if session is not None:
                raise ValueError("Use ohb_stop before starting another game")
            candidate = Game(host, game, mode, start, ini, span_drawer=span_drawer,
                             span_replay=span_replay)
            try:
                result = candidate.step(6000)
            except BaseException:
                candidate.close()
                raise
            session = candidate
            return result

    @server.tool()
    def ohb_state() -> dict:
        """Read the pause point. speed_word is a deprecated alias for material_index."""
        with lock:
            return current().state()

    @server.tool()
    def ohb_step(milliseconds: Milliseconds = 100,
                 buttons: list[Button] | None = None, frames: Frames = 0) -> dict:
        """Advance until time or a positive frame limit. Omit buttons to release all keys.

        Repeat held buttons to continue them. Includes actual elapsed microseconds and
        advanced frames. Time can cross the target within a single clock increment.
        """
        with lock:
            return current().step(milliseconds, buttons or [], frames)

    @server.tool(structured_output=False)
    def ohb_view(enhanced: bool = True) -> list:
        """Return a PNG of the paused game. Prefer the enhanced buffer when available."""
        with lock:
            g = current()
            w, h, source, data = g.image(enhanced)
            state = g.state()
        buf = BytesIO()
        Pixels.frombytes("RGB", (w, h), data).save(buf, format="PNG")
        label = f"Frame {state['frame']} at {state['virtual_us']} us, {source} {w}x{h}"
        return [label, Image(data=buf.getvalue(), format="png")]

    @server.tool()
    def ohb_stop() -> dict:
        """Stop only this server's game and discard its private runtime files."""
        nonlocal session
        with lock:
            if session is None:
                return {"stopped": False}
            session.close()
            session = None
            return {"stopped": True}

    try:
        server.run(transport="stdio")
    finally:
        ohb_stop()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True, help="Linux host built with HELLBENDER_AGENT=ON")
    parser.add_argument("--game", type=Path, required=True, help="Installed game directory")
    parser.add_argument("--ini", type=Path, help="Optional clean HELLBEND.INI")
    parser.add_argument("--span-drawer", choices=("native", "lifted"),
                        help="Compare 0x4A7C18 and include actual path counts in state")
    parser.add_argument("--span-replay", choices=("campaign", "flight"),
                        help="Run a fixed software comparison script with interactive input disabled")
    options = parser.parse_args()
    serve(options.host.resolve(strict=True), options.game.resolve(strict=True), options.ini,
          options.span_drawer, options.span_replay)
