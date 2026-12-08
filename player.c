#include "player.h" // must be in front
#include <math.h>
#include <stdbool.h>
#include "power3d.h"
#include "collide.h"


void MovePlayer_xyz(Player *ps, LevelHeader *map) {

	/* Game loop runs at 20 TPS (dt = 0.05 s):
	 * terminal fall speed 9.8 m/s = 0.49 units/tick,
	 * gravity accel 9.8 m/s^2  = 0.0245 units/tick^2. */
	const float decel = 0.4f;
	const float max_fall_speed = -0.49f;
	const float gravity_accel = 0.0245f;
	AABB tilebox;
	AABB pbb;
	float dx, dy, dz;
	float wanted_dy;
	CollisionTile *geoptr = NULL;
	int i;

	ps->PrevX = ps->x;
	ps->PrevY = ps->y;
	ps->PrevZ = ps->z;

	if (!ps->god_mode) {
		if (ps->Ymot - gravity_accel < max_fall_speed) {
			ps->Ymot = max_fall_speed;
		} else {
			ps->Ymot -= gravity_accel;
		}
	}

	pbb = Get_AABB_Player(ps);
	dx = ps->Xmot;
	dy = ps->Ymot;
	dz = ps->Zmot;
	wanted_dy = ps->Ymot;

	if (map && map->map_OffsetAddr && map->CollisionSize > 0) {
		geoptr = (CollisionTile *)((unsigned char *)map->map_OffsetAddr + map->CollisionOffset);

		for (i = 0; i < map->CollisionSize; i++) {
			if ((geoptr[i].flags & 0x0007) < 1 || (geoptr[i].flags & 0x0007) > 3) continue;
			RegisterCollisionTile(&tilebox, &geoptr[i]);
			dy = AABB_clipYCollide(&tilebox, &pbb, dy);
		}
		pbb.y0 += dy;
		pbb.y1 += dy;

		for (i = 0; i < map->CollisionSize; i++) {
			if ((geoptr[i].flags & 0x0007) < 1 || (geoptr[i].flags & 0x0007) > 3) continue;
			RegisterCollisionTile(&tilebox, &geoptr[i]);
			dx = AABB_clipXCollide(&tilebox, &pbb, dx);
		}
		pbb.x0 += dx;
		pbb.x1 += dx;

		for (i = 0; i < map->CollisionSize; i++) {
			if ((geoptr[i].flags & 0x0007) < 1 || (geoptr[i].flags & 0x0007) > 3) continue;
			RegisterCollisionTile(&tilebox, &geoptr[i]);
			dz = AABB_clipZCollide(&tilebox, &pbb, dz);
		}
	}

	ps->x += dx;
	ps->y += dy;
	ps->z += dz;
	ps->bb = Get_AABB_Player(ps);

	ps->is_onground = (wanted_dy < 0.0f && dy > wanted_dy);
	if (ps->god_mode || ps->is_onground || (wanted_dy > 0.0f && dy < wanted_dy)) {
		ps->Ymot = 0.0f;
	}

	// reduce over time but dont allow them to go away from 0, especally if negitive
	if (ps->Xmot < 0.0f) {
		if (ps->Xmot + decel > 0.0f) {
			ps->Xmot = 0.0f;
		} else {
			ps->Xmot += decel;
		}
	} else if (ps->Xmot - decel < 0.0f) {
		ps->Xmot = 0.0f;
	} else {
		ps->Xmot -= decel;
	}

	if (ps->Zmot < 0.0f) {
		if (ps->Zmot + decel > 0.0f) {
			ps->Zmot = 0.0f;
		} else {
			ps->Zmot += decel;
		}
	} else if (ps->Zmot - decel < 0.0f) {
		ps->Zmot = 0.0f;
	} else {
		ps->Zmot -= decel;
	}

}
//done
void TurnPlayer(Player *ps, float xamount, float yamount, float maxpitch, float minpitch) {
	
	 ps->yrot += xamount * 0.15f;
	 ps->xrot += yamount * 0.15f;
	 
	 if (ps->xrot > maxpitch) {
	 	ps->xrot = maxpitch;  
	 }	  
     if (ps->xrot < minpitch) {	
     	ps->xrot = minpitch;
	 } 
	 return;
}

void MovePlayer_Relative(Player *ps, float x, float z, float speed) {
    float d2 = x * x + z * z;
    if (d2 < 0.01f) return;

    float k = speed / sqrtf(d2);
    double s = sin(ps->yrot * 3.141592653589793f / 180.0f); //M_PI wasn't working
    double c = cos(ps->yrot * 3.141592653589793f / 180.0f);

    x *= k;
    z *= k;
    ps->Xmot = (float)(x * c + z * s);
    ps->Zmot = (float)(z * c - x * s);
}

AABB Get_AABB_Player(Player *source) {

	AABB box;
	box.x0 = source->x - (source->width / 2);
	box.z0 = source->z - (source->width / 2);
	box.x1 = source->x + (source->width / 2);
	box.z1 = source->z + (source->width / 2);
	box.y0 = source->y - source->eye_height;
	box.y1 = box.y0 + source->height;
	return box;

}