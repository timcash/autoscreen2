#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

// Pattern types
typedef enum {
    PATTERN_SOLID,
    PATTERN_CHECKERED
} PatternType;

// Configuration structure
typedef struct {
    int width;
    int height;
    int x;
    int y;
    PatternType pattern;
    BYTE color1_r, color1_g, color1_b;  // First color
    BYTE color2_r, color2_g, color2_b;  // Second color (for checkered)
    int interval;                       // Checker size in pixels
    int cycling_mode;                   // 1 if cycling through patterns, 0 otherwise
    int cycle_time_ms;                  // Time in milliseconds for each pattern
} Config;

// Function declarations
void PrintUsage(const char* programName);
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
void CreateSolidColorBitmap(int width, int height, BYTE r, BYTE g, BYTE b, BYTE** pixelData);
void CreateCheckeredBitmap(int width, int height, BYTE r1, BYTE g1, BYTE b1, 
                          BYTE r2, BYTE g2, BYTE b2, int interval, BYTE** pixelData);
void CreatePredefinedPattern(int width, int height, int patternIndex, BYTE** pixelData);
void DisplayImage(Config* config);
int ParseCommandLine(int argc, char* argv[], Config* config);

// Global variables
HWND g_hwnd = NULL;
BYTE* g_pixelData = NULL;
int g_imageWidth = 0;
int g_imageHeight = 0;
int g_shouldExit = 0;

int main(int argc, char* argv[]) {
    // Set DPI awareness to prevent scaling issues
    SetProcessDPIAware();
    
    printf("Image Tester - Display Images with Various Patterns\n");
    printf("==================================================\n\n");
    
    // Initialize configuration with defaults
    Config config = {0};
    config.pattern = PATTERN_SOLID;
    config.color1_r = 255;
    config.color1_g = 0;
    config.color1_b = 0;
    config.color2_r = 255;
    config.color2_g = 255;
    config.color2_b = 255;
    config.interval = 10;
    config.cycling_mode = 0;
    config.cycle_time_ms = 3000;  // Default 3 seconds
    
    // Parse command line arguments
    if (ParseCommandLine(argc, argv, &config) != 0) {
        PrintUsage(argv[0]);
        return 1;
    }
    
    // Validate configuration
    if (config.width <= 0 || config.height <= 0) {
        printf("Error: Width and height must be positive values\n");
        return 1;
    }
    
    if (config.x < 0 || config.y < 0) {
        printf("Error: X and Y coordinates must be non-negative\n");
        return 1;
    }
    
    if (config.interval <= 0) {
        printf("Error: Checker interval must be positive\n");
        return 1;
    }
    
    // Print configuration
    if (config.pattern == PATTERN_SOLID) {
        printf("Creating %dx%d solid color image with RGB(%d, %d, %d) at position (%d, %d)\n", 
               config.width, config.height, config.color1_r, config.color1_g, config.color1_b, 
               config.x, config.y);
    } else {
        printf("Creating %dx%d checkered image with %dpx intervals:\n", 
               config.width, config.height, config.interval);
        printf("  Color 1: RGB(%d, %d, %d)\n", config.color1_r, config.color1_g, config.color1_b);
        printf("  Color 2: RGB(%d, %d, %d)\n", config.color2_r, config.color2_g, config.color2_b);
        printf("  Position: (%d, %d)\n", config.x, config.y);
    }
    
    // Display the image
    DisplayImage(&config);
    
    // Cleanup
    if (g_pixelData) {
        free(g_pixelData);
    }
    
    return 0;
}

