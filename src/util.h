/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#ifndef UTIL_H
#define UTIL_H

#include <stdbool.h>
#include <glad.h>
#include <al.h>
#include <math.h>

#define PI 3.14159265358979323846
#define SQRT2 1.14121356237309504880
#define RAD(x) (((x) / 180.0) * PI)
#define GLPRINTERROR() (printf("OpenGL error %u at %llu:%s in function %s\n", glGetError(), __LINE__, __FILE__, __func__))

#define __TOSTR(x) #x
#define TOSTR(x) __TOSTR(x)

static inline float minf(float a, float b)
{ if (a < b) return a; return b; }
static inline float maxf(float a, float b)
{ if (a > b) return a; return b; }
static inline float clampf(float in, float min, float max)
{ if (in < min) return min; if (in > max) return max; return in; }
static inline float fractf(float in) { return in - floorf(in); }

// returns 0 on success, non-zero otherwise.
char genshader(GLuint * restrict shader, GLenum type, const char *source, char ** restrict log);
char linkprogram(GLuint program, char ** restrict log);
char loadGLtexture(GLuint *texture, const char *file, bool genmipmap);

// ========================================================================

typedef unsigned char loadsound_mode_flags_t;

#define LSMF_CHANNELS_BIT 1
#define LSMF_CHANNELS_MONO 0
#define LSMF_CHANNELS_STEREO 1

#define LSMF_MIXING_MODE_BIT 2
#define LSMF_STRICT 0
#define LSMF_MIXED 2

#define LSMF_MONO_NORMALIZE_BIT 4
#define LSMF_MONO_RAW 0
#define LSMF_MONO_NORMALIZED 4

#define LSMF_STEREO_NORMALIZATION_MODE_BITS 12
#define LSMF_STEREO_RAW 0
#define LSMF_STEREO_SEPARATED_NORMALIZED 4
#define LSMF_STEREO_WHOLE_NORMALIZED 8

char loadsound(ALuint * restrict buffer, const char *path, loadsound_mode_flags_t mode);

// ========================================================================

struct Framebuffer
{
    // === [READ ONLY FIELDS] ===
    GLuint fb, texcolor, rbdepth;
    unsigned int MSAAsamples;
} typedef Framebuffer;

void fb_init(Framebuffer * restrict fb, unsigned int width, unsigned int height, bool depthrendbuff, unsigned int MSAAsamples);
bool fb_checkcomplete(const Framebuffer * restrict fb);
void fb_resize(const Framebuffer * restrict fb, unsigned int width, unsigned int height);
void fb_free(Framebuffer * restrict fb);

#endif