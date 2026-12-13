# Development checklist

The first playable milestone is a Windows x64 build that can switch between Classic and an original Neon Overdrive theme. The proposed 3.0 release adds modes, customization and local progression.

## 1. Establish a baseline

- [x] Fork the repository and connect the local checkout to the fork and upstream.
- [x] Smoke-test the published Windows x64 build with locally supplied data.
- [x] Build the Windows x64 baseline from source and record [versions and build steps](Doc/Windows-build.md).
- [x] Keep the source build in bin/Release and verify it starts with local game data alongside the executable.
- [x] Compile and launch the Windows x64 game with local data from a clean checkout.
- [x] Verify Pulse loads in both Windows builds using a packaged media cache when loose BMP reads fail.
- [ ] Check launch, flippers, scoring, drain, pause, audio and score persistence. Record frame times at 1080p and 4K for comparison.

## 2. Make one theme playable

- [x] Trace how pb.cpp, GroupData.cpp and render.cpp associate bitmaps, depth maps and collision geometry.
- [x] Define [theme.json v1](Doc/Texture-packs.md) with name, author, license, compatible data sets and sprite overrides.
- [x] Load the Pulse sample for all seven Windows bumpers and verify live texture restoration.
- [x] Extend the manifest with optional WAV overrides and verify original cue timing and restoration.
- [x] Support PNG and BMP frames in the same pack, including alpha blending.
- [x] Pair a PNG starburst with a synthesized bumper hit in Pulse.
- [ ] Check sprite alignment, depth and collision timing at each supported resolution.
- [x] Add a live Table Theme picker under Options with persisted selection and Classic fallback.
- [x] Verify Neon Overdrive and Deep Space color previews and a lossless return to Classic on a test texture.
- [x] Handle missing files, invalid dimensions and incompatible packs with a clear message and a working fallback. Reject paths outside the theme folder.
- [x] Complete Neon Overdrive with original artwork, lighting, scoreboard, sound effects and music.
- [ ] Play a full game in each theme, restart and verify the selection persists. Check that switching themes preserves scores and controls.

## 3. Finish the 3.0 presentation

- [ ] Support sharp 1080p, 1440p and 4K output. Check ultrawide layouts for stretching and clipping.
- [x] Add optional glow, sparks, trails and screen shake. Include reduced motion and a high-contrast ball.
- [x] Show floating bumper scores using the points awarded after multipliers.
- [x] Support 1× through 4× custom sprite artwork with native-size filtering and depth masking.
- [x] Add original 4× artwork for all eight frames on both Pulse flippers.
- [x] Add five selectable ball skins with previews and saved selection. Verify all seven perspective sizes and occlusion.
- [x] Build a main menu with keyboard and controller navigation, remappable inputs and independent audio levels.
- [x] Compare offscreen rendering times with trails, glow and sparks on and off.
- [ ] Check input response and presented frame times during live play.

### Neon and menu checks

Windows x64 with PINBALL.DAT loaded 56 bumper frames, 16 flipper frames, Flux, the new score display, six WAV overrides and a 32-second Night Run loop. SDL_mixer switched from WAV to MIDI and back with a score of 987654 unchanged. An SDL virtual controller exercised left stick, D-pad, A, B, Start and Back through the event loop. Separate input checks covered keyboard navigation, rebinding and the two mixer levels. Hardware controller feel and speaker playback remain manual checks.

### Rendering check

Pulse on Windows x64 with SDL Direct3D, a moving ball and repeated bumper hits. Each run sampled 72 offscreen frames after 12 warm-up frames. Measurements include the playfield redraw and a one-pixel GPU readback. The display, menus, score popups and input latency are outside this measurement.

| Output | Median off | Median on | 95th percentile on |
| --- | ---: | ---: | ---: |
| 1920×1080 | 3.74 ms | 3.93 ms | 5.47 ms |
| 2560×1440 | 6.14 ms | 6.50 ms | 7.96 ms |
| 3840×2160 | 12.33 ms | 12.38 ms | 14.47 ms |

