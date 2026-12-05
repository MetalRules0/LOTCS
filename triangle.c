#include "triangle.h"
#include "vmath.h"
#include <math.h>
#include <string.h>

// ===========================================================================
// frame state
// ===========================================================================
static uint32_t *g_fb = 0;
static float g_zbuf[SCREEN_WIDTH * SCREEN_HEIGHT]; // 1/z, larger = nearer, 0 = nothing drawn

static double g_focal = 1.0;
static double g_cx = SCREEN_WIDTH * 0.5;
static double g_cy = SCREEN_HEIGHT * 0.5;

static unsigned long g_pixels_drawn = 0;
#ifdef RASTER_STATS
#define STAT_PIXEL() (g_pixels_drawn++)
#else
#define STAT_PIXEL() ((void)0)
#endif

unsigned long Raster_PixelsDrawn(void) { return g_pixels_drawn; }

void Raster_BeginFrame(uint32_t *framebuffer) {
    g_fb = framebuffer;
    memset(g_zbuf, 0, sizeof(g_zbuf)); // 0.0f is all-zero bits
    g_pixels_drawn = 0;
}

// ===========================================================================
// frustum planes + polygon clipping
// ===========================================================================
enum {
    LEFT_FRUSTUM_PLANE,
    RIGHT_FRUSTUM_PLANE,
    TOP_FRUSTUM_PLANE,
    BOTTOM_FRUSTUM_PLANE,
    NEAR_FRUSTUM_PLANE,
    FAR_FRUSTUM_PLANE
};

static plane_t frustum_planes[NUM_PLANES];

///////////////////////////////////////////////////////////////////////////////
// Frustum planes are defined by a point and a normal vector. A point is
// INSIDE a plane when dot(p - point, normal) >= 0.
///////////////////////////////////////////////////////////////////////////////
// Near plane   :  P=(0, 0, znear), N=(0, 0,  1)
// Far plane    :  P=(0, 0, zfar),  N=(0, 0, -1)
// Top plane    :  P=(0, 0, 0),     N=(0, -cos(fovy/2), sin(fovy/2))
// Bottom plane :  P=(0, 0, 0),     N=(0,  cos(fovy/2), sin(fovy/2))
// Left plane   :  P=(0, 0, 0),     N=( cos(fovx/2), 0, sin(fovx/2))
// Right plane  :  P=(0, 0, 0),     N=(-cos(fovx/2), 0, sin(fovx/2))
///////////////////////////////////////////////////////////////////////////////
void init_frustum_planes(float fov_x, float fov_y, float z_near, float z_far) {
    float cos_half_fov_x = cosf(fov_x / 2);
    float sin_half_fov_x = sinf(fov_x / 2);
    float cos_half_fov_y = cosf(fov_y / 2);
    float sin_half_fov_y = sinf(fov_y / 2);

    frustum_planes[LEFT_FRUSTUM_PLANE].point = vec3_new(0, 0, 0);
    frustum_planes[LEFT_FRUSTUM_PLANE].normal = vec3_new(cos_half_fov_x, 0, sin_half_fov_x);

    frustum_planes[RIGHT_FRUSTUM_PLANE].point = vec3_new(0, 0, 0);
    frustum_planes[RIGHT_FRUSTUM_PLANE].normal = vec3_new(-cos_half_fov_x, 0, sin_half_fov_x);

    frustum_planes[TOP_FRUSTUM_PLANE].point = vec3_new(0, 0, 0);
    frustum_planes[TOP_FRUSTUM_PLANE].normal = vec3_new(0, -cos_half_fov_y, sin_half_fov_y);

    frustum_planes[BOTTOM_FRUSTUM_PLANE].point = vec3_new(0, 0, 0);
    frustum_planes[BOTTOM_FRUSTUM_PLANE].normal = vec3_new(0, cos_half_fov_y, sin_half_fov_y);

    frustum_planes[NEAR_FRUSTUM_PLANE].point = vec3_new(0, 0, z_near);
    frustum_planes[NEAR_FRUSTUM_PLANE].normal = vec3_new(0, 0, 1);

    frustum_planes[FAR_FRUSTUM_PLANE].point = vec3_new(0, 0, z_far);
    frustum_planes[FAR_FRUSTUM_PLANE].normal = vec3_new(0, 0, -1);
}