void PrintUsage(const char* programName) {
    printf("Image Tester - Display Images with Various Patterns\n");
    printf("==================================================\n");
    printf("Usage: %s [OPTIONS]\n", programName);
    printf("\n");
    printf("Required Options:\n");
    printf("  --width <pixels>     Width of the image in pixels\n");
    printf("  --height <pixels>    Height of the image in pixels\n");
    printf("  --x <pixels>         X coordinate of the top-left corner\n");
    printf("  --y <pixels>         Y coordinate of the top-left corner\n");
    printf("\n");
    printf("Pattern Options:\n");
    printf("  --solid              Create a solid color image (default)\n");
    printf("  --checkered          Create a checkered pattern\n");
    printf("  --cycle              Cycle through 4 predefined checkered patterns\n");
    printf("\n");
    printf("Color Options:\n");
    printf("  --color1 <r,g,b>     First color as RGB values (0-255) (default: 255,0,0)\n");
    printf("  --color2 <r,g,b>     Second color for checkered pattern (default: 255,255,255)\n");
    printf("\n");
    printf("Checkered Pattern Options:\n");
    printf("  --interval <pixels>  Size of each checker square in pixels (default: 10)\n");
    printf("\n");
    printf("Cycling Options:\n");
    printf("  --cycle-time <ms>    Time in milliseconds for each pattern (default: 3000)\n");
    printf("\n");
    printf("Examples:\n");
    printf("  # Solid red square\n");
    printf("  %s --width 100 --height 100 --x 100 --y 100 --solid --color1 255,0,0\n", programName);
    printf("\n");
    printf("  # Checkered pattern with 10px red/white squares\n");
    printf("  %s --width 200 --height 200 --x 50 --y 50 --checkered --color1 255,0,0 --color2 255,255,255 --interval 10\n", programName);
    printf("\n");
    printf("  # Cycle through 4 predefined patterns every 2 seconds\n");
    printf("  %s --width 300 --height 200 --x 0 --y 0 --cycle --cycle-time 2000\n", programName);
    printf("\n");
    printf("  # Checkered pattern with 20px blue/yellow squares\n");
    printf("  %s --width 300 --height 200 --x 0 --y 0 --checkered --color1 0,0,255 --color2 255,255,0 --interval 20\n", programName);
    printf("\n");
    printf("The program will display an image without any window decorations.\n");
    printf("Press Ctrl+C to close the image.\n");
    printf("\n");
    printf("Predefined patterns (when using --cycle):\n");
    printf("  1. Red/White checkered (20px squares)\n");
    printf("  2. Green/Black checkered (15px squares)\n");
    printf("  3. Blue/Yellow checkered (25px squares)\n");
    printf("  4. Magenta/Cyan checkered (10px squares)\n");
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            
            if (g_pixelData && g_imageWidth > 0 && g_imageHeight > 0) {
                // Create a bitmap from our pixel data
                BITMAPINFO bmi;
                ZeroMemory(&bmi, sizeof(BITMAPINFO));
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = g_imageWidth;
                bmi.bmiHeader.biHeight = -g_imageHeight; // Negative for top-down
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 24;
                bmi.bmiHeader.biCompression = BI_RGB;
                
                // Draw the bitmap
                SetDIBitsToDevice(hdc, 0, 0, g_imageWidth, g_imageHeight, 0, 0, 0, g_imageHeight, 
                                g_pixelData, &bmi, DIB_RGB_COLORS);
            }
            
            EndPaint(hwnd, &ps);
            return 0;
        }
        
        case WM_KEYDOWN:
            // Only respond to Ctrl+C (VK_CANCEL is Ctrl+Break, but we'll use Ctrl+C detection)
            if (wParam == 'C' && (GetKeyState(VK_CONTROL) & 0x8000)) {
                g_shouldExit = 1;
                PostQuitMessage(0);
            }
            return 0;
            
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int ParseCommandLine(int argc, char* argv[], Config* config) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--width") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --width requires a value\n");
                return -1;
            }
            config->width = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--height") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --height requires a value\n");
                return -1;
            }
            config->height = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--x") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --x requires a value\n");
                return -1;
            }
            config->x = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--y") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --y requires a value\n");
                return -1;
            }
            config->y = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--solid") == 0) {
            config->pattern = PATTERN_SOLID;
        }
        else if (strcmp(argv[i], "--checkered") == 0) {
            config->pattern = PATTERN_CHECKERED;
        }
        else if (strcmp(argv[i], "--color1") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --color1 requires RGB values (r,g,b)\n");
                return -1;
            }
            char* colorStr = argv[++i];
            if (sscanf(colorStr, "%hhu,%hhu,%hhu", &config->color1_r, &config->color1_g, &config->color1_b) != 3) {
                printf("Error: Invalid color format for --color1. Use r,g,b (e.g., 255,0,0)\n");
                return -1;
            }
        }
        else if (strcmp(argv[i], "--color2") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --color2 requires RGB values (r,g,b)\n");
                return -1;
            }
            char* colorStr = argv[++i];
            if (sscanf(colorStr, "%hhu,%hhu,%hhu", &config->color2_r, &config->color2_g, &config->color2_b) != 3) {
                printf("Error: Invalid color format for --color2. Use r,g,b (e.g., 255,255,255)\n");
                return -1;
            }
        }
        else if (strcmp(argv[i], "--interval") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --interval requires a value\n");
                return -1;
            }
            config->interval = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--cycle") == 0) {
            config->cycling_mode = 1;
        }
        else if (strcmp(argv[i], "--cycle-time") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --cycle-time requires a value (milliseconds)\n");
                return -1;
            }
            config->cycle_time_ms = atoi(argv[++i]);
            if (config->cycle_time_ms <= 0) {
                printf("Error: Cycle time must be positive\n");
                return -1;
            }
        }
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            return -1; // Will trigger usage display
        }
        else {
            printf("Error: Unknown option '%s'\n", argv[i]);
            return -1;
        }
    }
    
    // Check required parameters
    if (config->width <= 0 || config->height <= 0) {
        printf("Error: --width and --height are required\n");
        return -1;
    }
    
    return 0;
}

