# Texture packs

Use **Options → Table Theme → Textures → Pulse** to try the included pack with PINBALL.DAT. **Original** restores the table sprites. The color choices in the parent menu apply independently, so choose **Classic** to see a pack's own colors. The game saves both settings on normal exit.

## Create a pack

Make a new folder beside Pulse in the executable's Themes directory. The folder name is the saved pack ID. Give it a unique name because a rebuild can replace files in Pulse. Save a UTF-8 theme.json in that folder alongside the BMP files. Choose **Reload packs**, then select the pack. Reload also refreshes the active pack after edits.

This example replaces the first idle and hit frames of the first bumper. The two files are in [Pulse](../Themes/Pulse/theme.json).

    {
      "version": 1,
      "name": "First bumper",
      "author": "Pulse contributors",
      "license": "CC0-1.0",
      "dataSets": ["PINBALL.DAT"],
      "textures": {
        "a_bump1": ["halo-25x26-0.bmp", "halo-25x24-0-flash.bmp"]
      }
    }

- Use a version 1 manifest up to 64 KiB. Supply a name, author and license for your own work. Use uppercase data filenames in dataSets.
- Each key in textures identifies a named, depth-mapped sprite group. The array follows the table's visual state order, starting at zero. Use null to skip a frame or stop the array after the last frame you want to replace. Include at least one replacement.
- Use uncompressed, bottom-up 24-bit Windows BMPs with a 40-byte information header. Each image must match the frame's dimensions at the active resolution. Put files directly in the pack folder. Subdirectories and external paths are rejected.
- The Windows table's seven a_bump groups each contain four pairs of idle and hit frames. Dimensions vary across states. See the [table dump](.dat%20dump.txt) or the in-game sprite viewer for group names and sizes.
- A failed selection keeps the current textures. An invalid saved pack falls back to Original at startup or reload. Reopen the Textures menu to see errors.

## Rendering

GroupData pairs each bitmap with its depth map by resolution. After pb initializes the table and expands the palette, the loader validates the requested frames and updates their existing pixel buffers. The renderer redraws affected sprites on the next update. Transparent pixels and alpha come from the table. Collision geometry and depth maps stay attached to their original components.
