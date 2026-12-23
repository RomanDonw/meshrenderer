/*
    This Source Code Form is subject to the terms of the Mozilla Public
    License, v. 2.0. If a copy of the MPL was not distributed with this
    file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "util.h"

#include <stdlib.h>
#include <stb_image.h>
#include <sndfile.h>
#include <alext.h>
#include <math.h>

char genshader(GLuint * restrict shader, GLenum type, const char *source, char ** restrict log)
{
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &source, NULL);
    glCompileShader(sh);

    GLint status;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &status);
    if (!status)
    {
        GLint length;
        glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &length);
        if (length <= 0) { *log = NULL; glDeleteShader(sh); return 2; }

        if (!(*log = malloc(length))) goto delshader;
        glGetShaderInfoLog(sh, length, NULL, *log);
        delshader:
            glDeleteShader(sh);
        return 1;
    }

    *shader = sh;
    return 0;
}

char linkprogram(GLuint program, char ** restrict log)
{
    glLinkProgram(program);

    GLint status;
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (!status)
    {
        GLint length;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        if (length > 0)
        {
            if (!(*log = malloc(length))) return 1;
            glGetProgramInfoLog(program, length, NULL, *log);
            return 1;
        }
        *log = NULL;
        return 2;
    }

    return 0;
}

char loadGLtexture(GLuint *texture, const char *file, bool genmipmap)
{
    int x, y, ch;
    void *data = stbi_load(file, &x, &y, &ch, 0);
    if (!data) return 1;

    if (x <= 0 || y <= 0 || ch > 4 || ch < 3) { stbi_image_free(data); return 1; }

    glGenTextures(1, texture);
    glBindTexture(GL_TEXTURE_2D, *texture);

    glTexImage2D(GL_TEXTURE_2D, 0, ch == 4 ? GL_RGBA8 : GL_RGB8, x, y, 0, ch == 4 ? GL_RGBA : GL_RGB, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);

    if (genmipmap) glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, genmipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glBindTexture(GL_TEXTURE_2D, 0);
    return 0;
}

static inline void normmonoframes(float *data, size_t length)
{
    float max = -1;
    for (size_t i = 0; i < length; i++) if (fabsf(data[i]) > max) max = fabsf(data[i]);
    if (max <= 0) max = 1;
    for (size_t i = 0; i < length; i++) data[i] /= max;
}

// TODO: add checking and, if required, channel remapping for stereo.
char loadsound(ALuint * restrict buffer, const char *path, loadsound_flags_t mode)
{
    if (!(~mode & (LSF_STEREO_NORMALIZATION_MODE_BITS | LSF_CHANNELS_STEREO))) return 1;

    SF_INFO info;
    SNDFILE *f = sf_open(path, SFM_READ, &info);
    if (!f) return 1;
    if (info.channels <= 0 || info.frames <= 0 || info.samplerate <= 0 ||
        (!(mode & LSF_MIXING_MODE_BIT) && info.channels != (mode & LSF_CHANNELS_BIT) + 1) ||
        (mode & LSF_CHANNELS_BIT && info.channels > 2)
    ) goto sndferror;

    float *data = malloc(info.frames * (mode & LSF_CHANNELS_BIT ? 2 : info.channels) * sizeof(float));
    if (!data) goto sndferror;

    sf_count_t readframes = sf_readf_float(f, data, info.frames);
    sf_close(f);
    if (readframes < info.frames) goto afterallocerror;

    if (mode & LSF_CHANNELS_BIT)
    {
        if (info.channels == 1)
        {
            if (mode & LSF_STEREO_NORMALIZATION_MODE_BITS) normmonoframes(data, info.frames);
            size_t i = info.frames - 1;
            do { data[i << 1] = data[(i << 1) + 1] = data[i]; } while (i--);
        }
        else switch (mode & LSF_STEREO_NORMALIZATION_MODE_BITS)
        {
            case LSF_STEREO_SEPARATED_NORMALIZED:
            {
                float max1 = -1, max2 = -1;
                for (size_t i = 0; i < info.frames; i++)
                {
                    if (fabsf(data[i << 1]) > max1) max1 = fabsf(data[i << 1]);
                    if (fabsf(data[(i << 1) + 1]) > max2) max2 = fabsf(data[(i << 1) + 1]);
                }
                if (max1 <= 0) max1 = 1;
                if (max2 <= 0) max2 = 1;
                for (size_t i = 0; i < ((size_t)info.frames) << 1;) { data[i++] /= max1; data[i++] /= max2; }
            }
            break;

            case LSF_STEREO_WHOLE_NORMALIZED:
                normmonoframes(data, ((size_t)info.frames) << 1);
                break;

            default:
                break;
        }
    }
    else
    {
        if (mode & LSF_MIXING_MODE_BIT && info.channels > 1) for (size_t f = 0; f < info.frames; f++)
        {
            float sum = 0;
            for (size_t c = 0; c < info.channels; c++) sum += data[f * info.channels + c];
            data[f] = sum / (float)info.channels;
        }
        if (mode & LSF_MONO_NORMALIZED) normmonoframes(data, info.frames);
    }

    #if 0
    ALenum fmt;
    unsigned char chs;
    {
        float max = -1, max2 = -1;
        switch (mode)
        {
            case LOADSOUND_MODE_STRICT_NORMALIZED_MONO:
                for (size_t i = 0; i < info.frames; i++) if (fabsf(data[i]) > max) max = fabsf(data[i]);
                if (max <= 0) max = 1;
                for (size_t i = 0; i < info.frames; i++)
                { data[i] /= max; data[i] = clampf(data[i], -1, 1); }

            case LOADSOUND_MODE_STRICT_RAW_MONO:
                fmt = AL_FORMAT_MONO_FLOAT32;
                chs = 1;
                break;

            case LOADSOUND_MODE_MIXED_RAW_MONO:
                if (info.channels != 1) for (size_t i = 0; i < info.frames; i++)
                {
                    float sum = 0;
                    const size_t framebeginidx = i * (size_t)info.channels;
                    for (size_t j = 0; j < info.channels; j++) sum += data[framebeginidx + j];
                    data[i] = clampf(sum / (float)info.channels, -1, 1);
                }
                fmt = AL_FORMAT_MONO_FLOAT32;
                chs = 1;
                break;

            case LOADSOUND_MODE_MIXED_NORMALIZED_MONO:
                for (size_t i = 0; i < info.frames; i++)
                {
                    float sum = 0;
                    const size_t framebeginidx = i * (size_t)info.channels;
                    for (size_t j = 0; j < info.channels; j++) sum += data[framebeginidx + j];
                    sum /= (float)info.channels;
                    if (fabsf(sum) > max) max = fabsf(sum);
                    data[i] = sum;
                }
                if (max > 0) max = 1;
                for (size_t i = 0; i < info.frames; i++) data[i] /= max;
                fmt = AL_FORMAT_MONO_FLOAT32;
                chs = 1;
                break;

            case LOADSOUND_MODE_STRICT_SEPARATED_NORMALIZED_STEREO:
                for (size_t i = 0; i < ((size_t)info.frames) * 2;)
                {
                    if (fabsf(data[i]) > max) max = fabsf(data[i]);
                    ++i;
                    if (fabsf(data[i]) > max2) max2 = fabsf(data[i]);
                    ++i;
                }
                if (max <= 0) max = 1;
                if (max2 <= 0) max2 = 1;
                for (size_t i = 0; i < ((size_t)info.frames) * 2;)
                {
                    data[i] /= max;
                    data[i] = clampf(data[i], -1, 1);
                    ++i;
                    data[i] /= max2;
                    data[i] = clampf(data[i], -1, 1);
                    ++i;
                }

            case LOADSOUND_MODE_STRICT_RAW_STEREO:
                fmt = AL_FORMAT_STEREO_FLOAT32;
                chs = 2;
                break;

            case LOADSOUND_MODE_STRICT_WHOLE_NORMALIZED_STEREO:
                for (size_t i = 0; i < ((size_t)info.frames) * 2; i++) if (fabsf(data[i]) > max) max = fabsf(data[i]);
                if (max <= 0) max = 1;
                for (size_t i = 0; i < ((size_t)info.frames) * 2; i++)
                { data[i] = clampf(data[i] / max, -1, 1); }
                fmt = AL_FORMAT_STEREO_FLOAT32;
                chs = 2;
                break;

            default:
                free(data);
                return 1;
        }
    }
    #endif

    ALuint ret;
    alGenBuffers(1, &ret);
    if (alGetError() != AL_NO_ERROR) goto afterallocerror;

    alBufferData(ret, mode & LSF_CHANNELS_BIT ? AL_FORMAT_STEREO_FLOAT32 : AL_FORMAT_MONO_FLOAT32, data,
        info.frames * ((mode & LSF_CHANNELS_BIT) + 1) * sizeof(float), info.samplerate);
    if (alGetError() != AL_NO_ERROR) { alDeleteBuffers(1, &ret); goto afterallocerror; }

    free(data);
    *buffer = ret;
    return 0;
    // =====================================
    sndferror:
        sf_close(f);
    return 1;
    afterallocerror:
        free(data);
    return 1;
}

void fb_init(Framebuffer * restrict fb, unsigned int width, unsigned int height, bool depthrendbuff, unsigned int MSAAsamples)
{
    glGenFramebuffers(1, &fb->fb);
    glBindFramebuffer(GL_FRAMEBUFFER, fb->fb);

    if (MSAAsamples)
    {
        glGenTextures(1, &fb->texcolor);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, fb->texcolor);

        glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, MSAAsamples, GL_RGB32F, width, height, GL_TRUE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, fb->texcolor, 0);

        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    }
    else
    {
        glGenTextures(1, &fb->texcolor);
        glBindTexture(GL_TEXTURE_2D, fb->texcolor);

        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, width, height, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fb->texcolor, 0);

        glBindTexture(GL_TEXTURE_2D, 0);
    }

    if (depthrendbuff)
    {
        glGenRenderbuffers(1, &fb->rbdepth);
        glBindRenderbuffer(GL_RENDERBUFFER, fb->rbdepth);

        if (MSAAsamples) glRenderbufferStorageMultisample(GL_RENDERBUFFER, MSAAsamples, GL_DEPTH_COMPONENT32F, width, height);
        else glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32F, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fb->rbdepth);

        glBindRenderbuffer(GL_RENDERBUFFER, 0);
    }
    else fb->rbdepth = 0;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    fb->MSAAsamples = MSAAsamples;
}

bool fb_checkcomplete(const Framebuffer * restrict fb)
{ return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; }

void fb_resize(const Framebuffer * restrict fb, unsigned int width, unsigned int height)
{
    if (fb->MSAAsamples)
    {
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, fb->texcolor);
        glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, fb->MSAAsamples, GL_RGB32F, width, height, GL_TRUE);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    }
    else
    {
        glBindTexture(GL_TEXTURE_2D, fb->texcolor);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, width, height, 0, GL_RGB, GL_FLOAT, NULL);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    if (fb->rbdepth)
    {
        glBindRenderbuffer(GL_RENDERBUFFER, fb->rbdepth);
        if (fb->MSAAsamples) glRenderbufferStorageMultisample(GL_RENDERBUFFER, fb->MSAAsamples, GL_DEPTH_COMPONENT32F, width, height);
        else glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32F, width, height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
    }
}

void fb_free(Framebuffer * restrict fb)
{
    if (fb->rbdepth) glDeleteRenderbuffers(1, &fb->rbdepth);
    glDeleteTextures(1, &fb->texcolor);
    glDeleteFramebuffers(1, &fb->fb);
}