# Texture and sound packs

With PINBALL.DAT, select **Options → Table Theme → Textures and Sounds → Pulse**. Pulse changes all seven bumpers, adds a PNG starburst on bumper five and plays a synthesized chime for the shared bumper hit cue. Choose **Original** to restore the default sprites and sounds. Color presets work independently. Choose **Classic** to see the pack's own colors.

Enlarge the window to see Pulse's 4× flippers. With Pulse active, open **Options → Table Theme → Ball Skin** to preview Aurora, Ember, Ion, Nova and Solar. Choose **Table default** to use the current pack's ball frames. The game remembers the skin by name and uses the table default when that name is unavailable.

## Neon Overdrive

Select **Theme > Neon Overdrive** from the start screen with the Windows table. This loads the Neon folder, a cyan and magenta palette, a seven-segment score display, 4× coils and flippers, a Flux ball and six sounds. Enable **Audio > Music** to hear Night Run. Music starts with play. Switching away restores the previous pack if available. Choose **Options > Table Theme > Ball Skin > Table default** to disable Flux. Full Tilt uses the color preview only.

The optional manifest field `"music": "night-run.wav"` selects a looping WAV in the pack folder. The 8 MiB file limit applies. Keep the loop seamless. Music uses its own volume setting and follows the game's pause and resume behavior. A pack without music uses the table soundtrack. Pulse and Neon include generated media.json caches in Windows builds.

The Neon artwork and audio are original CC0 assets. To regenerate them from the source tree run `python Doc/Neon.py` with NumPy and Pillow installed. The script replaces the generated files in Themes/Neon. Rebuild the executable and regenerate the cache after changing media.

## Table effects

Open **Options → Table Effects** to toggle trails, bumper sparks, lighting, floating scores and screen shake. Shake starts off. Reduced motion suppresses trails, bursts, moving scores and shake while preserving the individual settings. High contrast temporarily replaces the selected skin with a yellow ball outlined in black and white. These settings also work with the original textures.

## Create a pack

Create a folder beside Pulse under the executable's Themes directory. Its name becomes the saved pack ID. Save a UTF-8 theme.json and the referenced media directly in that folder. Select **Reload packs**, then select the pack. After edits, **Reload packs** refreshes the active pack. The game saves the selection on normal exit.

This example uses five files from [Pulse](../Themes/Pulse/theme.json).

    {
      "version": 1,
      "name": "Starburst",
      "author": "Pulse contributors",
      "license": "CC0-1.0",
      "dataSets": ["PINBALL.DAT"],
      "textures": {
        "a_bump5": ["halo-20x20-0.bmp", "starburst.png"]
      },
      "ballSkins": {
        "Ion": "ion.png",
        "Solar": "solar.png"
      },
      "sounds": {
        "SOUND12.WAV": "pulse-hit.wav"
      }
    }

Supply your own name, author and license. Use uppercase data filenames in dataSets. Include at least one replacement in textures, ballSkins or sounds. The manifest limit is 64 KiB and each media file can be up to 8 MiB. Use plain filenames without directory separators.

### Images

Each textures key names a depth-mapped sprite group. The array follows the table's visual state order, starting at zero. Use null to skip a frame or stop the array after the last replacement.

Use BMP or PNG at 1×, 2×, 3× or 4× the frame dimensions for the active resolution. Use the same multiplier on both axes. You can mix scales in a pack. The limit is 4096 pixels per side and 128 MiB of decoded sprite data per pack.

The Windows table uses a_flip1 for the left flipper and a_flip2 for the right. Each has eight frames. Their native dimensions in order are 43×36, 46×30, 49×23, 50×16, 50×16, 49×23, 47×29 and 43×35. A 4× replacement for the first frame is 172×144.

At native size, the renderer averages each block of samples. At larger sizes, it draws the high-resolution artwork at the display scale, masked by the sprite that won each depth test.

PNG alpha blends custom artwork over the original pixels. Fully transparent pixels reveal the original artwork. The table's own transparency mask, depth maps and collision geometry stay in effect.

The Windows table's seven a_bump groups each have four pairs of idle and hit frames. Sizes vary by state. See the [table dump](.dat%20dump.txt) or the in-game sprite viewer.

### Ball skins

Each ballSkins entry maps a menu label to one square PNG or BMP, 8 through 256 pixels per side. Use up to 32 skins per pack. A 64×64 PNG with a centered sphere works well. The renderer fits it to the projected ball size and uses the existing depth and silhouette. Alpha reveals the underlying ball. The collision radius stays the same.

For frame-specific artwork, use the ball group in textures. The Windows table has seven square frames from 9×9 through 15×15. Choose **Table default** to see these frames. Full Tilt tables can use ball0, ball1 or ball2 according to resolution.

### Audio

Each sounds key is an original table WAV filename, matched without regard to case. Its value names a replacement WAV in the pack. Use PCM WAV for compatibility. A shared cue changes everywhere the table uses it. The game keeps the original timer duration and applies the normal volume and stereo controls. With audio disabled the graphics still work.

### Troubleshooting

An invalid saved pack falls back to Original at startup. A failed live selection or reload keeps the current sprites and sounds. Reopen the pack menu to see the error.

On Windows, some installations can read the manifest but receive access denied when opening individual media files. The build creates a portable media.json cache for Pulse. Loose media takes priority. If file access is denied, the game can read the matching cached bytes. Keep the media files in place. Missing, resized or newer files require a fresh cache.

For a custom pack, run this from the repository root after adding or editing media. Use lowercase .png, .bmp and .wav extensions and simple filenames for the cache generator.

    cmake -DPACK=bin/Release/Themes/MyPack -P CMakeModules/PackMedia.cmake

### Rendering

GroupData pairs each bitmap with its depth map by resolution. After pb initializes the table and expands the palette, the loader validates the pack before updating the existing pixel buffers. The renderer redraws affected sprites on the next update.
