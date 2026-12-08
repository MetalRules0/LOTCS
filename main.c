#include <stdio.h>
#include <stdlib.h>
#include <string.h> // memcpy / memset
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <windows.h>
#include "power3d.h" // main engine header
#include "collide.h" // done
#include "player.h" //done
#include "camera.h" //done
#include "polygon.h" // done
#include "render.h" // 3D renderer (render.c, triangle.c, texture.c)
#include "texpack.h" // texture pack scanning / hot swapping
#include "map.h" // maps\*.lotcsmap scanning / loading


Player playerdata;
Camera viewport; 
LevelHeader gym;
char videomode;
bool debug_toggle = FALSE;
int fps_count; // for later ; MetalRules
int tps_count;

#define MAX_LEVEL_TILES 512

// texture slots, registered once in main() (map files refer to these by index)
static int g_tex_wall = -1;
static int g_tex_crate = -1;
static int g_tex_floor = -1;
static int g_tex_ceiling = -1;

// current map (-1 = the built-in gym) and its spawn point
static MapSpawn g_spawn;
static float g_kill_y = -64.0f;
static int g_current_map = -1;

// ---------------------------------------------------------------------------
// level building
// ---------------------------------------------------------------------------

int Draw_backround(int color) {

    // set up the loop for the scan lines
    for (int j = 0; j < SCREEN_HEIGHT; j++) {
    // draw a scan line
        for (int i = 0; i < SCREEN_WIDTH; i++) {
            // set the pixel on the screen of the desired color
            _SetPixel(i, j, color);

        }

    }
        return 0;
}

// Appends a tile to the level's render list. Returns its index, or -1 when full.
int AddRenderPlane(LevelHeader *finalmap, const RenderTile *ntile) {

    if (finalmap->RenderSize >= MAX_LEVEL_TILES) return -1;

    int spot = finalmap->RenderSize * (int)sizeof(RenderTile);
    unsigned char *base = (unsigned char *)finalmap->map_OffsetAddr;
    RenderTile *addptr = (RenderTile *)(base + finalmap->RenderOffset + spot);
    memcpy(addptr, ntile, sizeof(RenderTile));
    return finalmap->RenderSize++;

}

int AddCollisionTile(LevelHeader *finalmap, const CollisionTile *ntile) {

    if (finalmap->CollisionSize >= MAX_LEVEL_TILES) return -1;

    int spot = finalmap->CollisionSize * (int)sizeof(CollisionTile);
    unsigned char *base = (unsigned char *)finalmap->map_OffsetAddr;
    CollisionTile *addptr = (CollisionTile *)(base + finalmap->CollisionOffset + spot);
    memcpy(addptr, ntile, sizeof(CollisionTile));
    return finalmap->CollisionSize++;

}

