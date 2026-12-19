"""Exercise the MCP transport, real game input, capture and deterministic restart."""
import argparse
import asyncio
import base64
from io import BytesIO
import json
from pathlib import Path
import sys


async def exercise(options):
    from mcp import ClientSession, StdioServerParameters
    from mcp.client.stdio import stdio_client
    from PIL import Image

    args = ["-B", str(Path(__file__).with_name("ohb_mcp.py")), "--host", str(options.host),
            "--game", str(options.game)]
    if options.ini:
        args.extend(("--ini", str(options.ini)))
    params = StdioServerParameters(command=sys.executable, args=args)
    async with stdio_client(params) as (reader, writer), ClientSession(reader, writer) as client:
        await client.initialize()
        tools = {t.name for t in (await client.list_tools()).tools}
        assert tools == {"ohb_start", "ohb_state", "ohb_step", "ohb_view", "ohb_stop"}

        async def call(tool, error=False, **kw):
            reply = await client.call_tool(tool, kw)
            assert bool(reply.isError) == error, (tool, reply.content[0].type,
                                                  getattr(reply.content[0], "text", "")[:300])
            if error:
                return
            if tool == "ohb_view":
                label, image = reply.content
                assert image.type == "image" and image.mimeType == "image/png"
                with Image.open(BytesIO(base64.b64decode(image.data, validate=True))) as picture:
                    picture.load()
                    assert picture.format == "PNG" and picture.mode == "RGB"
                    assert any(a != b for a, b in picture.getextrema())
                    print(label.text, flush=True)
                    return picture.size
            return reply.structuredContent or json.loads(reply.content[0].text)

        await call("ohb_state", error=True)
        await call("ohb_start", error=True, mode="invalid")
        await call("ohb_start", mode=options.mode)
        await call("ohb_start", error=True)
        initial = await call("ohb_state")
        assert initial["frame"] > 0
        size = await call("ohb_view")
        if options.mode == "wide":
            assert size == (960, 540)
        await call("ohb_step", error=True, milliseconds=0)
        await call("ohb_step", error=True, buttons=["unknown"])
        await call("ohb_step", error=True, buttons=["fire", "fire"])
        assert await call("ohb_state") == initial
        coast = await call("ohb_step", milliseconds=1000)
        assert (await call("ohb_stop"))["stopped"]

        await call("ohb_start", mode=options.mode)
        assert await call("ohb_state") == initial
        held = ["right", "accelerate"]
        turn = await call("ohb_step", milliseconds=1000, buttons=held)
        assert turn["held"] == held and coast["picture_hash"] != turn["picture_hash"]
        assert coast["turn_a"] != turn["turn_a"]
        assert turn["speed_word"] == turn["material_index"]
        single = await call("ohb_step", milliseconds=1000, frames=1, buttons=held)
        assert single["advanced_frames"] == 1
        released = await call("ohb_step")
        assert not released["held"]
        await call("ohb_view", enhanced=False)
        assert (await call("ohb_stop"))["stopped"]
        assert not (await call("ohb_stop"))["stopped"]
        await call("ohb_state", error=True)
        print(options.mode, "MCP passed", initial["frame"], coast["picture_hash"],
              turn["picture_hash"], coast["material_index"], turn["material_index"], flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path, required=True)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--ini", type=Path)
    parser.add_argument("--mode", choices=("software", "d3d", "wide"), default="software")
    asyncio.run(exercise(parser.parse_args()))
