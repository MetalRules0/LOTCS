#include "player.h" // must be in front
#include <math.h>
#include <stdbool.h>
#include "power3d.h"
#include "collide.h"


void MovePlayer_xyz(Player *ps, LevelHeader *map) {

	float decel = 0.4f;
	float gravity = -0.49f;
	AABB tilebox;
	Vec3f newpos;
	 
	CollisionTile *geoptr;
	 
	newpos.x = ps->x + ps->Xmot;
	newpos.y = ps->y + ps->Ymot;
	newpos.z = ps->z + ps->Zmot;	
	 
	geoptr = (CollisionTile *)((unsigned char *) map->map_OffsetAddr + map->CollisionOffset);
	 
	 // getPlayerAABB(&newplayerbb, nx, ny, nz);
	for (int i = 0; i < map->CollisionSize; i++) {
     // AABB data gets overwritten every time a new tile is called so it doesn't really matter that much
		RegisterCollisionTile(&tilebox, &geoptr[i]);
		// correct the player's movement to comply with AABB
		Vec3f mc = getAABBClip(&ps->bb, &tilebox);
		// check for player direction in order to correct movement properly
	if (ps->Xmot < 0.0f) {
        newpos.x += mc.x;
	} else {
        newpos.x -= mc.x;
	}

    if (ps->Ymot < 0.0f) {
        newpos.y += mc.y;
	} else {
        newpos.y -= mc.y;
	}
    if (ps->Zmot < 0.0f) {
        newpos.z += mc.z;
	} else {
        newpos.z -= mc.z;
	}
    }

    ps->x = newpos.x;
    if (!ps->is_onground) {
		ps->y = newpos.y;
	}
    ps->z = newpos.z;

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
	box.y1 = source->y + source->height;
	box.y0 = source->y; // the player stands here
	return box;

}