#include "render.h"
#include "triangle.h"
#include <math.h>
#include <string.h>

#define DEFAULT_NEAR 0.5f
#define DEFAULT_FAR  4096.0f

static Texture g_textures[RENDER_MAX_TEXTURES];
static int g_texture_count = 0;

// camera basis (rows of Camera.CameraControlMatrix) and position
static Vec3f g_right   = { 1.0f, 0.0f, 0.0f };
static Vec3f g_up      = { 0.0f, 1.0f, 0.0f };
static Vec3f g_forward = { 0.0f, 0.0f, 1.0f };
static Vec3f g_eye     = { 0.0f, 0.0f, 0.0f };

// ---------------------------------------------------------------------------
// textures
// ---------------------------------------------------------------------------
int Render_LoadTexture(const char *path) {
    int rc;
    if (g_texture_count >= RENDER_MAX_TEXTURES) return -TEX_ERR_MEMORY;
    rc = Texture_LoadBMP(&g_textures[g_texture_count], path);
    if (rc != TEX_OK) return -rc;
    return g_texture_count++;
}

int Render_CreateCheckerTexture(int size, uint32_t c0, uint32_t c1) {
    int rc;
    if (g_texture_count >= RENDER_MAX_TEXTURES) return -TEX_ERR_MEMORY;
    rc = Texture_CreateChecker(&g_textures[g_texture_count], size, c0, c1);
    if (rc != TEX_OK) return -rc;
    return g_texture_count++;
}

static int ReplaceSlot(int id, Texture *fresh) {
    Texture_Free(&g_textures[id]);
    g_textures[id] = *fresh;
    return 0;
}

int Render_ReloadTexture(int id, const char *path) {
    Texture fresh;
    int rc;
    if (id < 0 || id >= g_texture_count) return -TEX_ERR_FORMAT;
    rc = Texture_LoadBMP(&fresh, path);
    if (rc != TEX_OK) return -rc;
    return ReplaceSlot(id, &fresh);
}

int Render_ReloadCheckerTexture(int id, int size, uint32_t c0, uint32_t c1) {
    Texture fresh;
    int rc;
    if (id < 0 || id >= g_texture_count) return -TEX_ERR_FORMAT;
    rc = Texture_CreateChecker(&fresh, size, c0, c1);
    if (rc != TEX_OK) return -rc;
    return ReplaceSlot(id, &fresh);
}

const Texture *Render_GetTexture(int id) {
    if (id < 0 || id >= g_texture_count) return NULL;
    return &g_textures[id];
}

void Render_FreeTextures(void) {
    int i;
    for (i = 0; i < g_texture_count; i++) Texture_Free(&g_textures[i]);
    g_texture_count = 0;
}

// ---------------------------------------------------------------------------
// frame / camera
// ---------------------------------------------------------------------------
void Render_BeginFrame(void *framebuffer) {
    Raster_BeginFrame((uint32_t *)framebuffer);
}

void Render_SetCamera(const Camera *cam) {
    const Mat4f *m = &cam->CameraControlMatrix;
    float znear = cam->Config.nearClip > 0.0f ? cam->Config.nearClip : DEFAULT_NEAR;
    float zfar  = cam->Config.farClip  > znear ? cam->Config.farClip : DEFAULT_FAR;

    g_right.x   = m->m[0][0]; g_right.y   = m->m[0][1]; g_right.z   = m->m[0][2];
    g_up.x      = m->m[1][0]; g_up.y      = m->m[1][1]; g_up.z      = m->m[1][2];
    g_forward.x = m->m[2][0]; g_forward.y = m->m[2][1]; g_forward.z = m->m[2][2];
    g_eye.x     = m->m[3][0]; g_eye.y     = m->m[3][1]; g_eye.z     = m->m[3][2];

    Raster_SetProjection(cam->vfov, znear, zfar);
}

// ---------------------------------------------------------------------------
// drawing
// ---------------------------------------------------------------------------
static vec3_t to_view(const Vec3f *p) {
    float dx = p->x - g_eye.x;
    float dy = p->y - g_eye.y;
    float dz = p->z - g_eye.z;
    vec3_t v;
    v.x = dx * g_right.x   + dy * g_right.y   + dz * g_right.z;
    v.y = dx * g_up.x      + dy * g_up.y      + dz * g_up.z;
    v.z = dx * g_forward.x + dy * g_forward.y + dz * g_forward.z;
    return v;
}

void Render_Triangle(const Vec3f world[3], const tex2_t uv[3], int texture, uint32_t color, int double_sided) {
    vec3_t view[3];
    const Texture *tex = Render_GetTexture(texture); // NULL -> flat colour

    view[0] = to_view(&world[0]);
    view[1] = to_view(&world[1]);
    view[2] = to_view(&world[2]);

    Raster_DrawViewTriangle(view, uv, tex, color, double_sided);
}

void Render_Tile(const RenderTile *tile) {
    Vec3f world[3];
    tex2_t uv[3];

    if (!(tile->flags & RT_VISIBLE)) return;

    world[0] = tile->a; world[1] = tile->b; world[2] = tile->c;
    uv[0] = tile->uva;  uv[1] = tile->uvb;  uv[2] = tile->uvc;

    Render_Triangle(world, uv, tile->texture, tile->color, (tile->flags & RT_DOUBLESIDED) != 0);
}