LevelHeader NewLevel(int xdim, int ydim, int zdim) {

	
  LevelHeader newmap = {0};

    if (xdim <= 0 || ydim <= 0 || zdim <= 0) {
        return newmap;
    }

    newmap.width = (float)xdim;
    newmap.height = (float)zdim;
    newmap.depth = (float)ydim;

    /* Keep the existing map layout, but calculate sizes without signed overflow. */
    size_t collision_bytes = (size_t)xdim * (size_t)ydim * 32u;
    size_t collision_offset = 128u;
    size_t render_offset = collision_bytes + 64u ;
    size_t allocation_size = render_offset + 0x000FFFFFu;

    if (collision_offset > INT_MAX || render_offset > INT_MAX ||
        allocation_size > INT_MAX) {
        return newmap;
    }

    newmap.CollisionOffset = (int)collision_offset;
    newmap.RenderOffset = (int)render_offset;
    newmap.CollisionSize = 0;
    newmap.RenderSize = 24; // tile count
    newmap.totalmapsize = (int)allocation_size;

    void *memory = VirtualAlloc(NULL, allocation_size,
                                MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (memory == NULL) {
        newmap.totalmapsize = 0;
        newmap.RenderSize = 0;
        return newmap;
    }

    newmap.map_OffsetAddr = (int *)memory;
    return newmap;

}

static Vec3f V3(float x, float y, float z) {
    Vec3f v = { x, y, z };
    return v;
}

// A quad = two triangles (p0,p1,p2) and (p0,p2,p3). Give the corners CLOCKWISE as
// seen from the side that must be visible. The texture is repeated `repeat` times
// across the quad: p0 = (0,0), p1 = (0,v), p2 = (u,v), p3 = (u,0) in texture space,
// i.e. looking at the quad, p0 is the bottom-left and the texture stands upright
// when the corners are given bottom-left, top-left, top-right, bottom-right.
static void AddQuad(LevelHeader *map, Vec3f p0, Vec3f p1, Vec3f p2, Vec3f p3,
                    int texture, uint32_t color, float repeat_u, float repeat_v,uint32_t tileflags) {

    RenderTile t;
    memset(&t, 0, sizeof(t));
    t.flags = tileflags;
    t.color = color;
    t.texture = texture;

    // v = 1 is the BOTTOM of the image (bitmaps are stored top row first), so the
    // bottom-left corner gets v = repeat_v.
    t.a = p0; t.uva.u = 0.0f;       t.uva.v = repeat_v;
    t.b = p1; t.uvb.u = 0.0f;       t.uvb.v = 0.0f;
    t.c = p2; t.uvc.u = repeat_u;   t.uvc.v = 0.0f;
    AddRenderPlane(map, &t);

    t.a = p0; t.uva.u = 0.0f;       t.uva.v = repeat_v;
    t.b = p2; t.uvb.u = repeat_u;   t.uvb.v = 0.0f;
    t.c = p3; t.uvc.u = repeat_u;   t.uvc.v = repeat_v;
    AddRenderPlane(map, &t);
}

// Axis-aligned box. All six faces are visible from the OUTSIDE; the textures
// are assigned per axis pair so each of the 8/16/24 bit demo textures shows up.
static void AddBox(LevelHeader *map, float x0, float y0, float z0, float x1, float y1, float z1,
                   int tex_z, int tex_x, int tex_y) {

    const uint32_t col = 0xFFFFFFFF;
    // -Z face (seen from -Z, looking towards +Z: +X is to the right)
    AddQuad(map, V3(x0, y0, z0), V3(x0, y1, z0), V3(x1, y1, z0), V3(x1, y0, z0), tex_z, col, 1, 1, RT_VISIBLE);
    // +Z face (seen from +Z, looking towards -Z: +X is to the left)
    AddQuad(map, V3(x1, y0, z1), V3(x1, y1, z1), V3(x0, y1, z1), V3(x0, y0, z1), tex_z, col, 1, 1, RT_VISIBLE);
    // +X face (seen from +X, looking towards -X: +Z is to the right... -Z is right)
    AddQuad(map, V3(x1, y0, z0), V3(x1, y1, z0), V3(x1, y1, z1), V3(x1, y0, z1), tex_x, col, 1, 1, RT_VISIBLE);
    // -X face
    AddQuad(map, V3(x0, y0, z1), V3(x0, y1, z1), V3(x0, y1, z0), V3(x0, y0, z0), tex_x, col, 1, 1, RT_VISIBLE);
    // +Y face (top, seen from above with +Z up the screen)
    AddQuad(map, V3(x0, y1, z0), V3(x0, y1, z1), V3(x1, y1, z1), V3(x1, y1, z0), tex_y, col, 1, 1, RT_VISIBLE);
    // -Y face (bottom, seen from below)
    AddQuad(map, V3(x0, y0, z1), V3(x0, y0, z0), V3(x1, y0, z0), V3(x1, y0, z1), tex_y, col, 1, 1, RT_VISIBLE);
}

static void AddSolidBox(LevelHeader *map, float x0, float y0, float z0, float x1, float y1, float z1,
                        int tex_z, int tex_x, int tex_y) {
    CollisionTile box = {0};
    AddBox(map, x0, y0, z0, x1, y1, z1, tex_z, tex_x, tex_y);
    box.flags = COLLISION_BOX;
    box.xpos = (x0 + x1) * 0.5f;
    box.ypos = (y0 + y1) * 0.5f;
    box.zpos = (z0 + z1) * 0.5f;
    box.xsize = x1 - x0;
    box.xrot  = y1 - y0;
    box.zsize = z1 - z0;
    AddCollisionTile(map, &box);
}

static void AddWallCollision(LevelHeader *map, uint8_t flags, float x, float y, float z,
                             float height, float span) {
    CollisionTile wall = {0};
    wall.flags = flags;
    wall.xpos = x;
    wall.ypos = y;
    wall.zpos = z;
    wall.xsize = height;
    wall.zsize = span;
    AddCollisionTile(map, &wall);
}

// ---------------------------------------------------------------------------
// levels
// ---------------------------------------------------------------------------

static const MapSpawn g_default_spawn = {
    0.0f, 26.0f, 0.0f,  // feet on the gym floor
    0.0f, 0.0f,         // yaw / pitch
    -64.0f,             // respawn if you fall below this
    SKYCOLOR
};

// The original room, built in code. Also used when "Maps -> Built-in Gym" is
// selected after loading a map file.
static void BuildDefaultGym(LevelHeader *map) {

    const float x0 = -16.0f, x1 = 16.0f, z0 = -16.0f, z1 = 16.0f, yf = 26.0f, yt = 42.0f;
    CollisionTile boundary = {0};

    *map = NewLevel(256, 64, 256);
    map->sky_color = (int)SKYCOLOR;
    if (!map->map_OffsetAddr) return;

    // floor (seen from above, +Z up the screen) - tiled 16 times
    AddQuad(map, V3(x0, yf, z0), V3(x0, yf, z1), V3(x1, yf, z1), V3(x1, yf, z0), g_tex_floor, GRASSCOLOR, 24, 24, RT_VISIBLE);
    // ceiling (the top of the gym)
    AddQuad(map, V3(x0, yt, z0), V3(x0, yt, z1), V3(x1, yt, z1), V3(x1, yt, z0), g_tex_ceiling, GRASSCOLOR, 6, 6, RT_VISIBLE | RT_DOUBLESIDED);
    // walls, seen from INSIDE the room
    AddQuad(map, V3(x0, yf, z1), V3(x0, yt, z1), V3(x1, yt, z1), V3(x1, yf, z1), g_tex_wall, WALLCOLOR, 32, 20, RT_VISIBLE); // +Z
    AddQuad(map, V3(x1, yf, z0), V3(x1, yt, z0), V3(x0, yt, z0), V3(x0, yf, z0), g_tex_wall, WALLCOLOR, 32, 20, RT_VISIBLE); // -Z
    AddQuad(map, V3(x1, yf, z1), V3(x1, yt, z1), V3(x1, yt, z0), V3(x1, yf, z0), g_tex_wall, WALLCOLOR, 32, 20, RT_VISIBLE); // +X
    AddQuad(map, V3(x0, yf, z0), V3(x0, yt, z0), V3(x0, yt, z1), V3(x0, yf, z1), g_tex_wall, WALLCOLOR, 32, 20, RT_VISIBLE); // -X

    // the cube: 2 units wide, standing on the floor in front of the player
    AddSolidBox(map, -1.0f, 26.0f, 5.0f, 1.0f, 28.0f, 7.0f, g_tex_crate, g_tex_crate, g_tex_floor);

    // stairs next to the crate (+X side, climbing from x = 5 up to x = 1)
    for (int s = 0; s < 4; s++) {
        float sx1 = 5.0f - (float)s;
        float sx0 = sx1 - 1.0f;
        float sy1 = 26.5f + 0.5f * (float)s;
        AddSolidBox(map, sx0, yf, 5.0f, sx1, sy1, 7.0f, g_tex_crate, g_tex_crate, g_tex_floor);
    }

    boundary.xpos = 0;
    boundary.zpos = 0;
    boundary.ypos = yf;
    boundary.xsize = x1 - x0;
    boundary.zsize = z1 - z0;
    boundary.flags = COLLISION_FLOOR;
    AddCollisionTile(map, &boundary);

    // wall collisions matching the four room walls
    {
        const float ymid = (yf + yt) * 0.5f;
        const float wh = yt - yf;
        AddWallCollision(map, COLLISION_WALL_X, 0.0f, ymid, z1, wh, x1 - x0); // +Z
        AddWallCollision(map, COLLISION_WALL_X, 0.0f, ymid, z0, wh, x1 - x0); // -Z
        AddWallCollision(map, COLLISION_WALL_Z, x1, ymid, 0.0f, wh, z1 - z0); // +X
        AddWallCollision(map, COLLISION_WALL_Z, x0, ymid, 0.0f, wh, z1 - z0); // -X
    }
}

// Put the player at a spawn point (spawn.y is the floor position of the feet).
static void ApplySpawn(const MapSpawn *sp) {
    g_spawn = *sp;
    g_kill_y = sp->kill_y;

    playerdata.x = sp->x;
    playerdata.z = sp->z;
    playerdata.y = sp->y + playerdata.eye_height;
    playerdata.yrot = sp->yaw;
    playerdata.xrot = sp->pitch;
    playerdata.Xmot = 0.0f;
    playerdata.Ymot = 0.0f;
    playerdata.Zmot = 0.0f;
    playerdata.is_onground = FALSE;
    playerdata.bb = Get_AABB_Player(&playerdata);
    update_camera(&viewport, &playerdata);
}

static void ResetToBuiltIn(void) {
    LevelHeader next;
    BuildDefaultGym(&next);
    if (!next.map_OffsetAddr) return;
    Map_Free(&gym);
    gym = next;
    g_current_map = -1;
    ApplySpawn(&g_default_spawn);
}

// ---------------------------------------------------------------------------
// textures
// ---------------------------------------------------------------------------

#define SPEED_MIN_TENTHS 1
#define SPEED_MAX_TENTHS 200
static int g_speed_tenths = 10;

static float MoveSpeed(void) {
    return 0.03f * (float)g_speed_tenths;
}

#ifdef _WIN32
#define ID_PACK_BASE   3000
#define ID_PACK_RELOAD 3100

static HWND g_engine_hwnd = NULL;
static HMENU g_pack_menu = NULL;
static WNDPROC g_engine_proc = NULL;

static HWND FindEngineWindow(void) {
    HWND hwnd = NULL;
    while ((hwnd = FindWindowExA(NULL, hwnd, "P3D_Class", NULL)) != NULL) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == GetCurrentProcessId()) break;
    }
    return hwnd;
}

