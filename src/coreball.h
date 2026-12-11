/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#ifndef COREBALL_H
#define COREBALL_H

#include <glad.h>
#include "mat4.h"
#include "vec3.h"

#define COREBALL_DIAMETER 8.1915
#define COREBALL_RADIUS (COREBALL_DIAMETER / 2.0)
#define COREBALL_HIT_DURATION 3

/*
struct CoreballSFXOptions
{
    const char *path; // if equals to NULL, disables the sound.
    float gain, refdist, maxdist; // gain [0 ... 1], refdist/maxdist - [0 ... FLT_MAX]
} typedef CoreballSFXOptions
 */
char coreball_init(const vec3f pos, float scale/*, const CoreballSFXOptions * restrict sfxopts*/); // sfxopts can be NULL.

void coreball_render(GLuint fbtexture, const vec3f campos, float time, const mat4f view);
void coreball_quit(void);

// all there functions below change & doesn't restore current shader program.
void coreball_updateprojmat(const mat4f mat);
void coreball_setcenter(const vec3f pos);
void coreball_setscale(float scale);

#endif