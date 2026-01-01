#include "io.h"
#include "state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>

#ifdef _WIN32
#include <windows.h>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")
#endif

// Global hook variables
bool hooksInitialized = false;  // Track if hooks are enabled
HHOOK mouseHook = NULL;  // Windows mouse hook handle
HHOOK keyboardHook = NULL;  // Windows keyboard hook handle
HANDLE hookThread = NULL;  // Thread handle for hook processing
bool hookThreadRunning = false;  // Flag to control hook thread

// Convert character to virtual key code
UINT CharToVirtualKey(char key) {
    // Handle lowercase letters (VK_A = 0x41)
    if (key >= 'a' && key <= 'z') {
        return 0x41 + (key - 'a');
    }
    // Handle uppercase letters (VK_A = 0x41)
    if (key >= 'A' && key <= 'Z') {
        return 0x41 + (key - 'A');
    }
    // Handle numbers (VK_0 = 0x30)
    if (key >= '0' && key <= '9') {
        return 0x30 + (key - '0');
    }
    // Handle special characters
    switch (key) {
        case ' ': return 0x20; // VK_SPACE
        case '\t': return 0x09; // VK_TAB
        case '\r': return 0x0D; // VK_RETURN
        case '\n': return 0x0D; // VK_RETURN
        case '\b': return 0x08; // VK_BACK
        case '\x1B': return 0x1B; // VK_ESCAPE
        default: return 0; // Unknown key
    }
}

// Send key command function (from autoscreen.c)
void SendKeyCommand(char key, UINT modifierKey) {
    if (key == 0) return;
    
    // Convert character to virtual key code
    UINT vk = CharToVirtualKey(key);
    if (vk == 0) {
        printf("Unknown key: %c\n", key);
        return;
    }
    
    INPUT inputs[4] = {0}; // Up to 2 modifier keys + main key down + main key up
    int inputCount = 0;
    
    // Press modifier keys first
    if (modifierKey & MOD_SHIFT) {
        inputs[inputCount].type = INPUT_KEYBOARD;
        inputs[inputCount].ki.wVk = VK_SHIFT;
        inputCount++;
    }
    if (modifierKey & MOD_CONTROL) {
        inputs[inputCount].type = INPUT_KEYBOARD;
        inputs[inputCount].ki.wVk = VK_CONTROL;
        inputCount++;
    }
    if (modifierKey & MOD_ALT) {
        inputs[inputCount].type = INPUT_KEYBOARD;
        inputs[inputCount].ki.wVk = VK_MENU; // VK_MENU is Alt key
        inputCount++;
    }
    
    // Press main key
    inputs[inputCount].type = INPUT_KEYBOARD;
    inputs[inputCount].ki.wVk = vk;
    inputCount++;
    
    // Send all key down events
    SendInput(inputCount, inputs, sizeof(INPUT));
    
    // Release main key
    inputs[inputCount-1].ki.dwFlags |= KEYEVENTF_KEYUP;
    SendInput(1, &inputs[inputCount-1], sizeof(INPUT));
    
    // Release modifier keys in reverse order
    for (int i = inputCount - 2; i >= 0; i--) {
        inputs[i].ki.dwFlags |= KEYEVENTF_KEYUP;
        SendInput(1, &inputs[i], sizeof(INPUT));
    }
    
    printf("Sent key command: %c (VK: 0x%02X) with modifier: 0x%x\n", key, vk, modifierKey);
}