static void FillPackMenu(void) {
    int i, n = GetMenuItemCount(g_pack_menu);
    while (n-- > 0) DeleteMenu(g_pack_menu, 0, MF_BYPOSITION);

    for (i = 0; i < TexPack_Count(); i++) {
        char text[2 * TEXPACK_LABEL_MAX + 2];
        const char *label = TexPack_Label(i);
        size_t o = 0;
        while (*label && o + 2 < sizeof(text)) {
            if (*label == '&') text[o++] = '&';
            text[o++] = *label++;
        }
        text[o] = 0;
        AppendMenuA(g_pack_menu, MF_STRING | (i == TexPack_Current() ? MF_CHECKED : 0), ID_PACK_BASE + i, text);
    }
    AppendMenuA(g_pack_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_pack_menu, MF_STRING, ID_PACK_RELOAD, "&Reload current pack");
}

#define ID_MOUSE_TOGGLE    3200
#define ID_MOUSE_SENS_BASE 3210
#define MOUSE_SENS_COUNT   3

static HMENU g_mouse_menu = NULL;
static int g_mouse_enabled = 0;
static int g_mouse_in_menu = 0;
static int g_mouse_skip = 0;
static int g_cursor_hidden = 0;
static int g_mouse_sens = 1;
static int g_esc_was_down = 1;
static const float g_sens_values[MOUSE_SENS_COUNT] = { 0.08f, 0.15f, 0.30f };

