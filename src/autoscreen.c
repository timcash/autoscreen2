#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

// Constants
#define MAX_IMAGES 100
#define MAX_FILENAME 256
#define DIFFERENCE_THRESHOLD 100
#define CAPTURE_INTERVAL 1000  // 1 second in milliseconds

// Data structures
typedef struct {
    char filename[MAX_FILENAME];
    BYTE* pixelData;
    int width;
    int height;
    char keyCommand;
} ImageData;

// create a fucntion that returns a key based on the passed in filename
char GetKeyCommand(const char* filename) {
    if (strcmp(filename, "charge.bmp") == 0) return '1';
    if (strcmp(filename, "attack.bmp") == 0) return '2';
    if (strcmp(filename, "defend.bmp") == 0) return '3';
    if (strcmp(filename, "heal.bmp") == 0) return '4';
    if (strcmp(filename, "special.bmp") == 0) return '5';
    return '0';
}

// Global variables
ImageData loadedImages[MAX_IMAGES];
int imageCount = 0;
HHOOK hMouseHook;
int captureX, captureY, captureWidth, captureHeight;
BOOL isRunning = TRUE;
char mostRecentKeyCommand = '0';

// GDI objects for screen capture optimization
HDC hScreenDC = NULL;
HDC hMemoryDC = NULL;
HBITMAP hBitmap = NULL;
HBITMAP hOldBitmap = NULL;

// Function declarations
void PrintUsage(const char* programName);
void CreateCaptureFolder();
void GetTimestamp(char* buffer, size_t size);
void LogToNotes(const char* message);
int LoadAllImages();
void FreeAllImages();
int ReadBitmapFile(const char* filename, BYTE** pixelData, int* width, int* height);
int CompareBitmaps(BYTE* pixels1, BYTE* pixels2, int width, int height);
void InitializeGDIObjects();
void CleanupGDIObjects();
void CaptureScreenSection(int x, int y, int width, int height, BYTE** pixelData, int* capturedWidth, int* capturedHeight);
void SavePixelDataToFile(BYTE* pixelData, int width, int height, const char* filename);
void SendKeyCommand(char key);
LRESULT CALLBACK MouseProc(int nCode, WPARAM wParam, LPARAM lParam);
void SetupKeyMappings();
int FindMatchingImage(BYTE* currentPixels, int width, int height);
void MainLoop();

int main(int argc, char* argv[]) {
    printf("Autoscreen - Automated Screen Capture and Key Mapping\n");
    printf("====================================================\n\n");
    
    // Check command line arguments
    if (argc != 5) {
        PrintUsage(argv[0]);
        return 1;
    }
    
    // Parse command line arguments
    captureX = atoi(argv[1]);
    captureY = atoi(argv[2]);
    captureWidth = atoi(argv[3]);
    captureHeight = atoi(argv[4]);
    
    // Validate arguments
    if (captureWidth <= 0 || captureHeight <= 0) {
        printf("Error: Width and height must be positive values\n");
        return 1;
    }
    
    if (captureX < 0 || captureY < 0) {
        printf("Error: X and Y coordinates must be non-negative\n");
        return 1;
    }
    
    printf("Capture region: x=%d, y=%d, width=%d, height=%d\n", 
           captureX, captureY, captureWidth, captureHeight);
    
    // Create capture folder
    CreateCaptureFolder();
    
    // Load all existing images
    printf("Loading existing images...\n");
    if (!LoadAllImages()) {
        printf("Warning: No images loaded or error loading images\n");
    } else {
        printf("Loaded %d images\n", imageCount);
    }
    
    // Initialize GDI objects for screen capture
    printf("Initializing GDI objects...\n");
    InitializeGDIObjects();
    
    // Setup mouse wheel hook
    printf("Setting up mouse wheel hook...\n");
    hMouseHook = SetWindowsHookEx(WH_MOUSE_LL, MouseProc, GetModuleHandle(NULL), 0);
    
    if (hMouseHook == NULL) {
        printf("Failed to set mouse hook\n");
        CleanupGDIObjects();
        return 1;
    }
    
    printf("Autoscreen started. Press Ctrl+C to exit.\n");
    printf("Mouse wheel scroll will trigger key commands for matching images.\n\n");
    
    // Start main loop
    MainLoop();
    
    // Cleanup
    UnhookWindowsHookEx(hMouseHook);
    CleanupGDIObjects();
    FreeAllImages();
    
    printf("Autoscreen stopped.\n");
    return 0;
}

