#include "map.h"
#include "collide.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#define MAP_HEADER_SIZE 44
#define MAP_BOX_SIZE    36

#define MAP_BOX_BOTTOM  0x01 // draw the -Y face too (default)

typedef struct {
	char     magic[4];      // "LOTM"
	uint16_t version;
	uint16_t header_size;
	uint32_t box_count;
	float    spawn_x, spawn_y, spawn_z;
	float    spawn_yaw, spawn_pitch;
	float    kill_y;
	uint32_t sky_color;
	uint32_t reserved;
} MapFileHeader;

typedef struct {
	float    x0, z0, x1, z1; // footprint (min/max)
	float    y0, y1;         // vertical extent
	uint32_t color;          // flat colour (0xFFRRGGBB) used when a slot is -1
	int16_t  tex_x;          // texture slot for the +-X faces
	int16_t  tex_z;          // texture slot for the +-Z faces
	int16_t  tex_top;        // texture slot for the top / bottom faces
	uint8_t  collide;
	uint8_t  flags;
} MapBox;

// Layout checks: the python side packs these fields without padding.
typedef char map_header_size_check[(sizeof(MapFileHeader) == MAP_HEADER_SIZE) ? 1 : -1];
typedef char map_box_size_check[(sizeof(MapBox) == MAP_BOX_SIZE) ? 1 : -1];

#define MAP_PATH_MAX 600

static char g_dir[MAP_PATH_MAX];
static char g_paths[MAP_MAX_FILES][MAP_PATH_MAX];
static char g_labels[MAP_MAX_FILES][MAP_NAME_MAX];
static int  g_count = 0;
static char g_error[128];

static int fail(const char *msg) {
	size_t n = strlen(msg);
	if (n >= sizeof(g_error)) n = sizeof(g_error) - 1;
	memcpy(g_error, msg, n);
	g_error[n] = 0;
	return -1;
}

const char *Map_LastError(void) {
	return g_error;
}

static int lower(int c) {
	return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int ci_compare(const char *a, const char *b) {
	while (*a && *b && lower((unsigned char)*a) == lower((unsigned char)*b)) { a++; b++; }
	return lower((unsigned char)*a) - lower((unsigned char)*b);
}

static int join(char *out, size_t size, const char *a, const char *b) {
	size_t la = strlen(a), lb = strlen(b);
	size_t need = la + lb + 2;
	if (need > size) return 0;
	memcpy(out, a, la);
	out[la] = 0;
	if (la && out[la - 1] != '\\') { out[la++] = '\\'; out[la] = 0; }
	memcpy(out + la, b, lb + 1);
	return 1;
}

static void make_label(char *out, const char *file) {
	size_t n = strlen(file);
	size_t ext = strlen(MAP_EXT);
	if (n > ext && ci_compare(file + n - ext, MAP_EXT) == 0) n -= ext;
	if (n >= MAP_NAME_MAX) n = MAP_NAME_MAX - 1;
	memcpy(out, file, n);
	out[n] = 0;
}

void Map_Init(void) {
	char exe[MAP_PATH_MAX];
	DWORD n;
	size_t len = 0;

	g_dir[0] = 0;
	n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof(exe));
	if (n > 0 && n < sizeof(exe)) {
		char *slash = strrchr(exe, '\\');
		if (slash) {
			slash[1] = 0;
			len = strlen(exe);
		}
	}
	if (len > 0 && len + 5 < sizeof(g_dir)) {
		memcpy(g_dir, exe, len);
		strcpy(g_dir + len, "maps\\");
	}
	Map_Scan();
}