// Parse key command and modifier from filename
// Examples: "a.bmp" -> key='a', modifier=0
//           "shift+1.bmp" -> key='1', modifier=MOD_SHIFT
//           "ctrl+alt+q.bmp" -> key='q', modifier=MOD_CONTROL|MOD_ALT
// Returns true if parsing was successful, false if filename format is invalid
bool ParseKeyCommandFromFilename(const char* filename, char* key, UINT* modifierKey) {
    if (!filename || !key || !modifierKey) {
        *key = '0';
        *modifierKey = 0;
        return false;
    }
    
    // Initialize defaults
    *key = '0';
    *modifierKey = 0;
    
    // Find the last dot to get the base filename without extension
    const char* lastDot = strrchr(filename, '.');
    if (!lastDot) {
        return false; // No extension found
    }
    
    // Extract base filename (without extension)
    char baseFilename[256];
    size_t baseLen = lastDot - filename;
    if (baseLen >= sizeof(baseFilename)) {
        baseLen = sizeof(baseFilename) - 1;
    }
    strncpy_s(baseFilename, sizeof(baseFilename), filename, baseLen);
    baseFilename[baseLen] = '\0';
    
    // Check for modifier combinations
    char* plusPos = strchr(baseFilename, '+');
    if (plusPos) {
        // Has modifiers, parse them
        char modifiers[256];
        strncpy_s(modifiers, sizeof(modifiers), baseFilename, plusPos - baseFilename);
        modifiers[plusPos - baseFilename] = '\0';
        
        // Parse modifiers (case insensitive)
        char* token = strtok(modifiers, "+");
        bool validModifiers = true;
        while (token != NULL) {
            // Trim whitespace
            while (*token == ' ' || *token == '\t') token++;
            char* end = token + strlen(token) - 1;
            while (end > token && (*end == ' ' || *end == '\t')) {
                *end = '\0';
                end--;
            }
            
            // Convert to lowercase for comparison
            for (char* p = token; *p; p++) {
                *p = tolower(*p);
            }
            
            if (strcmp(token, "shift") == 0) {
                *modifierKey |= MOD_SHIFT;
            } else if (strcmp(token, "ctrl") == 0 || strcmp(token, "control") == 0) {
                *modifierKey |= MOD_CONTROL;
            } else if (strcmp(token, "alt") == 0) {
                *modifierKey |= MOD_ALT;
            } else {
                // Invalid modifier
                validModifiers = false;
                break;
            }
            
            token = strtok(NULL, "+");
        }
        
        if (!validModifiers) {
            return false;
        }
        
        // Get the key from after the last '+'
        const char* keyPart = plusPos + 1;
        while (*keyPart == ' ' || *keyPart == '\t') keyPart++; // Skip whitespace
        
        if (*keyPart != '\0' && strlen(keyPart) == 1) {
            *key = *keyPart;
            return true;
        } else {
            return false; // Invalid key part (must be single character)
        }
    } else {
        // No modifiers, just a single key - must be exactly one character
        if (strlen(baseFilename) == 1) {
            *key = baseFilename[0];
            return true;
        } else {
            return false; // Invalid format - not a single character
        }
    }
}

// Check if a hook command matches the current input event
bool CheckHookCommand(HookCommand* command, WPARAM wParam, LPARAM lParam) {
    if (!command) {
        return false;
    }
    
#ifdef _WIN32
    // Check if message type matches
    if (wParam != command->messageType) {
        return false;
    }
    
    // Check for mouse wheel commands
    if (command->messageType == WM_MOUSEWHEEL) {
        MSLLHOOKSTRUCT* mouseData = (MSLLHOOKSTRUCT*)lParam;
        short wheelDelta = HIWORD(mouseData->mouseData);
        
        // Check modifier keys
        bool shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool ctrlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
        
        // Check if modifier keys match
        bool modifiersMatch = true;
        if (command->modifierKeys & MOD_SHIFT && !shiftPressed) modifiersMatch = false;
        if (command->modifierKeys & MOD_CONTROL && !ctrlPressed) modifiersMatch = false;
        if (command->modifierKeys & MOD_ALT && !altPressed) modifiersMatch = false;
        
        // Check for extra modifiers that shouldn't be pressed
        if (!(command->modifierKeys & MOD_SHIFT) && shiftPressed) modifiersMatch = false;
        if (!(command->modifierKeys & MOD_CONTROL) && ctrlPressed) modifiersMatch = false;
        if (!(command->modifierKeys & MOD_ALT) && altPressed) modifiersMatch = false;
        
        if (modifiersMatch) {
            // Check wheel direction based on virtualKey
            if (command->virtualKey == 0 && wheelDelta < 0) return true;  // wheel_down
            if (command->virtualKey == 1 && wheelDelta > 0) return true;  // wheel_up
        }
    }
    
    // Check for keyboard commands
    if (command->messageType == WM_KEYDOWN) {
        KBDLLHOOKSTRUCT* keyboardData = (KBDLLHOOKSTRUCT*)lParam;
        
        if (keyboardData->vkCode == command->virtualKey) {
            // Check modifier keys
            bool shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            bool ctrlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
            
            // Check if modifier keys match
            bool modifiersMatch = true;
            if (command->modifierKeys & MOD_SHIFT && !shiftPressed) modifiersMatch = false;
            if (command->modifierKeys & MOD_CONTROL && !ctrlPressed) modifiersMatch = false;
            if (command->modifierKeys & MOD_ALT && !altPressed) modifiersMatch = false;
            
            // Check for extra modifiers that shouldn't be pressed
            if (!(command->modifierKeys & MOD_SHIFT) && shiftPressed) modifiersMatch = false;
            if (!(command->modifierKeys & MOD_CONTROL) && ctrlPressed) modifiersMatch = false;
            if (!(command->modifierKeys & MOD_ALT) && altPressed) modifiersMatch = false;
            
            return modifiersMatch;
        }
    }
#endif
    
    return false;
}

// Process a hook command for a specific watch area
void ProcessHookCommand(HookCommand* command, WatchArea* area) {
    if (!command || !area) {
        return;
    }
    
    if (!area->isActive) {
        return;
    }
    
    // Check if this watch area has a current match
    if (area->currentMatchIndex >= 0 && area->currentMatchIndex < area->imageCount) {
        // Send key command when hook is activated
        if (area->currentMatchKeyCommand != '0') {
            SendKeyCommand(area->currentMatchKeyCommand, area->currentMatchModifierKey);
        }
    }
}

