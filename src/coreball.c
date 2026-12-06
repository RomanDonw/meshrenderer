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
static GLint u_proj, u_view, u_campos, u_time;
static struct
{
    GLuint color, flow, normal;
} textures;

char coreball_init(void)
{
    Mesh *mesh = loadmesh("res/coreball.mesh");
    if (!mesh) { puts("failed loading mesh res/coreball.mesh"); return 1; }

    glmesh = glmesh_frommesh(mesh);
    freemesh(mesh);
    if (!glmesh) { puts("failed generating coreball GLMesh from generic Mesh"); return 1; }

    if (loadGLtexture(&textures.color, "res/core_color.png", false))
    { puts("failed loading texture res/core_color.png"); goto errorquit_glmesh; }
    if (loadGLtexture(&textures.flow, "res/core_flow.png", false))
    { puts("failed loading texture res/core_flow.png"); goto errorquit_texture_color; }
    if (loadGLtexture(&textures.normal, "res/core_normal.png", false))
    { puts("failed loading texture res/core_normal.png"); goto errorquit_texture_flow; }

    {
        char *log;
        GLuint vs;
        if (genshader(&vs, GL_VERTEX_SHADER, coreshaders.vertex, &log))
        {
            if (log) { printf("failed compiling vertex shader of core shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_textures;
        }
        GLuint fs;
        if (genshader(&fs, GL_FRAGMENT_SHADER, coreshaders.fragment, &log))
        {
            if (log) { printf("failed compiling fragment shader of core shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            glDeleteShader(vs);
            goto errorquit_textures;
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
            goto errorquit_textures;
        }
    }

    glUseProgram(prog);

    u_proj = glGetUniformLocation(prog, "proj");
    u_view = glGetUniformLocation(prog, "view");
    u_campos = glGetUniformLocation(prog, "campos");
    u_time = glGetUniformLocation(prog, "time");

    glUniform1i(glGetUniformLocation(prog, "texcolor"), 0);
    glUniform1i(glGetUniformLocation(prog, "texflow"), 1);
    glUniform1i(glGetUniformLocation(prog, "texnormal"), 2);
    glUniform1i(glGetUniformLocation(prog, "texscreen"), 3);

    return 0;

    errorquit_deleteprogram:
        glDeleteProgram(prog);
    errorquit_textures:
        glDeleteTextures(1, &textures.normal);
    errorquit_texture_flow:
        glDeleteTextures(1, &textures.flow);
    errorquit_texture_color:
        glDeleteTextures(1, &textures.color);
    errorquit_glmesh:
        glmesh_free(glmesh);
    return 1;
}

void coreball_render(GLuint fbtexture, const vec3f campos, float time)
{
    GLboolean oldusecullface;
    GLenum oldcullfacemode;
    glGetBooleanv(GL_CULL_FACE, &oldusecullface);
    glGetIntegerv(GL_CULL_FACE_MODE, (GLint *)&oldcullfacemode);
    glUseProgram(prog);
    // ===================

    glUniform3fv(u_campos, 1, campos);
    glUniform1f(u_time, time);

    glCullFace(GL_FRONT);
    glEnable(GL_CULL_FACE);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textures.color);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textures.flow);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, textures.normal);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, fbtexture);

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
    glDeleteTextures(1, &textures.normal);
    glDeleteTextures(1, &textures.flow);
    glDeleteTextures(1, &textures.color);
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

    "layout (location = 0) in vec3 lpos;\n"
    "layout (location = 1) in vec2 luv;\n"
    "layout (location = 2) in vec3 lnorm;\n"

    "uniform mat4 proj;\n"
    "uniform mat4 view;\n"
    "uniform vec3 campos;\n"

    "out vec2 uv;\n"
    "out vec3 norm;\n"

    "out vec3 wpos;\n"
    "out vec4 ppos;\n"
    "out vec3 pnorm;\n"

    "out vec3 refractxyw;\n"
    "out vec3 eyevec;\n"

    "void main(void)\n"
    "{\n"
        "wpos = lpos + vec3(0, 10, 0);\n"
        "ppos = proj * view * vec4(wpos, 1);\n"
        "gl_Position = ppos;\n"
        "uv = luv;\n"
        "norm = lnorm;\n"

        "pnorm = (view * vec4(lnorm, 0)).xyz;\n"
        "refractxyw = vec3((ppos.xy + vec2(ppos.w)) * 0.5, ppos.w);\n"
        "eyevec = campos - wpos;\n"
    "}",

    // ========================================

    .fragment = ""
    "#version 330 core\n"

    "in vec2 uv;\n"
    "in vec3 norm;\n"

    "in vec3 wpos;\n"
    "in vec4 ppos;\n"
    "in vec3 pnorm;\n"

    "in vec3 refractxyw;\n"
    "in vec3 eyevec;\n"

    "out vec4 FragmentColor;\n"

    "uniform sampler2D texcolor;\n"
    "uniform sampler2D texflow;\n"
    "uniform sampler2D texnormal;\n"
    "uniform sampler2D texscreen;\n"

    "uniform vec3 campos;\n"
    "uniform float time;\n"

    "float calclents(vec3 rayorigin, vec3 raydelta, vec3 scenter, float sradius, out float alpha)\n"
    "{\n"
        "vec3 tovec = rayorigin - scenter;\n"
        "float t_a = dot(raydelta, raydelta);\n"
        "float t_b = 2 * dot(tovec, raydelta);\n"
        "float t_c = dot(tovec, tovec) - sradius * sradius;\n"
        "float discrim = t_b * t_b - 4 * t_a * t_c;\n"

        "if (discrim < 0)\n"
        "{\n"
            "alpha = 0;\n"
            "return 0.0;\n"
        "}\n"
        "else\n"
        "{\n"
            "alpha = 1;\n"
            "return abs(sqrt(discrim)) / t_a;\n"
        "}\n"
    "}\n"

    "void main(void)\n"
    "{\n"
        "const vec3 scenter = vec3(0, 10, 0);\n"
        "const float sdiameter = 8.1915;\n"
        "const float sradius = sdiameter * 0.5;\n"
        "const vec3 refractcolor = vec3(0.7, 0.7, 0.6);\n"
        "const float refractscale = 0.15;\n"
        "const float resultblend = 0;\n"
        "const float corecoloroffset = 1;\n"
        "const vec2 flowscrollrate = vec2(0.475, 0.133);\n"

        /*
        "mat3 tbn;\n"
        "{\n"
            "vec3 t1 = cross(norm, dFdx(wpos));\n"
            "vec3 t2 = cross(dFdy(wpos), norm);\n"
            "vec2 duvx = dFdx(uv);\n"
            "vec2 duvy = dFdy(uv);\n"

            "vec3 t = t2 * duvx.x + t1 * duvy.x;\n"
            "vec3 b = t2 * duvx.y + t1 * duvy.y;\n"

            "float i = inversesqrt(max(dot(t, t), dot(b, b)));\n"
            "tbn = mat3(t * i, b * i, norm);\n"
        "}\n"
        */

        //"vec3 fromsphere = wpos - scenter;\n"
        //"vec3 nfromsphere = normalize(fromsphere);\n"
        "float trad = 1.05 * sqrt(dot(wpos - scenter, wpos - scenter));\n"

        // =======================

        //"vec3 tosphere = wpos - scenter;\n"
        "float alpha;\n"
        "float lents = calclents(campos, normalize(wpos - campos), scenter, trad, alpha);\n"
        "float nlents = lents / sdiameter;\n"

        // =======================

        //"vec3 ntosphere = normalize(tosphere);\n"
        //"vec3 t_normabs = abs(ntosphere);\n"
        //"t_normabs /= (t_normabs.x + t_normabs.y + t_normabs.z);\n"
        //"vec3 t_norm = vec3(0.5) * (ntosphere + vec3(1));\n"
        "vec3 t_wnorm = normalize(wpos - scenter);\n"
        "vec3 t_abswnorm = abs(t_wnorm);\n"
        "t_wnorm = vec3(0.5) * (t_wnorm + vec3(1));\n"

        "vec2 flowuv = t_abswnorm.z * texture(texflow, t_wnorm.xy).xy +\n"
            "t_abswnorm.y * texture(texflow, t_wnorm.xz).xy +\n"
            "t_abswnorm.x * texture(texflow, t_wnorm.yz).xy + flowscrollrate * vec2(time);\n"

        "vec4 rawtexnorm = texture(texnormal, flowuv);\n"
        "vec3 tgnorm = rawtexnorm.xyz * vec3(2) - vec3(1);\n"

        "float invw = 1 / refractxyw.z;\n"
        "vec2 refractuv_nw = refractxyw.xy * vec2(invw);\n"
        "vec2 refractuv = tgnorm.xy * vec2(rawtexnorm.a * refractscale * nlents);\n"
        "vec2 t_offset = refractuv;\n"
        "refractuv += refractuv_nw;\n"

        "vec3 rcolor = texture(texscreen, refractuv).rgb * refractcolor;\n"
        "vec3 rcolor_nw = texture(texscreen, refractuv_nw).rgb;\n"

        "vec4 corecolor = texture(texcolor, t_offset + vec2(nlents, corecoloroffset));\n"
        "FragmentColor = vec4(mix(mix(rcolor, rcolor_nw, resultblend), corecolor.rgb, corecolor.a), alpha);\n"
    "}"
};