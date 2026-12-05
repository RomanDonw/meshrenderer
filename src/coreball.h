/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#ifndef COREBALL_H
#define COREBALL_H

#include "mat4.h"

char coreball_init(void);

void coreball_render(void);
void coreball_quit(void);

void coreball_updateprojmat(const mat4f mat);
void coreball_updateviewmat(const mat4f mat);

#endif