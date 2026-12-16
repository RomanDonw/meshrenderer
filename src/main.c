/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glad.h>
#include <stdio.h>
#include <getopt.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <getopt.h>
#include <ctype.h>
#include <time.h>
#include <stdint.h>
#include <alc.h>
#include <al.h>

#include "vec2.h"
#include "vec3.h"
#include "mesh.h"
#include "glmesh.h"
#include "mat4.h"
#include "shaders.h"
#include "quat4.h"
#include "util.h"
#include "coreball.h"

static const char *memallocfailstr = "memory allocation failed";

static unsigned int fbfixedwidth = 0, fbfixedheight = 0;
static Framebuffer fbs[3] = {0};

static GLint u_proj = -1, modelprog = 0, u_ppe2_ilenabled = -1, u_cube_proj = -1;
static unsigned int winwidth = 1, winheight = 1, ppe2prog = 0, cubeprog = 0;
static void onresize(GLFWwindow *window, int width, int height)
{
    winwidth = width > 0 ? width : 1;
    winheight = height > 0 ? height : 1;

    if (u_proj >= 0 && modelprog)
    {
        mat4f projm;
        mat4f_perspective(projm, RAD(45), (float)winwidth / (float)winheight, 0.01, 1000);

        glUseProgram(modelprog);
        glUniformMatrix4fv(u_proj, 1, GL_TRUE, projm);

        glUseProgram(cubeprog);
        glUniformMatrix4fv(u_cube_proj, 1, GL_TRUE, projm);

        coreball_updateprojmat(projm);
    }

    if (!fbfixedwidth || !fbfixedheight)
    {
        fb_resize(fbs, winwidth, winheight);
        fb_resize(fbs + 1, winwidth, winheight);
        fb_resize(fbs + 2, winwidth, winheight);
    }
}

#define DEFAULT_FLY_SPEED 2.0
#define DEFAULT_COREBALL_SCALE 1
static float flyspeed = DEFAULT_FLY_SPEED, coreballscale = DEFAULT_COREBALL_SCALE;
static void onscroll(GLFWwindow *w, double x, double y)
{
    if (glfwGetKey(w, GLFW_KEY_LEFT_CONTROL))
    {
        float d = coreballscale + y * (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ? 0.2 : 0.01);
        coreballscale = d > 0 ? d : 0;
        coreball_setscale(coreballscale);
    }
    else
    {
        float s = flyspeed + y * 0.2;
        flyspeed = s > 0 ? s : 0;
    }
}
static void onGLdebug(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar *message, const void *userdata);
static void onerror(int code, const char *message) { printf("GLFW error %d: %s.\n", code, message); }

static bool ilenabled = false;
static void onkey(GLFWwindow *w, int key, int scancode, int action, int mods)
{
    if (action == GLFW_PRESS || action == GLFW_REPEAT)
    {
        if (key == GLFW_KEY_I && action == GLFW_PRESS && u_ppe2_ilenabled >= 0)
        {
            ilenabled = !ilenabled;
            glUseProgram(ppe2prog);
            glUniform1ui(u_ppe2_ilenabled, ilenabled);
        }
        else switch (key)
        {
            case GLFW_KEY_UP:
                onscroll(w, 0, 1);
                break;

            case GLFW_KEY_DOWN:
                onscroll(w, 0, -1);
                break;
        }
    }
}