// Get a human-readable description of a hook command
const char* GetHookCommandDescription(HookCommand* command) {
    if (!command) return "None";
    
    static char description[128];
    description[0] = '\0';
    
#ifdef _WIN32
    // Add modifier keys
    if (command->modifierKeys & MOD_SHIFT) strcat(description, "Shift+");
    if (command->modifierKeys & MOD_CONTROL) strcat(description, "Ctrl+");
    if (command->modifierKeys & MOD_ALT) strcat(description, "Alt+");
    
    // Add main command
    if (command->messageType == WM_MOUSEWHEEL) {
        if (command->virtualKey == 0) strcat(description, "Wheel Down");
        else if (command->virtualKey == 1) strcat(description, "Wheel Up");
        else strcat(description, "Wheel");
    } else if (command->messageType == WM_KEYDOWN) {
        if (command->virtualKey == VK_SPACE) strcat(description, "Space");
        else if (command->virtualKey == VK_RETURN) strcat(description, "Enter");
        else if (command->virtualKey == 0x43) strcat(description, "C");
        else strcat(description, "Key");
    } else {
        strcat(description, "Unknown");
    }
#endif
    
    return description;
}

#ifdef _WIN32
// Windows mouse hook procedure - optimized for performance
LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0 && hooksInitialized) {
        // Check all watch areas for matching hook commands
        for (int i = 0; i < globalUIState.watchAreaCount; i++) {
            WatchArea* area = &globalUIState.watchAreas[i];
            if (area->isActive && CheckHookCommand(&area->hookCommand, wParam, lParam)) {
                ProcessHookCommand(&area->hookCommand, &globalUIState.watchAreas[i]);
                break; // Only process the first matching command
            }
        }
    }
    
    // Call the next hook in the chain
    return CallNextHookEx(mouseHook, nCode, wParam, lParam);
}

// Windows keyboard hook procedure - optimized for performance
LRESULT CALLBACK KeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0 && hooksInitialized) {
        // Check all watch areas for matching hook commands
        for (int i = 0; i < globalUIState.watchAreaCount; i++) {
            WatchArea* area = &globalUIState.watchAreas[i];
            if (area->isActive && CheckHookCommand(&area->hookCommand, wParam, lParam)) {
                ProcessHookCommand(&area->hookCommand, &globalUIState.watchAreas[i]);
                break; // Only process the first matching command
            }
        }
    }
    
    // Call the next hook in the chain
    return CallNextHookEx(keyboardHook, nCode, wParam, lParam);
}

// Dedicated thread for hook processing
DWORD WINAPI HookThreadProc(LPVOID lpParam) {
    (void)lpParam; // Suppress unused parameter warning
    
    // Install hooks in this thread
    mouseHook = SetWindowsHookEx(WH_MOUSE_LL, MouseHookProc, GetModuleHandle(NULL), 0);
    if (!mouseHook) {
        printf("Failed to install mouse hook: %lu\n", GetLastError());
        return 1;
    }
    
    keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, KeyboardHookProc, GetModuleHandle(NULL), 0);
    if (!keyboardHook) {
        printf("Failed to install keyboard hook: %lu\n", GetLastError());
        UnhookWindowsHookEx(mouseHook);
        mouseHook = NULL;
        return 1;
    }
    
    printf("System-wide mouse and keyboard hooks installed in dedicated thread\n");
    
    // Message loop for this thread
    MSG msg;
    while (hookThreadRunning) {
        // Use GetMessage instead of PeekMessage for better performance
        BOOL result = GetMessage(&msg, NULL, 0, 0);
        if (result > 0) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        } else if (result == 0) {
            // WM_QUIT received
            break;
        } else {
            // Error occurred
            printf("GetMessage error: %lu\n", GetLastError());
            break;
        }
    }
    
    // Cleanup hooks
    if (mouseHook) {
        UnhookWindowsHookEx(mouseHook);
        mouseHook = NULL;
    }
    if (keyboardHook) {
        UnhookWindowsHookEx(keyboardHook);
        keyboardHook = NULL;
    }
    
    printf("Hook thread exiting\n");
    return 0;
}
#endif

// Enable hooks function (now uses dedicated thread for better performance)
void EnableHooks(void) {
    if (!hooksInitialized) {
#ifdef _WIN32
        hookThreadRunning = true;
        hookThread = CreateThread(NULL, 0, HookThreadProc, NULL, 0, NULL);
        if (hookThread) {
            hooksInitialized = true;
            printf("System-wide hooks thread created\n");
        } else {
            printf("Failed to create hook thread: %lu\n", GetLastError());
            hookThreadRunning = false;
        }
#else
        hooksInitialized = true;
        printf("System-wide hooks not supported on this platform\n");
#endif
    } else {
        printf("System-wide hooks already enabled\n");
    }
}

