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
#define MAP_EXT       ".wld"

// Texture slots are the order the textures are registered in main():
//   0 = gym_wall.bmp, 1 = crate16.bmp, 2 = gym_floor.bmp, 3 = gym_top.bmp
// A slot of -1 draws the box with its flat colour instead.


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


#endif
