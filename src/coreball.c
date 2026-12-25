/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "coreball.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <al.h>
#include <alext.h>

#include "mat4.h"
#include "mesh.h"
#include "glmesh.h"
#include "shaders.h"
#include "util.h"

static const char *memallocfailstr = "memory allocation failed";
static const shadersourcepair coreshaders;

static GLuint prog;
static GLMesh *glmesh;
static GLint u_proj, u_view, u_campos, u_time, u_flowoffset, u_scenter, u_sscale, u_colortexvoffset;
static float sscale;
static struct
{
    GLuint color, flow, normal;
} textures;
static ALuint albuffers[2] = {0}, alsources[2];

static void updateOALsourcesradius(float currrad);
static inline void setscl(float scale);

char coreball_init(const vec3f pos, float scale/*, const CoreballSFXOptions * restrict sfxopts*/)
{
    if (scale < 0) scale = 0;
    sscale = scale;

    Mesh *mesh = loadmesh("res/coreball/model.mesh");
    if (!mesh) { puts("failed loading mesh res/coreball/model.mesh"); return 1; }

    glmesh = glmesh_frommesh(mesh);
    freemesh(mesh);
    if (!glmesh) { puts("failed generating coreball GLMesh from generic Mesh"); return 1; }

    if (loadGLtexture(&textures.color, "res/coreball/color.png", false))
    { puts("failed loading texture res/coreball/color.png"); goto errorquit_glmesh; }
    if (loadGLtexture(&textures.flow, "res/coreball/flow.png", false))
    { puts("failed loading texture res/coreball/flow.png"); goto errorquit_texture_color; }
    if (loadGLtexture(&textures.normal, "res/coreball/normal.png", false))
    { puts("failed loading texture res/coreball/normal.png"); goto errorquit_texture_flow; }

    if (loadsound(albuffers, "res/coreball/ambient.opus", LSMF_MONO_NORMALIZED | LSMF_STRICT | LSMF_CHANNELS_MONO))
    { puts("failed to load sound res/coreball/ambient.opus"); goto errorquit_textures; }
    if (loadsound(albuffers + 1, "res/coreball/hit.opus", LSMF_MONO_NORMALIZED | LSMF_STRICT | LSMF_CHANNELS_MONO))
    { puts("failed to load sound res/coreball/hit.opus"); alDeleteBuffers(1, albuffers); goto errorquit_textures; }

    alGenSources(2, alsources);

    alSourcefv(alsources[0], AL_POSITION, pos);
    alSourcei(alsources[0], AL_BUFFER, albuffers[0]);
    alSourcei(alsources[0], AL_LOOPING, AL_TRUE);

    alSourcefv(alsources[1], AL_POSITION, pos);
    alSourcei(alsources[1], AL_BUFFER, albuffers[1]);
    alSourcei(alsources[1], AL_LOOPING, AL_FALSE);

    updateOALsourcesradius(COREBALL_RADIUS * scale);
    alSourcePlay(alsources[0]);

    {
        char *log;
        GLuint vs;
        if (genshader(&vs, GL_VERTEX_SHADER, coreshaders.vertex, &log))
        {
            if (log) { printf("failed compiling vertex shader of core shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_alsetup;
        }
        GLuint fs;
        if (genshader(&fs, GL_FRAGMENT_SHADER, coreshaders.fragment, &log))
        {
            if (log) { printf("failed compiling fragment shader of core shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            glDeleteShader(vs);
            goto errorquit_alsetup;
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
            goto errorquit_alsetup;
        }
    }

    glUseProgram(prog);

    u_proj = glGetUniformLocation(prog, "proj");
    u_view = glGetUniformLocation(prog, "view");
    u_campos = glGetUniformLocation(prog, "campos");
    u_time = glGetUniformLocation(prog, "time");
    u_flowoffset = glGetUniformLocation(prog, "flowoffset");
    u_scenter = glGetUniformLocation(prog, "scenter");
    u_sscale = glGetUniformLocation(prog, "sscale");
    u_colortexvoffset = glGetUniformLocation(prog, "colortexvoffset");

    glUniform3fv(u_scenter, 1, pos);

    glUniform1i(glGetUniformLocation(prog, "texcolor"), 0);
    glUniform1i(glGetUniformLocation(prog, "texflow"), 1);
    glUniform1i(glGetUniformLocation(prog, "texnormal"), 2);
    glUniform1i(glGetUniformLocation(prog, "texscreen"), 3);

    return 0;

    errorquit_deleteprogram:
        glDeleteProgram(prog);
    errorquit_alsetup:
        alDeleteSources(2, alsources);
        alDeleteBuffers(2, albuffers);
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

void coreball_render(GLuint fbtexture, const vec3f campos, float time, const mat4f view)
{
    if (sscale <= 0) return;

    GLboolean oldusecullface;
    GLenum oldcullfacemode;
    glGetBooleanv(GL_CULL_FACE, &oldusecullface);
    glGetIntegerv(GL_CULL_FACE_MODE, (GLint *)&oldcullfacemode);
    glUseProgram(prog);
    // ===================

    glUniformMatrix4fv(u_view, 1, GL_TRUE, view);
    glUniform3fv(u_campos, 1, campos);
    glUniform1f(u_time, time);
    glUniform2f(u_flowoffset, time * 0.0475, time * 0.133);
    glUniform1f(u_colortexvoffset, (sinf((PI / 2) * time) + 1) * 0.5);
    setscl(sscale * (1 + sinf(powf(1 - fractf(time / COREBALL_HIT_DURATION), 10 / 3) * PI) * 0.5));

    {
        static size_t currcycle = ~0;
        const size_t nowcycle = (size_t)maxf(0, floorf(time / COREBALL_HIT_DURATION));
        if (nowcycle != currcycle)
        {
            alSourceRewind(alsources[1]);
            alSourcePlay(alsources[1]);
            currcycle = nowcycle;
        }
    }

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
    glCullFace(oldcullfacemode);
    oldusecullface ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
}

void coreball_quit(void)
{
    alDeleteSources(2, alsources);
    alDeleteBuffers(2, albuffers);

    glDeleteProgram(prog);
    glDeleteTextures(1, &textures.normal);
    glDeleteTextures(1, &textures.flow);
    glDeleteTextures(1, &textures.color);
    glmesh_free(glmesh);
}

void coreball_updateprojmat(const mat4f mat)
{
    glUseProgram(prog);
    glUniformMatrix4fv(u_proj, 1, GL_TRUE, mat);
}

void coreball_setcenter(const vec3f pos)
{
    glUseProgram(prog);
    glUniform3fv(u_scenter, 1, pos);
    alSourcefv(alsources[0], AL_POSITION, pos);
    alSourcefv(alsources[1], AL_POSITION, pos);
}

void coreball_setscale(float scale)
{
    if (scale < 0) scale = 0;
    sscale = scale;

    glUseProgram(prog);
    setscl(scale);
}

// ===============================================================================

static void updateOALsourcesradius(float currrad)
{
    if (currrad > 0)
    {
        /* maybe optimize this by using flag like `srcsdisabled` idk */
        alSourcef(alsources[0], AL_GAIN, 1);
        alSourcef(alsources[1], AL_GAIN, 1);

        alSourcef(alsources[0], AL_SOURCE_RADIUS, currrad);
        alSourcef(alsources[0], AL_REFERENCE_DISTANCE, currrad * 1.05);
        alSourcef(alsources[0], AL_MAX_DISTANCE, currrad * (1.05 + 15));

        alSourcef(alsources[1], AL_SOURCE_RADIUS, currrad);
        alSourcef(alsources[1], AL_REFERENCE_DISTANCE, currrad * 1.05);
        alSourcef(alsources[1], AL_MAX_DISTANCE, currrad * (1.05 + 15));
    }
    else
    {
        alSourcef(alsources[0], AL_GAIN, 0);
        alSourcef(alsources[1], AL_GAIN, 0);
    }
}

static inline void setscl(float scale)
{
    glUniform1f(u_sscale, scale);
    updateOALsourcesradius(COREBALL_RADIUS * scale);
}

// ===============================================================================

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
    "uniform vec3 scenter;\n"
    "uniform float sscale;\n"

    "out vec2 uv;\n"
    "out vec3 norm;\n"

    "out vec3 wpos;\n"
    "out vec4 ppos;\n"
    "out vec3 pnorm;\n"

    "out vec3 refractxyw;\n"
    "out vec3 eyevec;\n"

    "void main(void)\n"
    "{\n"
        "wpos = lpos * sscale + scenter;\n"
        "ppos = proj * view * vec4(wpos, 1);\n"
        "gl_Position = ppos;\n"
        "uv = luv;\n"
        "norm = lnorm;\n"

        "pnorm = normalize((view * vec4(lnorm, 0)).xyz);\n"
        "refractxyw = vec3((ppos.xy + ppos.w) * 0.5, ppos.w);\n"
        "eyevec = normalize(campos - wpos);\n"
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

    "uniform vec3 scenter;\n"
    "uniform float sscale;\n"
    "uniform vec3 campos;\n"
    "uniform float time;\n"
    "uniform vec2 flowoffset;\n"
    "uniform float colortexvoffset;\n"

    "float calclents(vec3 rayorigin, vec3 raydelta, vec3 scenter, float sradiussq, out float alpha)\n"
    "{\n"
        "vec3 tovec = rayorigin - scenter;\n"
        "float t_a = dot(raydelta, raydelta);\n"
        "float t_b = 2 * dot(tovec, raydelta);\n"
        "float t_c = dot(tovec, tovec) - sradiussq;\n"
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
        "const vec3 refractcolor = vec3(0.7, 0.7, 0.6);\n"
        "const float refractscale = 0.15;\n"
        "const float resultblend = 0;\n"
        "const float radiusfactor = 1.05;\n"

        "float sdiameter = (" TOSTR(COREBALL_DIAMETER) ") * sscale;\n"
        "float sradius = sdiameter * 0.5;\n"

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

        "float alpha;\n"
        "float lents = calclents(campos, normalize(wpos - campos), scenter, \n"
            "(radiusfactor * radiusfactor) * dot(wpos - scenter, wpos - scenter), alpha);\n"
        "float nlents = lents / sdiameter;\n"

        "vec3 t_wnorm = normalize(wpos - scenter);\n"
        "vec3 t_abswnorm = abs(t_wnorm);\n"
        "t_wnorm = (t_wnorm + 1) * 0.5;\n"

        "vec2 flowuv = t_abswnorm.z * texture(texflow, t_wnorm.xy).xy +\n"
            "t_abswnorm.y * texture(texflow, t_wnorm.xz).xy +\n"
            "t_abswnorm.x * texture(texflow, t_wnorm.yz).xy + flowoffset;\n"

        "vec4 rawtexnorm = texture(texnormal, flowuv);\n"
        "vec3 tgnorm = rawtexnorm.xyz * 2 - 1;\n"

        "vec2 refractuv_nw = refractxyw.xy / refractxyw.z;\n"
        "vec2 refractuv = tgnorm.xy * rawtexnorm.a * refractscale * nlents;\n"
        "vec2 t_offset = refractuv;\n"
        "refractuv += refractuv_nw;\n"

        "vec3 rcolor = texture(texscreen, refractuv).rgb * refractcolor;\n"
        "vec3 rcolor_nw = texture(texscreen, refractuv_nw).rgb;\n"

        "vec4 corecolor = texture(texcolor, t_offset + vec2(nlents, colortexvoffset));\n"
        "FragmentColor = vec4(mix(mix(rcolor, rcolor_nw, resultblend), corecolor.rgb, corecolor.a), alpha);\n"
    "}"
};