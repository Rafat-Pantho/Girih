#include "gpu_renderer.hpp"

#include <GL/glew.h>
#include <EGL/egl.h>
#include <iostream>
#include <vector>
#include <cstring>

static bool glInitialized = false;
static EGLDisplay eglDisplay;
static EGLContext eglContext;
static EGLSurface eglSurface;
static GLuint computeProgram;
static GLuint ssboPix, ssboOverlay, ssboOutput;

const char* computeShaderSource = R"(
#version 430
layout(local_size_x = 16, local_size_y = 16) in;

struct RGBA {
    float r, g, b, a;
};

layout(std430, binding = 0) buffer PixBuffer {
    RGBA pix[];
};

layout(std430, binding = 1) buffer OverlayBuffer {
    RGBA overlay[];
};

layout(std430, binding = 2) buffer OutputBuffer {
    uint outputData[]; // Packed RGB (r, g, b, padding?) or just bytes? 
                       // SSBOs are 4-byte aligned usually. 
                       // Let's use a struct or pack manually.
                       // Actually, writing to a uvec3 array might be easier if we align.
                       // But the output is a byte array (uchar*).
                       // We can treat it as an array of uints where we pack 4 bytes, 
                       // but 3 bytes per pixel is awkward.
                       // Let's just use a byte array in the shader? No, GLSL doesn't support byte arrays well.
                       // We'll write to a buffer of uints and unpack on CPU? 
                       // Or better: Use an Image Load/Store (glBindImageTexture) for output?
                       // But the input is a buffer.
                       // Let's use a buffer for output and pack 3 bytes per pixel.
                       // Since we can't write bytes easily, we'll write ints and handle the offset.
                       // Actually, let's just use a struct { uint r, g, b; } ? No, that's 12 bytes.
                       // We need tight packing.
                       // Let's use an Image (Texture) for output. It handles packing.
};

// Re-defining output to use Image Store
layout(binding = 2, rgba8) uniform writeonly image2D imgOutput;

float clamp255(float v) {
    return clamp(v, 0.0, 255.0);
}

void main() {
    ivec2 gid = ivec2(gl_GlobalInvocationID.xy);
    ivec2 size = imageSize(imgOutput);
    if (gid.x >= size.x || gid.y >= size.y) return;

    int idx = gid.y * size.x + gid.x;

    RGBA p = pix[idx];
    RGBA o = overlay[idx];

    // Blend
    // src = o, dest = p
    // out.r = (src.r * src.a + dest.r * (255 - src.a)) / 255;
    // ...
    // out.a = src.a + (dest.a * (255 - src.a)) / 255;
    
    // Note: The CPU code uses 0-255 range for float r,g,b,a in RGBA struct.
    
    float r = (o.r * o.a + p.r * (255.0 - o.a)) / 255.0;
    float g = (o.g * o.a + p.g * (255.0 - o.a)) / 255.0;
    float b = (o.b * o.a + p.b * (255.0 - o.a)) / 255.0;
    
    vec4 color = vec4(r/255.0, g/255.0, b/255.0, 1.0);
    
    imageStore(imgOutput, gid, color);
}
)";

static void checkError(const char* msg) {
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        std::cerr << "OpenGL Error (" << msg << "): " << err << std::endl;
    }
}

