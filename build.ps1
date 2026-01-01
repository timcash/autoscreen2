# AutoScreen Build Script for Windows PowerShell
# This script compiles the AutoScreen application using zig cc

param(
    [string]$Target = "demo"
)

Write-Host "Building AutoScreen Application..." -ForegroundColor Green

# Check if zig is available
try {
    $zigVersion = zig version
    Write-Host "Using Zig version: $zigVersion" -ForegroundColor Cyan
} catch {
    Write-Host "Error: zig is not installed or not in PATH" -ForegroundColor Red
    Write-Host "Please install Zig from https://ziglang.org/download/" -ForegroundColor Yellow
    exit 1
}

# Create bin directory if it doesn't exist
if (!(Test-Path "bin")) {
    New-Item -ItemType Directory -Path "bin" | Out-Null
    Write-Host "Created bin directory" -ForegroundColor Cyan
}

# Compile based on target
if ($Target -eq "test") {
    Write-Host "Compiling clay_sdl_img_test.c with zig cc..." -ForegroundColor Yellow
    zig cc src/clay_sdl_img_test.c src/sdl_render.c -I./SDL3/include -I./SDL3_ttf/include -I./SDL3_image/include ./SDL3/lib/libSDL3.dll.a ./SDL3/lib/libSDL3_ttf.dll.a ./SDL3/lib/libSDL3_image.dll.a -lgdi32 -luser32 -o bin/clay_img_test.exe
    $exeName = "bin/clay_img_test.exe"
} elseif ($Target -eq "image_tester") {
    Write-Host "Compiling image_tester.c with zig cc..." -ForegroundColor Yellow
    zig cc src/image_tester.c -lgdi32 -luser32 -o bin/image_tester.exe
    $exeName = "bin/image_tester.exe"
} else {
    Write-Host "Compiling main.c, state.c, io.c and sdl_render.c with zig cc..." -ForegroundColor Yellow
    zig cc src/main.c src/state.c src/io.c src/sdl_render.c -I./SDL3/include -I./SDL3_ttf/include -I./SDL3_image/include ./SDL3/lib/libSDL3.dll.a ./SDL3/lib/libSDL3_ttf.dll.a ./SDL3/lib/libSDL3_image.dll.a -lgdi32 -luser32 -o bin/autoscreen.exe
    $exeName = "bin/autoscreen.exe"
}

if ($LASTEXITCODE -eq 0) {
    Write-Host "Compilation successful!" -ForegroundColor Green
    Write-Host "Executable created: $exeName" -ForegroundColor Cyan
    
    # Copy DLLs to bin directory for the executable to find them (only for SDL-based targets)
    if ($Target -ne "image_tester") {
        Write-Host "Copying DLLs to bin directory..." -ForegroundColor Yellow
        Copy-Item "lib\*.dll" -Destination "bin" -Force
        Write-Host "DLLs copied successfully!" -ForegroundColor Green
    }
    
    # Run the application
    Write-Host "Running the application..." -ForegroundColor Yellow
    Write-Host "----------------------------------------" -ForegroundColor Gray
    
    if ($Target -eq "test") {
        .\bin\clay_img_test.exe
    } elseif ($Target -eq "image_tester") {
        .\bin\image_tester.exe
    } else {
        .\bin\autoscreen.exe
    }
    Write-Host "----------------------------------------" -ForegroundColor Gray
    Write-Host "Application completed successfully!" -ForegroundColor Green
    
} else {
    Write-Host "Compilation failed!" -ForegroundColor Red
    exit 1
}
