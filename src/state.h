#ifndef STATE_H
#define STATE_H

#include <stdbool.h>
#include <time.h>
#include <SDL3/SDL.h>

#ifdef _WIN32
#include <windows.h>
#endif

// Hook command structure using Windows API enums
typedef struct {
    UINT messageType;    // WM_MOUSEWHEEL, WM_KEYDOWN, etc.
    UINT virtualKey;     // VK_* for keyboard keys, 0 for mouse events
    UINT modifierKeys;   // MOD_SHIFT, MOD_CONTROL, MOD_ALT combinations
} HookCommand;

// Key mapping structure
typedef struct {
    const char* filename;
    UINT modifierKey; // MOD_SHIFT, MOD_CONTROL, MOD_ALT
    char keyCommand; // 0-9, A-Z, [, ], \, ', ", ;, :, <, >, ?, @, _, `, a-z, -, =, ., /,
} KeyMapping;

// Watch area structure
typedef struct {
    int x, y, width, height;
    int tolerance;
    bool isActive;
    time_t lastWatchTime;
    BYTE* lastImage;
    char name[64];
    HookCommand hookCommand; // Input command using Windows API enums
    const KeyMapping* keyMappings; // Key mappings for this watch area
    // Image database for this watch area
    struct {
        char filename[256];
        BYTE* pixelData;
        int width;
        int height;
        char keyCommand;
        UINT modifierKey;
    } loadedImages[100];
    int imageCount;
    // Display image data for UI
    BYTE* displayImage;
    int displayImageWidth;
    int displayImageHeight;
    time_t displayImageTime;
    SDL_Texture* displayTexture; // SDL texture for Clay image display
    int imageUpdateCounter; // Counter to force Clay to recognize image changes
    int lastMatchIndex; // Track last matched image index to reduce logging
    // Current match state for this watch area
    int currentMatchIndex;
    char currentMatchKeyCommand;
    UINT currentMatchModifierKey;
    // Closest match tracking
    int closestMatchIndex;
    int closestMatchDifference;
    SDL_Texture* closestMatchTexture; // SDL texture for closest match display
    // Device context for screen capture (Windows only)
#ifdef _WIN32
    HDC hScreenDC;
    HDC hMemoryDC;
    HBITMAP hBitmap;
    HBITMAP hOldBitmap;
#endif
} WatchArea;

// Text input state structure
typedef struct {
    char text[256];
    int cursorPosition;
    int maxLength;
    bool isActive;
    bool hasFocus;
    bool hasBeenRenamed; // Flag to track if current text has been processed for renaming
} TextInputState;

// UI state structure
typedef struct {
    bool screenshotButtonHovered;
    bool hooksToggleButtonHovered;
    bool learningToggleButtonHovered;
    bool reloadButtonHovered;
    bool isLearningEnabled; // Toggle for learning new images
    bool isTyping; // Flag to pause screen capturing while typing
    bool watchButtonHovered[10]; // Individual hover state for each watch button
    TextInputState textInputs[10]; // Text input states for each watch area
    int activeTextInput; // Index of currently active text input (-1 if none)
    WatchArea* watchAreas;
    int watchAreaCount;
} UIState;

// Global state
extern UIState globalUIState;

// Function declarations
void InitializeWatchAreas(UIState* state);
void CleanupWatchAreas(UIState* state);
void ProcessAllWatchAreas(UIState* state, SDL_Renderer* renderer);
void InitializeTextInputs(UIState* state);
void HandleTextInput(SDL_Event* event, UIState* state);
void HandleTextInputClick(float mouseX, float mouseY, UIState* state);
void UpdateTextInput(UIState* state);

#endif // STATE_H
