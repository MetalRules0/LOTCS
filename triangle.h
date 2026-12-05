#ifndef TRIANGLE_H
#define TRIANGLE_H

// Triangle clipping + rasterizer (software, writes into a 32-bit framebuffer).
//
// View space: +X right, +Y up, +Z forward (left-handed). Screen space: pixel
// centres are at (i + 0.5, j + 0.5), +Y down. Depth is a 1/z buffer.
//
// Fill rule: a pixel belongs to a triangle when its centre is inside it; the
// left and top edges are inclusive, the right and bottom exclusive, so two
// triangles sharing an edge never leave a gap and never draw a pixel twice.

#include <stdint.h>
#include "power3d.h"
#include "texture.h"

// ---- frame / projection setup ---------------------------------------------

// Start a frame: `framebuffer` is SCREEN_WIDTH * SCREEN_HEIGHT uint32_t pixels.
// Clears the depth buffer (the colour buffer is NOT touched: draw the sky first).
void Raster_BeginFrame(uint32_t *framebuffer);

// Vertical field of view in degrees, near/far clip distances (view-space Z).
void Raster_SetProjection(float vfov_deg, float z_near, float z_far);

// ---- drawing ----------------------------------------------------------------

// Draw a triangle given in VIEW space (camera at the origin looking down +Z).
// Back-face culling, frustum clipping (all six planes), projection, then raster.
// `uv` is in texture repeats (1.0 = one full copy, values outside 0..1 wrap).
// tex == NULL draws a flat `color` (0xFFRRGGBB). Vertices must be CLOCKWISE when
// seen from the visible side, unless double_sided is non-zero.
void Raster_DrawViewTriangle(const vec3_t v[3], const tex2_t uv[3], const Texture *tex,
                             uint32_t color, int double_sided);

// Lower level: an already projected vertex. x,y in pixels, z = view-space depth (> 0).
typedef struct {
    float x, y;
    float z;
    float u, v;
} RasterVertex;

void Raster_DrawTriangle(const RasterVertex v[3], const Texture *tex, uint32_t color);

// ---- frustum clipping (view space) -------------------------------------------

#define MAX_NUM_POLY_VERTICES 10

typedef struct {
    vec3_t point;
    vec3_t normal;
} plane_t;

typedef struct {
    vec3_t vertices[MAX_NUM_POLY_VERTICES];
    tex2_t texcoords[MAX_NUM_POLY_VERTICES];
    int num_vertices;
} polygon_t;

void init_frustum_planes(float fov_x, float fov_y, float z_near, float z_far); // radians
polygon_t polygon_from_triangle(vec3_t v0, vec3_t v1, vec3_t v2, tex2_t t0, tex2_t t1, tex2_t t2);
void clip_polygon(polygon_t *polygon);
void triangles_from_polygon(polygon_t *polygon, triangle_t triangles[], int *num_triangles);

// ---- test hooks ----------------------------------------------------------------
unsigned long Raster_PixelsDrawn(void); // only counts when compiled with -DRASTER_STATS

#endif