void PrintUsage(const char* programName) {
    printf("Autoscreen - Automated Screen Capture and Key Mapping\n");
    printf("====================================================\n");
    printf("Usage: %s <x> <y> <width> <height>\n", programName);
    printf("\n");
    printf("Arguments:\n");
    printf("  x       - X coordinate of the top-left corner\n");
    printf("  y       - Y coordinate of the top-left corner\n");
    printf("  width   - Width of the capture region\n");
    printf("  height  - Height of the capture region\n");
    printf("\n");
    printf("Example:\n");
    printf("  %s 100 100 800 600\n", programName);
    printf("  %s 0 0 1920 1080\n", programName);
    printf("\n");
    printf("The program will:\n");
    printf("1. Capture the specified screen region every 1 second\n");
    printf("2. Compare with existing images in the capture folder\n");
    printf("3. Save new images (difference > %d) to capture folder\n", DIFFERENCE_THRESHOLD);
    printf("4. Send key commands when mouse wheel is scrolled and image matches\n");
}

void CreateCaptureFolder() {
    CreateDirectoryA("capture", NULL);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        printf("Capture folder already exists\n");
    } else {
        printf("Created capture folder\n");
    }
}

void GetTimestamp(char* buffer, size_t size) {
    time_t now = time(NULL);
    struct tm* timeinfo = localtime(&now);
    strftime(buffer, size, "%Y%m%d_%H%M%S", timeinfo);
}

void LogToNotes(const char* message) {
    FILE* notesFile = fopen("notes.md", "a");
    if (notesFile) {
        char timestamp[64];
        GetTimestamp(timestamp, sizeof(timestamp));
        fprintf(notesFile, "[%s] %s\n", timestamp, message);
        fclose(notesFile);
    }
}

int LoadAllImages() {
    WIN32_FIND_DATAA findData;
    HANDLE hFind = FindFirstFileA("capture\\*.bmp", &findData);
    
    if (hFind == INVALID_HANDLE_VALUE) {
        printf("No BMP files found in capture directory\n");
        return 0;
    }
    
    imageCount = 0;
    do {
        if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && 
            imageCount < MAX_IMAGES) {
            
            char fullPath[MAX_FILENAME];
            sprintf(fullPath, "capture/%s", findData.cFileName);
            
            strcpy_s(loadedImages[imageCount].filename, sizeof(loadedImages[imageCount].filename), findData.cFileName);
            
            if (ReadBitmapFile(fullPath, &loadedImages[imageCount].pixelData,
                              &loadedImages[imageCount].width, 
                              &loadedImages[imageCount].height)) {
                
                // Set keyCommand to the mapped key command
                loadedImages[imageCount].keyCommand = GetKeyCommand(findData.cFileName);
                
                printf("Loaded: %s (%dx%d) -> Key: %c\n", 
                       findData.cFileName, 
                       loadedImages[imageCount].width,
                       loadedImages[imageCount].height,
                       loadedImages[imageCount].keyCommand ? loadedImages[imageCount].keyCommand : '?');
                
                imageCount++;
            } else {
                printf("Failed to load: %s\n", findData.cFileName);
            }
        }
    } while (FindNextFileA(hFind, &findData) && imageCount < MAX_IMAGES);
    
    FindClose(hFind);
    return imageCount;
}

void FreeAllImages() {
    for (int i = 0; i < imageCount; i++) {
        if (loadedImages[i].pixelData) {
            free(loadedImages[i].pixelData);
            loadedImages[i].pixelData = NULL;
        }
    }
    imageCount = 0;
}

int ReadBitmapFile(const char* filename, BYTE** pixelData, int* width, int* height) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        return 0;
    }
    
    // Read BMP file header
    BITMAPFILEHEADER fileHeader;
    if (fread(&fileHeader, sizeof(BITMAPFILEHEADER), 1, file) != 1) {
        fclose(file);
        return 0;
    }
    
    // Check if it's a valid BMP file
    if (fileHeader.bfType != 0x4D42) { // 'BM'
        fclose(file);
        return 0;
    }
    
    // Read BMP info header
    BITMAPINFOHEADER infoHeader;
    if (fread(&infoHeader, sizeof(BITMAPINFOHEADER), 1, file) != 1) {
        fclose(file);
        return 0;
    }
    
    // Check if it's a 24-bit bitmap
    if (infoHeader.biBitCount != 24) {
        fclose(file);
        return 0;
    }
    
    *width = infoHeader.biWidth;
    *height = abs(infoHeader.biHeight);
    
    // Calculate row size (padded to 4-byte boundary)
    int bytesPerRow = ((*width * 3 + 3) / 4) * 4;
    int totalBytes = bytesPerRow * *height;
    
    // Allocate memory for pixel data
    *pixelData = (BYTE*)malloc(totalBytes);
    if (!*pixelData) {
        fclose(file);
        return 0;
    }
    
    // Seek to pixel data
    fseek(file, fileHeader.bfOffBits, SEEK_SET);
    
    // Read pixel data
    if (fread(*pixelData, 1, totalBytes, file) != totalBytes) {
        free(*pixelData);
        *pixelData = NULL;
        fclose(file);
        return 0;
    }
    
    fclose(file);
    return 1;
}