// Disable hooks function (now stops dedicated thread)
void DisableHooks(void) {
    if (hooksInitialized) {
#ifdef _WIN32
        hookThreadRunning = false;
        
        // Post a quit message to wake up the thread
        PostThreadMessage(GetThreadId(hookThread), WM_QUIT, 0, 0);
        
        // Wait for thread to exit
        if (hookThread) {
            WaitForSingleObject(hookThread, 5000); // Wait up to 5 seconds
            CloseHandle(hookThread);
            hookThread = NULL;
        }
#endif
        hooksInitialized = false;
        printf("System-wide hooks disabled\n");
    } else {
        printf("System-wide hooks already disabled\n");
    }
}

// Toggle hooks function
void ToggleHooks(void) {
    if (hooksInitialized) {
        DisableHooks();
    } else {
        EnableHooks();
    }
}

// Toggle learning function
void ToggleLearning(void) {
    globalUIState.isLearningEnabled = !globalUIState.isLearningEnabled;
    printf("Learning %s\n", globalUIState.isLearningEnabled ? "enabled" : "disabled");
}

// Reload all images function
void ReloadAllImages(void) {
    printf("Reloading all images for all watch areas...\n");
    
    for (int i = 0; i < globalUIState.watchAreaCount; i++) {
        WatchArea* area = &globalUIState.watchAreas[i];
        
        // Free existing images
        FreeWatchAreaImages(area);
        
        // Reload images from disk
        int loadedCount = LoadWatchAreaImages(area);
        printf("Reloaded %d images for watch area %s\n", loadedCount, area->name);
    }
    
    printf("All images reloaded successfully\n");
}

// Rename image file function
bool RenameImageFile(WatchArea* area, int imageIndex, const char* newFilename) {
    if (!area || imageIndex < 0 || imageIndex >= area->imageCount || !newFilename) {
        return false;
    }
    
    // Get the current filename
    char* currentFilename = area->loadedImages[imageIndex].filename;
    
    // Create full paths
    char folderName[512];
    sprintf(folderName, "profiles/%s/watch/%d_%d_%d_%d", profileFolderName, area->x, area->y, area->width, area->height);
    
    char oldPath[512];
    char newPath[512];
    sprintf(oldPath, "%s/%s", folderName, currentFilename);
    sprintf(newPath, "%s/%s", folderName, newFilename);
    
    // Check if the new filename already exists
    if (GetFileAttributesA(newPath) != INVALID_FILE_ATTRIBUTES) {
        // File already exists - rename it to a timestamp first
        char timestamp[64];
        GetTimestamp(timestamp, sizeof(timestamp));
        
        // Create a backup filename with timestamp
        char backupFilename[256];
        // Extract the base name without extension
        char* lastDot = strrchr(newFilename, '.');
        if (lastDot) {
            size_t baseLen = lastDot - newFilename;
            strncpy_s(backupFilename, sizeof(backupFilename), newFilename, baseLen);
            backupFilename[baseLen] = '\0';
            sprintf(backupFilename + baseLen, "_backup_%s.bmp", timestamp);
        } else {
            sprintf(backupFilename, "%s_backup_%s.bmp", newFilename, timestamp);
        }
        
        char backupPath[512];
        sprintf(backupPath, "%s/%s", folderName, backupFilename);
        
        // Rename the existing file to the backup name
        if (MoveFileA(newPath, backupPath)) {
            printf("Renamed existing file %s to backup: %s\n", newFilename, backupFilename);
        } else {
            printf("Warning: Failed to backup existing file %s (Error: %lu)\n", newFilename, GetLastError());
            // Continue anyway - we'll overwrite the existing file
        }
    }
    
    // Rename the current file to the new filename
    if (MoveFileA(oldPath, newPath)) {
        // Update the filename in memory
        strcpy_s(currentFilename, 256, newFilename);
        printf("Renamed image file: %s -> %s\n", currentFilename, newFilename);
        return true;
    } else {
        printf("Error: Failed to rename file %s to %s (Error: %lu)\n", currentFilename, newFilename, GetLastError());
        return false;
    }
}

void HandleSDLInput(void) {
    // Handle SDL input events - currently no specific handling needed
    // This function is called from the main loop but doesn't need to do anything
    // since mouse wheel events are handled by system-wide hooks
}

#ifdef _WIN32
// Global capture folder name
char captureFolderName[256] = "capture";

// Global profile folder name
char profileFolderName[256] = "default";

