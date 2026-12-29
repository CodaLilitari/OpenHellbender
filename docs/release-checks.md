# Standalone release checks

These checks cover the [standalone game](standalone.md). Keep the checkout, build
directories and the private play folder separate. The [package](install.md) supplies
the engine and its licenses. Only the player supplies archives and movies.

## Before using game data

With the [Windows build tools](install.md#build-on-windows) available, use a new folder
outside the checkout. The [Windows workflow](../.github/workflows/installer.yml) runs the
same checks without a display, controller or game files.

```bat
Setup.cmd --build D:\Builds\ohb --package-only --define OHB_STANDALONE_TESTS=ON
ctest --test-dir D:\Builds\ohb --no-tests=error --output-on-failure
python -B tools/test_standalone_data.py D:\Builds\ohb\openhellbender.exe
python -B tools/test_package_windows.py D:\Builds\ohb\package
```

On Linux, use an external build folder with the [Linux dependencies](install.md#linux).
The launcher script builds the game target. Build the test target separately.

```sh
./setup.sh --build-dir ../ohb -- -DOHB_STANDALONE_TESTS=ON
cmake --build ../ohb --target test_standalone_host --parallel 1
ctest --test-dir ../ohb --no-tests=error --output-on-failure
python3 -B tools/test_standalone_data.py ../ohb/openhellbender
```

- [Host checks](../tools/test_standalone_host.c) use SDL's dummy video driver, two virtual
  controllers and a new save folder under the test executable. They check axes, triggers,
  taps, unplugging a pad, mouse and keyboard state, interrupted writes and save selection.
- [Data checks](../tools/test_standalone_data.py) make tiny archives and a two-frame silent
  movie. They check startup paths, bad inputs, audio duration and picture output.
- [Package checks](../tools/test_package_windows.py) verify the shipping file list,
  launcher and setup, split installations, damaged copies, rollback and preservation of user files.

Run the engine tests in a second, empty build directory. These include the menu, world,
flight, sound, film and network simulations.

```sh
cmake -S . -B ../engine-checks -G Ninja -DHELLBENDER_GEOMETRY_ONLY=ON -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build ../engine-checks --parallel 1
ctest --test-dir ../engine-checks --no-tests=error --output-on-failure
python3 -B tools/test_setup.py
```

## With a private game copy

1. Extract the portable ZIP to an empty folder. Start **Play OpenHellbender** and
   import the two archives and optional Story movies. Try a path with spaces and
   non-ASCII characters. Click **Play**, quit and reopen the launcher with no arguments.
   Also try the installer with a small install and the disc in separate folders.
2. Start a new game, skip the opening movies and take control. Open the throttle with
   `X`, switch on the headlight with `L`, pause and resume. Save with `F5`. Quit,
   update in place, then verify the saved file, settings, packs and game data are unchanged.
   Start another mission and use `F9`. Check the original world, headlight, difficulty
   and progress. Save again and verify **Continue** after a restart. Press a second key
   immediately after choosing Continue. The [event loop](../src/standalone/main.c)
   should finish loading the world before it accepts flight commands.
3. Check a mission checkpoint against a different title difficulty. Try naming a save after
   an existing one and cancel the replacement. In a disposable copy, damage the checksum
   of a quick save and verify that `F9` leaves the current flight intact.
   Put a [`.hel` of the original game](saves.md#from-the-original-game) into its `DATA` folder, go on from it with **Load game**, and
   save under a new name. The `.hel` should be unchanged and offered neither for saving over nor for deleting.
4. Check the default and remapped controls on physical hardware. Run windowed and
   full screen. Try changing focus, disconnecting a controller and losing the sound
   device. When focus returns, the solo flight should still be paused. Resume and check
   the changed binding again. Listen to speech over effects and the transition from
   briefing to flight.
5. Host an arena and a cooperative mission on an isolated test network. Join, leave and
   reconnect. Look for advancing settled steps and `0 times not the same` on the joining
   pilot. For the second join, have another pilot stay in flight. Compare checksums
   from the same settled step. See [multiplayer](multiplayer.md) for hosting and
   connecting. Repeat across two physical machines before claiming LAN coverage.
6. Copy a quick save between test profiles on Windows and Linux. Use the same data,
   fly on, save and move the new copy back. Verify mission, difficulty, headlight
   and advancing flight steps using the [save format](saves.md).

The [short playback test](../tools/test_own_playback.py) checks control input, audio,
frames, a private arena and preservation of earlier captures on error. It needs a Vulkan
device and keeps no recordings.

The [campaign runner](../tools/test_own_campaign.py) takes the program or launcher path
and then the game folder. It flies a private game with an autopilot and three wingmen.
Record the entire output, the data hashes and the build revision. Compare the per-mission
results as well as the last line. The baseline for the same data and settings since
[ships no longer stick to slopes](handoff.md#ships-that-stuck-to-slopes-29-december-2026) is
`23 wins in 822856 steps, last sum 96a15e90`. Any change to how the game plays or how
the pilots fly moves it. When it does, also fly each mission twelve times with the
[mission pilots](handoff.md#repeating-the-checks) (`test_bots`, with `0 4 60 3 0 1 12`, 20 minutes). None should
be left at `goes on` after the hour, and all together should get nowhere for no more than 0.3% of the time.

```sh
python3 -B tools/test_own_playback.py "../ohb/Play OpenHellbender.sh" "$GAME"
python3 -B tools/test_own_campaign.py "../ohb/Play OpenHellbender.sh" "$GAME"
cmake --build ../engine-checks --target test_flight test_keep test_campaign --parallel 1
../engine-checks/test_flight "$GAME/system/GAME.POD" "$GAME/system/STARTUP.POD" 45 1729
../engine-checks/test_keep "$GAME/system/GAME.POD" "$GAME/system/STARTUP.POD" 20 1729 0
../engine-checks/test_film "$GAME"/system/Story/*.SMK
../engine-checks/test_campaign "$GAME/system/GAME.POD" "$GAME/system/STARTUP.POD"
../engine-checks/test_campaign "$GAME/system/GAME.POD" "$GAME/system/STARTUP.POD" 1800 3
```

Set `$GAME` to a private folder containing `system`, or adjust those paths for your
layout. The [flight test](../tools/test_flight.c) runs seeded inputs through each world.
The [save test](../tools/test_keep.c) compares the resumed flight to the original step
by step. The [film test](../tools/test_film.c) reports frame and audio counts without
exporting recordings. The last two commands run the [objective test](../tools/test_campaign.c)
solo and with three pilots. That driver moves ships directly to their targets and
can restore their hulls. Use it to check mission completion and handoffs. Use the
launcher campaign above to check flying the route.

## Replaying the solo campaign

With recordings of solo wins, [verify_missions.py](agent.md#continue-the-campaign) flies them again
and fails at the first step that differs. No graphics device is needed. Run it on the final build of either system.

```sh
python3 -B tools/verify_missions.py --host ../ohb/openhellbender --game "$GAME" --campaign RUN.json
python3 -B tools/verify_missions.py --host ../ohb/openhellbender --game "$GAME" --recordings RUNS
```

The run of [29 December](handoff.md#the-whole-campaign-solo-29-december-2026) ends with hash `d2fdadbb99fdaa47`
at tick 154072 of mission 23 and takes about three minutes to replay, on `7750eb6` and before. Since
[ships no longer stick to slopes](handoff.md#ships-that-stuck-to-slopes-29-december-2026) it stops in mission 1, and a new
one has yet to be flown. A change to how the game plays, meant or not, shows here first.

## Joining a game in progress

On Linux, the [late join test](../tools/test_own_join.py) starts a timed cooperative
host and joins it twice as the same pilot. Each three-second visit must record 90
frames and 144,000 stereo sample frames and reach a later settled checksum. It uses
two instances of the standalone game. The test refuses to run if it sees any network
interface besides loopback.

Where unprivileged user and network namespaces are available, run this from the
checkout with a writable temporary folder outside it.

```sh
unshare --user --map-root-user --net sh -ec '
  ip link set lo up
  exec python3 -B tools/test_own_join.py "$1" "$2"
' test "../ohb/Play OpenHellbender.sh" "$GAME"
```

If private namespaces are unavailable, use the manual two-machine check above.

Keep the private data, saves, captures and path-specific logs out of the package.
Check the ZIP against its file list and verify that the installer embeds that same ZIP.
A passing automated run still leaves the physical and subjective checks above.
