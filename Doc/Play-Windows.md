# Windows x64 playtest

Extract the ZIP to a new writable folder. Copy your own Windows table files (PINBALL.DAT, FONT.DAT, MID and WAV files) alongside SpaceCadetPinball.exe and start it. Keep the Themes folder intact. The ZIP contains the Pulse and Neon Overdrive packs and excludes commercial game data.

Choose **Theme** and press Right to switch from Classic to Neon Overdrive. Open **Audio** and turn on **Music** to hear the new soundtrack. Press **Play**. The current music preference is preserved.

Use the arrows, D-pad or left stick to move and adjust settings. Enter or A selects. Esc or B goes back. During play press Esc or the controller Back button to reopen the menu. In **Controls**, choose an action and press a key or controller button. Esc or Back cancels rebinding. Reusing another gameplay button swaps the two bindings. Advanced mappings remain available in the in-game options.

| Action | Keyboard | Controller |
| --- | --- | --- |
| Launch | Hold and release Space | A |
| Left and right flippers | Z and / | Left and right shoulder |
| Nudge | X, period, Up | D-pad left, right, up |
| Pause | F3 | Start |
| Restart mode | F2 | Assign in controls |

Use **Game > Start mode** for Classic, Endless, Time Attack and Multiball Madness. Use **Game > Finish Endless** before leaving an Endless run, or open the main menu and press F or controller X. See **Game > Achievements and rewards** for earned colors. [Mode rules and test notes](ROADMAP.md) describe the scoring and save format.

Choose **Options > Table Effects** for trails, sparks, lighting, scores and reduced motion. Choose **Options > Table Theme > Textures and Sounds > Pulse** for the custom sprites and sound. See the [pack guide](Doc/Texture-packs.md) for custom artwork.

## Playtest limits

Settings and records are shared with existing installs in %APPDATA%/SpaceCadetPinball. Back up that folder to keep a separate snapshot. A damaged pack can revert to the table defaults. Restore the pack including media.json and select it again. The new modes have been tested with the Windows table. Full Tilt, live input latency and a clean-machine install still need testing. This local playtest build awaits a third-party license review before public distribution.
