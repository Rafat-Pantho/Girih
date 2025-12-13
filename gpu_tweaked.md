# GPU Acceleration for Girih

This project now supports GPU acceleration for rendering frames using OpenGL Compute Shaders. This allows for significantly faster rendering times compared to the CPU-only implementation.

## Prerequisites

- OpenGL 4.3 or higher
- GLEW
- EGL

## How it works

The rendering pipeline offloads the pixel blending and packing stage to the GPU. The CPU still handles the geometry calculations and drawing to the internal buffers, but the final composition and format conversion are done in parallel on the GPU.

## Switching between GPU and CPU

By default, the application will attempt to use the GPU. If GPU initialization fails, it will automatically fall back to the CPU.

### Running with GPU (Default)

Simply run the executable:

```bash
./build/Girih
```

You will see `[GPU]` in the standard output for each frame that was successfully processed by the GPU.

### Forcing CPU Rendering

If you wish to disable GPU acceleration and force the application to use the CPU (for benchmarking or debugging purposes), set the `GIRIH_FORCE_CPU` environment variable to any value.

```bash
GIRIH_FORCE_CPU=1 ./build/Girih
```

## Troubleshooting

If you do not see `[GPU]` in the output:
1. Ensure you have the latest graphics drivers installed.
2. Check the console output for any OpenGL or EGL error messages.
3. Verify that your hardware supports OpenGL 4.3+.