int CompareBitmaps(BYTE* pixels1, BYTE* pixels2, int width, int height) {
    int bytesPerRow = ((width * 3 + 3) / 4) * 4;
    int totalDifference = 0;
    
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int offset = y * bytesPerRow + x * 3;
            
            // Compare RGB values
            int diffR = abs(pixels1[offset + 2] - pixels2[offset + 2]);     // Red
            int diffG = abs(pixels1[offset + 1] - pixels2[offset + 1]);     // Green
            int diffB = abs(pixels1[offset] - pixels2[offset]);             // Blue
            
            totalDifference += diffR + diffG + diffB;
        }
    }
    
    return totalDifference;
}

void InitializeGDIObjects() {
    // Get screen DC
    hScreenDC = GetDC(NULL);
    if (!hScreenDC) {
        printf("Failed to get screen DC\n");
        return;
    }
    
    // Create memory DC
    hMemoryDC = CreateCompatibleDC(hScreenDC);
    if (!hMemoryDC) {
        printf("Failed to create memory DC\n");
        ReleaseDC(NULL, hScreenDC);
        hScreenDC = NULL;
        return;
    }
    
    // Create bitmap (will be resized in CaptureScreenSection if needed)
    hBitmap = CreateCompatibleBitmap(hScreenDC, captureWidth, captureHeight);
    if (!hBitmap) {
        printf("Failed to create bitmap\n");
        DeleteDC(hMemoryDC);
        ReleaseDC(NULL, hScreenDC);
        hMemoryDC = NULL;
        hScreenDC = NULL;
        return;
    }
    
    // Select bitmap into memory DC
    hOldBitmap = (HBITMAP)SelectObject(hMemoryDC, hBitmap);
    
    printf("GDI objects initialized successfully\n");
}

void CleanupGDIObjects() {
    if (hOldBitmap && hMemoryDC) {
        SelectObject(hMemoryDC, hOldBitmap);
        hOldBitmap = NULL;
    }
    
    if (hBitmap) {
        DeleteObject(hBitmap);
        hBitmap = NULL;
    }
    
    if (hMemoryDC) {
        DeleteDC(hMemoryDC);
        hMemoryDC = NULL;
    }
    
    if (hScreenDC) {
        ReleaseDC(NULL, hScreenDC);
        hScreenDC = NULL;
    }
    
    printf("GDI objects cleaned up\n");
}

void CaptureScreenSection(int x, int y, int width, int height, BYTE** pixelData, int* capturedWidth, int* capturedHeight) {
    // Check if GDI objects are initialized
    if (!hScreenDC || !hMemoryDC || !hBitmap) {
        printf("Error: GDI objects not initialized\n");
        *pixelData = NULL;
        *capturedWidth = 0;
        *capturedHeight = 0;
        return;
    }
    
    // Check if we need to recreate the bitmap for different dimensions
    static int lastWidth = 0, lastHeight = 0;
    if (width != lastWidth || height != lastHeight) {
        // Deselect current bitmap
        if (hOldBitmap) {
            SelectObject(hMemoryDC, hOldBitmap);
        }
        
        // Delete old bitmap
        if (hBitmap) {
            DeleteObject(hBitmap);
        }
        
        // Create new bitmap with correct dimensions
        hBitmap = CreateCompatibleBitmap(hScreenDC, width, height);
        if (!hBitmap) {
            printf("Failed to create bitmap for dimensions %dx%d\n", width, height);
            *pixelData = NULL;
            *capturedWidth = 0;
            *capturedHeight = 0;
            return;
        }
        
        // Select new bitmap into memory DC
        hOldBitmap = (HBITMAP)SelectObject(hMemoryDC, hBitmap);
        
        lastWidth = width;
        lastHeight = height;
    }
    
    // Copy screen section to memory DC
    BitBlt(hMemoryDC, 0, 0, width, height, hScreenDC, x, y, SRCCOPY);
    
    // Get bitmap info - use negative height for top-down format
    BITMAPINFOHEADER bi;
    ZeroMemory(&bi, sizeof(BITMAPINFOHEADER));
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = width;
    bi.biHeight = -height;  // Negative height means top-down (Windows format)
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;
    
    // Allocate memory for bitmap data
    int bytesPerRow = ((width * 3 + 3) / 4) * 4; // Align to 4-byte boundary
    int totalBytes = bytesPerRow * height;
    *pixelData = (BYTE*)malloc(totalBytes);
    
    if (*pixelData) {
        // Get bitmap data from source (top-down order from GDI)
        GetDIBits(hMemoryDC, hBitmap, 0, height, *pixelData, (BITMAPINFO*)&bi, DIB_RGB_COLORS);
        *capturedWidth = width;
        *capturedHeight = height;
    } else {
        *pixelData = NULL;
        *capturedWidth = 0;
        *capturedHeight = 0;
    }
}