static void SetCursorHidden(int hidden) {
    if (hidden && !g_cursor_hidden) { ShowCursor(FALSE); g_cursor_hidden = 1; }
    else if (!hidden && g_cursor_hidden) { ShowCursor(TRUE); g_cursor_hidden = 0; }
}

static int GetWindowCenter(POINT *pt) {
    RECT rc;
    if (!g_engine_hwnd || !GetClientRect(g_engine_hwnd, &rc)) return 0;
    pt->x = (rc.right - rc.left) / 2;
    pt->y = (rc.bottom - rc.top) / 2;
    return ClientToScreen(g_engine_hwnd, pt) != 0;
}

static void RefreshMouseMenu(void) {
    if (!g_mouse_menu) return;
    CheckMenuItem(g_mouse_menu, ID_MOUSE_TOGGLE, MF_BYCOMMAND | (g_mouse_enabled ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuRadioItem(g_mouse_menu, ID_MOUSE_SENS_BASE, ID_MOUSE_SENS_BASE + MOUSE_SENS_COUNT - 1,
                       ID_MOUSE_SENS_BASE + g_mouse_sens, MF_BYCOMMAND);
}

static void SetMouseCamera(int enabled) {
    POINT c;
    g_mouse_enabled = enabled;
    if (enabled) {
        g_mouse_skip = 1;
        if (GetWindowCenter(&c)) SetCursorPos(c.x, c.y);
        SetCursorHidden(1);
    } else {
        SetCursorHidden(0);
    }
    RefreshMouseMenu();
}

static void PollMouseCamera(void) {
    POINT cur, c;
    int esc_down;

    if (!g_mouse_enabled || !g_engine_hwnd) return;

    esc_down = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
    if (esc_down && !g_esc_was_down && GetForegroundWindow() == g_engine_hwnd) {
        g_esc_was_down = esc_down;
        SetMouseCamera(0);
        return;
    }
    g_esc_was_down = esc_down;

    if (g_mouse_in_menu || GetForegroundWindow() != g_engine_hwnd) return;
    if (!GetWindowCenter(&c) || !GetCursorPos(&cur)) return;

    if (g_mouse_skip) {
        g_mouse_skip = 0;
    } else if (cur.x != c.x || cur.y != c.y) {
        playerdata.yrot += (float)(cur.x - c.x) * g_sens_values[g_mouse_sens];
        playerdata.xrot -= (float)(cur.y - c.y) * g_sens_values[g_mouse_sens];
        if (playerdata.xrot > 85.0f) playerdata.xrot = 85.0f;
        if (playerdata.xrot < -85.0f) playerdata.xrot = -85.0f;
        update_camera(&viewport, &playerdata);
    }
    SetCursorPos(c.x, c.y);
}

#define ID_SPEED_LABEL  3300
#define ID_SPEED_UP     3301
#define ID_SPEED_DOWN   3302
#define ID_SPEED_RESET  3303
#define ID_SPEED_PRESET 3310
#define SPEED_PRESET_COUNT 6

static HMENU g_speed_menu = NULL;
static const int g_speed_presets[SPEED_PRESET_COUNT] = { 5, 10, 20, 30, 50, 100 };

#define ID_GOD_TOGGLE 3400
static HMENU g_god_menu = NULL;

static void RefreshGodMenu(void) {
    if (!g_god_menu) return;
    CheckMenuItem(g_god_menu, ID_GOD_TOGGLE,
                  MF_BYCOMMAND | (playerdata.god_mode ? MF_CHECKED : MF_UNCHECKED));
}

#define ID_MAP_BUILTIN 4000
#define ID_MAP_BASE    4010
#define ID_MAP_RELOAD  4100
static HMENU g_maps_menu = NULL;

static void FillMapsMenu(void) {
    int i, n;
    if (!g_maps_menu) return;
    n = GetMenuItemCount(g_maps_menu);
    while (n-- > 0) DeleteMenu(g_maps_menu, 0, MF_BYPOSITION);

    AppendMenuA(g_maps_menu, MF_STRING | (g_current_map < 0 ? MF_CHECKED : 0),
                ID_MAP_BUILTIN, "&Built-in Gym");
    for (i = 0; i < Map_Count(); i++) {
        char text[2 * MAP_NAME_MAX + 2];
        const char *label = Map_Label(i);
        size_t o = 0;
        while (*label && o + 2 < sizeof(text)) {
            if (*label == '&') text[o++] = '&';
            text[o++] = *label++;
        }
        text[o] = 0;
        AppendMenuA(g_maps_menu, MF_STRING | (i == g_current_map ? MF_CHECKED : 0),
                    ID_MAP_BASE + i, text);
    }
    if (Map_Count() == 0) {
        AppendMenuA(g_maps_menu, MF_STRING | MF_GRAYED, 0, "(no maps in maps folder)");
    }
    AppendMenuA(g_maps_menu, MF_SEPARATOR, 0, NULL);
    AppendMenuA(g_maps_menu, MF_STRING, ID_MAP_RELOAD, "&Reload list");
}

static int LoadMapByIndex(int index) {
    LevelHeader next;
    MapSpawn spawn;
    char text[2 * MAP_NAME_MAX + 80];

    if (Map_LoadIndex(index, &next, &spawn) != 0) {
        sprintf(text, "Could not load \"%s\":\n%s", Map_Label(index), Map_LastError());
        MessageBoxA(g_engine_hwnd, text, "Legacy of the Chaos Soul", MB_OK | MB_ICONWARNING);
        return 0;
    }

    Map_Free(&gym);
    gym = next;
    g_current_map = index;
    ApplySpawn(&spawn);
    return 1;
}

static int IsKeyDownFocused(int vk) {
    return g_engine_hwnd && GetForegroundWindow() == g_engine_hwnd &&
           (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static void RefreshSpeedMenu(void) {
    char text[32];
    int i;
    if (!g_speed_menu) return;
    sprintf(text, "Speed: %d.%dx", g_speed_tenths / 10, g_speed_tenths % 10);
    ModifyMenuA(g_speed_menu, ID_SPEED_LABEL, MF_BYCOMMAND | MF_STRING | MF_GRAYED, ID_SPEED_LABEL, text);
    for (i = 0; i < SPEED_PRESET_COUNT; i++) {
        CheckMenuItem(g_speed_menu, ID_SPEED_PRESET + i,
                      MF_BYCOMMAND | (g_speed_presets[i] == g_speed_tenths ? MF_CHECKED : MF_UNCHECKED));
    }
}

static void SetSpeed(int tenths) {
    if (tenths < SPEED_MIN_TENTHS) tenths = SPEED_MIN_TENTHS;
    if (tenths > SPEED_MAX_TENTHS) tenths = SPEED_MAX_TENTHS;
    g_speed_tenths = tenths;
    RefreshSpeedMenu();
}

static LRESULT CALLBACK PackWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITMENUPOPUP && (HMENU)wp == g_pack_menu) {
        TexPack_Refresh();
        FillPackMenu();
    } else if (msg == WM_INITMENUPOPUP && (HMENU)wp == g_mouse_menu) {
        RefreshMouseMenu();
    } else if (msg == WM_INITMENUPOPUP && (HMENU)wp == g_speed_menu) {
        RefreshSpeedMenu();
    } else if (msg == WM_INITMENUPOPUP && (HMENU)wp == g_god_menu) {
        RefreshGodMenu();
    } else if (msg == WM_INITMENUPOPUP && (HMENU)wp == g_maps_menu) {
        Map_Scan();
        FillMapsMenu();
    } else if (msg == WM_ENTERMENULOOP) {
        g_mouse_in_menu = 1;
        if (g_mouse_enabled) SetCursorHidden(0);
    } else if (msg == WM_EXITMENULOOP) {
        g_mouse_in_menu = 0;
        if (g_mouse_enabled) {
            POINT c;
            g_mouse_skip = 1;
            if (GetWindowCenter(&c)) SetCursorPos(c.x, c.y);
            SetCursorHidden(1);
        }
    } else if (msg == WM_COMMAND && HIWORD(wp) == 0) {
        int id = (int)LOWORD(wp);
        if (id == ID_SPEED_UP) {
            SetSpeed(g_speed_tenths + (g_speed_tenths < 10 ? 1 : 5));
            return 0;
        }
        if (id == ID_SPEED_DOWN) {
            SetSpeed(g_speed_tenths - (g_speed_tenths <= 10 ? 1 : 5));
            return 0;
        }
        if (id == ID_SPEED_RESET) {
            SetSpeed(10);
            return 0;
        }
        if (id == ID_GOD_TOGGLE) {
            playerdata.god_mode = !playerdata.god_mode;
            if (playerdata.god_mode) playerdata.Ymot = 0.0f;
            RefreshGodMenu();
            return 0;
        }
        if (id >= ID_SPEED_PRESET && id < ID_SPEED_PRESET + SPEED_PRESET_COUNT) {
            SetSpeed(g_speed_presets[id - ID_SPEED_PRESET]);
            return 0;
        }
        if (id == ID_MOUSE_TOGGLE) {
            SetMouseCamera(!g_mouse_enabled);
            return 0;
        }
        if (id >= ID_MOUSE_SENS_BASE && id < ID_MOUSE_SENS_BASE + MOUSE_SENS_COUNT) {
            g_mouse_sens = id - ID_MOUSE_SENS_BASE;
            RefreshMouseMenu();
            return 0;
        }
        if (id >= ID_PACK_BASE && id < ID_PACK_BASE + TEXPACK_MAX) {
            TexPack_Select(id - ID_PACK_BASE);
            return 0;
        }
        if (id == ID_PACK_RELOAD) {
            TexPack_Rescan();
            return 0;
        }
        if (id == ID_MAP_BUILTIN) {
            ResetToBuiltIn();
            return 0;
        }
        if (id == ID_MAP_RELOAD) {
            Map_Scan();
            FillMapsMenu();
            return 0;
        }
        if (id >= ID_MAP_BASE && id < ID_MAP_BASE + MAP_MAX_FILES) {
            LoadMapByIndex(id - ID_MAP_BASE);
            return 0;
        }
    }
    return CallWindowProcA(g_engine_proc, hwnd, msg, wp, lp);
}

static void InstallPacksMenu(void) {
    HMENU bar;
    g_engine_hwnd = FindEngineWindow();
    if (!g_engine_hwnd) return;
    bar = GetMenu(g_engine_hwnd);
    if (!bar) return;
    g_pack_menu = CreatePopupMenu();
    if (!g_pack_menu) return;
    FillPackMenu();
    if (!InsertMenuA(bar, 2, MF_BYPOSITION | MF_POPUP | MF_STRING, (UINT_PTR)g_pack_menu, "&Packs")) {
        AppendMenuA(bar, MF_POPUP | MF_STRING, (UINT_PTR)g_pack_menu, "&Packs");
    }
    g_mouse_menu = CreatePopupMenu();
    if (g_mouse_menu) {
        AppendMenuA(g_mouse_menu, MF_STRING, ID_MOUSE_TOGGLE, "&Enable (Esc to release)");
        AppendMenuA(g_mouse_menu, MF_SEPARATOR, 0, NULL);
        AppendMenuA(g_mouse_menu, MF_STRING, ID_MOUSE_SENS_BASE, "&Slow");
        AppendMenuA(g_mouse_menu, MF_STRING, ID_MOUSE_SENS_BASE + 1, "&Normal");
        AppendMenuA(g_mouse_menu, MF_STRING, ID_MOUSE_SENS_BASE + 2, "&Fast");
        RefreshMouseMenu();
        if (!InsertMenuA(bar, 3, MF_BYPOSITION | MF_POPUP | MF_STRING, (UINT_PTR)g_mouse_menu, "&Mouse Camera")) {
            AppendMenuA(bar, MF_POPUP | MF_STRING, (UINT_PTR)g_mouse_menu, "&Mouse Camera");
        }
    }
    g_speed_menu = CreatePopupMenu();
    if (g_speed_menu) {
        AppendMenuA(g_speed_menu, MF_STRING | MF_GRAYED, ID_SPEED_LABEL, "Speed");
        AppendMenuA(g_speed_menu, MF_SEPARATOR, 0, NULL);
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_UP, "&Increase (+0.5x)");
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_DOWN, "&Decrease (-0.5x)");
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_RESET, "&Reset (1.0x)");
        AppendMenuA(g_speed_menu, MF_SEPARATOR, 0, NULL);
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_PRESET, "0.5x");
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_PRESET + 1, "1x");
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_PRESET + 2, "2x");
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_PRESET + 3, "3x");
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_PRESET + 4, "5x");
        AppendMenuA(g_speed_menu, MF_STRING, ID_SPEED_PRESET + 5, "10x");
        RefreshSpeedMenu();
        if (!InsertMenuA(bar, 4, MF_BYPOSITION | MF_POPUP | MF_STRING, (UINT_PTR)g_speed_menu, "&Speed Mode")) {
            AppendMenuA(bar, MF_POPUP | MF_STRING, (UINT_PTR)g_speed_menu, "&Speed Mode");
        }
    }
    g_god_menu = CreatePopupMenu();
    if (g_god_menu) {
        AppendMenuA(g_god_menu, MF_STRING, ID_GOD_TOGGLE, "&Enable (I = Up, K = Down)");
        RefreshGodMenu();
        if (!InsertMenuA(bar, 5, MF_BYPOSITION | MF_POPUP | MF_STRING, (UINT_PTR)g_god_menu, "&God Mode")) {
            AppendMenuA(bar, MF_POPUP | MF_STRING, (UINT_PTR)g_god_menu, "&God Mode");
        }
    }
    g_maps_menu = CreatePopupMenu();
    if (g_maps_menu) {
        FillMapsMenu();
        if (!InsertMenuA(bar, 6, MF_BYPOSITION | MF_POPUP | MF_STRING, (UINT_PTR)g_maps_menu, "&Maps")) {
            AppendMenuA(bar, MF_POPUP | MF_STRING, (UINT_PTR)g_maps_menu, "&Maps");
        }
    }
    g_engine_proc = (WNDPROC)GetWindowLongA(g_engine_hwnd, GWL_WNDPROC);
    SetWindowLongA(g_engine_hwnd, GWL_WNDPROC, (LONG)(LONG_PTR)PackWndProc);
    DrawMenuBar(g_engine_hwnd);
}
#endif

