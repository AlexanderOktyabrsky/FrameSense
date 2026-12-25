# FrameSense

**Geometry Dash 2.2081 · Geode 5.11.2 · Windows x64 · v0.10.10 beta**

[Инструкция на русском](README-RU.txt)

Record a section in Normal or Practice, replay it, then measure how far each jump can move before the run fails. FrameSense shifts one press and its release together while keeping the other inputs fixed. The resulting windows describe that specific route.

## Install

1. Install [Geode](https://geode-sdk.org/) and close Geometry Dash.
2. Place the built **framesense.recorder.geode** file in the game's **geode/mods** directory.
3. Launch the game and open FrameSense from the pause menu of a classic level.

## Try a short run

- Select **Record**, play a few jumps and choose **Stop & save**. Completing the level also saves a recording.
- Use **Replays** to load a shared FSR or compatible Mega Hack GDR2. Recordings live in **replays/FrameSense** inside the game directory.
- Check the FPS and Start Pos, then run **Playback** before **Analyze**. The counter, markers and audio cues show which jumps have the smallest windows.

Analysis resets practice checkpoints and adds attempts. Single-player jump input only. Start Pos analysis runs at 1×. Practice respawns may produce a route that cannot be replayed continuously. Repair hold changes the replay in memory. Reload the original to undo it.

Use automated runs for practice and identify them as replays when sharing.

## Build on Windows

Use Visual Studio 2022 with Desktop development with C++, CMake 3.25+, Geode CLI and the Geode SDK. Set GEODE_SDK to the SDK directory. In a developer shell run

    cmake -S . -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

For the three standalone tests without the SDK, add -DFRAMESENSE_TESTS_ONLY=ON to the configure command in a fresh build directory.

## Reporting problems

Include the mod version, game version, FPS, level revision, mode and steps to reproduce. Describe whether Playback already diverges before Analyze. Remove personal data from logs before posting.