void CreateCaptureFolder(const char* folderName) {
    if (folderName == NULL) {
        folderName = captureFolderName;
    }
    
    CreateDirectoryA(folderName, NULL);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        printf("Capture folder '%s' already exists\n", folderName);
    } else {
        printf("Created capture folder '%s'\n", folderName);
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

void CaptureScreenSection(int x, int y, int width, int height, const char* filename) {
    HDC hScreenDC = GetDC(NULL);
    HDC hMemoryDC = CreateCompatibleDC(hScreenDC);
    
    HBITMAP hBitmap = CreateCompatibleBitmap(hScreenDC, width, height);
    HBITMAP hOldBitmap = (HBITMAP)SelectObject(hMemoryDC, hBitmap);
    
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
    BYTE* pSourcePixels = (BYTE*)malloc(totalBytes);
    
    if (pSourcePixels) {
        // Get bitmap data from source (top-down order from GDI)
        GetDIBits(hMemoryDC, hBitmap, 0, height, pSourcePixels, (BITMAPINFO*)&bi, DIB_RGB_COLORS);
        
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
            fwrite(pSourcePixels, 1, totalBytes, file);
            
            fclose(file);
            printf("Screen captured: %s\n", filename);
        } else {
            printf("Error: Could not create file %s\n", filename);
            LogToNotes("Error: Failed to create output file");
        }
        
        free(pSourcePixels);
    }
    
    // Cleanup
    SelectObject(hMemoryDC, hOldBitmap);
    DeleteObject(hBitmap);
    DeleteDC(hMemoryDC);
    ReleaseDC(NULL, hScreenDC);
}

void TakeScreenshot(void) {
    printf("Taking screenshot...\n");
    
    // Create capture folder
    CreateCaptureFolder(captureFolderName);
    
    // Generate filename with timestamp
    char timestamp[64];
    GetTimestamp(timestamp, sizeof(timestamp));
    char filename[256];
    sprintf(filename, "%s/screen_%s.bmp", captureFolderName, timestamp);
    
    // Capture the entire screen (0, 0, 1920, 1080 - adjust as needed)
    // For now, we'll capture a reasonable default size
    int screenWidth = 1920;
    int screenHeight = 1080;
    
    // Log capture attempt
    char logMsg[512];
    sprintf(logMsg, "Attempting to capture screen: %dx%d", screenWidth, screenHeight);
    LogToNotes(logMsg);
    
    // Capture the screen
    CaptureScreenSection(0, 0, screenWidth, screenHeight, filename);
    
    // Log successful capture
    sprintf(logMsg, "Successfully captured: %s", filename);
    LogToNotes(logMsg);
    
    printf("Screenshot saved: %s\n", filename);
}
#else
// Non-Windows platforms - placeholder function
void TakeScreenshot(void) {
    printf("Screenshot functionality is only available on Windows\n");
}
#endif

// Watch area functionality
void CreateProfileDirectory(void) {
    // First create the profiles directory
    CreateDirectoryA("profiles", NULL);
    if (GetLastError() != ERROR_ALREADY_EXISTS) {
        printf("Created profiles directory\n");
    }
    
    // Then create the specific profile directory within profiles
    char profilePath[512];
    sprintf(profilePath, "profiles/%s", profileFolderName);
    CreateDirectoryA(profilePath, NULL);
    if (GetLastError() != ERROR_ALREADY_EXISTS) {
        printf("Created profile directory: %s\n", profilePath);
    }
    
    // Then create the watch subdirectory within the profile
    char watchPath[512];
    sprintf(watchPath, "profiles/%s/watch", profileFolderName);
    CreateDirectoryA(watchPath, NULL);
    if (GetLastError() != ERROR_ALREADY_EXISTS) {
        printf("Created watch directory: %s\n", watchPath);
    }
}

void CreateWatchFolder(int x, int y, int width, int height) {
    // Create the specific watch area folder (profile structure already exists)
    char folderName[512];
    sprintf(folderName, "profiles/%s/watch/%d_%d_%d_%d", profileFolderName, x, y, width, height);
    CreateDirectoryA(folderName, NULL);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        printf("Watch folder already exists: %s\n", folderName);
    } else {
        printf("Created watch folder: %s\n", folderName);
    }
}

BYTE* CaptureWatchArea(WatchArea* area) {
#ifdef _WIN32
    if (!area || !area->hScreenDC || !area->hMemoryDC || !area->hBitmap) {
        return NULL;
    }
    
    // Copy screen section to memory DC
    BitBlt(area->hMemoryDC, 0, 0, area->width, area->height, area->hScreenDC, area->x, area->y, SRCCOPY);
    
    // Get bitmap info
    BITMAPINFOHEADER bi;
    ZeroMemory(&bi, sizeof(BITMAPINFOHEADER));
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = area->width;
    bi.biHeight = -area->height;
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;
    
    // Allocate memory for bitmap data
    int bytesPerRow = ((area->width * 3 + 3) / 4) * 4;
    int totalBytes = bytesPerRow * area->height;
    BYTE* pSourcePixels = (BYTE*)malloc(totalBytes);
    
    if (pSourcePixels) {
        GetDIBits(area->hMemoryDC, area->hBitmap, 0, area->height, pSourcePixels, (BITMAPINFO*)&bi, DIB_RGB_COLORS);
    }
    
    return pSourcePixels;
#else
    return NULL;
#endif
}

