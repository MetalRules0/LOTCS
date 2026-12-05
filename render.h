#ifndef RENDER_H
#define RENDER_H

// Power3D software 3D renderer front end.
//
// Typical frame (see videoloop() in main.c):
//
//     _DrawSky(0, SKYCOLOR);                       // clear the colour buffer
//     Render_BeginFrame(_GetFrameBuffer());        // clear the depth buffer
//     Render_SetCamera(&viewport);
//     Render_Tile(&tile) ...                       // any number of triangles, any order
//
// World space is left-handed: +X right, +Y up, +Z forward at yaw 0.
// Yaw/pitch are in degrees; positive yaw turns right, positive pitch looks up.

#include "power3d.h"
#include "camera.h"
#include "texture.h"

#define RENDER_MAX_TEXTURES 64

// Load a BMP (8/16/24 bit ...) into the texture table.
// Returns a texture id (>= 0), or -TEX_ERR_xxx (a negative texture.h error code).
int Render_LoadTexture(const char *path);

// Procedural 2-colour checkerboard (always works; handy as a placeholder).
int Render_CreateCheckerTexture(int size, uint32_t color0, uint32_t color1);

int Render_ReloadTexture(int id, const char *path);
int Render_ReloadCheckerTexture(int id, int size, uint32_t color0, uint32_t color1);

const Texture *Render_GetTexture(int id); // NULL for an invalid id
void Render_FreeTextures(void);

void Render_BeginFrame(void *framebuffer);
void Render_SetCamera(const Camera *cam);

// Draw one world-space triangle (RenderTile, see power3d.h). Tiles without
// RT_VISIBLE are skipped.
void Render_Tile(const RenderTile *tile);

// Draw a world-space triangle directly.
void Render_Triangle(const Vec3f world[3], const tex2_t uv[3], int texture, uint32_t color, int double_sided);

#endif