static bool initGL() {
    eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (eglDisplay == EGL_NO_DISPLAY) {
        std::cerr << "Failed to get EGL display" << std::endl;
        return false;
    }

    EGLint major, minor;
    if (!eglInitialize(eglDisplay, &major, &minor)) {
        std::cerr << "Failed to initialize EGL" << std::endl;
        return false;
    }

    EGLint configAttribs[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_BLUE_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_RED_SIZE, 8,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_NONE
    };

    EGLConfig config;
    EGLint numConfigs;
    if (!eglChooseConfig(eglDisplay, configAttribs, &config, 1, &numConfigs)) {
        std::cerr << "Failed to choose EGL config" << std::endl;
        return false;
    }

    if (!eglBindAPI(EGL_OPENGL_API)) {
        std::cerr << "Failed to bind OpenGL API" << std::endl;
        return false;
    }

    EGLint contextAttribs[] = {
        EGL_CONTEXT_MAJOR_VERSION, 4,
        EGL_CONTEXT_MINOR_VERSION, 3,
        EGL_NONE
    };

    eglContext = eglCreateContext(eglDisplay, config, EGL_NO_CONTEXT, contextAttribs);
    if (eglContext == EGL_NO_CONTEXT) {
        std::cerr << "Failed to create EGL context" << std::endl;
        return false;
    }

    EGLint pbufferAttribs[] = {
        EGL_WIDTH, 1,
        EGL_HEIGHT, 1,
        EGL_NONE
    };

    eglSurface = eglCreatePbufferSurface(eglDisplay, config, pbufferAttribs);
    if (eglSurface == EGL_NO_SURFACE) {
        std::cerr << "Failed to create EGL surface" << std::endl;
        return false;
    }

    if (!eglMakeCurrent(eglDisplay, eglSurface, eglSurface, eglContext)) {
        std::cerr << "Failed to make context current" << std::endl;
        return false;
    }

    if (glewInit() != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW" << std::endl;
        return false;
    }

    // Compile Shader
    GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(shader, 1, &computeShaderSource, NULL);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cerr << "Shader Compilation Failed: " << infoLog << std::endl;
        return false;
    }

    computeProgram = glCreateProgram();
    glAttachShader(computeProgram, shader);
    glLinkProgram(computeProgram);
    
    glGetProgramiv(computeProgram, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(computeProgram, 512, NULL, infoLog);
        std::cerr << "Program Linking Failed: " << infoLog << std::endl;
        return false;
    }

    glDeleteShader(shader);

    // Create Buffers
    glGenBuffers(1, &ssboPix);
    glGenBuffers(1, &ssboOverlay);
    
    // Create Output Texture
    glGenTextures(1, &ssboOutput);
    glBindTexture(GL_TEXTURE_2D, ssboOutput);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glInitialized = true;
    return true;
}

bool gpuBlendAndPack(const RGBA* pix,
                     const RGBA* overlay,
                     unsigned char* buffer,
                     int width,
                     int height) {
    if (!glInitialized) {
        if (!initGL()) return false;
    }

    size_t dataSize = width * height * sizeof(RGBA);

    // Upload Data
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssboPix);
    glBufferData(GL_SHADER_STORAGE_BUFFER, dataSize, pix, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, ssboPix);

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, ssboOverlay);
    glBufferData(GL_SHADER_STORAGE_BUFFER, dataSize, overlay, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, ssboOverlay);

    // Setup Output Texture
    glBindTexture(GL_TEXTURE_2D, ssboOutput);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindImageTexture(2, ssboOutput, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);

    // Dispatch
    glUseProgram(computeProgram);
    glDispatchCompute((width + 15) / 16, (height + 15) / 16, 1);
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

    // Read Back
    // We read back RGBA and then pack to RGB on CPU? 
    // Or we can use a PBO to read back.
    // glGetTexImage returns RGBA.
    // The original code wants RGB (3 bytes).
    // We can read RGBA and drop alpha on CPU.
    // This is still faster than blending on CPU.
    
    std::vector<unsigned char> tempBuffer(width * height * 4);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, tempBuffer.data());

    // Pack to RGB
    // This part is still CPU, but it's just a copy/swizzle, much cheaper than the blend math + exp() (wait, exp is in drawing, blend is simple).
    // Actually, the blend function in canvas.cpp is:
    // out.r = (src.r * src.a + dest.r * (255 - src.a)) / 255;
    // It's simple math.
    // Is GPU transfer + overhead worth it?
    // For 1024x1024, maybe.
    // But the user ASKED for GPU acceleration.
    
    int pixelCount = width * height;
    for (int i = 0; i < pixelCount; ++i) {
        buffer[i * 3 + 0] = tempBuffer[i * 4 + 0];
        buffer[i * 3 + 1] = tempBuffer[i * 4 + 1];
        buffer[i * 3 + 2] = tempBuffer[i * 4 + 2];
    }

    checkError("End of Frame");
    return true;
}