## 4. Add modes and progression

- [x] Keep Classic as the scoring reference. Isolate mode rules from rendering and give each competitive mode its own local leaderboard.
- [x] Add Endless with automatic replacement balls and session statistics.
- [x] Add five-minute Time Attack. Test pause, timeout and scoring at the buzzer.
- [x] Prototype Multiball Madness. Test simultaneous drains, replacement balls and game-over handling.
- [x] Store lifetime stats and personal bests locally. Test migration from existing saves and recovery after interrupted writes.
- [x] Define 25 achievements and verify each unlocks once. Add cosmetic rewards and a progress screen.

### Local records

**Game > Lifetime stats** counts finished, unflagged games on this device. Classic multiplayer contributes one game and the highest player score. The game imports existing best scores without guessing older play times or game counts. Two checksummed career files alternate in the preferences folder. The Windows test imported existing Classic and Endless scores, reloaded all four modes, truncated the newest file and verified fallback to the previous generation. The next completed game saved and reloaded successfully.

**Game > Achievements and rewards** shows 25 goals based on completed games, time, drains and best scores. Every five goals unlocks a palette for ball glow, trails and bumper sparks. Pick **Theme colors** to restore the original accents. A synthetic progression check completed 101 games, recalculated goals twice per checkpoint and reloaded from disk. All 25 counted once and each palette became available at the intended threshold.

### Playing the new modes

Choose **Game > Start mode**. F2 restarts the selected mode. A fresh launch starts in Classic. Each new mode uses one player and keeps its own top five under **Game > Mode scores**. Restarting abandons a run. Runs flagged for cheats are unranked.

- **Endless** replaces drained balls. Use **Game > Finish Endless** to record a score. The menu bar shows elapsed time, drains and points.
- **Time Attack** starts at the first ball feed. Drains cost time and pausing stops the clock. Play freezes at 0:00.
- **Multiball Madness** starts with three waves. Launch the first ball of each wave to trigger two staggered automatic launches while the lane is clear. Table saves and extra balls still apply.

Windows x64 regression check with the original table and Pulse, using simulated 8 ms frames. Forced six drains with ball saves disabled, checked a score above one billion and excluded a flagged run. Pausing left the clock unchanged. A 100 ms update with 8 ms remaining advanced only 8 ms and preserved the final score. Each multiball wave reached three balls before simultaneous drains. The third drain sequence ended play. Verified the three score keys on disk and a return to Classic with three balls. Full Tilt and extended live sessions still need testing.

## 5. Prepare a release

- [x] Test a fresh install and an upgrade on Windows x64, including missing data and a damaged theme pack.
- [ ] Check licenses and credits for all bundled assets. Keep original commercial game files local and out of Git and release archives.
- [ ] Document setup, controls, theme creation and known limitations. Package the build and verify it on a clean machine.

### Windows staging check

Tested a separate x64 build directory on the development PC with empty settings and an existing profile. Missing data produced the expected dialog and exit code 1. Pulse loaded with the existing volume setting, a truncated theme.json fell back to original graphics, and the repaired pack loaded when selected. The [staging script](Doc/Stage-Windows.ps1) rebuilds the media cache from tracked Pulse files. The extracted ZIP launched using local table data in a separate working directory. A clean machine and license review remain open.

## Later milestones

- [ ] Expand the Deep Space color preview into a full pack and validate the theme format with Deep Space and Synthwave 1985, then evaluate Steampunk, Dark Matter, Arcade Legends, Ocean Depths, Medieval Siege and seasonal packs.
- [ ] Prototype Survival, Practice, Chaos modifiers, daily challenges and a mission campaign.
- [ ] Design a data format for original tables. Test a small Event Horizon layout with a gravity well before building a full table.
- [ ] Build a visual editor for ramps, bumpers, lights and mission triggers with an in-editor playtest.
- [ ] Explore local tournaments, replay validation, online leaderboards and multiplayer.