void Raster_SetProjection(float vfov_deg, float z_near, float z_far) {
    static float last_fov = -1.0f, last_near = -1.0f, last_far = -1.0f;
    float fov_y, fov_x, aspect, half_tan;

    if (vfov_deg == last_fov && z_near == last_near && z_far == last_far) return;
    last_fov = vfov_deg; last_near = z_near; last_far = z_far;

    if (vfov_deg < 1.0f || vfov_deg > 170.0f) vfov_deg = 80.0f;

    aspect = (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT;
    fov_y = vfov_deg * 0.01745329251994329577f;
    half_tan = tanf(fov_y * 0.5f);
    fov_x = 2.0f * atanf(half_tan * aspect);

    g_focal = (SCREEN_HEIGHT * 0.5) / (double)half_tan;
    g_cx = SCREEN_WIDTH * 0.5;
    g_cy = SCREEN_HEIGHT * 0.5;

    init_frustum_planes(fov_x, fov_y, z_near, z_far);
}

polygon_t polygon_from_triangle(vec3_t v0, vec3_t v1, vec3_t v2, tex2_t t0, tex2_t t1, tex2_t t2) {
    polygon_t polygon;
    memset(&polygon, 0, sizeof(polygon));
    polygon.vertices[0] = v0;
    polygon.vertices[1] = v1;
    polygon.vertices[2] = v2;
    polygon.texcoords[0] = t0;
    polygon.texcoords[1] = t1;
    polygon.texcoords[2] = t2;
    polygon.num_vertices = 3;
    return polygon;
}

void triangles_from_polygon(polygon_t *polygon, triangle_t triangles[], int *num_triangles) {
    int i;
    for (i = 0; i < polygon->num_vertices - 2; i++) {
        int index0 = 0;
        int index1 = i + 1;
        int index2 = i + 2;

        triangles[i].points[0] = vec4_from_vec3(polygon->vertices[index0]);
        triangles[i].points[1] = vec4_from_vec3(polygon->vertices[index1]);
        triangles[i].points[2] = vec4_from_vec3(polygon->vertices[index2]);

        triangles[i].texcoords[0] = polygon->texcoords[index0];
        triangles[i].texcoords[1] = polygon->texcoords[index1];
        triangles[i].texcoords[2] = polygon->texcoords[index2];
    }
    *num_triangles = polygon->num_vertices > 2 ? polygon->num_vertices - 2 : 0;
}

static float float_lerp(float a, float b, float t) {
    return a + t * (b - a);
}

// Sutherland-Hodgman against one plane. A vertex exactly ON the plane counts as
// inside (the original dropped those, shaving slivers off polygons).
static void clip_polygon_against_plane(polygon_t *polygon, int plane) {
    vec3_t plane_point = frustum_planes[plane].point;
    vec3_t plane_normal = frustum_planes[plane].normal;

    vec3_t inside_vertices[MAX_NUM_POLY_VERTICES];
    tex2_t inside_texcoords[MAX_NUM_POLY_VERTICES];
    int num_inside_vertices = 0;
    int i;

    int prev = polygon->num_vertices - 1;
    float previous_dot;

    if (polygon->num_vertices < 3) { polygon->num_vertices = 0; return; }

    previous_dot = vec3_dot(vec3_sub(polygon->vertices[prev], plane_point), plane_normal);

    for (i = 0; i < polygon->num_vertices; i++) {
        float current_dot = vec3_dot(vec3_sub(polygon->vertices[i], plane_point), plane_normal);

        // the edge prev -> i crosses the plane
        if ((current_dot < 0 && previous_dot > 0) || (current_dot > 0 && previous_dot < 0)) {
            float t = previous_dot / (previous_dot - current_dot);
            vec3_t *pv = &polygon->vertices[prev];
            vec3_t *cv = &polygon->vertices[i];
            tex2_t *pt = &polygon->texcoords[prev];
            tex2_t *ct = &polygon->texcoords[i];

            if (num_inside_vertices < MAX_NUM_POLY_VERTICES) {
                inside_vertices[num_inside_vertices].x = float_lerp(pv->x, cv->x, t);
                inside_vertices[num_inside_vertices].y = float_lerp(pv->y, cv->y, t);
                inside_vertices[num_inside_vertices].z = float_lerp(pv->z, cv->z, t);
                inside_texcoords[num_inside_vertices].u = float_lerp(pt->u, ct->u, t);
                inside_texcoords[num_inside_vertices].v = float_lerp(pt->v, ct->v, t);
                num_inside_vertices++;
            }
        }

        if (current_dot >= 0 && num_inside_vertices < MAX_NUM_POLY_VERTICES) {
            inside_vertices[num_inside_vertices] = polygon->vertices[i];
            inside_texcoords[num_inside_vertices] = polygon->texcoords[i];
            num_inside_vertices++;
        }

        previous_dot = current_dot;
        prev = i;
    }

    for (i = 0; i < num_inside_vertices; i++) {
        polygon->vertices[i] = inside_vertices[i];
        polygon->texcoords[i] = inside_texcoords[i];
    }
    polygon->num_vertices = num_inside_vertices;
}

void clip_polygon(polygon_t *polygon) {
    int p;
    for (p = 0; p < NUM_PLANES && polygon->num_vertices >= 3; p++)
        clip_polygon_against_plane(polygon, p);
}

// bit i set = vertex is outside plane i
static int outcode(const vec3_t *v) {
    int code = 0, p;
    for (p = 0; p < NUM_PLANES; p++) {
        if (vec3_dot(vec3_sub(*v, frustum_planes[p].point), frustum_planes[p].normal) < 0) code |= 1 << p;
    }
    return code;
}

// ===========================================================================
// scan converter
// ===========================================================================
typedef struct {
    double x, y;     // screen position
    double iz;       // 1 / view-space z
    double uz, vz;   // (u, v in TEXELS) / z
} RV;

// float -> 16.16, clamped so the conversion can never overflow
static int32_t fix16(double v) {
    if (v > 32000.0) v = 32000.0;
    if (v < -32000.0) v = -32000.0;
    return (int32_t)(v * 65536.0);
}

static double clampd(double v, double lo, double hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Flat colour span with depth test.
static void span_flat(uint32_t *dst, float *zb, int n, double iz, double dizdx, uint32_t color) {
    float fiz = (float)iz;
    const float fdiz = (float)dizdx;
    int i;
    for (i = 0; i < n; i++) {
        if (fiz > zb[i]) {
            zb[i] = fiz;
            dst[i] = color;
            STAT_PIXEL();
        }
        fiz += fdiz;
    }
}

// Length of the affine runs between perspective divides. 16 is the classic
// trade-off (one FDIV per 16 pixels); 1 gives exact per-pixel perspective (used by the tests).
#ifndef RASTER_SPAN_LEN
#define RASTER_SPAN_LEN 16
#endif

// Textured span with depth test. Perspective correct: u/z, v/z and 1/z are
// linear in screen space, so the true (u, v) are computed with a divide every
// RASTER_SPAN_LEN (16) pixels and interpolated linearly (16.16 fixed point) in between.
// uz / vz are in texel units.
static void span_textured(uint32_t *dst, float *zb, int n,
                          double iz, double uz, double vz,
                          double dizdx, double duzdx, double dvzdx,
                          const Texture *t) {

    const uint32_t *pix = t->pixels;
    const uint32_t wmask = t->wmask;
    const uint32_t hmask = t->hmask;
    const int wshift = t->wshift;
    const double tw = (double)t->width;
    const double th = (double)t->height;
    const float fdiz = (float)dizdx;
    double u0, v0;

    if (iz < 1e-9) iz = 1e-9;
    u0 = uz / iz;
    v0 = vz / iz;

    while (n > 0) {
        const int len = n < RASTER_SPAN_LEN ? n : RASTER_SPAN_LEN;
        // where the next sample is taken: one run ahead, or the last pixel of the span
        const int steps = n > RASTER_SPAN_LEN ? RASTER_SPAN_LEN : (len > 1 ? len - 1 : 0);
        double iz1 = iz, uz1 = uz, vz1 = vz, u1 = u0, v1 = v0;
        double du = 0.0, dv = 0.0;
        uint32_t U, V, dU, dV;
        float fiz;
        int i;

        if (steps > 0) {
            iz1 = iz + dizdx * steps;
            uz1 = uz + duzdx * steps;
            vz1 = vz + dvzdx * steps;
            if (iz1 < 1e-9) iz1 = 1e-9;
            u1 = uz1 / iz1;
            v1 = vz1 / iz1;
            du = (u1 - u0) / steps;
            dv = (v1 - v0) / steps;
        }

        // wrap the start into [0, size) so it fits 16.16; the deltas are small
        U = (uint32_t)fix16(u0 - floor(u0 / tw) * tw);
        V = (uint32_t)fix16(v0 - floor(v0 / th) * th);
        dU = (uint32_t)fix16(du);
        dV = (uint32_t)fix16(dv);
        fiz = (float)iz;

        for (i = 0; i < len; i++) {
            if (fiz > zb[i]) {
                zb[i] = fiz;
                dst[i] = pix[(((V >> 16) & hmask) << wshift) + ((U >> 16) & wmask)];
                STAT_PIXEL();
            }
            fiz += fdiz;
            U += dU;
            V += dV;
        }

        dst += len;
        zb += len;
        n -= len;
        iz = iz1; uz = uz1; vz = vz1;
        u0 = u1; v0 = v1;
    }
}

static void fill_triangle(RV *a, RV *b, RV *c, const Texture *tex, uint32_t color) {

    RV *t;
    double det, inv_det;
    double dizdx, dizdy, duzdx, duzdy, dvzdx, dvzdy;
    double s_ac, s_ab, s_bc;
    double minx, maxx;
    int y, y0, y1;

    // sort by y: a is the top vertex, c the bottom
    if (a->y > b->y) { t = a; a = b; b = t; }
    if (b->y > c->y) { t = b; b = c; c = t; }
    if (a->y > b->y) { t = a; a = b; b = t; }

    if (c->y <= 0.0 || a->y >= (double)SCREEN_HEIGHT) return;

    minx = a->x < b->x ? a->x : b->x; if (c->x < minx) minx = c->x;
    maxx = a->x > b->x ? a->x : b->x; if (c->x > maxx) maxx = c->x;
    if (maxx <= 0.0 || minx >= (double)SCREEN_WIDTH) return;

    det = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (fabs(det) < 1e-9) return;
    inv_det = 1.0 / det;

    // attribute gradients (plane equations); attribute(x, y) = a0 + dadx*(x-ax) + dady*(y-ay)
    dizdx = ((b->iz - a->iz) * (c->y - a->y) - (c->iz - a->iz) * (b->y - a->y)) * inv_det;
    dizdy = ((c->iz - a->iz) * (b->x - a->x) - (b->iz - a->iz) * (c->x - a->x)) * inv_det;
    duzdx = ((b->uz - a->uz) * (c->y - a->y) - (c->uz - a->uz) * (b->y - a->y)) * inv_det;
    duzdy = ((c->uz - a->uz) * (b->x - a->x) - (b->uz - a->uz) * (c->x - a->x)) * inv_det;
    dvzdx = ((b->vz - a->vz) * (c->y - a->y) - (c->vz - a->vz) * (b->y - a->y)) * inv_det;
    dvzdy = ((c->vz - a->vz) * (b->x - a->x) - (b->vz - a->vz) * (c->x - a->x)) * inv_det;

    // edge slopes (dx per dy); only used for rows that lie inside the edge's y range
    s_ac = (c->x - a->x) / (c->y - a->y);
    s_ab = (b->y > a->y) ? (b->x - a->x) / (b->y - a->y) : 0.0;
    s_bc = (c->y > b->y) ? (c->x - b->x) / (c->y - b->y) : 0.0;

    // rows whose centre (y + 0.5) lies in [a.y, c.y)
    y0 = (int)clampd(ceil(a->y - 0.5), 0.0, (double)SCREEN_HEIGHT);
    y1 = (int)clampd(ceil(c->y - 0.5), 0.0, (double)SCREEN_HEIGHT);

    for (y = y0; y < y1; y++) {
        const double yc = y + 0.5;
        double xa = a->x + (yc - a->y) * s_ac;
        double xb = (yc < b->y) ? a->x + (yc - a->y) * s_ab : b->x + (yc - b->y) * s_bc;
        double xl = xa < xb ? xa : xb;
        double xr = xa < xb ? xb : xa;
        int i0 = (int)clampd(ceil(xl - 0.5), 0.0, (double)SCREEN_WIDTH);
        int i1 = (int)clampd(ceil(xr - 0.5), 0.0, (double)SCREEN_WIDTH);
        double dx, dy;

        if (i0 >= i1) continue;

        dx = (i0 + 0.5) - a->x;
        dy = yc - a->y;

        if (tex) {
            span_textured(g_fb + (size_t)y * SCREEN_WIDTH + i0, g_zbuf + (size_t)y * SCREEN_WIDTH + i0, i1 - i0,
                          a->iz + dizdx * dx + dizdy * dy,
                          a->uz + duzdx * dx + duzdy * dy,
                          a->vz + dvzdx * dx + dvzdy * dy,
                          dizdx, duzdx, dvzdx, tex);
        } else {
            span_flat(g_fb + (size_t)y * SCREEN_WIDTH + i0, g_zbuf + (size_t)y * SCREEN_WIDTH + i0, i1 - i0,
                      a->iz + dizdx * dx + dizdy * dy, dizdx, color);
        }
    }
}

static void make_rv(RV *out, double x, double y, double z, double u, double v, const Texture *tex) {
    out->x = x;
    out->y = y;
    out->iz = 1.0 / z;
    if (tex) {
        out->uz = u * (double)tex->width * out->iz;
        out->vz = v * (double)tex->height * out->iz;
    } else {
        out->uz = 0.0;
        out->vz = 0.0;
    }
}

void Raster_DrawTriangle(const RasterVertex v[3], const Texture *tex, uint32_t color) {
    RV a, b, c;
    if (!g_fb) return;
    if (v[0].z <= 0.0f || v[1].z <= 0.0f || v[2].z <= 0.0f) return;
    make_rv(&a, v[0].x, v[0].y, v[0].z, v[0].u, v[0].v, tex);
    make_rv(&b, v[1].x, v[1].y, v[1].z, v[1].u, v[1].v, tex);
    make_rv(&c, v[2].x, v[2].y, v[2].z, v[2].u, v[2].v, tex);
    fill_triangle(&a, &b, &c, tex, color);
}

// view space -> screen
static void project_vertex(RV *out, const vec3_t *p, const tex2_t *uv, const Texture *tex) {
    double iz = 1.0 / (double)p->z;
    make_rv(out, g_cx + (double)p->x * g_focal * iz, g_cy - (double)p->y * g_focal * iz,
            (double)p->z, uv->u, uv->v, tex);
}

void Raster_DrawViewTriangle(const vec3_t v[3], const tex2_t uv[3], const Texture *tex,
                             uint32_t color, int double_sided) {
    int code0, code1, code2;
    RV a, b, c;

    if (!g_fb) return;

    // back-face culling in view space (before clipping, so it is exact): the
    // triangle faces the camera when its normal points against the view ray.
    if (!double_sided) {
        vec3_t n = vec3_cross(vec3_sub(v[1], v[0]), vec3_sub(v[2], v[0]));
        if (vec3_dot(n, v[0]) >= 0.0f) return;
    }

    code0 = outcode(&v[0]);
    code1 = outcode(&v[1]);
    code2 = outcode(&v[2]);

    if (code0 & code1 & code2) return; // all outside the same plane

    if ((code0 | code1 | code2) == 0) { // completely inside: no clipping needed
        project_vertex(&a, &v[0], &uv[0], tex);
        project_vertex(&b, &v[1], &uv[1], tex);
        project_vertex(&c, &v[2], &uv[2], tex);
        fill_triangle(&a, &b, &c, tex, color);
        return;
    }

    {
        polygon_t poly = polygon_from_triangle(v[0], v[1], v[2], uv[0], uv[1], uv[2]);
        triangle_t tris[MAX_NUM_POLY_VERTICES];
        int num_tris = 0, i;

        clip_polygon(&poly);
        triangles_from_polygon(&poly, tris, &num_tris);

        for (i = 0; i < num_tris; i++) {
            vec3_t p0 = vec3_from_vec4(tris[i].points[0]);
            vec3_t p1 = vec3_from_vec4(tris[i].points[1]);
            vec3_t p2 = vec3_from_vec4(tris[i].points[2]);
            project_vertex(&a, &p0, &tris[i].texcoords[0], tex);
            project_vertex(&b, &p1, &tris[i].texcoords[1], tex);
            project_vertex(&c, &p2, &tris[i].texcoords[2], tex);
            fill_triangle(&a, &b, &c, tex, color);
        }
    }
}
