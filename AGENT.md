# Build Instructions

## Building the Project
- Use `build.ps1` to build the code
- This is a C project that uses SDL3 and related libraries
- The build script handles all compilation and linking

## Project Structure
- Main source files: `main.c`, `sdl_render.c`
- Header files: `clay.h`
- Build script: `build.ps1`
- Dependencies: SDL3, SDL3_image, SDL3_ttf, user32.lib, gdi32.lib

## Development Guidelines
- Always use the provided build script for compilation
- The project uses Windows-specific build tools and PowerShell
- Generated executables and debug files are tracked in git
