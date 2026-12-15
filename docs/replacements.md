# Replaced functions

Phase 2 of the [roadmap](roadmap.md) replaces the game's functions one at a time with readable C, inside the running game. This file is the ledger the roadmap asks for: every replacement, with its address and how it was checked.

## How a replacement goes in

The recomp already builds every function of `HELLBEND.EXE` from lifted C, so no hook DLL is needed: a replacement takes the lifted function's place in the build. How it takes that place (the lifter leaving the function out, or the link preferring ours), and the trace recorder that checks a replacement against the unmodified game, are the first work of Phase 2.

## Replacements

None yet.

| Address | Name | Replacement | Checked by |
| --- | --- | --- | --- |
