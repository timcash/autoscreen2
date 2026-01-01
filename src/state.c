#include "state.h"
#include "io.h"
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <windows.h>

// Global state
UIState globalUIState = {
    .screenshotButtonHovered = false,
    .hooksToggleButtonHovered = false,
    .learningToggleButtonHovered = false,
    .reloadButtonHovered = false,
    .isLearningEnabled = false, // Disable learning by default
    .isTyping = false, // Not typing initially
    .watchButtonHovered = {false},
    .watchAreas = NULL,
    .watchAreaCount = 0
};

// Initialize watch areas with predefined configurations
void InitializeWatchAreas(UIState* state) {

    const int startX = 10;
    const int startY = 10;
    const int width = 64;
    const int height = 64;
    const int gap = 22;
    const int tolerance = 10 * 1000;

    // Define multiple watch areas
    state->watchAreaCount = 3;
    state->watchAreas = malloc(sizeof(WatchArea) * state->watchAreaCount);
    
    if (!state->watchAreas) {
        printf("Failed to allocate memory for watch areas\n");
        state->watchAreaCount = 0;
        return;
    }
    
    // Watch area 1: Top-left corner
    state->watchAreas[0] = (WatchArea){
        .x = startX, .y = startY, .width = width, .height = height,
        .tolerance = tolerance,
        .isActive = false,
        .lastWatchTime = 0,
        .lastImage = NULL,
        .name = "Top-Left",
        .hookCommand = { .messageType = WM_MOUSEWHEEL, .virtualKey = 0, .modifierKeys = 0 }, // wheel_up
        .keyMappings = NULL,
        .imageCount = 0,
        .displayImage = NULL,
        .displayImageWidth = 0,
        .displayImageHeight = 0,
        .displayImageTime = 0,
        .displayTexture = NULL,
        .imageUpdateCounter = 0,
        .lastMatchIndex = -1,
        .currentMatchIndex = -1,
        .currentMatchKeyCommand = '0',
        .currentMatchModifierKey = 0,
        .closestMatchIndex = -1,
        .closestMatchDifference = INT_MAX,
        .closestMatchTexture = NULL
    };
    
    // Watch area 2: Center of screen
    state->watchAreas[1] = (WatchArea){
        .x = startX + width + gap, .y = startY, .width = width, .height = height,
        .tolerance = tolerance,
        .isActive = false,
        .lastWatchTime = 0,
        .lastImage = NULL,
        .name = "Center",
        .hookCommand = { .messageType = WM_MOUSEWHEEL, .virtualKey = 1, .modifierKeys = 0 }, // shift+wheel_down
        .keyMappings = NULL,
        .imageCount = 0,
        .displayImage = NULL,
        .displayImageWidth = 0,
        .displayImageHeight = 0,
        .displayImageTime = 0,
        .displayTexture = NULL,
        .imageUpdateCounter = 0,
        .lastMatchIndex = -1,
        .currentMatchIndex = -1,
        .currentMatchKeyCommand = '0',
        .currentMatchModifierKey = 0,
        .closestMatchIndex = -1,
        .closestMatchDifference = INT_MAX,
        .closestMatchTexture = NULL
    };
    
    // Watch area 3: Bottom-right corner
    state->watchAreas[2] = (WatchArea){
        .x = startX +(width + gap)*2, .y = startY, .width = width, .height = height,
        .tolerance = tolerance,
        .isActive = false,
        .lastWatchTime = 0,
        .lastImage = NULL,
        .name = "Bottom-Right",
        .hookCommand = { .messageType = WM_MOUSEWHEEL, .virtualKey = 0, .modifierKeys = MOD_SHIFT }, // ctrl+wheel_up
        .keyMappings = NULL,
        .imageCount = 0,
        .displayImage = NULL,
        .displayImageWidth = 0,
        .displayImageHeight = 0,
        .displayImageTime = 0,
        .displayTexture = NULL,
        .imageUpdateCounter = 0,
        .lastMatchIndex = -1,
        .currentMatchIndex = -1,
        .currentMatchKeyCommand = '0',
        .currentMatchModifierKey = 0,
        .closestMatchIndex = -1,
        .closestMatchDifference = INT_MAX,
        .closestMatchTexture = NULL
    };
    
    // Initialize device contexts for each watch area (Windows only)
#ifdef _WIN32
    for (int i = 0; i < state->watchAreaCount; i++) {
        WatchArea* area = &state->watchAreas[i];
        
        // Get screen device context
        area->hScreenDC = GetDC(NULL);
        if (!area->hScreenDC) {
            printf("Failed to get screen DC for watch area %s\n", area->name);
            continue;
        }
        
        // Create compatible memory device context
        area->hMemoryDC = CreateCompatibleDC(area->hScreenDC);
        if (!area->hMemoryDC) {
            printf("Failed to create memory DC for watch area %s\n", area->name);
            ReleaseDC(NULL, area->hScreenDC);
            area->hScreenDC = NULL;
            continue;
        }
        
        // Create compatible bitmap
        area->hBitmap = CreateCompatibleBitmap(area->hScreenDC, area->width, area->height);
        if (!area->hBitmap) {
            printf("Failed to create bitmap for watch area %s\n", area->name);
            DeleteDC(area->hMemoryDC);
            ReleaseDC(NULL, area->hScreenDC);
            area->hMemoryDC = NULL;
            area->hScreenDC = NULL;
            continue;
        }
        
        // Select bitmap into memory DC
        area->hOldBitmap = (HBITMAP)SelectObject(area->hMemoryDC, area->hBitmap);
        
        printf("Initialized device contexts for watch area %s\n", area->name);
    }
#endif
    
    // Load existing images for each watch area
    for (int i = 0; i < state->watchAreaCount; i++) {
        printf("Loading existing images for watch area %s...\n", state->watchAreas[i].name);
        int loadedCount = LoadWatchAreaImages(&state->watchAreas[i]);
        printf("Loaded %d images for watch area %s\n", loadedCount, state->watchAreas[i].name);
    }
    
    printf("Initialized %d watch areas\n", state->watchAreaCount);
}

