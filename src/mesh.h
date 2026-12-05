/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#ifndef MESH_H
#define MESH_H

#include <stddef.h>

#include "vec2.h"
#include "vec3.h"

typedef unsigned int tri[3];

struct Surface
{
    size_t namesize;
    unsigned char *name; // not zero-terminated string.

    vec3f *poss;
    vec2f *uvs;
    vec3f *norms; // NULL if surface don't have normal vectors.
    size_t verticescount;

    tri *tris;
    size_t triscount;
} typedef Surface;

struct Mesh
{
    Surface *surfaces;
    size_t surfacescount;
} typedef Mesh;

// allocated in the heap, requires freeing. returns NULL on error.
Mesh *loadmesh(const char *file);
void freemesh(Mesh *mesh);

#endif