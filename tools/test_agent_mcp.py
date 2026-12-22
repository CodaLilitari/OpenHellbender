"""The MCP server from a client's side: its answers and errors, the controls, the
pictures, and a restart that repeats. Linux and Windows; --sdk also has the
official Python SDK's client talk to it (pip install "mcp>=1.30,<2")."""
import argparse
import asyncio
from pathlib import Path
import sys

if __package__:
    from .mcp_client import Client, ToolError
else:
    from mcp_client import Client, ToolError

TOOLS = {"ohb_start", "ohb_step", "ohb_state", "ohb_view", "ohb_things", "ohb_mission", "ohb_read", "ohb_log", "ohb_stop"}


def refused(client, tool, **arguments):
    try:
        client.call(tool, **arguments)
    except ToolError as why:
        assert str(why)
        return
    raise AssertionError(f"{tool} accepted {arguments}")


def exercise(options, arguments):
    with Client(*arguments) as client:
        assert client.info["serverInfo"]["name"] == "openhellbender" and client.info["protocolVersion"] == "2025-11-25"
        assert client.info["instructions"]
        tools = {t["name"]: t for t in client.request("tools/list")["tools"]}
        assert tools.keys() == TOOLS and all(t["inputSchema"]["type"] == "object" for t in tools.values())
        for method, code in (("no/such", -32601),):
            assert client.receive(client.send(method))["error"]["code"] == code
        assert client.receive(client.start_call("ohb_nothing"))["error"]["code"] == -32602
        client.write(b"not json")
        assert client.receive(None)["error"]["code"] == -32700

        refused(client, "ohb_state")
        refused(client, "ohb_start", mode="invalid")
        initial = client.call("ohb_start", mode=options.mode)
        refused(client, "ohb_start")
        assert initial["frame"] > 0 and initial["in_flight"] and "fire" in initial["buttons"]
        assert (options.mode == "software") == ("drawn_by" not in initial)
        paused = client.call("ohb_state")
        assert paused.items() <= initial.items()
        label, (w, h, rgb) = client.call("ohb_view")
        assert (w, h) == {"software": (640, 480), "d3d": (960, 720), "wide": (960, 540)}[options.mode] and len(set(rgb)) > 8
        assert label.startswith(f"Frame {initial['frame']} at {initial['virtual_us']} us, ")
        _, (cw, ch, part) = client.call("ohb_view", crop=[100, 60, 50, 20])
        assert (cw, ch) == (50, 20) and part[:150] == rgb[3 * (w * 60 + 100):][:150]
        assert client.call("ohb_view", width=320)[1][:2] == (320, h * 320 // w)
        assert client.call("ohb_view", enhanced=False)[1][:2] == (640, 480)
        for bad in ({"milliseconds": 0}, {"milliseconds": "many"}, {"buttons": ["unknown"]}, {"buttons": ["fire", "fire"]},
                    {"buttons": ["fire"], "tap": ["fire"]}, {"turn": 1.5}, {"click": [1]}, {"text": "no-dash"}, {"speed": 3}):
            refused(client, "ohb_step", **bad)
        refused(client, "ohb_read", address="0x10")
        refused(client, "ohb_read")
        assert client.call("ohb_state") == paused
        assert client.call("ohb_read", address="0x611C18")["signed"] == [paused["level_index"]]
        assert client.call("ohb_mission")["objectives"][1]["index"] == paused["objective"]["index"]
        near = client.call("ohb_things", nearest=5, flying=True)["things"]
        assert len(near) == 5 and all(t["flies"] for t in near)
        coast = client.call("ohb_step", milliseconds=1000)
        assert client.call("ohb_log", lines=3).count("\n") == 2
        assert client.call("ohb_stop")["stopped"]

        assert client.call("ohb_start", mode=options.mode) == initial                # the same game to the bit
        step = client.start_call("ohb_step", milliseconds=1000, buttons=["accelerate"], turn=0.5, view=True)
        assert client.request("ping") == {} and step not in client.answers           # answered while the game still flies
        turn, label, (w, h, rgb) = client.finish_call(step)
        assert turn["held"] == ["accelerate"] and coast["picture_hash"] != turn["picture_hash"]
        assert turn["ship"]["speed"] > coast["ship"]["speed"] == 0 and turn["ship"]["heading"] != coast["ship"]["heading"]
        assert label.startswith(f"Frame {turn['frame']} ") and len(rgb) == 3 * w * h
        single = client.call("ohb_step", milliseconds=1000, frames=1, buttons=["accelerate"])
        assert single["advanced_frames"] == 1
        assert not client.call("ohb_step")["held"]
        assert client.call("ohb_stop")["stopped"] and not client.call("ohb_stop")["stopped"]
        refused(client, "ohb_state")
        client.call("ohb_start", mode="software", start="demo")                      # a client that just goes away
        assert client.close() == 0
        print(options.mode, "MCP passed", initial["frame"], coast["picture_hash"], turn["picture_hash"], flush=True)


async def official(options, arguments):
    from mcp import ClientSession, StdioServerParameters
    from mcp.client.stdio import stdio_client

    params = StdioServerParameters(command=sys.executable,
                                   args=["-B", str(Path(__file__).with_name("ohb_mcp.py")), *map(str, arguments)])
    async with stdio_client(params) as (reader, writer), ClientSession(reader, writer) as client:
        hello = await client.initialize()
        assert {t.name for t in (await client.list_tools()).tools} == TOOLS
        for tool, arguments, wrong in (("ohb_state", {}, True), ("ohb_start", {"mode": options.mode}, False),
                                       ("ohb_step", {"buttons": ["accelerate"], "view": True}, False), ("ohb_stop", {}, False)):
            reply = await client.call_tool(tool, arguments)
            assert bool(reply.isError) == wrong, reply
            if "view" in arguments:
                assert [block.type for block in reply.content] == ["text", "text", "image"]
        print(options.mode, "official SDK client passed, protocol", hello.protocolVersion, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", type=Path)
    parser.add_argument("--game", type=Path)
    parser.add_argument("--ini", type=Path)
    parser.add_argument("--gpu", action="store_true", help="let the graphics card draw")
    parser.add_argument("--mode", choices=("software", "d3d", "wide"), default="software")
    parser.add_argument("--sdk", action="store_true", help="also with the official SDK's client")
    options = parser.parse_args()
    given = [x for name in ("host", "game", "ini") if (value := getattr(options, name)) for x in (f"--{name}", value)]
    given += [] if options.gpu else ["--no-gpu"]
    exercise(options, given)
    if options.sdk:
        asyncio.run(official(options, given))