// Clean up watch areas
void CleanupWatchAreas(UIState* state) {
    if (state->watchAreas) {
        for (int i = 0; i < state->watchAreaCount; i++) {
            if (state->watchAreas[i].lastImage) {
                free(state->watchAreas[i].lastImage);
                state->watchAreas[i].lastImage = NULL;
            }
            if (state->watchAreas[i].displayImage) {
                free(state->watchAreas[i].displayImage);
                state->watchAreas[i].displayImage = NULL;
            }
            if (state->watchAreas[i].displayTexture) {
                SDL_DestroyTexture(state->watchAreas[i].displayTexture);
                state->watchAreas[i].displayTexture = NULL;
            }
            if (state->watchAreas[i].closestMatchTexture) {
                SDL_DestroyTexture(state->watchAreas[i].closestMatchTexture);
                state->watchAreas[i].closestMatchTexture = NULL;
            }
            // Free all loaded images for this watch area
            FreeWatchAreaImages(&state->watchAreas[i]);
            
            // Clean up device contexts (Windows only)
#ifdef _WIN32
            if (state->watchAreas[i].hMemoryDC && state->watchAreas[i].hOldBitmap) {
                SelectObject(state->watchAreas[i].hMemoryDC, state->watchAreas[i].hOldBitmap);
            }
            if (state->watchAreas[i].hBitmap) {
                DeleteObject(state->watchAreas[i].hBitmap);
                state->watchAreas[i].hBitmap = NULL;
            }
            if (state->watchAreas[i].hMemoryDC) {
                DeleteDC(state->watchAreas[i].hMemoryDC);
                state->watchAreas[i].hMemoryDC = NULL;
            }
            if (state->watchAreas[i].hScreenDC) {
                ReleaseDC(NULL, state->watchAreas[i].hScreenDC);
                state->watchAreas[i].hScreenDC = NULL;
            }
#endif
        }
        free(state->watchAreas);
        state->watchAreas = NULL;
        state->watchAreaCount = 0;
    }
}

// Process all watch areas
void ProcessAllWatchAreas(UIState* state, SDL_Renderer* renderer) {
    // Skip processing if user is typing to keep the image stable
    if (state->isTyping) {
        return;
    }
    
    for (int i = 0; i < state->watchAreaCount; i++) {
        ProcessWatchArea(&state->watchAreas[i], renderer, state->isLearningEnabled);
    }
}