#ifndef _WIN32
static int g_mouse_enabled = 0;
static void PollMouseCamera(void) {}
static int IsKeyDownFocused(int vk) { (void)vk; return 0; }
#endif

#define DEG2RAD 0.01745329251994329577f // player/camera angles are stored in degrees

void gameloop() {

    
    float move_x = 0.0f, move_z = 0.0f;

    if (_iskeydown(LKEY_UP))   move_z += 0.5f;
    if (_iskeydown(LKEY_DOWN)) move_z -= 0.5f;

    if (g_mouse_enabled) {
        if (_iskeydown(LKEY_RIGHT)) move_x += 0.5f;
        if (_iskeydown(LKEY_LEFT))  move_x -= 0.5f;
    } else {
        if (_iskeydown(LKEY_RIGHT)) TurnPlayer(&playerdata,  10.0f, 0.0f, 85.0f, -85.0f);
        if (_iskeydown(LKEY_LEFT))  TurnPlayer(&playerdata, -10.0f, 0.0f, 85.0f, -85.0f);
    }

    if (move_x != 0.0f || move_z != 0.0f) MovePlayer_Relative(&playerdata, move_x, move_z, MoveSpeed());

    // Q / E look up / down (it is a real 3D camera now, not 2.5D)
    if (_iskeydown(LKEY_R))     TurnPlayer(&playerdata, 0.0f,  10.0f, 85.0f, -85.0f);
    if (_iskeydown(LKEY_L))     TurnPlayer(&playerdata, 0.0f, -10.0f, 85.0f, -85.0f);

    if (playerdata.god_mode) {
        float move_y = 0.0f;
        if (IsKeyDownFocused('I')) move_y += MoveSpeed();
        if (IsKeyDownFocused('K')) move_y -= MoveSpeed();
        playerdata.Ymot = move_y;
    }

    MovePlayer_xyz(&playerdata, &gym);
    if (playerdata.y < g_kill_y) ApplySpawn(&g_spawn);
    update_camera(&viewport, &playerdata); 

    
    return;

}

