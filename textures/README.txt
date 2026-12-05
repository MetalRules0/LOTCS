TEXTURE PACKS
=============

Every folder in here that contains at least one .bmp file is a texture pack.
The folder name is the pack name shown in the game.

    textures\
        Default\            <- the built-in pack, always listed first
            gym_wall.bmp
            gym_floor.bmp
            gym_top.bmp
            crate16.bmp
        My Cool Pack\       <- your pack: just make a folder and drop BMPs in it
            gym_wall.bmp

In the game, open the "Packs" menu in the top bar and click a pack.
The list is rescanned every time the menu opens (add a folder while the game
runs and it shows up); "Reload current pack" re-reads edited BMPs.

A pack only has to contain the textures it wants to change. Anything it leaves
out comes from the Default pack.

Use the same file names as the Default pack. BMP files only (1/4/8/16/24/32 bit,
no RLE compression); any size, it is stretched to a power of two.
