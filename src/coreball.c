/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "coreball.h"

#include <glad.h>
#include <stdio.h>
#include <stdlib.h>

#include "mat4.h"
#include "mesh.h"
#include "glmesh.h"
#include "shaders.h"
#include "util.h"

static const char *memallocfailstr = "memory allocation failed";
static const shadersourcepair coreshaders;
static GLuint prog;
static GLMesh *glmesh;
static GLint u_proj, u_view;

char coreball_init(void)
{
    Mesh *mesh = loadmesh("res/coreball.mesh");
    if (!mesh) { puts("failed loading mesh res/coreball.mesh"); return 1; }

    glmesh = glmesh_frommesh(mesh);
    freemesh(mesh);
    if (!glmesh) { puts("failed generating coreball GLMesh from generic Mesh"); return 1; }

    {
        char *log;
        GLuint vs;
        if (genshader(&vs, GL_VERTEX_SHADER, coreshaders.vertex, &log))
        {
            if (log) { printf("failed compiling vertex shader of core shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glmesh;
        }
        GLuint fs;
        if (genshader(&fs, GL_FRAGMENT_SHADER, coreshaders.fragment, &log))
        {
            if (log) { printf("failed compiling fragment shader of core shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            glDeleteShader(vs);
            goto errorquit_glmesh;
        }

        prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        char status = linkprogram(prog, &log);
        glDetachShader(prog, vs);
        glDetachShader(prog, fs);
        glDeleteShader(vs);
        glDeleteShader(fs);
        if (status)
        {
            if (log) { printf("failed linking core shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glmesh;
        }
    }

    glUseProgram(prog);

    u_proj = glGetUniformLocation(prog, "proj");
    u_view = glGetUniformLocation(prog, "view");

    return 0;

    errorquit_deleteprogram:
        glDeleteProgram(prog);
    errorquit_glmesh:
        glmesh_free(glmesh);
    return 1;
}

void coreball_render(void)
{
    GLboolean oldusecullface;
    GLenum oldcullfacemode;
    glGetBooleanv(GL_CULL_FACE, &oldusecullface);
    glGetIntegerv(GL_CULL_FACE_MODE, (GLint *)&oldcullfacemode);
    glUseProgram(prog);
    // ===================

    glCullFace(GL_FRONT);
    glEnable(GL_CULL_FACE);

    for (size_t i = 0; i < glmesh->surfacescount; i++)
    {
        glBindVertexArray(glmesh->surfaces[i].VAO);
        glDrawElements(GL_TRIANGLES, glmesh->surfaces[i].triscount * 3, GL_UNSIGNED_INT, NULL);
    }

    // ===================
    oldusecullface ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
    glCullFace(oldcullfacemode);
}

void coreball_quit(void)
{
    glDeleteProgram(prog);
    glmesh_free(glmesh);
}

void coreball_updateprojmat(const mat4f mat)
{
    GLuint oldprog;
    glGetIntegerv(GL_CURRENT_PROGRAM, (GLint *)&oldprog);

    glUseProgram(prog);
    glUniformMatrix4fv(u_proj, 1, GL_TRUE, mat);

    glUseProgram(oldprog);
}

void coreball_updateviewmat(const mat4f mat)
{
    GLuint oldprog;
    glGetIntegerv(GL_CURRENT_PROGRAM, (GLint *)&oldprog);

    glUseProgram(prog);
    glUniformMatrix4fv(u_view, 1, GL_TRUE, mat);

    glUseProgram(oldprog);
}

static const shadersourcepair coreshaders =
{
    .vertex = ""
    "#version 330 core\n"

    "layout (location = 0) in vec3 pos;\n"
    "layout (location = 1) in vec2 uv;\n"
    "layout (location = 2) in vec3 norm;\n"

    "uniform mat4 proj;\n"
    "uniform mat4 view;\n"

    "void main(void)\n"
    "{\n"
        "gl_Position = proj * view * vec4(pos + vec3(0, 10, 0), 1);\n"
    "}",

    // ========================================

    .fragment = ""
    "#version 330 core\n"

    "out vec4 FragmentColor;\n"

    "void main(void)\n"
    "{\n"
        "FragmentColor = vec4(0.5, 0.5, 0.5, 1);\n"
    "}"
};