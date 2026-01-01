# AutoScreen

AutoScreen is a screen monitoring and automation tool built with C, SDL3, and the Clay UI framework.

## Project Structure

- `src/`: Core application source code.
- `SDL3/`, `SDL3_ttf/`, `SDL3_image/`: Development libraries and headers.
- `lib/`: Shared libraries (.dll) required for execution.
- `bin/`: Output directory for compiled executables.

## Prerequisites

- **OS**: Windows (The build script uses PowerShell and targets Windows APIs).
- **Compiler**: [Zig](https://ziglang.org/download/) (The project uses `zig cc` for compilation).

## Installation & Dependencies

1. **Install Zig**: Ensure `zig` is in your system PATH.
2. **Clone the Repository**:
   ```powershell
   git clone <repository-url>
   cd autoscreen2
   ```
3. **Libraries**: The project includes the necessary SDL3 development libraries in the repository.

## Building

The project uses a PowerShell build script (`build.ps1`) to compile the application with `zig cc`.

To build the default application:
```powershell
./build.ps1
```

### Build Targets

You can specify a target using the `-Target` parameter:

- **demo** (Default): Builds the main AutoScreen application (`bin/autoscreen.exe`).
  ```powershell
  ./build.ps1 -Target demo
  ```
- **test**: Builds the Clay SDL image test utility (`bin/clay_img_test.exe`).
  ```powershell
  ./build.ps1 -Target test
  ```
- **image_tester**: Builds a standalone image tester utility (`bin/image_tester.exe`).
  ```powershell
  ./build.ps1 -Target image_tester
  ```

## Running

After a successful build, the executables are located in the `bin/` directory. The build script automatically copies necessary DLLs and runs the application after compilation.

### Command Line Arguments for `autoscreen.exe`

- `--folder <name>`, `-f <name>`: Specify a custom capture folder name (default: `capture`).
- `--profile <path>`, `-p <path>`: Specify the profile folder to load.
- `--help`, `-h`: Show usage information.

Example:
```powershell
.\bin\autoscreen.exe --profile my_game_profile
```

## Internal Dependencies
- [Clay](https://github.com/nicbarker/clay): A high-performance, layout-centric UI library for C.
- [SDL3](https://www.libsdl.org/): For window management, rendering, and input.
- [SDL3_ttf](https://github.com/libsdl-org/SDL_ttf): For font rendering.
- [SDL3_image](https://github.com/libsdl-org/SDL_image): For image loading.
