#include "player.h" // must be in front
#include <math.h>
#include <stdbool.h>
#include "power3d.h"
#include "collide.h"


void MovePlayer_xyz(Player *ps, LevelHeader *map) {

	float decel = 0.4f;
	float gravity = -0.49f;
	AABB tilebox;
	AABB pbb = Get_AABB_Player(ps);
	float dx = ps->Xmot;
	float dy = ps->Ymot;
	float dz = ps->Zmot;
	float wanted_dy = ps->Ymot;
	CollisionTile *geoptr;
	int i;

	geoptr = (CollisionTile *)((unsigned char *) map->map_OffsetAddr + map->CollisionOffset);

	for (i = 0; i < map->CollisionSize; i++) {
		RegisterCollisionTile(&tilebox, &geoptr[i]);
		dy = AABB_clipYCollide(&tilebox, &pbb, dy);
	}
	pbb.y0 += dy;
	pbb.y1 += dy;

	for (i = 0; i < map->CollisionSize; i++) {
		RegisterCollisionTile(&tilebox, &geoptr[i]);
		dx = AABB_clipXCollide(&tilebox, &pbb, dx);
	}
	pbb.x0 += dx;
	pbb.x1 += dx;

	for (i = 0; i < map->CollisionSize; i++) {
		RegisterCollisionTile(&tilebox, &geoptr[i]);
		dz = AABB_clipZCollide(&tilebox, &pbb, dz);
	}

	ps->x += dx;
	ps->y += dy;
	ps->z += dz;

	ps->is_onground = (wanted_dy < 0.0f && dy > wanted_dy);
	if (ps->is_onground) {
		ps->Ymot = 0.0f;
	}

	// reduce over time but dont allow them to go away from 0, especally if negitive
	if (ps->Xmot < 0.0f ) {
		if (ps->Xmot + decel > 0) {
			ps->Xmot = 0;
		} 
		else {
			 ps->Xmot += decel; 
			} 
		}
    else if (ps->Xmot - decel < 0.0f) {
		 
		ps->Xmot = 0;

	} else { 
		ps->Xmot -= decel; 
	}

    if (ps->Ymot - 0.03 < gravity) { 
		ps->Ymot = gravity; 
	} else { 
		ps->Ymot -= 0.03; 
	}

    if (ps->Zmot < 0.0f ) {
		if (ps->Zmot + decel > 0) {
			ps->Zmot = 0;
		} else { 
			ps->Zmot += decel; 
		} 
	} else if (ps->Zmot - decel < 0.0f) { 
		ps->Zmot = 0; 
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