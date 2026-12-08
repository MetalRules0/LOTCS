#ifndef MAP_H
#define MAP_H

// Map files (*.lotcsmap) live in a "maps" folder next to LOTCS.EXE.
// A map is a list of axis-aligned boxes (render + collision) plus a spawn.
// The map maker (python, in "map maker") writes these files.

#include <stdint.h>
#include "power3d.h"

#define MAP_MAX_FILES 32
#define MAP_NAME_MAX  64
#define MAP_MAX_BOXES 170
#define MAP_EXT       ".lotcsmap"

// Texture slots are the order the textures are registered in main():
//   0 = gym_wall.bmp, 1 = crate16.bmp, 2 = gym_floor.bmp, 3 = gym_top.bmp
// A slot of -1 draws the box with its flat colour instead.
#define MAP_TEX_WALL    0
#define MAP_TEX_CRATE   1
#define MAP_TEX_FLOOR   2
#define MAP_TEX_CEILING 3


typedef struct {
	float x, y, z;     // spawn position of the FEET
	float yaw, pitch;  // start view angles, degrees
	float kill_y;      // fall below this y and the player respawns
	uint32_t sky_color;
} MapSpawn;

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
	MapSpawn spawn;

} LevelHeader;



void Map_Init(void);
int  Map_Scan(void);
int  Map_Count(void);
const char *Map_Label(int index);
const char *Map_Path(int index);
const char *Map_LastError(void);

// 0 on success, negative on failure. Allocates a fresh level; free it with Map_Free().
int Map_LoadIndex(int index, LevelHeader *out, MapSpawn *spawn);
int Map_LoadFile(const char *path, LevelHeader *out, MapSpawn *spawn);
void Map_Free(LevelHeader *map);

#endif
