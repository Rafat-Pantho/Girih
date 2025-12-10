#ifndef GIRIH_GPU_RENDERER_HPP
#define GIRIH_GPU_RENDERER_HPP

#include "color.hpp"

// Attempts to blend the permanent and overlay buffers on the GPU and pack the
// result into the provided RGB buffer. Returns true when the GPU path
// successfully completes so callers can fall back to the CPU path otherwise.
bool gpuBlendAndPack(const RGBA* pix,
                     const RGBA* overlay,
                     unsigned char* buffer,
                     int width,
                     int height);

#endif  // GIRIH_GPU_RENDERER_HPP