void videoloop() {
    _DrawSky(0, gym.sky_color ? (uint32_t)gym.sky_color : SKYCOLOR); // flags unused for now; fills the whole video layer

    void *framebuffer = _GetFrameBuffer();
    PollMouseCamera();
    if (framebuffer) {

        unsigned char *base = (unsigned char *)gym.map_OffsetAddr;
        RenderTile *planes = (RenderTile *)(base + gym.RenderOffset);

        Render_BeginFrame(framebuffer); // clears the depth buffer
        Render_SetCamera(&viewport);

        for (int i = 0; i < gym.RenderSize; i++) {
            Render_Tile(&planes[i]);
        }
    }

    // text API test: drawn last so it ends up on top of the scene
	if (debug_toggle == TRUE) {
		int ms = _GetFrameRate();
		_Print_string(4, 4, "LEGACY OF THE CHAOS SOUL c0.09_12 edit_1", 0xFFFFFFFF);
		_Print_string(4, 14, "FPS:\nX:\nY:\nZ:", 0xFFFFFF00);
		_Print_string(4, 46, "PACK:", 0xFFFFFF00);
		_Print_string(4 + 6 * TEXT_CELL_W, 46, TexPack_Label(TexPack_Current()), 0xFFFFFF00);
		_Print_int(6 + 4 * TEXT_CELL_W, 14, ms > 0 ? 1000 / ms : 0, 0xFFFFFF00); // _GetFrameRate() can be 0 or -1
		_Print_int(6 + 2 * TEXT_CELL_W, 22, (int)playerdata.x, 0xFFFFFF00);
		_Print_int(6 + 2 * TEXT_CELL_W, 30, (int)playerdata.y, 0xFFFFFF00);
		_Print_int(6 + 2 * TEXT_CELL_W, 38, (int)playerdata.z, 0xFFFFFF00);
	}
}

