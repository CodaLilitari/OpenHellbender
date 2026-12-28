"""Pack this checkout's MCP server for the Claude app: double-click the .mcpb it
writes and press Install (docs/agent.md).

The bundle holds no program and no game: it starts tools/ohb_mcp.py here, so an
update of this folder is an update of the server."""
import argparse
import json
from pathlib import Path
import zipfile

if __package__:
    from .ohb_mcp import ROOT, TOOLS, VERSION, StandaloneTools, load_examples
else:
    from ohb_mcp import ROOT, TOOLS, VERSION, StandaloneTools, load_examples

NAME = "OpenHellbender for Claude.mcpb"
START = '''\
"""Starts the MCP server of the OpenHellbender folder that is its first argument."""
import os
import runpy
import sys

folder = sys.argv.pop(1)
server = os.path.join(folder, "tools", "ohb_mcp.py")
if not os.path.isfile(server):
    sys.exit(f"There is no tools/ohb_mcp.py in {folder}: choose the OpenHellbender folder in this extension's settings")
sys.path.insert(0, os.path.dirname(server))
sys.argv[0] = server
runpy.run_path(server, run_name="__main__")
'''


def manifest(folder, engine="recompiled", host=None, game=None, gpu=True, recordings=()):
    standalone = engine == "standalone"
    if recordings and not standalone:
        raise ValueError("--recording needs --engine standalone")
    tools = StandaloneTools(argparse.Namespace(gpu=gpu), load_examples(recordings)).catalog if standalone else TOOLS
    args = ["-B", "${__dirname}/start.py", "${user_config.folder}", "--engine", engine]
    if host:
        args.extend(("--host", str(host.resolve())))
    if game:
        args.extend(("--game", str(game.resolve())))
    for name, path in recordings:
        args.extend(("--recording", name, str(Path(path).resolve())))
    if not gpu:
        args.append("--no-gpu")
    return {
        "manifest_version": "0.3",
        "name": "openhellbender-standalone" if standalone else "openhellbender",
        "display_name": "OpenHellbender Standalone" if standalone else "OpenHellbender",
        "version": VERSION,
        "description": "Fly Hellbender (1996) step by step in a private, hidden game.",
        "long_description": ("Start a private campaign mission using the standalone engine and local archives. "
                             "Fly, inspect the mission, save checkpoints in memory, and replay the inputs. "
                             "The player's settings and saves are left alone." if standalone else
                            "Starts the 64-bit OpenHellbender built in your folder, hidden and muted, on a copy of the game that "
                            "is thrown away afterwards. Claude flies it with the stick, the throttle and the weapons, reads the "
                            "ship, the mission and what is around, and looks at the picture. Your own game, its settings and "
                            "its saves are never touched."),
        "author": {"name": "Coda Lilitari", "url": "https://github.com/CodaLilitari"},
        "repository": {"type": "git", "url": "https://github.com/CodaLilitari/OpenHellbender"},
        "documentation": "https://github.com/CodaLilitari/OpenHellbender/blob/main/docs/agent.md",
        "license": "Apache-2.0",
        "keywords": ["hellbender", "game", engine],
        "server": {
            "type": "python",
            "entry_point": "start.py",
            "mcp_config": {
                "command": "python3", "args": args,
                "platform_overrides": {"win32": {"command": "py", "args": ["-3", *args]}}}},
        "tools": [{"name": t["name"], "description": t["description"]} for t in tools.values()],
        "compatibility": {"platforms": ["win32", "linux"]},
        "user_config": {"folder": {
            "type": "directory", "title": "OpenHellbender folder", "required": True, "default": str(folder),
            "description": "The folder you set up OpenHellbender in, with its 64-bit program built."}}}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--folder", type=Path, default=ROOT, help="the OpenHellbender folder it starts (default: this one)")
    parser.add_argument("--engine", choices=("standalone", "recompiled"), default="recompiled")
    parser.add_argument("--host", type=Path, help="include a local engine executable path in this bundle")
    parser.add_argument("--game", type=Path, help="include a local game directory path in this bundle")
    parser.add_argument("--recording", nargs=2, metavar=("NAME", "FILE"), action="append", default=[],
                        help="include a local path for a named standalone recording (repeatable)")
    parser.add_argument("--no-gpu", action="store_true", help="state only for standalone or CPU rendering for recompiled")
    parser.add_argument("--out", type=Path, help="output filename")
    options = parser.parse_args()
    name = "OpenHellbender Standalone for Claude.mcpb" if options.engine == "standalone" else NAME
    # Keep new standalone bundles beside the checkout. The recompiled
    # Windows setup expects its bundle in the same directory as before.
    folder = options.folder.resolve()
    out = options.out or (folder.parent if options.engine == "standalone" else folder) / name
    try:
        config = manifest(folder, options.engine, options.host, options.game, not options.no_gpu, options.recording)
    except (ValueError, OSError) as error:
        parser.error(str(error))
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as bundle:
        for name, text in (("manifest.json", json.dumps(config, indent=2)), ("start.py", START)):
            bundle.writestr(zipfile.ZipInfo(name, (1996, 8, 31, 0, 0, 0)), text)
    print(out)


if __name__ == "__main__":
    main()
