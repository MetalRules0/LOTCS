#ifndef COLLISION_H
#define COLLISION_H
#include <stdint.h>
#include "power3d.h"
#include "map.h"
// remove duplicate includes

#define COLLISION_FLOOR 0x01
#define COLLISION_WALL_X 0x03
#define COLLISION_WALL_Z 0x02 
#define COLLISION_BOX 0x04

typedef struct {

	float x0;
	float y0;
	float z0;
	float x1;
	float y1;
	float z1;

} AABB;

typedef struct {

	uint8_t flags;
	uint8_t other;
	uint16_t zrot;
	uint32_t ReactProc;
	float xpos;
	float ypos;
	float zpos;
	float xsize;
	float zsize;
	float xrot;
	

} CollisionTile;


void RegisterCollisionTile(AABB *newtile, CollisionTile *oldtile);

Vec3f getAABBClip(AABB *a, AABB *b);

float AABB_clipXCollide(const AABB* a, const AABB* b, float x);
float AABB_clipYCollide(const AABB* a, const AABB* b, float y);
float AABB_clipZCollide(const AABB* a, const AABB* b, float x);


#endif