void SavePixelDataToFile(BYTE* pixelData, int width, int height, const char* filename) {
    if (!pixelData) return;
    
    // Get bitmap info - use negative height for top-down format
    BITMAPINFOHEADER bi;
    ZeroMemory(&bi, sizeof(BITMAPINFOHEADER));
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = width;
    bi.biHeight = -height;  // Negative height means top-down (Windows format)
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;
    
    // Calculate total bytes
    int bytesPerRow = ((width * 3 + 3) / 4) * 4; // Align to 4-byte boundary
    int totalBytes = bytesPerRow * height;
    
    // Create BMP file
    FILE* file = fopen(filename, "wb");
    if (file) {
        // BMP header
        BITMAPFILEHEADER bfh;
        ZeroMemory(&bfh, sizeof(BITMAPFILEHEADER));
        bfh.bfType = 0x4D42; // 'BM'
        bfh.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + totalBytes;
        bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
        
        // Write headers
        fwrite(&bfh, sizeof(BITMAPFILEHEADER), 1, file);
        fwrite(&bi, sizeof(BITMAPINFOHEADER), 1, file);
        
        // Write the pixel data directly - no flipping needed with negative height
        fwrite(pixelData, 1, totalBytes, file);
        
        fclose(file);
    }
}

void SendKeyCommand(char key) {
    if (key == 0) return;
    
    INPUT input = {0};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = key;
    
    // Key down
    SendInput(1, &input, sizeof(INPUT));
    
    // Key up
    input.ki.dwFlags |= KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
    
    printf("Sent key command: %c\n", key);
}

LRESULT CALLBACK MouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0) {
        if (wParam == WM_MOUSEWHEEL) {
            MSLLHOOKSTRUCT* pMouseStruct = (MSLLHOOKSTRUCT*)lParam;
            short wheelDelta = HIWORD(pMouseStruct->mouseData);
            
            if (wheelDelta != 0) {
                SendKeyCommand(mostRecentKeyCommand);
                printf("Mouse wheel scrolled: %s\n", wheelDelta > 0 ? "UP" : "DOWN");
            }
        }
    }
    
    return CallNextHookEx(hMouseHook, nCode, wParam, lParam);
}

int FindMatchingImage(BYTE* currentPixels, int width, int height) {
    for (int i = 0; i < imageCount; i++) {
        if (loadedImages[i].width == width && loadedImages[i].height == height) {
            int difference = CompareBitmaps(currentPixels, loadedImages[i].pixelData, width, height);
            if (difference <= DIFFERENCE_THRESHOLD) {
                printf("Match found: %s (difference: %d) key command: %c\n", loadedImages[i].filename, difference, loadedImages[i].keyCommand);
                return i;
            }
        }
    }
    return -1;
}

void MainLoop() {
    BYTE* currentPixels = NULL;
    int currentWidth, currentHeight;
    DWORD lastCaptureTime = 0;
    
    while (isRunning) {
        MSG msg;
        
        // Process Windows messages (required for mouse hook to work)
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                isRunning = FALSE;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        
        // Check if it's time for the next capture
        DWORD currentTime = GetTickCount();
        if (currentTime - lastCaptureTime >= CAPTURE_INTERVAL) {
            // Capture current screen to memory
            CaptureScreenSection(captureX, captureY, captureWidth, captureHeight, &currentPixels, &currentWidth, &currentHeight);
            
            if (currentPixels) {
                // Find matching image
                int matchIndex = FindMatchingImage(currentPixels, currentWidth, currentHeight);
                
                if (matchIndex >= 0) {
                    // Image matches - check if mouse wheel was scrolled
                    mostRecentKeyCommand = loadedImages[matchIndex].keyCommand;
                } else {
                    // No match found - this is a new image, save it
                    char timestamp[64];
                    GetTimestamp(timestamp, sizeof(timestamp));
                    char newFilename[MAX_FILENAME];
                    sprintf(newFilename, "capture/capture_%s.bmp", timestamp);
                    
                    SavePixelDataToFile(currentPixels, currentWidth, currentHeight, newFilename);
                    printf("New image saved: %s\n", newFilename);
                    
                    // Reload images to include the new one
                    FreeAllImages();
                    LoadAllImages();
                }
                
                free(currentPixels);
                currentPixels = NULL;
            } else {
                printf("Failed to capture screen\n");
            }
            
            lastCaptureTime = currentTime;
        }
        
        // Small sleep to prevent excessive CPU usage
        Sleep(10);
    }
}
