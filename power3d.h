/*
Power3D Engine Library Header
*/

#ifndef POWERX3D_H
#define POWERX3D_H

#include <stdint.h>

// Functions exported by Power3D.dll. The macro is empty off-Windows so the
// renderer can be compiled and tested natively (see tests/).
#ifdef _WIN32
#define P3D_IMPORT __declspec(dllimport)
#else
#define P3D_IMPORT
#endif

#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 360

#define SKYCOLOR 0xFF8899DD
#define GRASSCOLOR 0xFF66EE88
#define WALLCOLOR 0xFFAA4466

#define MAP_ID_MAX_LEN 7
#define TEXT_CELL_W 8 // pixels advanced per character
#define TEXT_CELL_H 8 // pixels advanced per new line
#define CAMERA_UPDATE_CALCULATE 4

#define LKEY_UP 1
#define LKEY_DOWN 2
#define LKEY_RIGHT 3
#define LKEY_LEFT 4
#define LKEY_A 5
#define LKEY_B 6
#define LKEY_R 7
#define LKEY_L 8
#define LKEY_PAUSE 9
#define LKEY_MISC 10

typedef struct {

	uint16_t x;
	uint16_t y;

} Vec2s;

typedef struct {

	float x;
	float y;

} Vec2f;

typedef struct {

	float x;
	float y;
	float z;

} Vec3f, vec3_t;

typedef struct {

	float x;
	float y;
	float z;
	float w;

} Vec4f, vec4_t;

// Row-major 4x4 matrix. Same memory layout as the old x0,y0,z0,w0,x1.. fields
// and as Mat4_t in P3D/common.inc, m[row][column].
typedef struct {

	float m[4][4];

} Mat4f, mat4_t;


typedef struct {

	uint32_t color;
	Vec2s a;
	Vec2s b;
	Vec2s c;

} WirePolygon;

typedef struct {
    float u;
    float v;
} tex2_t;

// RenderTile.flags
#define RT_VISIBLE     0x01 // tile is drawn (zeroed / unused tiles are skipped)
#define RT_DOUBLESIDED 0x02 // draw both faces (default: back faces are culled)

#define RT_NO_TEXTURE (-1)

// One triangle of level geometry (world space).
// Winding: vertices a,b,c run CLOCKWISE when seen from the side that must be
// visible (left-handed, Y up, +Z forward - the same space the player lives in).
typedef struct {

	uint32_t flags;    // RT_*
	Vec3f a;           // world-space vertices
	Vec3f b;
	Vec3f c;
	tex2_t uva;        // texture coordinates, 1.0 = one repeat of the texture
	tex2_t uvb;
	tex2_t uvc;
	uint32_t color;    // 0xFFRRGGBB, used when texture == RT_NO_TEXTURE
	int32_t texture;   // id from Render_LoadTexture(), or RT_NO_TEXTURE
	uint32_t type;	   // contains info about the type
	uint32_t sound;    // sound that plays when someone walks on it
	uint64_t padding; 
	uint64_t padding_2;
	uint64_t misc;
	int64_t misc_signed;
	Vec4f unused;      // must be 128 bytes
	

} RenderTile;


typedef struct {

	uint32_t modelTreeRoot;
	uint32_t hitAssetCollisionoffset;
    uint32_t hitAssetZoneOffset;
	void *totalmapsize;
	uint32_t main;
	uint32_t entryList;
	int entrycount;
	char unk_1C[12];
    char** modelNameList;
    char** colliderNameList;
    char** zoneNameList;
	char unk_34[4];
	uint32_t background;
	float width;
	float height;
	float depth;



} MapSettings;

typedef struct {

	int flags;
	int CollisionOffset;
	int RenderOffset;
	int CollisionSize;
	int RenderSize;
	int *backround;
	int sky_color;
	int totalmapsize;
	float width;
	float height;
	float depth;
	int* map_OffsetAddr;


} LevelHeader;

P3D_IMPORT void _StartEngine();
P3D_IMPORT int _SetCoreProc(void (*funcptr)(), char type);
P3D_IMPORT void _SetWindowTitle(char* WindowTitle);
P3D_IMPORT void _SetWindowIcon(int WindowIcon, int Width, int Height, int SetLargeIcon);
P3D_IMPORT void _Timer_new(int TPS);
P3D_IMPORT void _SetFrameRate(int FrameRate);
P3D_IMPORT int _GetFrameRate();
P3D_IMPORT void _DrawLine(short x0, short y0, short x1, short y1, uint32_t color, uint32_t vbuffer);
P3D_IMPORT void _DrawWirePolygon(WirePolygon *polygon);
P3D_IMPORT void _SetPixel(short x, short y, uint32_t color);
P3D_IMPORT int _iskeydown(short key); //changed to a short
P3D_IMPORT void _DrawSky(uint32_t flags, uint32_t color); // don't worry about flags for now 

// Pointer to the main video layer: SCREEN_WIDTH * SCREEN_HEIGHT uint32_t pixels
// (0xFFRRGGBB), top row first. NULL until _StartEngine() has created the display,
// so only call it from the core procs (e.g. the video loop).
P3D_IMPORT void *_GetFrameBuffer(void);

// Text API: 8x8 font, transparent background, clipped to the screen (x/y may be negative)
P3D_IMPORT void _Print_char(int x, int y, int ch, uint32_t color);
P3D_IMPORT int _Print_string(int x, int y, const char *str, uint32_t color); // '\n' starts a new line, returns chars drawn
P3D_IMPORT void _Print_int(int x, int y, int value, uint32_t color);

// Add vec2_t definition
typedef Vec2f vec2_t;

typedef struct {
    vec4_t points[3];
    tex2_t texcoords[3];
} triangle_t;

#define NUM_PLANES 6

typedef Mat4f mat4f;

#endif