int Map_Scan(void) {
	WIN32_FIND_DATAA fd;
	HANDLE h;
	char pattern[MAP_PATH_MAX];

	g_count = 0;
	if (g_dir[0] == 0) return 0;
	if (!join(pattern, sizeof(pattern), g_dir, "*" MAP_EXT)) return 0;

	h = FindFirstFileA(pattern, &fd);
	if (h == INVALID_HANDLE_VALUE) return 0;
	do {
		int i;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		if (g_count >= MAP_MAX_FILES) break;
		if (!join(g_paths[g_count], sizeof(g_paths[g_count]), g_dir, fd.cFileName)) continue;
		make_label(g_labels[g_count], fd.cFileName);
		g_count++;
		// keep the list alphabetical, like the texture pack list
		for (i = g_count - 1; i > 0; i--) {
			char tmp_path[MAP_PATH_MAX];
			char tmp_label[MAP_NAME_MAX];
			if (ci_compare(g_labels[i - 1], g_labels[i]) <= 0) break;
			memcpy(tmp_path, g_paths[i - 1], sizeof(tmp_path));
			memcpy(tmp_label, g_labels[i - 1], sizeof(tmp_label));
			memcpy(g_paths[i - 1], g_paths[i], sizeof(tmp_path));
			memcpy(g_labels[i - 1], g_labels[i], sizeof(tmp_label));
			memcpy(g_paths[i], tmp_path, sizeof(tmp_path));
			memcpy(g_labels[i], tmp_label, sizeof(tmp_label));
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	return g_count;
}

int Map_Count(void) {
	return g_count;
}

const char *Map_Label(int index) {
	if (index < 0 || index >= g_count) return "";
	return g_labels[index];
}

const char *Map_Path(int index) {
	if (index < 0 || index >= g_count) return "";
	return g_paths[index];
}

void Map_Free(LevelHeader *map) {
	if (map->map_OffsetAddr) {
		VirtualFree(map->map_OffsetAddr, 0, MEM_RELEASE);
	}
	memset(map, 0, sizeof(*map));
}

static int alloc_level(LevelHeader *m, int render_count, int collision_count) {
	size_t collision_bytes = (size_t)collision_count * sizeof(CollisionTile);
	size_t render_offset = (128u + collision_bytes + 15u) & ~(size_t)15u;
	size_t total = render_offset + (size_t)render_count * sizeof(RenderTile);
	void *memory;

	if (total > 0x7FFFFFFFu) return 0;

	memory = VirtualAlloc(NULL, total, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (memory == NULL) return 0;

	memset(m, 0, sizeof(*m));
	m->CollisionOffset = 128;
	m->RenderOffset = (int)render_offset;
	m->totalmapsize = (int)total;
	m->map_OffsetAddr = (int *)memory;
	m->sky_color = (int)SKYCOLOR;
	return 1;
}

static Vec3f V3(float x, float y, float z) {
	Vec3f v;
	v.x = x; v.y = y; v.z = z;
	return v;
}

// One texture repeat every MAP_TEXTURE_UNITS world units, so large floors and
// walls tile instead of stretching a single image across the whole face.
// Offsets come from the box's world coordinates, so the pattern stays lined up
// across adjacent boxes (a wall split into pieces does not restart the texture).
#define MAP_TEXTURE_UNITS 2.0f

// Same geometry as AddQuad() in main.c: p0..p3 clockwise from the visible side,
// with p0 = bottom-left and p1 = top-left. u/v are in texture repeats.
static void emit_quad(LevelHeader *m, Vec3f p0, Vec3f p1, Vec3f p2, Vec3f p3,
                      int texture, uint32_t color,
                      float u0, float v0, float u1, float v1) {
	RenderTile *dst = (RenderTile *)((unsigned char *)m->map_OffsetAddr + m->RenderOffset);
	RenderTile t;

	memset(&t, 0, sizeof(t));
	t.flags = RT_VISIBLE;
	t.texture = texture;
	t.color = color;

	t.a = p0; t.uva.u = u0; t.uva.v = v0; // bottom-left
	t.b = p1; t.uvb.u = u0; t.uvb.v = v1; // top-left
	t.c = p2; t.uvc.u = u1; t.uvc.v = v1; // top-right
	dst[m->RenderSize++] = t;

	t.a = p0; t.uva.u = u0; t.uva.v = v0;
	t.b = p2; t.uvb.u = u1; t.uvb.v = v1;
	t.c = p3; t.uvc.u = u1; t.uvc.v = v0;
	dst[m->RenderSize++] = t;
}

// Same six faces as AddBox() in main.c, reusing its exact winding.
static void emit_box(LevelHeader *m, const MapBox *b) {
	const int tx = b->tex_x;
	const int tz = b->tex_z;
	const int ty = b->tex_top;
	const uint32_t col = b->color;
	const float s = 1.0f / MAP_TEXTURE_UNITS;
	const float v0 = b->y0 * s; // bottom edge of side faces
	const float v1 = b->y1 * s; // top edge of side faces

	// -Z face: u runs +X
	emit_quad(m, V3(b->x0, b->y0, b->z0), V3(b->x0, b->y1, b->z0), V3(b->x1, b->y1, b->z0), V3(b->x1, b->y0, b->z0), tz, col, b->x0 * s, v0, b->x1 * s, v1);
	// +Z face: u runs -X (the face is seen from the other side)
	emit_quad(m, V3(b->x1, b->y0, b->z1), V3(b->x1, b->y1, b->z1), V3(b->x0, b->y1, b->z1), V3(b->x0, b->y0, b->z1), tz, col, -b->x1 * s, v0, -b->x0 * s, v1);
	// +X face: u runs +Z
	emit_quad(m, V3(b->x1, b->y0, b->z0), V3(b->x1, b->y1, b->z0), V3(b->x1, b->y1, b->z1), V3(b->x1, b->y0, b->z1), tx, col, b->z0 * s, v0, b->z1 * s, v1);
	// -X face: u runs -Z
	emit_quad(m, V3(b->x0, b->y0, b->z1), V3(b->x0, b->y1, b->z1), V3(b->x0, b->y1, b->z0), V3(b->x0, b->y0, b->z0), tx, col, -b->z1 * s, v0, -b->z0 * s, v1);
	// +Y face (top): u runs +X, v runs -Z (so the texture is upright from above)
	emit_quad(m, V3(b->x0, b->y1, b->z0), V3(b->x0, b->y1, b->z1), V3(b->x1, b->y1, b->z1), V3(b->x1, b->y1, b->z0), ty, col, b->x0 * s, -b->z0 * s, b->x1 * s, -b->z1 * s);
	// -Y face (bottom): u runs +X, v runs +Z
	if (b->flags & MAP_BOX_BOTTOM) {
		emit_quad(m, V3(b->x0, b->y0, b->z1), V3(b->x0, b->y0, b->z0), V3(b->x1, b->y0, b->z0), V3(b->x1, b->y0, b->z1), ty, col, b->x0 * s, b->z1 * s, b->x1 * s, b->z0 * s);
	}
}

static void emit_collision(LevelHeader *m, const MapBox *b) {
	CollisionTile *dst = (CollisionTile *)((unsigned char *)m->map_OffsetAddr + m->CollisionOffset);
	CollisionTile box;

	memset(&box, 0, sizeof(box));
	box.flags = COLLISION_BOX;
	box.xpos = (b->x0 + b->x1) * 0.5f;
	box.ypos = (b->y0 + b->y1) * 0.5f;
	box.zpos = (b->z0 + b->z1) * 0.5f;
	box.xsize = b->x1 - b->x0;
	box.xrot = b->y1 - b->y0;
	box.zsize = b->z1 - b->z0;
	dst[m->CollisionSize++] = box;
}

static int bad_float(float v) {
	return v != v || v > 100000.0f || v < -100000.0f;
}

static int valid_box(const MapBox *b) {
	if (bad_float(b->x0) || bad_float(b->z0) || bad_float(b->x1) || bad_float(b->z1) ||
	    bad_float(b->y0) || bad_float(b->y1)) return 0;
	if (!(b->x0 < b->x1) || !(b->z0 < b->z1) || !(b->y0 < b->y1)) return 0;
	if (b->tex_x < -1 || b->tex_x > 3) return 0;
	if (b->tex_z < -1 || b->tex_z > 3) return 0;
	if (b->tex_top < -1 || b->tex_top > 3) return 0;
	return 1;
}

int Map_LoadFile(const char *path, LevelHeader *out, MapSpawn *spawn) {
	FILE *f;
	MapFileHeader h;
	MapBox boxes[MAP_MAX_BOXES];
	int i, render_count = 0, collision_count = 0;

	memset(out, 0, sizeof(*out));
	memset(spawn, 0, sizeof(*spawn));
	g_error[0] = 0;

	f = fopen(path, "rb");
	if (!f) return fail("cannot open map file");

	if (fread(&h, sizeof(h), 1, f) != 1) { fclose(f); return fail("map file is too short"); }
	if (memcmp(h.magic, "LOTM", 4) != 0) { fclose(f); return fail("not a LOTCS map file"); }
	if (h.version != 1) { fclose(f); return fail("unsupported map version"); }
	if (h.header_size != MAP_HEADER_SIZE) { fclose(f); return fail("unsupported map header"); }
	if (h.box_count > MAP_MAX_BOXES) { fclose(f); return fail("map has too many boxes"); }
	if (h.box_count > 0 &&
	    fread(boxes, sizeof(MapBox), h.box_count, f) != h.box_count) {
		fclose(f);
		return fail("map file ends early");
	}
	fclose(f);

	for (i = 0; i < (int)h.box_count; i++) {
		if (!valid_box(&boxes[i])) return fail("map contains an invalid box");
		render_count += 10 + ((boxes[i].flags & MAP_BOX_BOTTOM) ? 2 : 0);
		if (boxes[i].collide) collision_count++;
	}

	if (!alloc_level(out, render_count, collision_count)) return fail("out of memory");

	for (i = 0; i < (int)h.box_count; i++) {
		emit_box(out, &boxes[i]);
		if (boxes[i].collide) emit_collision(out, &boxes[i]);
	}

	out->sky_color = (int)h.sky_color;
	out->width = 0.0f;
	out->depth = 0.0f;
	out->height = 0.0f;

	spawn->x = h.spawn_x;
	spawn->y = h.spawn_y;
	spawn->z = h.spawn_z;
	spawn->yaw = h.spawn_yaw;
	spawn->pitch = h.spawn_pitch;
	spawn->kill_y = h.kill_y;
	spawn->sky_color = h.sky_color;
	return 0;
}

int Map_LoadIndex(int index, LevelHeader *out, MapSpawn *spawn) {
	if (index < 0 || index >= g_count) return fail("no such map");
	return Map_LoadFile(g_paths[index], out, spawn);
}