void CreateSolidColorBitmap(int width, int height, BYTE r, BYTE g, BYTE b, BYTE** pixelData) {
    // Calculate row size (padded to 4-byte boundary)
    int bytesPerRow = ((width * 3 + 3) / 4) * 4;
    int totalBytes = bytesPerRow * height;
    
    // Allocate memory for pixel data
    *pixelData = (BYTE*)malloc(totalBytes);
    if (!*pixelData) {
        printf("Error: Failed to allocate memory for image data\n");
        return;
    }
    
    // Fill with solid color (BGR format for Windows)
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int offset = y * bytesPerRow + x * 3;
            (*pixelData)[offset] = b;     // Blue
            (*pixelData)[offset + 1] = g; // Green
            (*pixelData)[offset + 2] = r; // Red
        }
    }
}

void CreateCheckeredBitmap(int width, int height, BYTE r1, BYTE g1, BYTE b1, 
                          BYTE r2, BYTE g2, BYTE b2, int interval, BYTE** pixelData) {
    // Calculate row size (padded to 4-byte boundary)
    int bytesPerRow = ((width * 3 + 3) / 4) * 4;
    int totalBytes = bytesPerRow * height;
    
    // Allocate memory for pixel data
    *pixelData = (BYTE*)malloc(totalBytes);
    if (!*pixelData) {
        printf("Error: Failed to allocate memory for image data\n");
        return;
    }
    
    // Fill with checkered pattern (BGR format for Windows)
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int offset = y * bytesPerRow + x * 3;
            
            // Determine which color to use based on checker position
            int checkerX = x / interval;
            int checkerY = y / interval;
            int useColor1 = (checkerX + checkerY) % 2 == 0;
            
            if (useColor1) {
                (*pixelData)[offset] = b1;     // Blue
                (*pixelData)[offset + 1] = g1; // Green
                (*pixelData)[offset + 2] = r1; // Red
            } else {
                (*pixelData)[offset] = b2;     // Blue
                (*pixelData)[offset + 1] = g2; // Green
                (*pixelData)[offset + 2] = r2; // Red
            }
        }
    }
}

void CreatePredefinedPattern(int width, int height, int patternIndex, BYTE** pixelData) {
    // Calculate row size (padded to 4-byte boundary)
    int bytesPerRow = ((width * 3 + 3) / 4) * 4;
    int totalBytes = bytesPerRow * height;
    
    // Allocate memory for pixel data
    *pixelData = (BYTE*)malloc(totalBytes);
    if (!*pixelData) {
        printf("Error: Failed to allocate memory for image data\n");
        return;
    }
    
    // Define 4 predefined patterns
    struct {
        BYTE r1, g1, b1;  // Color 1
        BYTE r2, g2, b2;  // Color 2
        int interval;     // Checker size
    } patterns[4] = {
        {255, 0, 0,   255, 255, 255, 20},  // Red/White, 20px
        {0, 255, 0,   0, 0, 0, 15},        // Green/Black, 15px
        {0, 0, 255,   255, 255, 0, 25},    // Blue/Yellow, 25px
        {255, 0, 255, 0, 255, 255, 10}     // Magenta/Cyan, 10px
    };
    
    if (patternIndex < 0 || patternIndex >= 4) {
        patternIndex = 0;  // Default to first pattern
    }
    
    BYTE r1 = patterns[patternIndex].r1;
    BYTE g1 = patterns[patternIndex].g1;
    BYTE b1 = patterns[patternIndex].b1;
    BYTE r2 = patterns[patternIndex].r2;
    BYTE g2 = patterns[patternIndex].g2;
    BYTE b2 = patterns[patternIndex].b2;
    int interval = patterns[patternIndex].interval;
    
    // Fill with checkered pattern (BGR format for Windows)
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int offset = y * bytesPerRow + x * 3;
            
            // Determine which color to use based on checker position
            int checkerX = x / interval;
            int checkerY = y / interval;
            int useColor1 = (checkerX + checkerY) % 2 == 0;
            
            if (useColor1) {
                (*pixelData)[offset] = b1;     // Blue
                (*pixelData)[offset + 1] = g1; // Green
                (*pixelData)[offset + 2] = r1; // Red
            } else {
                (*pixelData)[offset] = b2;     // Blue
                (*pixelData)[offset + 1] = g2; // Green
                (*pixelData)[offset + 2] = r2; // Red
            }
        }
    }
}