#define WIN_STARTUP_WIDTH 800
#define WIN_STARTUP_HEIGHT 600
int main(int argc, char *argv[])
{
    const char *meshpath = NULL, *texspath = NULL;
    bool downscale = false, flipv = false, gldebug = false, usemipmaps = false;
    unsigned int noisetexwidth = 800, noisetexheight = 600, MSAAsamples = 4;
    float mastergain = 0.4;
    /*
    CoreballSFXOptions coreballsfxopts =
    {
        .gain = 0.1,
        .maxdist = COREBALL_RADIUS * 10,
        .refdist = COREBALL_RADIUS * 2
    };
    */

    {
        static const struct option longopts[] =
        {
            { .name = "framebufferSize", .has_arg = required_argument, .val = 256, .flag = NULL },
            { .name = "noiseTextureSize", .has_arg = required_argument, .val = 257, .flag = NULL },
            { .name = "OGLdebug", .has_arg = no_argument, .val = 258, .flag = NULL },
            { .name = "MSAAsamples", .has_arg = required_argument, .val = 259, .flag = NULL },
            { .name = "useMipmaps", .has_arg = no_argument, .val = 260, .flag = NULL },

            /*
            { .name = "coreballSFXpath", .has_arg = required_argument, .val = 261, .flag = NULL },
            { .name = "coreballSFXgain", .has_arg = required_argument, .val = 262, .flag = NULL },
            { .name = "coreballSFXrefdist", .has_arg = required_argument, .val = 263, .flag = NULL },
            { .name = "coreballSFXmaxdist", .has_arg = required_argument, .val = 264, .flag = NULL },
            */
            { .name = "masterGain", .has_arg = required_argument, .val = 261, .flag = NULL },

            {0}
        };
        int p;
        while ((p = getopt_long(argc, argv, "m:dt:vf:", longopts, NULL)) != -1)
        {
            switch (p)
            {
                case 'm':
                    meshpath = optarg;
                    break;

                case 'd':
                    downscale = true;
                    break;

                case 't':
                    texspath = optarg;
                    break;

                case 'v':
                    flipv = true;
                    break;

                case 256:
                    if (sscanf(optarg, "%u,%u", &fbfixedwidth, &fbfixedheight) < 2)
                    { puts("failed parsing option --framebufferSize"); return 1; }
                    break;

                case 257:
                    if (sscanf(optarg, "%u,%u", &noisetexwidth, &noisetexheight) < 2)
                    { puts("failed parsing option --noiseTextureSize"); return 1; }
                    break;

                case 258:
                    gldebug = true;
                    break;

                case 259:
                    if (sscanf(optarg, "%u", &MSAAsamples) < 1)
                    { puts("failed parsing option --MSAAsamples"); return 1; }
                    break;

                case 260:
                    usemipmaps = true;
                    break;

                /*
                case 261:
                    coreballsfxopts.path = optarg;
                    break;

                case 262:
                    if (sscanf(optarg, "%f", &coreballsfxopts.gain) < 1)
                    { puts("failed parsing option --coreballSFXgain"); return 1; }
                    coreballsfxopts.gain = clampf(coreballsfxopts.gain, 0, 1);
                    break;

                case 263:
                    if (sscanf(optarg, "%f", &coreballsfxopts.refdist) < 1)
                    { puts("failed parsing option --coreballSFXrefdist"); return 1; }
                    coreballsfxopts.refdist = maxf(0, coreballsfxopts.refdist);
                    break;

                case 264:
                    if (sscanf(optarg, "%f", &coreballsfxopts.maxdist) < 1)
                    { puts("failed parsing option --coreballSFXmaxdist"); return 1; }
                    coreballsfxopts.maxdist = maxf(0, coreballsfxopts.maxdist);
                    break;
                */

                case 261:
                    if (sscanf(optarg, "%f", &mastergain) < 1)
                    { puts("failed pasring option --masterGain"); return 1; }
                    mastergain = clampf(mastergain, 0, 1);
                    break;
            }
        }
    }

    if (!meshpath) { puts("specify path to mesh through -m parameter"); return 1; }
    if (!texspath) { puts("specify path to textures folder through -t parameter"); return 1; }
    if (!noisetexwidth || !noisetexheight) { puts("noise texture size must be positive non-zero value"); return 1; }

    // ==========================================================================================

    if (!glfwInit()) { puts("failed to initialize GLFW"); return 1; }

    glfwSetErrorCallback(onerror);

    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);

    GLFWwindow *w;
    if (!(w = glfwCreateWindow(WIN_STARTUP_WIDTH, WIN_STARTUP_HEIGHT, "Mesh renderer", NULL, NULL)))
    { puts("failed creating window"); goto errorquit_glfw; }
    glfwMakeContextCurrent(w);

    {
        int oglver = gladLoadGL(glfwGetProcAddress);
        if (!oglver) { puts("error loading OpenGL context through GLAD"); goto errorquit_glfw; }
        printf("Loaded OpenGL version: %d.%d.\n", GLAD_VERSION_MAJOR(oglver), GLAD_VERSION_MINOR(oglver));
        if (!GLAD_GL_VERSION_3_3) { puts("Required OpenGL version 3.3 doesn't supported."); goto errorquit_glfw; }
    }

    // ==========================================================================================

    {
        GLint64 maxAAsamples, maxcolortextureAAsamples;
        glGetInteger64v(GL_MAX_SAMPLES, &maxAAsamples);
        printf("Max general anti-aliasing samples: %lu.\n", maxAAsamples);
        glGetInteger64v(GL_MAX_COLOR_TEXTURE_SAMPLES, &maxcolortextureAAsamples);
        printf("Max color texture anti-aliasing samples: %lu.\n", maxcolortextureAAsamples);

        if (MSAAsamples > maxAAsamples)
        { puts("Specified more anti-aliasing samples than maximum supported."); goto errorquit_glfw; }
        if (MSAAsamples > maxcolortextureAAsamples)
        { puts("Specified more anti-aliasing samples than maximum supported by color texture."); goto errorquit_glfw; }
        if (MSAAsamples) printf("MSAA samples used: %u.\n", MSAAsamples);
        else puts("MSAA samples used: (filtration disabled).");
    }

    // ==========================================================================================

    if (gldebug) { glEnable(GL_DEBUG_OUTPUT); glDebugMessageCallback(onGLdebug, NULL); }

    GLint u_view, u_ppe1_time, u_ppe2_time, u_ppe2_framerate, u_ppe2_frameindex, u_cube_view, u_cube_model;
    GLuint ppe1prog, copyfbprog;
    {
        char *log;
        GLuint vs, fs;

        if (genshader(&vs, GL_VERTEX_SHADER, modelshaders.vertex, &log))
        {
            if (log) { printf("failed compiling vertex shader for model shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        if (genshader(&fs, GL_FRAGMENT_SHADER, modelshaders.fragment, &log))
        {
            if (log) { printf("failed compiling fragment shader for model shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }

        modelprog = glCreateProgram();
        glAttachShader(modelprog, vs);
        glAttachShader(modelprog, fs);
        if (linkprogram(modelprog, &log))
        {
            if (log) { printf("failed linking model shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        glDetachShader(modelprog, vs);
        glDetachShader(modelprog, fs);
        glDeleteShader(vs);
        glDeleteShader(fs);

        // ===========================

        glUseProgram(modelprog);

        u_proj = glGetUniformLocation(modelprog, "proj");
        u_view = glGetUniformLocation(modelprog, "view");

        glUniform1ui(glGetUniformLocation(modelprog, "downscale"), downscale);
        glUniform1ui(glGetUniformLocation(modelprog, "flipv"), flipv);
        glUniform1i(glGetUniformLocation(modelprog, "albedo"), 0);

        // ==========================================================================================

        if (genshader(&vs, GL_VERTEX_SHADER, ppe1shaders.vertex, &log))
        {
            if (log) { printf("failed compiling vertex shader for shader program of post-processing stage 1:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        if (genshader(&fs, GL_FRAGMENT_SHADER, ppe1shaders.fragment, &log))
        {
            if (log) { printf("failed compiling fragment shader for shader program of post-processing stage 1:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }

        ppe1prog = glCreateProgram();
        glAttachShader(ppe1prog, vs);
        glAttachShader(ppe1prog, fs);
        if (linkprogram(ppe1prog, &log))
        {
            if (log) { printf("failed linking shader program for post-processing stage 1:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        glDetachShader(ppe1prog, vs);
        glDetachShader(ppe1prog, fs);
        glDeleteShader(vs);
        glDeleteShader(fs);

        // ===========================

        glUseProgram(ppe1prog);

        u_ppe1_time = glGetUniformLocation(ppe1prog, "time");

        glUniform1i(glGetUniformLocation(ppe1prog, "screen"), 0);
        glUniform1i(glGetUniformLocation(ppe1prog, "noise"), 1);

        // ==========================================================================================

        if (genshader(&vs, GL_VERTEX_SHADER, ppe2shaders.vertex, &log))
        {
            if (log) { printf("failed compiling vertex shader for shader program of post-processing stage 2:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        if (genshader(&fs, GL_FRAGMENT_SHADER, ppe2shaders.fragment, &log))
        {
            if (log) { printf("failed compiling fragment shader for shader program of post-processing stage 2:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }

        ppe2prog = glCreateProgram();
        glAttachShader(ppe2prog, vs);
        glAttachShader(ppe2prog, fs);
        if (linkprogram(ppe2prog, &log))
        {
            if (log) { printf("failed linking shader program of post-processing stage 2:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        glDetachShader(ppe2prog, vs);
        glDetachShader(ppe2prog, fs);
        glDeleteShader(vs);
        glDeleteShader(fs);

        // ===========================

        glUseProgram(ppe2prog);

        u_ppe2_time = glGetUniformLocation(ppe2prog, "time");
        u_ppe2_framerate = glGetUniformLocation(ppe2prog, "framerate");
        u_ppe2_frameindex = glGetUniformLocation(ppe2prog, "frameindex");
        u_ppe2_ilenabled = glGetUniformLocation(ppe2prog, "il_enabled");

        glUniform1ui(u_ppe2_ilenabled, ilenabled);
        glUniform1i(glGetUniformLocation(ppe2prog, "screen"), 0);

        // ==========================================================================================

        if (fbfixedwidth && fbfixedheight)
        {
            if (genshader(&vs, GL_VERTEX_SHADER, copyfbshaders.vertex, &log))
            {
                if (log) { printf("failed compiling vertex shader for shader program of copy framebuffer:\n%s\n", log); free(log); }
                else puts(memallocfailstr);
                goto errorquit_glfw;
            }
            if (genshader(&fs, GL_FRAGMENT_SHADER, copyfbshaders.fragment, &log))
            {
                if (log) { printf("failed compiling fragment shader for shader program of copy framebuffer:\n%s\n", log); free(log); }
                else puts(memallocfailstr);
                goto errorquit_glfw;
            }

            copyfbprog = glCreateProgram();
            glAttachShader(copyfbprog, vs);
            glAttachShader(copyfbprog, fs);
            if (linkprogram(copyfbprog, &log))
            {
                if (log) { printf("failed linking shader program of copy framebuffer:\n%s\n", log); free(log); }
                else puts(memallocfailstr);
                goto errorquit_glfw;
            }
            glDetachShader(copyfbprog, vs);
            glDetachShader(copyfbprog, fs);
            glDeleteShader(vs);
            glDeleteShader(fs);

            // ===========================

            glUseProgram(copyfbprog);

            glUniform1i(glGetUniformLocation(copyfbprog, "screen"), 0);
        }

        // ==========================================================================================

        if (genshader(&vs, GL_VERTEX_SHADER, cubeshaders.vertex, &log))
        {
            if (log) { printf("failed compiling vertex shader for cube's shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        if (genshader(&fs, GL_FRAGMENT_SHADER, cubeshaders.fragment, &log))
        {
            if (log) { printf("failed compiling fragment shader for cube's shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }

        cubeprog = glCreateProgram();
        glAttachShader(cubeprog, vs);
        glAttachShader(cubeprog, fs);
        if (linkprogram(cubeprog, &log))
        {
            if (log) { printf("failed linking shader program for cube's shader program:\n%s\n", log); free(log); }
            else puts(memallocfailstr);
            goto errorquit_glfw;
        }
        glDetachShader(cubeprog, vs);
        glDetachShader(cubeprog, fs);
        glDeleteShader(vs);
        glDeleteShader(fs);

        // ===========================

        glUseProgram(cubeprog);

        u_cube_proj = glGetUniformLocation(cubeprog, "proj");
        u_cube_view = glGetUniformLocation(cubeprog, "view");
        u_cube_model = glGetUniformLocation(cubeprog, "model");
    }

    // ==========================================================================================

    GLMesh *glmesh;
    {
        Mesh *mesh = loadmesh(meshpath);
        if (!mesh) { puts("error loading mesh"); goto errorquit_glfw; }

        glmesh = glmesh_frommesh(mesh);
        freemesh(mesh);
        if (!glmesh) { puts("error creating (translating) OpenGL mesh from generic mesh"); goto errorquit_glfw; }
    }

    GLuint *texs = malloc(glmesh->surfacescount * sizeof(GLuint));
    if (!texs) { puts(memallocfailstr); goto errorquit_glmesh; }
    memset(texs, 0, glmesh->surfacescount * sizeof(GLuint));

    {
        size_t texspathlen = strlen(texspath);
        size_t texpathsize = texspathlen + 256 + 4;
        char *texpath = malloc(texpathsize);
        if (!texpath) { puts(memallocfailstr); goto errorquit_maptextures; }

        memcpy(texpath, texspath, texspathlen);

        for (size_t i = 0; i < glmesh->surfacescount; i++)
        {
            size_t namesize = glmesh->surfaces[i].namesize > 255 ? 255 : glmesh->surfaces[i].namesize;
            for (size_t j = 0; j < namesize; j++)
            {
                *(texpath + texspathlen + j) = /*tolower*/(*(glmesh->surfaces[i].name + j));
            }

            memcpy(texpath + texspathlen + namesize, ".png", 4);
            *(texpath + texspathlen + namesize + 4) = 0;

            if (loadGLtexture(texs + i, texpath, usemipmaps)) printf("failed to load texture %s\n", texpath);
        }

        free(texpath);
    }

    GLuint tex;
    if (loadGLtexture(&tex, "res/generic/C3A2A_TRANS1.png", usemipmaps))
    {
        puts("failed loading texture res/generic/C3A2A_TRANS1.png");
        goto errorquit_maptextures;
    }

    // ==========================================================================================

    GLMesh *cube;
    {
        Mesh *mesh = loadmesh("res/generic/cube.mesh");
        if (!mesh) { puts("failed loading mesh res/generic/cube.mesh"); goto errorquit_maptextures; }

        cube = glmesh_frommesh(mesh);
        freemesh(mesh);
        if (!cube) { puts("failed converting generic mesh data to OpenGL mesh 'object'"); goto errorquit_maptextures; }
    }

    // ==========================================================================================

    #if 0
    GLuint VAO, VBO, EBO;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    static const float vertices[] =
    {
        -0.5, -0.5, -5,
        0, 0.5, -5,
        0.5, -0.5, -5
    };
    static const int indices[] =
    {
        0, 1, 2
    };

    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 3, NULL);
    glEnableVertexAttribArray(0);

    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glBindVertexArray(0);
    #endif

    struct
    {
        GLuint VAO, VBO, EBO;
    } ndcquad;
    {
        glGenVertexArrays(1, &ndcquad.VAO);
        glBindVertexArray(ndcquad.VAO);

        static const float vertices[] =
        {
            -1, -1,
            -1, 1,
            1, -1,
            1, 1
        };
        glGenBuffers(1, &ndcquad.VBO);
        glBindBuffer(GL_ARRAY_BUFFER, ndcquad.VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), NULL);
        glEnableVertexAttribArray(0);

        static const unsigned int indices[] =
        {
            3, 1, 0,
            0, 2, 3
        };
        glGenBuffers(1, &ndcquad.EBO);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ndcquad.EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

        glBindVertexArray(0);
    }

    // ==========================================================================================

    float *noisetexdata = malloc(noisetexwidth * noisetexheight * sizeof(float));
    if (!noisetexdata) { puts(memallocfailstr); goto errorquit_loadcubemesh; }

    GLuint noisetex;
    glGenTextures(1, &noisetex);
    glBindTexture(GL_TEXTURE_2D, noisetex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, noisetexwidth, noisetexheight, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    // ==========================================================================================

    ALCdevice *aldev = alcOpenDevice(NULL);
    if (!aldev) { puts("failed opening the default OpenAL audio device"); goto errorquit_afterallocnoisetexdata; }

    ALCcontext *alctx = alcCreateContext(aldev, NULL);
    if (!alctx) { puts("failed creating context from default OpenAL device"); goto errorquit_afteropendev; }
    alcMakeContextCurrent(alctx);

    if (!alIsExtensionPresent("AL_EXT_float32"))
    { puts("extension AL_EXT_float32 doesn't implemented by current OpenAL provider"); goto errorquit_aftercreatectx; }
    if (!alIsExtensionPresent("AL_EXT_SOURCE_RADIUS"))
    { puts("extension AL_EXT_SOURCE_RADIUS doesn't implemented by current OpenAL provider"); goto errorquit_aftercreatectx; }

    alListenerf(AL_GAIN, mastergain);
    alDistanceModel(AL_LINEAR_DISTANCE_CLAMPED);

    // ==========================================================================================

    if (coreball_init((float []){0, 10, 0}, 1/*, &coreballsfxopts*/)) goto errorquit_aftercreatectx;

    fb_init(fbs, fbfixedwidth ? fbfixedwidth : 1, fbfixedheight ? fbfixedheight : 1, true, MSAAsamples);
    printf("Framebuffer 0 complete status: %s.\n", fb_checkcomplete(fbs) ? "yes" : "no");
    fb_init(fbs + 1, fbfixedwidth ? fbfixedwidth : 1, fbfixedheight ? fbfixedheight : 1, false, 0);
    printf("Framebuffer 1 complete status: %s.\n", fb_checkcomplete(fbs + 1) ? "yes" : "no");
    fb_init(fbs + 2, fbfixedwidth ? fbfixedwidth : 1, fbfixedheight ? fbfixedheight : 1, false, 0);
    printf("Framebuffer 2 complete status: %s.\n", fb_checkcomplete(fbs + 2) ? "yes" : "no");

    // ==========================================================================================

    {
        int width, height;
        glfwGetFramebufferSize(w, &width, &height);

        glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        glfwSetCursorPos(w, width / 2.0, height / 2.0);

        glfwSetFramebufferSizeCallback(w, onresize);
        onresize(w, width, height);
    }
    glfwSetScrollCallback(w, onscroll);
    glfwSetKeyCallback(w, onkey);

    if (fbfixedwidth && fbfixedheight) printf("Framebuffers size (WxH): %ux%u.\n", fbfixedwidth, fbfixedheight);
    else puts("Framebuffers size (WxH): (aligned to window).");
    printf("Noise texture size (WxH): %ux%u.\n", noisetexwidth, noisetexheight);

    /*
    if (coreballsfxopts.path)
        printf("Coreball SFX settings:\n    Path: \"%s\".\n    Gain: %f.\n    Reference distance: %f.\n    Max distance: %f.\n",
            coreballsfxopts.path, coreballsfxopts.gain, coreballsfxopts.refdist, coreballsfxopts.maxdist);
    else puts("Coreball SFX: (not set).");
    */

    printf("Master gain: %f.\n", mastergain);

    srand(time(NULL));
    glClearColor(0, 0, 0, 1);
    glCullFace(GL_BACK);
    double lastframetime = 0, lastmousex = winwidth / 2.0, lastmousey = winheight / 2.0;
    unsigned int frameindex = 0;
    bool posteffects = true, mousegrabbed = true;
    glfwSetTime(0);
    while (!glfwWindowShouldClose(w))
    {
        double currentframetime = glfwGetTime();
        double deltatime = currentframetime - lastframetime;
        lastframetime = currentframetime;

        {
            static bool epressed = false;
            if (!epressed && glfwGetKey(w, GLFW_KEY_E) == GLFW_PRESS)
            {
                epressed = true;
                posteffects = !posteffects;
            }
            else if (epressed && glfwGetKey(w, GLFW_KEY_E) == GLFW_RELEASE) epressed = false;
        }

        {
            static bool gpressed = false;
            if (!gpressed && glfwGetKey(w, GLFW_KEY_G) == GLFW_PRESS)
            {
                gpressed = true;
                mousegrabbed = !mousegrabbed;
                glfwSetInputMode(w, GLFW_CURSOR, mousegrabbed ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
                if (mousegrabbed)
                {
                    double x, y;
                    glfwGetCursorPos(w, &x, &y);
                    lastmousex = x;
                    lastmousey = y;
                }
            }
            else if (gpressed && glfwGetKey(w, GLFW_KEY_G) == GLFW_RELEASE) gpressed = false;
        }

        // ==============================

        static vec3f campos = {0, 0, 0};

        if (glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS) coreball_setcenter(campos);
        int ctrlstate = glfwGetKey(w, GLFW_KEY_LEFT_CONTROL);
        if (glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS ||
            glfwGetKey(w, GLFW_KEY_R) == GLFW_PRESS)
        {
            if (ctrlstate == GLFW_PRESS)
            {
                coreballscale = DEFAULT_COREBALL_SCALE;
                coreball_setscale(DEFAULT_COREBALL_SCALE);
            }
            else flyspeed = DEFAULT_FLY_SPEED;
        }

        glUseProgram(modelprog);

        mat4f view;
        {
            static vec2f camrot = {0, 0};

            if (mousegrabbed)
            {
                double x, y;
                glfwGetCursorPos(w, &x, &y);
                double deltax = x - lastmousex;
                double deltay = y - lastmousey;
                lastmousex = x;
                lastmousey = y;

                camrot[1] += deltax * 0.005;
                camrot[0] += deltay * 0.005;

                camrot[1] = fmodf(camrot[1], 2 * PI);
                camrot[0] = fmodf(camrot[0], 2 * PI);

                if (camrot[0] > RAD(80)) camrot[0] = RAD(80);
                else if (camrot[0] < -RAD(80)) camrot[0] = -RAD(80);
            }

            {
                mat4f_rotatey(view, camrot[1]);
                mat4f t;
                mat4f_rotatex(t, camrot[0]);
                mat4f_mulm2(view, t);
            }

            vec4f front = {0, 0, -1, 0}, right = {1, 0, 0, 0}, up = {0, 1, 0, 0};
            mat4f_mulv2(front, view);
            mat4f_mulv2(right, view);
            mat4f_mulv2(up, view);

            vec3f_norm2(front);
            vec3f_norm2(right);
            vec3f_norm2(up);

            {
                float speedfactor;
                if (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speedfactor = 3;
                else if (ctrlstate == GLFW_PRESS) speedfactor = 0.3;
                else speedfactor = 1;

                float factor = 5 * deltatime * speedfactor * flyspeed;

                static const vec3f worldup = {0, 1, 0};
                vec3f vec3;
                if (glfwGetKey(w, GLFW_KEY_W) == GLFW_PRESS) { vec3f_muls(vec3, front, factor); vec3f_sub2(campos, vec3); }
                if (glfwGetKey(w, GLFW_KEY_S) == GLFW_PRESS) { vec3f_muls(vec3, front, factor); vec3f_add2(campos, vec3); }
                if (glfwGetKey(w, GLFW_KEY_A) == GLFW_PRESS) { vec3f_muls(vec3, right, factor); vec3f_sub2(campos, vec3); }
                if (glfwGetKey(w, GLFW_KEY_D) == GLFW_PRESS) { vec3f_muls(vec3, right, factor); vec3f_add2(campos, vec3); }
                if (glfwGetKey(w, GLFW_KEY_LEFT_ALT) == GLFW_PRESS) { vec3f_muls(vec3, worldup, factor); vec3f_sub2(campos, vec3); }
                if (glfwGetKey(w, GLFW_KEY_SPACE) == GLFW_PRESS) { vec3f_muls(vec3, worldup, factor); vec3f_add2(campos, vec3); }
            }

            mat4f_lookat(view, campos, right, up, front);
            glUniformMatrix4fv(u_view, 1, GL_TRUE, view);

            alListenerfv(AL_POSITION, campos);
            float alorient[6];
            vec3f_copy(alorient, front);
            vec3f_copy(alorient + 3, up);
            alListenerfv(AL_ORIENTATION, alorient);
        }

        // ==========================================================================================

        glBindFramebuffer(GL_FRAMEBUFFER, fbs[0].fb);
        glDisable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glViewport(0, 0, fbfixedwidth ? fbfixedwidth : winwidth, fbfixedheight ? fbfixedheight : winheight);

        for (size_t i = 0; i < glmesh->surfacescount; i++)
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texs[i] ? texs[i] : tex);

            glBindVertexArray(glmesh->surfaces[i].VAO);
            glDrawElements(GL_TRIANGLES, glmesh->surfaces[i].triscount * 3, GL_UNSIGNED_INT, NULL);
        }

        {
            static vec3f mdlpos = {-10, 0, 0};
            static quat4f mdlrot = {1, 0, 0, 0};
            static vec3f mdlscl = {1, 1, 1};

            {
                quat4f q;
                quat4f_rotate(q, (const vec3f){0, 1, 0}, RAD(90) * deltatime);
                quat4f_mulq2(mdlrot, q);
                quat4f_norm2(mdlrot);
            }

            glEnable(GL_CULL_FACE);
            glUseProgram(cubeprog);
            glUniformMatrix4fv(u_cube_view, 1, GL_TRUE, view);

            {
                mat4f mdl;
                quat4f_toTRSmat(mdl, mdlpos, mdlrot, mdlscl);
                glUniformMatrix4fv(u_cube_model, 1, GL_TRUE, mdl);
            }

            for (size_t i = 0; i < cube->surfacescount; i++)
            {
                glBindVertexArray(cube->surfaces[i].VAO);
                glDrawElements(GL_TRIANGLES, cube->surfaces[i].triscount * 3, GL_UNSIGNED_INT, NULL);
            }
        }

        // ==========================================================================================

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbs[1].fb);
        glBlitFramebuffer(0, 0, fbfixedwidth ? fbfixedwidth : winwidth, fbfixedheight ? fbfixedheight : winheight,
            0, 0, fbfixedwidth ? fbfixedwidth : winwidth, fbfixedheight ? fbfixedheight : winheight,
            GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glBindFramebuffer(GL_FRAMEBUFFER, fbs[0].fb);
        coreball_render(fbs[1].texcolor, campos, currentframetime, view);

        // ==========================================================================================

        if (MSAAsamples)
        {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbs[1].fb);
            glBlitFramebuffer(0, 0, fbfixedwidth ? fbfixedwidth : winwidth, fbfixedheight ? fbfixedheight : winheight,
                0, 0, fbfixedwidth ? fbfixedwidth : winwidth, fbfixedheight ? fbfixedheight : winheight,
                GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }

        // ==========================================================================================

        glDisable(GL_DEPTH_TEST);
        glBindVertexArray(ndcquad.VAO);

        if (!posteffects)
        {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            if (fbfixedwidth && fbfixedheight)
            {
                glUseProgram(copyfbprog);
                glViewport(0, 0, winwidth, winheight);

                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, fbs[MSAAsamples ? 1 : 0].texcolor);

                glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, NULL);
            }
            else glBlitFramebuffer(0, 0, winwidth, winheight, 0, 0, winwidth, winheight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            goto skipPPE;
        }

        // ==========================================================================================

        glBindFramebuffer(GL_FRAMEBUFFER, fbs[2].fb);
        glUseProgram(ppe1prog);
        glViewport(0, 0, fbfixedwidth ? fbfixedwidth : winwidth, fbfixedheight ? fbfixedheight : winheight);

        glUniform1f(u_ppe1_time, currentframetime);

        for (size_t j = 0; j < noisetexheight; j++)
            for (size_t i = 0; i < noisetexwidth; i++)
                noisetexdata[j * noisetexwidth + i] = rand() / (float)RAND_MAX;
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, noisetex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, noisetexwidth, noisetexheight, GL_RED, GL_FLOAT, noisetexdata);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, fbs[MSAAsamples ? 1 : 0].texcolor);

        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, NULL);

        // ==========================================================================================

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glUseProgram(ppe2prog);
        glViewport(0, 0, winwidth, winheight);

        glUniform1f(u_ppe2_time, currentframetime);
        glUniform1f(u_ppe2_framerate, 1 / deltatime);
        glUniform1ui(u_ppe2_frameindex, frameindex++);
        frameindex %= 3;

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, fbs[2].texcolor);

        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, NULL);

        // ==========================================================================================

        skipPPE:
        glfwSwapBuffers(w);
        glfwPollEvents();

        if (glfwGetKey(w, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(w, true);
    }

    alcMakeContextCurrent(NULL);
    alcDestroyContext(alctx);
    alcCloseDevice(aldev);

    free(noisetexdata);
    coreball_quit();
    free(texs);
    glmesh_free(glmesh);
    glfwTerminate();
    return 0;

    errorquit_initcoreball:
        coreball_quit();
    errorquit_aftercreatectx:
        alcMakeContextCurrent(NULL);
        alcDestroyContext(alctx);
    errorquit_afteropendev:
        alcCloseDevice(aldev);
    errorquit_afterallocnoisetexdata: // old naming, yeah.
        free(noisetexdata);
    errorquit_loadcubemesh:
        glmesh_free(cube);
    errorquit_maptextures:
        free(texs);
    errorquit_glmesh:
        glmesh_free(glmesh);
    errorquit_glfw:
        glfwTerminate();
    return 1;
}

static void onGLdebug(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar *message, const void *userdata)
{
    const char *sourcestr;
    switch (source)
    {
        case GL_DEBUG_SOURCE_API:
            sourcestr = "API";
            break;

        case GL_DEBUG_SOURCE_APPLICATION:
            sourcestr = "application";
            break;

        case GL_DEBUG_SOURCE_OTHER:
            sourcestr = "other";
            break;

        case GL_DEBUG_SOURCE_SHADER_COMPILER:
            sourcestr = "shader compiler";
            break;

        case GL_DEBUG_SOURCE_THIRD_PARTY:
            sourcestr = "third party";
            break;

        case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
            sourcestr = "window system";
            break;

        default:
            sourcestr = "(unknown)";
    }

    const char *typestr;
    switch (type)
    {
        case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
            typestr = "depracated behavior";
            break;

        case GL_DEBUG_TYPE_ERROR:
            typestr = "error";
            break;

        case GL_DEBUG_TYPE_MARKER:
            typestr = "marker";
            break;

        case GL_DEBUG_TYPE_OTHER:
            typestr = "other";
            break;

        case GL_DEBUG_TYPE_PERFORMANCE:
            typestr = "performance";
            break;

        case GL_DEBUG_TYPE_POP_GROUP:
            typestr = "pop group";
            break;

        case GL_DEBUG_TYPE_PORTABILITY:
            typestr = "portability";
            break;

        case GL_DEBUG_TYPE_PUSH_GROUP:
            typestr = "push group";
            break;

        case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
            typestr = "undefined behavior";
            break;

        default:
            typestr = "(unknown)";
    }

    const char *severitystr;
    switch (severity)
    {
        case GL_DEBUG_SEVERITY_HIGH:
            severitystr = "high";
            break;

        case GL_DEBUG_SEVERITY_LOW:
            severitystr = "low";
            break;

        case GL_DEBUG_SEVERITY_MEDIUM:
            severitystr = "medium";
            break;

        case GL_DEBUG_SEVERITY_NOTIFICATION:
            severitystr = "notification";
            break;

        default:
            severitystr = "(unknown)";
    }
    printf("GLdebug: [source: %s, type: %s, id: %u, severity: %s]: %s\n", sourcestr, typestr, id, severitystr, message);
}