// Compare bitmaps like autoscreen.c does
int CompareBitmaps(BYTE* pixels1, BYTE* pixels2, int width, int height, int skip) {
    int bytesPerRow = ((width * 3 + 3) / 4) * 4;
    int totalDifference = 0;
    
    for (int y = 0; y < height; y += skip) {
        for (int x = 0; x < width; x += skip) {
            // Bounds check to ensure we don't go outside the pixel array
            if (y >= height || x >= width) break;
            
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

// Compare bitmaps with 1-pixel misalignment at specified offset
int CompareBitmapsWithOffset(BYTE* pixels1, BYTE* pixels2, int width, int height, int skip, int offsetX, int offsetY) {
    int bytesPerRow = ((width * 3 + 3) / 4) * 4;
    int totalDifference = 0;
    
    for (int y = 0; y < height; y += skip) {
        for (int x = 0; x < width; x += skip) {
            // Bounds check for first image
            if (y >= height || x >= width) break;
            
            int offset1 = y * bytesPerRow + x * 3;
            
            // Calculate offset for second image with misalignment
            int x2 = x + offsetX;
            int y2 = y + offsetY;
            
            // Check bounds for second image
            if (x2 < 0 || x2 >= width || y2 < 0 || y2 >= height) {
                // Use black pixel (0,0,0) for out-of-bounds areas
                int diffR = abs(pixels1[offset1 + 2] - 0);     // Red
                int diffG = abs(pixels1[offset1 + 1] - 0);     // Green
                int diffB = abs(pixels1[offset1] - 0);         // Blue
                totalDifference += diffR + diffG + diffB;
            } else {
                int offset2 = y2 * bytesPerRow + x2 * 3;
                
                // Compare RGB values
                int diffR = abs(pixels1[offset1 + 2] - pixels2[offset2 + 2]);     // Red
                int diffG = abs(pixels1[offset1 + 1] - pixels2[offset2 + 1]);     // Green
                int diffB = abs(pixels1[offset1] - pixels2[offset2]);             // Blue
                
                totalDifference += diffR + diffG + diffB;
            }
        }
    }
    return totalDifference;
}

// Read bitmap file like autoscreen.c does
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
    if (fread(*pixelData, 1, totalBytes, file) != (size_t)totalBytes) {
        free(*pixelData);
        *pixelData = NULL;
        fclose(file);
        return 0;
    }
    
    fclose(file);
    return 1;
}

// Load all images for a watch area
int LoadWatchAreaImages(WatchArea* area) {
    char folderName[512];
    sprintf(folderName, "profiles/%s/watch/%d_%d_%d_%d", profileFolderName, area->x, area->y, area->width, area->height);
    
    WIN32_FIND_DATAA findData;
    char searchPattern[512];
    sprintf(searchPattern, "%s\\*.bmp", folderName);
    HANDLE hFind = FindFirstFileA(searchPattern, &findData);
    
    if (hFind == INVALID_HANDLE_VALUE) {
        printf("No BMP files found in watch directory: %s\n", folderName);
        return 0;
    }
    
    area->imageCount = 0;
    do {
        if (!(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && 
            area->imageCount < 100) {
            
            char fullPath[512];
            sprintf(fullPath, "%s/%s", folderName, findData.cFileName);
            
            strcpy_s(area->loadedImages[area->imageCount].filename, sizeof(area->loadedImages[area->imageCount].filename), findData.cFileName);
            
            if (ReadBitmapFile(fullPath, &area->loadedImages[area->imageCount].pixelData,
                              &area->loadedImages[area->imageCount].width, 
                              &area->loadedImages[area->imageCount].height)) {
                
                // Parse keyCommand and modifierKey directly from filename
                if (!ParseKeyCommandFromFilename(findData.cFileName, 
                                               &area->loadedImages[area->imageCount].keyCommand,
                                               &area->loadedImages[area->imageCount].modifierKey)) {
                    // Invalid filename format - set to '0' to indicate no valid key
                    area->loadedImages[area->imageCount].keyCommand = '0';
                    area->loadedImages[area->imageCount].modifierKey = 0;
                }
                
                printf("Loaded watch image: %s (%dx%d) -> Key: %c, Modifier: 0x%x\n", 
                       findData.cFileName, 
                       area->loadedImages[area->imageCount].width,
                       area->loadedImages[area->imageCount].height,
                       area->loadedImages[area->imageCount].keyCommand ? area->loadedImages[area->imageCount].keyCommand : '?',
                       area->loadedImages[area->imageCount].modifierKey);
                
                area->imageCount++;
            } else {
                printf("Failed to load watch image: %s\n", findData.cFileName);
            }
        }
    } while (FindNextFileA(hFind, &findData) && area->imageCount < 100);
    
    FindClose(hFind);
    return area->imageCount;
}

// Free all images for a watch area
void FreeWatchAreaImages(WatchArea* area) {
    for (int i = 0; i < area->imageCount; i++) {
        if (area->loadedImages[i].pixelData) {
            free(area->loadedImages[i].pixelData);
            area->loadedImages[i].pixelData = NULL;
        }
    }
    area->imageCount = 0;
}

// Find matching image in watch area database
int FindMatchingWatchImage(WatchArea* area, BYTE* currentPixels, int width, int height) {
    int bestMatchIndex = -1;
    int bestDifference = INT_MAX;
    
    // Define the 9 positions to test: original + 8 misaligned positions
    int offsets[9][2] = {
        {0, 0},   // Original position
        {-1, -1}, // Top left
        {1, -1},  // Top right
        {-1, 1},  // Bottom left
        {1, 1},   // Bottom right
        {0, -1},  // Top
        {0, 1},   // Bottom
        {-1, 0},  // Left
        {1, 0}    // Right
    };
    
    for (int i = 0; i < area->imageCount; i++) {
        if (area->loadedImages[i].width == width && area->loadedImages[i].height == height) {
            int bestImageDifference = INT_MAX;
            
            // Test all 9 positions for this image
            for (int pos = 0; pos < 9; pos++) {
                int difference = CompareBitmapsWithOffset(currentPixels, area->loadedImages[i].pixelData, width, height, 2, offsets[pos][0], offsets[pos][1]);
                
                // Keep track of the best difference for this image
                if (difference < bestImageDifference) {
                    bestImageDifference = difference;
                }
            }
            
            // Track the closest match regardless of tolerance
            if (bestImageDifference < bestDifference) {
                bestDifference = bestImageDifference;
                bestMatchIndex = i;
            }
            
            // Check if this is an exact match within tolerance
            if (bestImageDifference <= area->tolerance) {
                // Only log when match changes (not every second)
                if (area->lastMatchIndex != i) {
                    printf("Watch area %s: Match found: %s (difference: %d) key command: %c\n", 
                           area->name, area->loadedImages[i].filename, bestImageDifference, area->loadedImages[i].keyCommand);
                    area->lastMatchIndex = i;
                }
                
                // Track current match for keyboard/mouse wheel triggers
                area->currentMatchIndex = i;
                area->currentMatchKeyCommand = area->loadedImages[i].keyCommand;
                area->currentMatchModifierKey = area->loadedImages[i].modifierKey;
                
                // Update closest match tracking
                area->closestMatchIndex = i;
                area->closestMatchDifference = bestImageDifference;
                
                return i;
            }
        }
    }
    
    // No exact match found - update closest match tracking
    if (bestMatchIndex >= 0) {
        area->closestMatchIndex = bestMatchIndex;
        area->closestMatchDifference = bestDifference;
        printf("Watch area %s: No exact match, closest: %s (difference: %d)\n", 
               area->name, area->loadedImages[bestMatchIndex].filename, bestDifference);
    } else {
        area->closestMatchIndex = -1;
        area->closestMatchDifference = INT_MAX;
    }
    
    // Clear current match tracking
    if (area->lastMatchIndex != -1) {
        printf("Watch area %s: No match found (clearing previous match)\n", area->name);
        area->lastMatchIndex = -1;
    }
    area->currentMatchIndex = -1;
    area->currentMatchKeyCommand = '0';
    area->currentMatchModifierKey = 0;
    return -1;
}

void SaveWatchImage(int x, int y, int width, int height, BYTE* imageData, const char* areaName) {
    if (!imageData) return;
    
    char folderName[512];
    sprintf(folderName, "profiles/%s/watch/%d_%d_%d_%d", profileFolderName, x, y, width, height);
    CreateWatchFolder(x, y, width, height);
    
    char timestamp[64];
    GetTimestamp(timestamp, sizeof(timestamp));
    char filename[512];
    sprintf(filename, "%s/watch_%s_%s.bmp", folderName, areaName, timestamp);
    
    // Create BMP file
    FILE* file = fopen(filename, "wb");
    if (file) {
        // BMP header
        BITMAPFILEHEADER bfh;
        ZeroMemory(&bfh, sizeof(BITMAPFILEHEADER));
        bfh.bfType = 0x4D42; // 'BM'
        
        int bytesPerRow = ((width * 3 + 3) / 4) * 4;
        int totalBytes = bytesPerRow * height;
        
        bfh.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + totalBytes;
        bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
        
        // Bitmap info
        BITMAPINFOHEADER bi;
        ZeroMemory(&bi, sizeof(BITMAPINFOHEADER));
        bi.biSize = sizeof(BITMAPINFOHEADER);
        bi.biWidth = width;
        bi.biHeight = -height;
        bi.biPlanes = 1;
        bi.biBitCount = 24;
        bi.biCompression = BI_RGB;
        
        // Write headers
        fwrite(&bfh, sizeof(BITMAPFILEHEADER), 1, file);
        fwrite(&bi, sizeof(BITMAPINFOHEADER), 1, file);
        
        // Write pixel data
        fwrite(imageData, 1, totalBytes, file);
        
        fclose(file);
        printf("Watch image saved: %s\n", filename);
        
        char logMsg[512];
        sprintf(logMsg, "Watch area %s changed - saved: %s", areaName, filename);
        LogToNotes(logMsg);
    }
}

void ProcessWatchArea(WatchArea* area, SDL_Renderer* renderer, bool isLearningEnabled) {
    if (!area || !area->isActive) {
        return;
    }
    
    time_t currentTime = time(NULL);
    area->lastWatchTime = currentTime;
    
    // Capture current area
    BYTE* currentImage = CaptureWatchArea(area);
    if (!currentImage) {
        printf("Failed to capture watch area %s\n", area->name);
        return;
    }
    
    // Store image dimensions for display
    area->displayImageWidth = area->width;
    area->displayImageHeight = area->height;
    area->displayImageTime = currentTime;
    
    // Always update the display texture with the current captured image
    // This ensures the UI shows the latest captured image regardless of whether it's saved
    if (area->displayTexture) {
        SDL_DestroyTexture(area->displayTexture);
        area->displayTexture = NULL;
    }
    area->displayTexture = CreateTextureFromImageData(renderer, currentImage, area->width, area->height);
    
    // Increment counter to force Clay to recognize the image change
    if (area->displayTexture) {
        area->imageUpdateCounter++;
    }
    int matchIndex = FindMatchingWatchImage(area, currentImage, area->width, area->height);
    
    // Update closest match texture
    if (area->closestMatchTexture) {
        SDL_DestroyTexture(area->closestMatchTexture);
        area->closestMatchTexture = NULL;
    }
    
    if (area->closestMatchIndex >= 0 && area->closestMatchIndex < area->imageCount) {
        // Create texture from the closest match image data
        area->closestMatchTexture = CreateTextureFromImageData(renderer, 
            area->loadedImages[area->closestMatchIndex].pixelData, 
            area->loadedImages[area->closestMatchIndex].width, 
            area->loadedImages[area->closestMatchIndex].height);
    }
    
    if (matchIndex >= 0) {
        // Image matches an existing one
        if (!isLearningEnabled) {
            // Learning is disabled - log that we detected an image but didn't save it
            printf("Image detected in %s (matches existing) but learning is disabled - not saving\n", area->name);
        }
    } else {
        // No match found - this is a new image
        if (isLearningEnabled) {
            // Learning is enabled - save the new image (like autoscreen.c)
            char timestamp[64];
            GetTimestamp(timestamp, sizeof(timestamp));
            char folderName[512];
            sprintf(folderName, "profiles/%s/watch/%d_%d_%d_%d", profileFolderName, area->x, area->y, area->width, area->height);
            char newFilename[512];
            sprintf(newFilename, "%s/watch_%s_%s.bmp", folderName, area->name, timestamp);
            
            // Create the folder if it doesn't exist
            CreateWatchFolder(area->x, area->y, area->width, area->height);
            
            // Save the new image (this will log the change)
            SaveWatchImage(area->x, area->y, area->width, area->height, currentImage, area->name);
            
            // Reload images to include the new one (like autoscreen.c)
            FreeWatchAreaImages(area);
            LoadWatchAreaImages(area);
        } else {
            // Learning is disabled - log that a new image was detected but not saved
            printf("New image detected in %s but learning is disabled - not saving\n", area->name);
        }
    }
    
    // Copy the image data for display (since we'll free currentImage)
    int bytesPerRow = ((area->width * 3 + 3) / 4) * 4;
    int totalBytes = bytesPerRow * area->height;
    area->displayImage = (BYTE*)malloc(totalBytes);
    if (area->displayImage) {
        memcpy(area->displayImage, currentImage, totalBytes);
    }
    
    // Free current image (we don't store it as lastImage anymore)
    free(currentImage);
}

// Create SDL texture from image data using surface approach (like clay_sdl_img_test.c)
SDL_Texture* CreateTextureFromImageData(SDL_Renderer* renderer, BYTE* imageData, int width, int height) {
    if (!imageData) {
        printf("CreateTextureFromImageData: imageData is NULL\n");
        return NULL;
    }
    
    // Create surface manually
    // GetDIBits returns BGR24 format, so we need to create a surface with that format
    int bytesPerRow = ((width * 3 + 3) / 4) * 4;
    SDL_Surface* surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_BGR24);
    
    if (!surface) {
        printf("CreateTextureFromImageData: Failed to create surface: %s\n", SDL_GetError());
        return NULL;
    }
    
    // Copy the image data to the surface
    BYTE* surfacePixels = (BYTE*)surface->pixels;
    int surfacePitch = surface->pitch;
    
    for (int y = 0; y < height; y++) {
        memcpy(surfacePixels + y * surfacePitch, imageData + y * bytesPerRow, width * 3);
    }
    
    // Create texture from surface (like clay_sdl_img_test.c does)
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    
    if (!texture) {
        printf("CreateTextureFromImageData: Failed to create texture from surface: %s\n", SDL_GetError());
        return NULL;
    }
    
    return texture;
}
