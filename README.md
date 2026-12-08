# Legacy of the Chaos Soul
<img src="resources/wet_dog.png" alt="Icon" width="512" height="512">

> ###### Check out the [discord server](https://discord.gg/pD3qwdBd4f)!
## What is it?
LotCS is a 3D turn-based RPG for Windows 95 or above, similar to the Paper Mario series.

The game is made to run on vintage hardware, leveraging the custom Power3D Engine.
> ###### Note: See [/P3D/](./P3D) for Power3D source code and [API reference](./P3D/README.md).
## Compilation:
> ###### Note: On Linux, run `build.sh`; on Windows, run `build.bat` (requires 32-bit MinGW-w64 `i686-w64-mingw32-gcc` and the MASM32 SDK).
1: Install these programs with your package manager:
- WINE
- GCC
- MinGW-i686-GCC

2: Install the [MASM32 SDK](http://www.masm32.com/download.htm) - which is required to assemble Power3D - to your default WINE prefix.

> ###### Note: This can be done by simply running the installer in WINE. When prompted, install to the default path (`C:\masm32`).

3: Clone the repository.

4: Mark `build.sh` as executable.

5: Run `build.sh`.

This will produce `LOTCS.EXE`, `Power3D.dll` and a `textures\` folder (keep it next to the EXE). `LOTCS.EXE` is compiled with i586 instructions.

## 3D renderer
Real 3D (free camera with yaw and pitch):

| file | what it does |
|---|---|
| `render.c/.h` | frame setup, camera, texture table, `Render_Tile()` |
| `triangle.c/.h` | frustum clipping, 1/z depth buffer, perspective-correct textured scanline rasterizer |
| `texpack.c/.h` | texture pack folder scanning + hot swapping (Packs menu) |
| `texture.c/.h` | BMP loader: 1/4/**8**/**16**/**24**/32 bit, bottom-up or top-down, any size (stretched to a power of two) |
| `camera.c` | builds the camera basis from the player's position and angles (degrees) |

Conventions: left-handed, +X right, +Y up, +Z forward at yaw 0. Triangles must be **clockwise seen from the visible side** (back faces are culled unless `RT_DOUBLESIDED`). `AddQuad()` / `AddBox()` in `main.c` take care of this. Texture V = 0 is the top row of the image.

Controls in the demo: Up/Down = walk, Left/Right = turn, Q/E = look up/down.
Mouse look: menu bar > **Mouse Camera** > Enable (Slow / Normal / Fast sets the sensitivity). Esc or opening any menu releases the mouse. With the mouse camera on, W/A/S/D walk and strafe normally (A/D turn the camera when it is off).
Movement speed: menu bar > **Speed Mode** (Increase / Decrease in 0.5x steps, Reset, or a preset from 0.5x to 10x; range 0.1x to 20x).
God mode: menu bar > **God Mode** > Enable (`I` = fly up, `K` = fly down; disables gravity while enabled).
Eye height: menu bar > **Eye Height** (Higher / Lower in `0.1` steps, Reset to `1.4`, or presets `1.0` to `6.0`; also shown in the **Debug** overlay).

## Texture packs
Textures live in packs: `textures\Default\` ships with the game and every other folder under `textures\` that holds at least one `.bmp` is listed as an extra pack (the folder name is the pack name).

- Menu bar > **Packs**: click a pack to switch to it. The current pack is ticked.
- The list is rescanned every time the menu opens, so folders added while the game runs show up. **Reload current pack** re-reads the BMPs of the current pack.
- A pack may contain only some of the textures; missing ones come from `Default`.
- Old layouts with loose BMPs directly in `textures\` still work as a last-resort fallback.

See [`textures/README.txt`](./textures/README.txt). RLE-compressed BMPs are not supported.
`texpack.c/.h` does the scanning and swapping (Win32 `FindFirstFileA` only, so it runs on Windows 95 and up).

> ###### License: This code is licensed under GNU GPL v3. Read [LICENSE](./LICENSE) for more details.

## Versioning:
> **IMPORTANT!** Make sure you update the version string in `videoloop()` (`main.c`) where it displays the name of the game:
> - If you are making a small change, increase the `edit` number by 1 (if it is very tiny, append a letter, e.g. `edit_3a`).
> - If it is a larger change or update, add 1 to the `_` number (e.g. `_01` -> `_02`).

## Weekly To Do:
- Verify collision is working and the player cannot clip through collision tiles
- Make sure gravity is working properly and the player accelerates to 9.8 M/S when falling and does not exceed that or fall through the floor
