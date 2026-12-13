# Texture and sound packs

With PINBALL.DAT, select **Options → Table Theme → Textures and Sounds → Pulse**. Pulse changes all seven bumpers, adds a PNG starburst on bumper five and plays a synthesized chime for the shared bumper hit cue. Choose **Original** to restore the default sprites and sounds. Color presets work independently. Choose **Classic** to see the pack's own colors.

## Create a pack

Create a folder beside Pulse under the executable's Themes directory. Its name becomes the saved pack ID. Save a UTF-8 theme.json and the referenced media directly in that folder. Select **Reload packs**, then select the pack. After edits, **Reload packs** refreshes the active pack. The game saves the selection on normal exit.

This example uses three files from [Pulse](../Themes/Pulse/theme.json).

    {
      "version": 1,
      "name": "Starburst",
      "author": "Pulse contributors",
      "license": "CC0-1.0",
      "dataSets": ["PINBALL.DAT"],
      "textures": {
        "a_bump5": ["halo-20x20-0.bmp", "starburst.png"]
      },
      "sounds": {
        "SOUND12.WAV": "pulse-hit.wav"
      }
    }

Supply your own name, author and license. Use uppercase data filenames in dataSets. Include textures, sounds or both. The manifest limit is 64 KiB and each media file can be up to 8 MiB. Use plain filenames without directory separators.

### Images

Each textures key names a depth-mapped sprite group. The array follows the table's visual state order, starting at zero. Use null to skip a frame or stop the array after the last replacement.

Use BMP or PNG at the exact dimensions of the active resolution. PNG alpha blends custom artwork over the original pixels. Fully transparent pixels reveal the original artwork. The table's own transparency mask, depth maps and collision geometry stay in effect.

The Windows table's seven a_bump groups each have four pairs of idle and hit frames. Sizes vary by state. See the [table dump](.dat%20dump.txt) or the in-game sprite viewer.

### Audio

Each sounds key is an original table WAV filename, matched without regard to case. Its value names a replacement WAV in the pack. Use PCM WAV for compatibility. A shared cue changes everywhere the table uses it. The game keeps the original timer duration and applies the normal volume and stereo controls. With audio disabled the graphics still work.

### Troubleshooting

An invalid saved pack falls back to Original at startup. A failed live selection or reload keeps the current sprites and sounds. Reopen the pack menu to see the error.

On Windows, some installations can read the manifest but receive access denied when opening individual media files. The build creates a portable media.json cache for Pulse. Loose media takes priority. If file access is denied, the game can read the matching cached bytes. Keep the media files in place. Missing, resized or newer files require a fresh cache.

For a custom pack, run this from the repository root after adding or editing media. Use lowercase .png, .bmp and .wav extensions and simple filenames for the cache generator.

    cmake -DPACK=bin/Release/Themes/MyPack -P CMakeModules/PackMedia.cmake

### Rendering

GroupData pairs each bitmap with its depth map by resolution. After pb initializes the table and expands the palette, the loader validates the pack before updating the existing pixel buffers. The renderer redraws affected sprites on the next update.
