#include "collide.h" // swapped them

void RegisterCollisionTile(AABB *newtile, CollisionTile *oldtile) {

	newtile->x0 = 0.0f;
	newtile->y0 = 0.0f;
	newtile->z0 = 0.0f;
	newtile->x1 = 0.0f;
	newtile->y1 = 0.0f;
	newtile->z1 = 0.0f;

	// floor collision
	if ((oldtile->flags & 0x0007) == 1)  {
		newtile->y0 = oldtile->ypos;
		newtile->y1 = oldtile->ypos;
		newtile->x0 = oldtile->xpos - (oldtile->xsize / 2);
		newtile->x1 = oldtile->xpos + (oldtile->xsize / 2);
		newtile->z0 = oldtile->zpos - (oldtile->zsize / 2);
		newtile->z1 = oldtile->zpos + (oldtile->zsize / 2);
		return;
	} else if ((oldtile->flags & 0x0007) == 2) {
		newtile->x0 = oldtile->xpos;
		newtile->x1 = oldtile->xpos;
		newtile->y0 = oldtile->ypos - (oldtile->xsize / 2);
		newtile->y1 = oldtile->ypos + (oldtile->xsize / 2);
		newtile->z0 = oldtile->zpos - (oldtile->zsize / 2);
		newtile->z1 = oldtile->zpos + (oldtile->zsize / 2);
		return;
	} else if ((oldtile->flags & 0x0007) == 3) {
		newtile->z0 = oldtile->zpos;
		newtile->z1 = oldtile->zpos;
		newtile->y0 = oldtile->ypos - (oldtile->xsize / 2);
		newtile->y1 = oldtile->ypos + (oldtile->xsize / 2);
		newtile->x0 = oldtile->xpos - (oldtile->zsize / 2);
		newtile->x1 = oldtile->xpos + (oldtile->zsize / 2);
		return;
	} else if ((oldtile->flags & 0x0007) == 4) {
		/* Solid axis-aligned box: xrot carries ysize. */
		newtile->x0 = oldtile->xpos - (oldtile->xsize / 2);
		newtile->x1 = oldtile->xpos + (oldtile->xsize / 2);
		newtile->y0 = oldtile->ypos - (oldtile->xrot / 2);
		newtile->y1 = oldtile->ypos + (oldtile->xrot / 2);
		newtile->z0 = oldtile->zpos - (oldtile->zsize / 2);
		newtile->z1 = oldtile->zpos + (oldtile->zsize / 2);
		return;
	}
}
  
Vec3f getAABBClip(AABB *a, AABB *b) {

      Vec3f v;

      if ( a->x0 <= b->x1 && a->x1 >= b->x0 ) {
            v.x = a->x1 - b->x0;
      } else {
            v.x = 0;       
      }
      
      if (a->y0 <= b->y1 && a->y1 >= b->y0) {
            v.y = a->y1 - b->y0;
      } else {
            v.y = 0;     
      }
      
      if ( a->z0 <= b->z1 && a->z1 >= b->z0 ) {
            v.z = a->z1 - b->z0;
      } else {
            v.z = 0;       
      }
      
      return v;
      
}
/*
void Get_AABB_Clip_Collide(AABB *a, AABB *b, Vec3f *in) {

	in->x = AABB_clipXCollide(a, b, in->x);
	in->y = AABB_clipYCollide(a, b, in->y);
	in->z = AABB_clipZCollide(a, b, in->z);
            
}
*/
float AABB_clipXCollide(const AABB* a, const AABB* b, float x) {
    const float eps = 1e-4f;
    if (b->y1 <= a->y0 || b->y0 >= a->y1) return x;
    if (b->z1 <= a->z0 || b->z0 >= a->z1) return x;

    if (x > 0.0f && b->x1 <= a->x0 + eps) {
        float d = a->x0 - b->x1;
        return (d < x) ? d : x;
    }
    if (x < 0.0f && b->x0 >= a->x1 - eps) {
        float d = a->x1 - b->x0;
        return (d > x) ? d : x;
    }
    return x;
}

float AABB_clipYCollide(const AABB* a, const AABB* b, float y) {
    /* Small tolerance prevents float32 rounding from sinking feet below zero-thickness floors. */
    const float eps = 1e-4f;
    if (b->x1 <= a->x0 || b->x0 >= a->x1) return y;
    if (b->z1 <= a->z0 || b->z0 >= a->z1) return y;

    if (y > 0.0f && b->y1 <= a->y0 + eps) {
        float d = a->y0 - b->y1;
        return (d < y) ? d : y;
    }
    if (y < 0.0f && b->y0 >= a->y1 - eps) {
        float d = a->y1 - b->y0;
        return (d > y) ? d : y;
    }
    return y;
}


float AABB_clipZCollide(const AABB* a, const AABB* b, float z) {
    const float eps = 1e-4f;
    if (b->y1 <= a->y0 || b->y0 >= a->y1) return z;
    if (b->x1 <= a->x0 || b->x0 >= a->x1) return z;

    if (z > 0.0f && b->z1 <= a->z0 + eps) {
        float d = a->z0 - b->z1;
        return (d < z) ? d : z;
    }
    if (z < 0.0f && b->z0 >= a->z1 - eps) {
        float d = a->z1 - b->z0;
        return (d > z) ? d : z;
    }
    return z;
}


