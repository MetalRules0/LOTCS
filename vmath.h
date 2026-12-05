#ifndef VMATH_H
#define VMATH_H

// Vector / matrix helpers (vmath.c, matrix.c).
// Angles are in RADIANS here (the player and camera store DEGREES).

#include "power3d.h"

// 2D
float vec2_length(Vec2f v);
Vec2f vec2_add(Vec2f a, Vec2f b);
Vec2f vec2_sub(Vec2f a, Vec2f b);
Vec2f vec2_mul(Vec2f v, float factor);
Vec2f vec2_div(Vec2f v, float factor);
float vec2_dot(Vec2f a, Vec2f b);
void  vec2_normalize(Vec2f *v);

// 3D
float vec3_length(Vec3f v);
Vec3f vec3_add(Vec3f a, Vec3f b);
Vec3f vec3_sub(Vec3f a, Vec3f b);
Vec3f vec3_mul(Vec3f v, float factor);
Vec3f vec3_div(Vec3f v, float factor);
Vec3f vec3_cross(Vec3f a, Vec3f b);
float vec3_dot(Vec3f a, Vec3f b);
Vec3f vec3_rotate_x(Vec3f v, float angle);
Vec3f vec3_rotate_y(Vec3f v, float angle);
Vec3f vec3_rotate_z(Vec3f v, float angle);
void  vec3_normalize(Vec3f *v);
Vec3f vec3_new(float x, float y, float z);
Vec3f vec3_clone(Vec3f *v);

// conversions
Vec4f vec4_from_vec3(Vec3f v);
Vec3f vec3_from_vec4(Vec4f v);
Vec2f vec2_from_vec4(Vec4f v);

// texture coordinates
tex2_t tex2_clone(tex2_t *t);

// 4x4 matrices (matrix.c)
mat4f mat4_identity(void);
Vec4f mat4_mul_vec4(mat4f m, Vec4f v);
mat4f mat4_mul_mat4(mat4f a, mat4f b);
mat4f mat4_make_scale(float sx, float sy, float sz);
mat4f mat4_make_translation(float tx, float ty, float tz);
mat4f mat4_make_rotation_x(float angle);
mat4f mat4_make_rotation_y(float angle);
mat4f mat4_make_rotation_z(float angle);
Vec4f mat4_mul_vec4_project(mat4f mat_proj, Vec4f v);
mat4f mat4_make_ortho(float l, float b, float n, float r, float t, float f);
mat4f mat4_make_perspective(float n, float f);
mat4f mat4_make_projection(float fov, float aspect_ratio, float near, float far);
mat4f mat4_make_perspective_old(float fov, float aspect, float znear, float zfar);
mat4f mat4_look_at(Vec3f eye, Vec3f target, Vec3f up);

#endif