void debugtoggler() {
	debug_toggle = !debug_toggle;
}

#ifdef _WIN32
// Power3D creates its window with SCREEN_WIDTH x SCREEN_HEIGHT as the OUTER size,
// so the title bar, menu and borders eat into the picture. Grow the window so the
// CLIENT area is exactly the framebuffer size, and centre it.
// (The proper place for this is LibMain in P3D/power3d.asm.)
static void FitWindowToFramebuffer(void) {
    HWND hwnd = FindEngineWindow();
    RECT rc;
    LONG style, exstyle;
    int w, h;

    if (!hwnd) return;

    rc.left = 0; rc.top = 0; rc.right = SCREEN_WIDTH; rc.bottom = SCREEN_HEIGHT;
    style = GetWindowLongA(hwnd, GWL_STYLE);
    exstyle = GetWindowLongA(hwnd, GWL_EXSTYLE);
    AdjustWindowRectEx(&rc, (DWORD)style, GetMenu(hwnd) != NULL, (DWORD)exstyle);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;

    SetWindowPos(hwnd, NULL, (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2,
                 w, h, SWP_NOZORDER | SWP_NOACTIVATE);

    for (int pass = 0; pass < 3; pass++) {
        RECT client;
        int diff;
        if (!GetClientRect(hwnd, &client)) break;
        diff = SCREEN_HEIGHT - (client.bottom - client.top);
        if (diff == 0) break;
        h += diff;
        SetWindowPos(hwnd, NULL, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
    }
}
#endif

int main() {
 
    CameraInitData viewdata = {0};
    viewdata.flags = CAMERA_UPDATE_CALCULATE;
    viewdata.UpdateMode = 1;
    viewdata.vfov = 80;
    
    playerdata.width = 1.6f;
    playerdata.height = 1.8f;
    playerdata.eye_height = 0.9f;

    // --- textures: one BMP per bit depth, so all three loaders get used -------
    TexPack_Init();
    g_tex_wall    = TexPack_Register("gym_wall.bmp",  0xFF3060C0); // 24 bit
    g_tex_crate   = TexPack_Register("crate16.bmp",   0xFFC09040); // 16 bit (5-6-5)
    g_tex_floor   = TexPack_Register("gym_floor.bmp", 0xFF3060C0); //  8 bit (palette)
    g_tex_ceiling = TexPack_Register("gym_top.bmp",   0xFF021845);

    // --- the built-in room, then any *.lotcsmap files in maps\ next to the EXE
    BuildDefaultGym(&gym);
    Map_Init();
    ApplySpawn(&g_default_spawn);

    // camera
    make_camera(&viewport, &viewdata, &playerdata);
    _SetWindowTitle("Legacy of the Chaos Soul");
    _SetWindowIcon(500, 32, 32, 1);
    _SetWindowIcon(510, 16, 16, 0);
#ifdef _WIN32
    InstallPacksMenu();
    FitWindowToFramebuffer();
#endif
    _Timer_new(20);
    _SetFrameRate(16);
    _SetCoreProc(&gameloop, 1); // function 1 gets called 20 times a second
    _SetCoreProc(&videoloop, 2); // funtion 2 has no limit to how often it can get called
    _SetCoreProc(&debugtoggler, 3); // function 3 is only called when the debug menu option is selected
    _StartEngine();
    Render_FreeTextures();
    Map_Free(&gym);
    return 1;
}
