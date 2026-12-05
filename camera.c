#include "camera.h" // for the header
#include <math.h> // must be in the c file because of function use

#define DEG2RAD 0.01745329251994329577f // player/camera angles are stored in degrees
#define RAD2DEG 57.29577951308232f

// Fills CameraControlMatrix with the camera's orientation and position:
//
//     row 0 = right axis      row 1 = up axis      row 2 = forward axis      row 3 = position
//
// World space is left-handed (+X right, +Y up, +Z forward at yaw 0). rot.y is the
// yaw (positive = turn right), rot.x the pitch (positive = look up), both in
// DEGREES. Roll (rot.z) is not used. The renderer (render.c) reads these rows.
static void build_camera_matrix(Camera *cam) {

    float pitch = cam->rot.x * DEG2RAD;
    float yaw   = cam->rot.y * DEG2RAD;
    float cp = cosf(pitch);
    float sp = sinf(pitch);
    float cy = cosf(yaw);
    float sy = sinf(yaw);
    Mat4f *m = &cam->CameraControlMatrix;

    // right   = ( cy,  0, -sy)
    m->m[0][0] = cy;       m->m[0][1] = 0.0f;  m->m[0][2] = -sy;      m->m[0][3] = 0.0f;
    // up      = cross(forward, right) = (-sp*sy, cp, -sp*cy)
    m->m[1][0] = -sp * sy; m->m[1][1] = cp;    m->m[1][2] = -sp * cy; m->m[1][3] = 0.0f;
    // forward = ( sy*cp, sp, cy*cp)
    m->m[2][0] = sy * cp;  m->m[2][1] = sp;    m->m[2][2] = cy * cp;  m->m[2][3] = 0.0f;
    // position
    m->m[3][0] = cam->pos.x;
    m->m[3][1] = cam->pos.y;
    m->m[3][2] = cam->pos.z;
    m->m[3][3] = 1.0f;
}

int make_camera(Camera *cam_out, CameraInitData *camDataPtr, Player *playerDataPtr) {

    cam_out->Config.flags = camDataPtr->flags;
    cam_out->Config.farClip = camDataPtr->farClip;
    cam_out->Config.nearClip = camDataPtr->nearClip;
    cam_out->Config.vfov = camDataPtr->vfov;
    cam_out->Config.viewHeight = camDataPtr->viewHeight;
    cam_out->Config.viewStartX = camDataPtr->viewStartX;
    cam_out->Config.viewStartY = camDataPtr->viewStartY;
    cam_out->Config.viewWidth = camDataPtr->viewWidth;

    // NOTE: Camera.flags is deliberately NOT copied from the init data. With
    // CAMERA_UPDATE_CALCULATE set, update_camera() derives the angles from the
    // player's motion vector, which is zeroed every tick, so the view would
    // never turn. That mode is unfinished.
    cam_out->flags = 0;

    cam_out->vfov = camDataPtr->vfov;
    cam_out->rot.x = playerDataPtr->xrot;
    cam_out->rot.y = playerDataPtr->yrot;
    cam_out->rot.z = 0.0f;
    cam_out->pos.x = playerDataPtr->x;
    cam_out->pos.y = playerDataPtr->y;
    cam_out->pos.z = playerDataPtr->z;

    build_camera_matrix(cam_out);

    return 1;

}

int update_camera (Camera *camptr, Player *pdata) {

    camptr->pos.x = pdata->x;
    camptr->pos.y = pdata->y;
    camptr->pos.z = pdata->z;

    camptr->rot.x = pdata->xrot;
    camptr->rot.y = pdata->yrot;

    if ((camptr->flags & CAMERA_UPDATE_CALCULATE) == CAMERA_UPDATE_CALCULATE) {

        // unfinished mode: angles from the motion vector (converted to degrees)
        camptr->rot.x = asinf(pdata->Ymot) * RAD2DEG;
        camptr->rot.y = atan2f(pdata->Xmot, pdata->Zmot) * RAD2DEG;

    }

    build_camera_matrix(camptr);

    return 1;

}