void DisplayImage(Config* config) {
    g_imageWidth = config->width;
    g_imageHeight = config->height;
    
    // Register window class
    WNDCLASSEX wc = {0};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "ImageTesterWindow";
    
    if (!RegisterClassEx(&wc)) {
        printf("Error: Failed to register window class\n");
        return;
    }
    
    // Create window without decorations (WS_POPUP style)
    g_hwnd = CreateWindowEx(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,  // Always on top, no taskbar entry
        "ImageTesterWindow",
        "Image Tester",
        WS_POPUP,                          // No window decorations
        config->x, config->y, config->width, config->height,
        NULL, NULL, GetModuleHandle(NULL), NULL
    );
    
    if (!g_hwnd) {
        printf("Error: Failed to create window\n");
        return;
    }
    
    // Ensure the window is exactly the size we want
    SetWindowPos(g_hwnd, HWND_TOPMOST, config->x, config->y, config->width, config->height, SWP_NOZORDER | SWP_NOACTIVATE);
    
    // Show the window
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    
    if (config->cycling_mode) {
        printf("Cycling through 4 predefined patterns every %dms. Press Ctrl+C to exit.\n", config->cycle_time_ms);
        
        int currentPattern = 0;
        DWORD lastUpdate = GetTickCount();
        
        // Message loop with cycling
        MSG msg;
        while (!g_shouldExit) {
            // Check for messages
            while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
                if (g_shouldExit) break;
            }
            
            // Check if it's time to cycle to next pattern
            DWORD currentTime = GetTickCount();
            if (currentTime - lastUpdate >= config->cycle_time_ms) {
                // Free previous pixel data
                if (g_pixelData) {
                    free(g_pixelData);
                    g_pixelData = NULL;
                }
                
                // Create next pattern
                CreatePredefinedPattern(config->width, config->height, currentPattern, &g_pixelData);
                if (g_pixelData) {
                    // Force window redraw
                    InvalidateRect(g_hwnd, NULL, TRUE);
                    UpdateWindow(g_hwnd);
                    
                    printf("Switched to pattern %d\n", currentPattern + 1);
                }
                
                // Move to next pattern
                currentPattern = (currentPattern + 1) % 4;
                lastUpdate = currentTime;
            }
            
            // Small sleep to prevent 100% CPU usage
            Sleep(10);
        }
    } else {
        // Static mode - create the appropriate bitmap based on pattern type
        if (config->pattern == PATTERN_SOLID) {
            CreateSolidColorBitmap(config->width, config->height, 
                                  config->color1_r, config->color1_g, config->color1_b, &g_pixelData);
        } else {
            CreateCheckeredBitmap(config->width, config->height,
                                 config->color1_r, config->color1_g, config->color1_b,
                                 config->color2_r, config->color2_g, config->color2_b,
                                 config->interval, &g_pixelData);
        }
        
        if (!g_pixelData) {
            DestroyWindow(g_hwnd);
            UnregisterClass("ImageTesterWindow", GetModuleHandle(NULL));
            return;
        }
        
        printf("Image displayed. Press Ctrl+C to close.\n");
        
        // Message loop for static mode
        MSG msg;
        while (GetMessage(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (g_shouldExit) break;
        }
    }
    
    // Cleanup
    if (g_pixelData) {
        free(g_pixelData);
        g_pixelData = NULL;
    }
    DestroyWindow(g_hwnd);
    UnregisterClass("ImageTesterWindow", GetModuleHandle(NULL));
}
