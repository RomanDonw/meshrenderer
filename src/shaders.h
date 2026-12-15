/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#ifndef SHADERS_H
#define SHADERS_H

struct shadersourcepair
{
    const char *vertex, *fragment;
} typedef shadersourcepair;

extern const shadersourcepair modelshaders, ppe1shaders, ppe2shaders, copyfbshaders, cubeshaders;

#endif
