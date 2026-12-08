#include "player.h" // must be in front
#include <math.h>
#include <stdbool.h>
#include "power3d.h"
#include "collide.h"
#include "map.h"

typedef enum { AXIS_X, AXIS_Y, AXIS_Z } MoveAxis;

static float ClipMoveAxis(const CollisionTile *geoptr, int count, const AABB *pbb, float d, MoveAxis axis) {
	AABB tilebox;
	int i;
	for (i = 0; i < count; i++) {
		uint8_t kind = geoptr[i].flags & 0x0007;
		if (kind < 1 || kind > 4) continue;
		RegisterCollisionTile(&tilebox, (CollisionTile *)&geoptr[i]);
		if (axis == AXIS_Y)      d = AABB_clipYCollide(&tilebox, pbb, d);
		else if (axis == AXIS_X) d = AABB_clipXCollide(&tilebox, pbb, d);
		else                     d = AABB_clipZCollide(&tilebox, pbb, d);
	}
	return d;
}

static float DecelAxis(float v, float decel) {
	if (v < 0.0f) return (v + decel > 0.0f) ? 0.0f : (v + decel);
	return (v - decel < 0.0f) ? 0.0f : (v - decel);
}

void MovePlayer_xyz(Player *ps, LevelHeader *map) {

	/* Game loop runs at 20 TPS (dt = 0.05 s):
	 * terminal fall speed 9.8 m/s = 0.49 units/tick,
	 * gravity accel 9.8 m/s^2  = 0.0245 units/tick^2. */
	const float decel = 0.4f;
	const float max_fall_speed = -0.49f;
	const float gravity_accel = 0.0245f;
	const float step_height = 0.6f;
	AABB pbb, base_pbb;
	float dx, dy, dz;
	float wanted_dx, wanted_dy, wanted_dz;
	const CollisionTile *geoptr = NULL;
	int count = 0;
	bool grounded;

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
	wanted_dx = ps->Xmot;
	wanted_dy = ps->Ymot;
	wanted_dz = ps->Zmot;
	dx = wanted_dx;
	dy = wanted_dy;
	dz = wanted_dz;

	if (map && map->map_OffsetAddr && map->CollisionSize > 0) {
		geoptr = (const CollisionTile *)((const unsigned char *)map->map_OffsetAddr + map->CollisionOffset);
		count = map->CollisionSize;

		dy = ClipMoveAxis(geoptr, count, &pbb, dy, AXIS_Y);
		pbb.y0 += dy;
		pbb.y1 += dy;
		base_pbb = pbb;

		dx = ClipMoveAxis(geoptr, count, &pbb, dx, AXIS_X);
		pbb.x0 += dx;
		pbb.x1 += dx;

		dz = ClipMoveAxis(geoptr, count, &pbb, dz, AXIS_Z);
		grounded = (wanted_dy < 0.0f && dy > wanted_dy);

		/* Auto-step onto low ledges/stairs up to step_height when horizontally blocked. */
		if (!ps->god_mode && grounded && (dx != wanted_dx || dz != wanted_dz)) {
			AABB step_pbb = base_pbb;
			float up_dy = ClipMoveAxis(geoptr, count, &step_pbb, step_height, AXIS_Y);
			step_pbb.y0 += up_dy;
			step_pbb.y1 += up_dy;

			float step_dx = ClipMoveAxis(geoptr, count, &step_pbb, wanted_dx, AXIS_X);
			step_pbb.x0 += step_dx;
			step_pbb.x1 += step_dx;

			float step_dz = ClipMoveAxis(geoptr, count, &step_pbb, wanted_dz, AXIS_Z);
			step_pbb.z0 += step_dz;
			step_pbb.z1 += step_dz;

			float down_dy = ClipMoveAxis(geoptr, count, &step_pbb, -up_dy, AXIS_Y);
			float norm_d2 = dx * dx + dz * dz;
			float step_d2 = step_dx * step_dx + step_dz * step_dz;
			if (step_d2 > norm_d2 + 1e-6f) {
				dx = step_dx;
				dz = step_dz;
				dy += up_dy + down_dy;
			}
		}
	} else {
		grounded = false;
	}

	ps->x += dx;
	ps->y += dy;
	ps->z += dz;
	ps->bb = Get_AABB_Player(ps);

	ps->is_onground = grounded;
	if (ps->god_mode || ps->is_onground || (wanted_dy > 0.0f && dy < wanted_dy)) {
		ps->Ymot = 0.0f;
	}

	ps->Xmot = DecelAxis(ps->Xmot, decel);
	ps->Zmot = DecelAxis(ps->Zmot, decel);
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
