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

enum loadsound_mode
{
    LOADSOUND_MODE_STRICT_RAW_MONO = 0,
    LOADSOUND_MODE_STRICT_NORMALIZED_MONO = 1,
    LOADSOUND_MODE_MIXED_RAW_MONO = 2,
    LOADSOUND_MODE_MIXED_NORMALIZED_MONO = 3,
    LOADSOUND_MODE_STRICT_RAW_STEREO = 4,
    LOADSOUND_MODE_STRICT_SEPARATED_NORMALIZED_STEREO = 5,
    LOADSOUND_MODE_STRICT_WHOLE_NORMALIZED_STEREO = 6
} typedef loadsound_mode_t;

typedef unsigned char loadsound_flags_t;

#define LSF_CHANNELS_BIT 1
#define LSF_CHANNELS_MONO 0
#define LSF_CHANNELS_STEREO 1

#define LSF_MIXING_MODE_BIT 2
#define LSF_STRICT 0
#define LSF_MIXED 1

#define LSF_MONO_NORMALIZE_BIT 4
#define LSF_MONO_RAW 0
#define LSF_MONO_NORMALIZED 4

#define LSF_STEREO_NORMALIZATION_MODE_BITS 12
#define LSF_STEREO_RAW 0
#define LSF_STEREO_SEPARATED_NORMALIZED 4
#define LSF_STEREO_WHOLE_NORMALIZED 8

/*
#define LSF_MONO_MIXED_STRICT_BIT 2
#define LSF_MONO_STRICT_FLAG 0
#define LSF_MONO_MIXED_FLAG 2

#define LSF_MONO_RAW_NORMALIZED_BIT
#define LSF_MONO_RAW 0
#define LSF_MONO_NORMALIZED 4

#define LSF_STEREO_RAW 0
#define LSF_STEREO_SEPARATED_NORMALIZED 2
#define LSF_STEREO_WHOLE_NORMALIZED 4
*/

char loadsound(ALuint * restrict buffer, const char *path, loadsound_flags_t mode);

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