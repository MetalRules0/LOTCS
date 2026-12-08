MAPS
====

Every *.lotcsmap file in this folder is listed in the game's "Maps" menu.
build.sh / build.bat copy this folder to bin\maps, which is where LOTCS.EXE
looks for maps (next to the EXE).

Create and edit maps with the map maker:

    python3 "map maker/map_maker.py"

That opens the editor in your browser. Saving writes to this folder and also
to bin\maps when it exists, so you can press "Maps -> Reload list" in a running
game after saving.

Level format
------------
.map files are a small binary format (no external tools needed):

    header  44 bytes: "LOTM", version 1, box count, spawn x/y/z, yaw, pitch,
                      kill_y, sky colour
    boxes   36 bytes each: x0 z0 x1 z1 y0 y1, colour, texture slots, flags

A map is a list of solid axis-aligned boxes. Each box is drawn as a textured
cube and (optionally) acts as collision. This is the same geometry the built-in
gym uses, so maps can be as simple as a floor slab or as complex as a small
arena.

Textures are tiled every 2 world units (world-aligned), so a large floor or
wall repeats its texture instead of stretching one image across the whole face.

Maps are NOT added to this file automatically; save them from the map maker.
