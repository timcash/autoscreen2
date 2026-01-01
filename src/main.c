#define CLAY_IMPLEMENTATION
#include "clay.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>
#include "sdl_render.c"
#include "state.h"
#include "io.h"

#define MAX_WATCH_AREAS 10
#define MATCHCHECK_INTERVAL 300 // 500ms = 2 times per second

// Simple text measurement function
Clay_Dimensions measureText(Clay_StringSlice text, Clay_TextElementConfig *config, void *userData) {
    (void)config; (void)userData; // Suppress unused parameter warnings
    
    // For this simple example, we'll use a basic estimation
    // In a real application, you'd use a proper text rendering library
    float width = text.length * 8.0f; // Approximate 8 pixels per character
    float height = 16.0f; // Approximate line height
    
    return (Clay_Dimensions) {
        .width = width,
        .height = height
    };
}

// Error handler function
void errorHandler(Clay_ErrorData errorData) {
    printf("Clay Error: %.*s\n", (int)errorData.errorText.length, errorData.errorText.chars);
}


// Helper function to create dynamic Clay_String from C string
Clay_String CreateClayString(const char* cString) {
    Clay_Context* context = Clay_GetCurrentContext();
    if (!context || !cString) {
        return (Clay_String){ .length = 0, .chars = NULL };
    }
    
    int32_t length = strlen(cString);
    char *chars = (char *)(context->dynamicStringData.internalArray + context->dynamicStringData.length);
    
    // Copy the string to Clay's internal buffer
    for (int32_t i = 0; i < length; i++) {
        chars[i] = cString[i];
    }
    
    context->dynamicStringData.length += length;
    return (Clay_String){ .length = length, .chars = chars };
}

// Initialize text input states
void InitializeTextInputs(UIState* state) {
    for (int i = 0; i < 10; i++) {
        state->textInputs[i].text[0] = '\0';
        state->textInputs[i].cursorPosition = 0;
        state->textInputs[i].maxLength = 255;
        state->textInputs[i].isActive = false;
        state->textInputs[i].hasFocus = false;
        state->textInputs[i].hasBeenRenamed = false;
    }
    state->activeTextInput = -1;
}

// Handle text input events
void HandleTextInput(SDL_Event* event, UIState* state) {
    if (state->activeTextInput < 0 || state->activeTextInput >= 10) {
        return;
    }
    
    TextInputState* textInput = &state->textInputs[state->activeTextInput];
    
    switch (event->type) {
        case SDL_EVENT_TEXT_INPUT: {
            // Set typing flag to pause screen capturing
            state->isTyping = true;
            
            // Add character to text
            const char* inputText = event->text.text;
            int inputLen = strlen(inputText);
            
            for (int i = 0; i < inputLen; i++) {
                char c = inputText[i];
                if (c >= 32 && c <= 126 && strlen(textInput->text) < textInput->maxLength) {
                    // Insert character at cursor position
                    int textLen = strlen(textInput->text);
                    if (textInput->cursorPosition < textLen) {
                        // Shift characters to the right
                        for (int j = textLen; j >= textInput->cursorPosition; j--) {
                            textInput->text[j + 1] = textInput->text[j];
                        }
                    }
                    textInput->text[textInput->cursorPosition] = c;
                    textInput->cursorPosition++;
                    textInput->text[textLen + 1] = '\0';
                    
                    // Reset rename flag when text changes
                    textInput->hasBeenRenamed = false;
                }
            }
            break;
        }
        case SDL_EVENT_KEY_DOWN: {
            // Set typing flag for any key that modifies text
            switch (event->key.key) {
                case SDLK_BACKSPACE:
                case SDLK_DELETE:
                    state->isTyping = true;
                    break;
                default:
                    break;
            }
            
            switch (event->key.key) {
                case SDLK_BACKSPACE: {
                    if (textInput->cursorPosition > 0) {
                        int textLen = strlen(textInput->text);
                        // Shift characters to the left
                        for (int i = textInput->cursorPosition - 1; i < textLen; i++) {
                            textInput->text[i] = textInput->text[i + 1];
                        }
                        textInput->cursorPosition--;
                        // Reset rename flag when text changes
                        textInput->hasBeenRenamed = false;
                    }
                    break;
                }
                case SDLK_DELETE: {
                    int textLen = strlen(textInput->text);
                    if (textInput->cursorPosition < textLen) {
                        // Shift characters to the left
                        for (int i = textInput->cursorPosition; i < textLen; i++) {
                            textInput->text[i] = textInput->text[i + 1];
                        }
                        // Reset rename flag when text changes
                        textInput->hasBeenRenamed = false;
                    }
                    break;
                }
                case SDLK_LEFT: {
                    if (textInput->cursorPosition > 0) {
                        textInput->cursorPosition--;
                    }
                    break;
                }
                case SDLK_RIGHT: {
                    int textLen = strlen(textInput->text);
                    if (textInput->cursorPosition < textLen) {
                        textInput->cursorPosition++;
                    }
                    break;
                }
                case SDLK_HOME: {
                    textInput->cursorPosition = 0;
                    break;
                }
                case SDLK_END: {
                    textInput->cursorPosition = strlen(textInput->text);
                    break;
                }
                case SDLK_ESCAPE: {
                    // Clear focus, clear text, and stop typing
                    textInput->hasFocus = false;
                    textInput->text[0] = '\0'; // Clear the text input
                    textInput->cursorPosition = 0;
                    textInput->hasBeenRenamed = false; // Reset rename flag
                    state->activeTextInput = -1;
                    state->isTyping = false;
                    break;
                }
                case SDLK_RETURN: {
                    // Stop typing when Enter is pressed
                    state->isTyping = false;
                    break;
                }
            }
            break;
        }
    }
}

// Handle text input click detection
void HandleTextInputClick(float mouseX, float mouseY, UIState* state) {
    // Check each text input box to see if the click is within its bounds
    for (int i = 0; i < state->watchAreaCount; i++) {
        // Get the element ID for this text input box
        Clay_ElementId textInputId;
        if (i == 0) {
            textInputId = CLAY_ID("Top-Left-Filename-Box");
        } else if (i == 1) {
            textInputId = CLAY_ID("Center-Filename-Box");
        } else if (i == 2) {
            textInputId = CLAY_ID("Bottom-Right-Filename-Box");
        } else {
            // For additional watch areas beyond the first 3, we'd need to extend this
            continue;
        }
        
        // Get the bounding box for this text input element
        Clay_ElementData elementData = Clay_GetElementData(textInputId);
        if (elementData.found) {
            // Check if mouse click is within the text input box bounds
            if (mouseX >= elementData.boundingBox.x && 
                mouseX <= elementData.boundingBox.x + elementData.boundingBox.width &&
                mouseY >= elementData.boundingBox.y && 
                mouseY <= elementData.boundingBox.y + elementData.boundingBox.height) {
                
                // Clear focus from all text inputs first
                for (int j = 0; j < 10; j++) {
                    state->textInputs[j].hasFocus = false;
                    state->textInputs[j].isActive = false;
                }
                
                // Set focus to the clicked text input
                state->activeTextInput = i;
                state->textInputs[i].hasFocus = true;
                state->textInputs[i].isActive = true;
                
                // Stop typing when clicking to focus (user is done editing)
                state->isTyping = false;
                
                // Found the clicked text input, no need to check others
                return;
            }
        }
    }
    
    // If no text input was clicked, clear focus from all text inputs
    for (int j = 0; j < 10; j++) {
        state->textInputs[j].hasFocus = false;
        state->textInputs[j].isActive = false;
    }
    state->activeTextInput = -1;
    state->isTyping = false;
}

// Update text input state
void UpdateTextInput(UIState* state) {
    // Update the watch area's matched image filename based on text input
    for (int i = 0; i < state->watchAreaCount; i++) {
        if (state->textInputs[i].isActive && strlen(state->textInputs[i].text) > 0 && !state->textInputs[i].hasBeenRenamed) {
            // Check if there's a currently matched image and we have text to rename it
            if (state->watchAreas[i].currentMatchIndex >= 0 && 
                state->watchAreas[i].currentMatchIndex < state->watchAreas[i].imageCount) {
                
                // Get the current filename
                char* currentFilename = state->watchAreas[i].loadedImages[state->watchAreas[i].currentMatchIndex].filename;
                
                // Add .bmp extension if not present for comparison
                char newFilename[256];
                strcpy_s(newFilename, sizeof(newFilename), state->textInputs[i].text);
                
                // Check if .bmp extension is already present (case-insensitive)
                int textLen = strlen(newFilename);
                if (textLen < 4 || 
                    (strcmp(newFilename + textLen - 4, ".bmp") != 0 && 
                     strcmp(newFilename + textLen - 4, ".BMP") != 0)) {
                    strcat_s(newFilename, sizeof(newFilename), ".bmp");
                }
                
                // Check if the text is different from the current filename
                if (strcmp(currentFilename, newFilename) != 0) {
                    // Rename the file on disk
                    if (RenameImageFile(&state->watchAreas[i], state->watchAreas[i].currentMatchIndex, newFilename)) {
                        printf("Successfully renamed matched image to: %s\n", newFilename);
                        // Mark as renamed to prevent duplicate attempts
                        state->textInputs[i].hasBeenRenamed = true;
                    }
                } else {
                    // Filename is the same, mark as renamed to prevent duplicate attempts
                    state->textInputs[i].hasBeenRenamed = true;
                }
            }
        }
    }
}

// Header section rendering function
void renderHeader(void) {
    CLAY({
        .id = CLAY_ID("header"),
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_GROW(0),
                .height = CLAY_SIZING_FIT(0, 0)
            },
            .padding = { 15, 15, 15, 15 },
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .childGap = 20
        },
        .backgroundColor = { 45, 45, 50, 255 },
        .cornerRadius = { 12, 12, 12, 12 }
    }) {
        // Profile name as main title
        char titleText[512];
        sprintf(titleText, "%s", profileFolderName);
        CLAY_TEXT(CreateClayString(titleText), CLAY_TEXT_CONFIG({
            .textColor = { 255, 255, 255, 255 },
            .fontSize = 28.0f,
            .textAlignment = CLAY_TEXT_ALIGN_CENTER
        }));
    }
}




// Hooks toggle button rendering function
void renderHooksToggleButton(UIState* state) {
    CLAY({
        .id = CLAY_ID("hooks_toggle_button"),
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_FIXED(250),
                .height = CLAY_SIZING_FIXED(60)
            },
            .padding = { 10, 10, 10, 10 },
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = state->hooksToggleButtonHovered ? 
            (Clay_Color){ 50, 150, 150, 255 } : // Lighter teal when hovered
            (Clay_Color){ 40, 120, 120, 255 },  // Original teal
        .cornerRadius = { 12, 12, 12, 12 }
    }) {
        char buttonText[64];
        sprintf(buttonText, "Hooks: %s", hooksInitialized ? "ON" : "OFF");
        CLAY_TEXT(CreateClayString(buttonText), CLAY_TEXT_CONFIG({
            .textColor = { 255, 255, 255, 255 },
            .fontSize = 18.0f,
            .wrapMode = CLAY_TEXT_WRAP_NONE,
            .textAlignment = CLAY_TEXT_ALIGN_LEFT
        }));
    }
}

// Learning toggle button rendering function
void renderLearningToggleButton(UIState* state) {
    CLAY({
        .id = CLAY_ID("learning_toggle_button"),
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_FIXED(250),
                .height = CLAY_SIZING_FIXED(60)
            },
            .padding = { 10, 10, 10, 10 },
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = state->learningToggleButtonHovered ? 
            (Clay_Color){ 150, 50, 150, 255 } : // Lighter purple when hovered
            (Clay_Color){ 120, 40, 120, 255 },  // Original purple
        .cornerRadius = { 12, 12, 12, 12 }
    }) {
        char buttonText[64];
        sprintf(buttonText, "Learning: %s", state->isLearningEnabled ? "ON" : "OFF");
        CLAY_TEXT(CreateClayString(buttonText), CLAY_TEXT_CONFIG({
            .textColor = { 255, 255, 255, 255 },
            .fontSize = 18.0f,
            .wrapMode = CLAY_TEXT_WRAP_NONE,
            .textAlignment = CLAY_TEXT_ALIGN_LEFT
        }));
    }
}

// Reload images button rendering function
void renderReloadButton(UIState* state) {
    CLAY({
        .id = CLAY_ID("reload_button"),
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_FIXED(250),
                .height = CLAY_SIZING_FIXED(60)
            },
            .padding = { 10, 10, 10, 10 },
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER }
        },
        .backgroundColor = state->reloadButtonHovered ? 
            (Clay_Color){ 150, 100, 50, 255 } : // Lighter orange when hovered
            (Clay_Color){ 120, 80, 40, 255 },   // Original orange
        .cornerRadius = { 12, 12, 12, 12 }
    }) {
        CLAY_TEXT(CLAY_STRING("Reload All Images"), CLAY_TEXT_CONFIG({
            .textColor = { 255, 255, 255, 255 },
            .fontSize = 18.0f,
            .wrapMode = CLAY_TEXT_WRAP_NONE,
            .textAlignment = CLAY_TEXT_ALIGN_LEFT
        }));
    }
}

// Main UI layout function
void renderMainUI(UIState* state) {
    // Main application container
    CLAY({
        .id = CLAY_ID("main_container"),
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_GROW(0),
                .height = CLAY_SIZING_GROW(0)
            },
            .padding = { 20, 20, 20, 20 },
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
            .childGap = 20
        },
        .backgroundColor = { 30, 30, 35, 255 } // Dark background
    }) {
        // Header section
        renderHeader();
        
        // Watch areas container with vertical layout (rows)
        CLAY({
            .id = CLAY_ID("watch_areas_container"),
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIT(0, 0)
                },
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .childGap = 20
            }
        }) {
            // Display all watch areas directly
            for (int i = 0; i < state->watchAreaCount; i++) {
                WatchArea* area = &state->watchAreas[i];
                
                // Watch area container with horizontal layout (images left, text right)
                CLAY({
                    .id = (i == 0) ? CLAY_ID("Top-Left-Area") : (i == 1) ? CLAY_ID("Center-Area") : CLAY_ID("Bottom-Right-Area"),
                    .layout = {
                        .sizing = {
                            .width = CLAY_SIZING_GROW(0),
                            .height = CLAY_SIZING_FIT(0, 0)
                        },
                        .padding = { 15, 15, 15, 15 },
                        .layoutDirection = CLAY_LEFT_TO_RIGHT,
                        .childGap = 15
                    },
                    .backgroundColor = { 35, 35, 40, 255 },
                    .cornerRadius = { 8, 8, 8, 8 }
                }) {
                    // Left side - Images container (current and closest match)
                    CLAY({
                        .id = (i == 0) ? CLAY_ID("Top-Left-Images") : (i == 1) ? CLAY_ID("Center-Images") : CLAY_ID("Bottom-Right-Images"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_FIXED(420),
                                .height = CLAY_SIZING_FIT(0, 0)
                            },
                            .layoutDirection = CLAY_LEFT_TO_RIGHT,
                            .childGap = 10
                        }
                    }) {
                        // Current image
                        CLAY({
                            .id = (i == 0) ? CLAY_IDI("Top-Left-Current", area->imageUpdateCounter) : 
                                  (i == 1) ? CLAY_IDI("Center-Current", area->imageUpdateCounter) : 
                                  CLAY_IDI("Bottom-Right-Current", area->imageUpdateCounter),
                            .layout = {
                                .sizing = {
                                    .width = CLAY_SIZING_FIXED(200),
                                    .height = CLAY_SIZING_FIXED(150)
                                }
                            },
                            .backgroundColor = { 50, 50, 55, 255 },
                            .cornerRadius = { 6, 6, 6, 6 },
                            .image = area->displayTexture ? (Clay_ImageElementConfig){ .imageData = area->displayTexture } : (Clay_ImageElementConfig){ .imageData = NULL },
                            .aspectRatio = area->displayTexture ? ((float)area->width / (float)area->height) : 1.0f
                        }) {
                            // Show placeholder text only when no image is available
                            if (!area->displayTexture) {
                                CLAY_TEXT(CLAY_STRING("Current"), CLAY_TEXT_CONFIG({
                                    .textColor = { 150, 150, 150, 255 },
                                    .fontSize = 14.0f,
                                    .textAlignment = CLAY_TEXT_ALIGN_CENTER
                                }));
                            }
                        }
                        
                        // Closest match image
                        CLAY({
                            .id = (i == 0) ? CLAY_IDI("Top-Left-Closest", area->imageUpdateCounter) : 
                                  (i == 1) ? CLAY_IDI("Center-Closest", area->imageUpdateCounter) : 
                                  CLAY_IDI("Bottom-Right-Closest", area->imageUpdateCounter),
                            .layout = {
                                .sizing = {
                                    .width = CLAY_SIZING_FIXED(200),
                                    .height = CLAY_SIZING_FIXED(150)
                                }
                            },
                            .backgroundColor = { 50, 50, 55, 255 },
                            .cornerRadius = { 6, 6, 6, 6 },
                            .image = area->closestMatchTexture ? (Clay_ImageElementConfig){ .imageData = area->closestMatchTexture } : (Clay_ImageElementConfig){ .imageData = NULL },
                            .aspectRatio = (area->closestMatchTexture && area->closestMatchIndex >= 0 && area->closestMatchIndex < area->imageCount) ? 
                                ((float)area->loadedImages[area->closestMatchIndex].width / (float)area->loadedImages[area->closestMatchIndex].height) : 1.0f
                        }) {
                            // Show placeholder text when no closest match is available
                            if (!area->closestMatchTexture) {
                                CLAY_TEXT(CLAY_STRING("Closest Match"), CLAY_TEXT_CONFIG({
                                    .textColor = { 150, 150, 150, 255 },
                                    .fontSize = 14.0f,
                                    .textAlignment = CLAY_TEXT_ALIGN_CENTER
                                }));
                            }
                        }
                    }
                    
                    // Right side - Text content container
                    CLAY({
                        .id = (i == 0) ? CLAY_ID("Top-Left-Content") : (i == 1) ? CLAY_ID("Center-Content") : CLAY_ID("Bottom-Right-Content"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_GROW(0),
                                .height = CLAY_SIZING_FIT(0, 0)
                            },
                            .layoutDirection = CLAY_TOP_TO_BOTTOM,
                            .childGap = 12
                        }
                    }) {
                    // Watch control button
                    CLAY({
                        .id = (i == 0) ? CLAY_ID("Top-Left-Button") : (i == 1) ? CLAY_ID("Center-Button") : CLAY_ID("Bottom-Right-Button"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_FIXED(120),
                                .height = CLAY_SIZING_FIXED(40)
                            },
                            .padding = { 10, 10, 10, 10 },
                            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER }
                        },
                        .backgroundColor = state->watchButtonHovered[i] ? 
                            (Clay_Color){ 50, 150, 50, 255 } : // Lighter green when hovered
                            (Clay_Color){ 40, 120, 40, 255 },   // Original green
                        .cornerRadius = { 6, 6, 6, 6 }
                    }) {
                        char buttonText[32];
                        sprintf(buttonText, "%s", area->isActive ? "Stop" : "Start");
                        CLAY_TEXT(CreateClayString(buttonText), CLAY_TEXT_CONFIG({
                            .textColor = { 255, 255, 255, 255 },
                            .fontSize = 14.0f,
                            .wrapMode = CLAY_TEXT_WRAP_NONE,
                            .textAlignment = CLAY_TEXT_ALIGN_CENTER
                        }));
                    }
                    
                    // Watch coordinates display
                    char coordText[128];
                    sprintf(coordText, "Area: x:%d y:%d w:%d h:%d", area->x, area->y, area->width, area->height);
                    CLAY_TEXT(CreateClayString(coordText), CLAY_TEXT_CONFIG({
                        .textColor = { 180, 180, 200, 255 },
                        .fontSize = 12.0f
                    }));
                    
                    // Watch status
                    char statusText[64];
                    sprintf(statusText, "Status: %s", area->isActive ? "WATCHING" : "STOPPED");
                    CLAY_TEXT(CreateClayString(statusText), CLAY_TEXT_CONFIG({
                        .textColor = area->isActive ? (Clay_Color){ 100, 255, 100, 255 } : (Clay_Color){ 255, 100, 100, 255 },
                        .fontSize = 12.0f
                    }));
                    
                    // Tolerance display
                    // char toleranceText[64];
                    // sprintf(toleranceText, "Tolerance: %d", area->tolerance);
                    // CLAY_TEXT(CreateClayString(toleranceText), CLAY_TEXT_CONFIG({
                    //     .textColor = { 200, 200, 200, 255 },
                    //     .fontSize = 12.0f
                    // }));
                    
                    // Hook command display
                    char hookCommandText[128];
                    sprintf(hookCommandText, "Hook Command: %s", GetHookCommandDescription(&area->hookCommand));
                    CLAY_TEXT(CreateClayString(hookCommandText), CLAY_TEXT_CONFIG({
                        .textColor = { 150, 200, 255, 255 },
                        .fontSize = 12.0f
                    }));
                    
                    // Matched image name display
                    // char matchedImageText[128];
                    // if (area->currentMatchIndex >= 0 && area->currentMatchIndex < area->imageCount) {
                    //     sprintf(matchedImageText, "Matched: %s", area->loadedImages[area->currentMatchIndex].filename);
                    // } else {
                    //     sprintf(matchedImageText, "Matched: None");
                    // }
                    // CLAY_TEXT(CreateClayString(matchedImageText), CLAY_TEXT_CONFIG({
                    //     .textColor = { 255, 200, 100, 255 },
                    //     .fontSize = 12.0f
                    // }));
                    
                    // Text box for matched image filename
                    CLAY({
                        .id = (i == 0) ? CLAY_ID("Top-Left-Filename-Box") : (i == 1) ? CLAY_ID("Center-Filename-Box") : CLAY_ID("Bottom-Right-Filename-Box"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_GROW(0, 0),
                                .height = CLAY_SIZING_FIXED(30)
                            },
                            .padding = { 8, 8, 8, 8 },
                            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER }
                        },
                        .backgroundColor = state->textInputs[i].hasFocus ? 
                            (Clay_Color){ 35, 35, 40, 255 } : // Lighter when focused
                            (Clay_Color){ 25, 25, 30, 255 },  // Original color
                        .cornerRadius = { 4, 4, 4, 4 }
                    }) {
                        char filenameText[256];
                        if (state->textInputs[i].hasFocus && strlen(state->textInputs[i].text) > 0) {
                            // Show text input content
                            strncpy(filenameText, state->textInputs[i].text, sizeof(filenameText) - 1);
                            filenameText[sizeof(filenameText) - 1] = '\0';
                        } else if (area->currentMatchIndex >= 0 && area->currentMatchIndex < area->imageCount) {
                            strncpy(filenameText, area->loadedImages[area->currentMatchIndex].filename, sizeof(filenameText) - 1);
                            filenameText[sizeof(filenameText) - 1] = '\0';
                        } else {
                            strcpy(filenameText, "No image matched");
                        }
                        
                        // Add cursor if focused
                        if (state->textInputs[i].hasFocus) {
                            int cursorPos = state->textInputs[i].cursorPosition;
                            int textLen = strlen(filenameText);
                            
                            // Insert cursor character at cursor position
                            if (cursorPos <= textLen) {
                                for (int j = textLen; j >= cursorPos; j--) {
                                    filenameText[j + 1] = filenameText[j];
                                }
                                filenameText[cursorPos] = '|'; // Cursor character
                                filenameText[textLen + 1] = '\0';
                            }
                        }
                        
                        CLAY_TEXT(CreateClayString(filenameText), CLAY_TEXT_CONFIG({
                            .textColor = state->textInputs[i].hasFocus ? 
                                (Clay_Color){ 255, 255, 255, 255 } : // White when focused
                                (Clay_Color){ 220, 220, 220, 255 },  // Gray when not focused
                            .fontSize = 14.0f,
                            .wrapMode = CLAY_TEXT_WRAP_NONE,
                            .textAlignment = CLAY_TEXT_ALIGN_LEFT
                        }));
                    }
                    
                    // Key command display
                    char keyCommandText[128];
                    if (area->currentMatchIndex >= 0 && area->currentMatchIndex < area->imageCount && 
                        area->currentMatchKeyCommand != '0') {
                        char modifierStr[32] = "";
                        if (area->currentMatchModifierKey & MOD_SHIFT) strcat(modifierStr, "Shift+");
                        if (area->currentMatchModifierKey & MOD_CONTROL) strcat(modifierStr, "Ctrl+");
                        if (area->currentMatchModifierKey & MOD_ALT) strcat(modifierStr, "Alt+");
                        
                        sprintf(keyCommandText, "Key: %s%c", modifierStr, area->currentMatchKeyCommand);
                    } else {
                        sprintf(keyCommandText, "Key: NONE");
                    }
                    CLAY_TEXT(CreateClayString(keyCommandText), CLAY_TEXT_CONFIG({
                        .textColor = { 100, 255, 150, 255 },
                        .fontSize = 12.0f
                    }));
                    
                    // Closest match display
                    char closestMatchText[128];
                    if (area->closestMatchIndex >= 0 && area->closestMatchIndex < area->imageCount) {
                        sprintf(closestMatchText, "Closest: %s (diff: %d)", 
                                area->loadedImages[area->closestMatchIndex].filename, 
                                area->closestMatchDifference);
                    } else {
                        sprintf(closestMatchText, "Closest: None");
                    }
                    CLAY_TEXT(CreateClayString(closestMatchText), CLAY_TEXT_CONFIG({
                        .textColor = { 255, 200, 100, 255 },
                        .fontSize = 12.0f
                    }));
                    }
                }
            }
        }
        
        // Button container for horizontal layout
        CLAY({
            .id = CLAY_ID("button_container"),
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIT(0, 0)
                },
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
                .childGap = 20
            }
        }) {
            // Hooks Toggle Button
            renderHooksToggleButton(state);
            
            // Reload Images Button
            renderReloadButton(state);
        }
        
        // Learning Toggle Button
        renderLearningToggleButton(state);
    }
}

// Button hover and click handling
void HandleButtonHover(Clay_ElementId buttonId, float mouseX, float mouseY, bool leftButtonDown,
                      bool* buttonPressed, bool* hoverState, WatchArea* watchArea, 
                      void (*onClick)(void));











// Generic button hover and click handling function
void HandleButtonHover(Clay_ElementId buttonId, float mouseX, float mouseY, bool leftButtonDown,
                      bool* buttonPressed, bool* hoverState, WatchArea* watchArea, 
                      void (*onClick)(void)) {
    Clay_ElementData buttonData = Clay_GetElementData(buttonId);
    
    if (buttonData.found) {
        Clay_BoundingBox buttonRect = buttonData.boundingBox;
        bool mouseOverButton = (mouseX >= buttonRect.x && mouseX <= buttonRect.x + buttonRect.width &&
                               mouseY >= buttonRect.y && mouseY <= buttonRect.y + buttonRect.height);
        
        // Update hover state
        if (hoverState) {
            *hoverState = mouseOverButton;
        }
        
        // Check for mouse button press (detect button down event)
        if (mouseOverButton) {
            if (leftButtonDown && !(*buttonPressed)) {
                // Handle screenshot button click
                if (onClick) {
                    onClick();
                }
                // Handle watch area button click
                else if (watchArea) {
                    watchArea->isActive = !watchArea->isActive;
                    if (!watchArea->isActive && watchArea->lastImage) {
                        free(watchArea->lastImage);
                        watchArea->lastImage = NULL;
                    } else if (watchArea->isActive) {
                        // When starting a watch area, reload its images
                        FreeWatchAreaImages(watchArea);
                        LoadWatchAreaImages(watchArea);
                    }
                    printf("Watch area %s %s\n", watchArea->name, 
                           watchArea->isActive ? "started" : "stopped");
                }
                *buttonPressed = true;
            } else if (!leftButtonDown) {
                *buttonPressed = false;
            }
        } else {
            *buttonPressed = false;
        }
    } else {
        // Button not found, clear hover state
        if (hoverState) {
            *hoverState = false;
        }
    }
}

int main(int argc, char* argv[]) {
    printf("Starting AutoScreen Application with SDL3\n");
    
    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--folder") == 0 || strcmp(argv[i], "-f") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --folder requires a folder name\n");
                printf("Usage: %s [--folder <name>] [-f <name>] [--profile <path>] [-p <path>]\n", argv[0]);
                return 1;
            }
            strncpy(captureFolderName, argv[++i], sizeof(captureFolderName) - 1);
            captureFolderName[sizeof(captureFolderName) - 1] = '\0';
            printf("Using custom capture folder: %s\n", captureFolderName);
        } else if (strcmp(argv[i], "--profile") == 0 || strcmp(argv[i], "-p") == 0) {
            if (i + 1 >= argc) {
                printf("Error: --profile requires a profile path\n");
                printf("Usage: %s [--folder <name>] [-f <name>] [--profile <path>] [-p <path>]\n", argv[0]);
                return 1;
            }
            strncpy(profileFolderName, argv[++i], sizeof(profileFolderName) - 1);
            profileFolderName[sizeof(profileFolderName) - 1] = '\0';
            printf("Using profile folder: %s\n", profileFolderName);
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [options]\n", argv[0]);
            printf("Options:\n");
            printf("  --folder <name>, -f <name>  Specify custom capture folder name (default: capture)\n");
            printf("  --profile <path>, -p <path> Specify profile folder path (default: default)\n");
            printf("  --help, -h                  Show this help message\n");
            return 0;
        } else {
            printf("Error: Unknown option '%s'\n", argv[i]);
            printf("Use --help for usage information\n");
            return 1;
        }
    }
    
    // Create profile directory structure at startup
    CreateProfileDirectory();
    
    // Initialize UI state
    InitializeWatchAreas(&globalUIState);
    
    // Initialize text inputs
    InitializeTextInputs(&globalUIState);
    
    // Initialize system-wide hooks as enabled by default
    printf("Initializing system-wide mouse and keyboard hooks...\n");
    EnableHooks();
    
    // Initialize SDL3
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("Failed to initialize SDL3: %s\n", SDL_GetError());
        return 1;
    }
    
    // Initialize SDL3_ttf
    if (!TTF_Init()) {
        printf("Failed to initialize SDL3_ttf: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    
    // Enable text input for SDL (will be called after window creation)
    
    // SDL3_image doesn't need initialization
    
    // Create window with reasonable initial size
    SDL_Window *window = SDL_CreateWindow("AutoScreen", 1000, 600, SDL_WINDOW_RESIZABLE);
    if (!window) {
        printf("Failed to create window: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Enable text input for SDL
    SDL_StartTextInput(window);
    
    // Create renderer
    SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        printf("Failed to create renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Create text engine
    TTF_TextEngine *textEngine = TTF_CreateRendererTextEngine(renderer);
    if (!textEngine) {
        printf("Failed to create text engine: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Allocate space for fonts array (we'll use a simple approach with one default font)
    TTF_Font **fonts = malloc(sizeof(TTF_Font*) * 1);
    if (!fonts) {
        printf("Failed to allocate memory for fonts array\n");
        TTF_DestroyRendererTextEngine(textEngine);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Load a default font
    // Try to load a system font first, then fall back to NULL
    fonts[0] = TTF_OpenFont("C:/Windows/Fonts/arial.ttf", 16);
    if (!fonts[0]) {
        // Try alternative font paths
        fonts[0] = TTF_OpenFont("C:/Windows/Fonts/calibri.ttf", 16);
    }
    if (!fonts[0]) {
        // Try another common font
        fonts[0] = TTF_OpenFont("C:/Windows/Fonts/consola.ttf", 16);
    }
    if (!fonts[0]) {
        SDL_Log("Warning: Could not load any system fonts, text rendering will be skipped");
        fonts[0] = NULL;
    } else {
        SDL_Log("Successfully loaded default font");
    }
    
    // Create SDL renderer data structure
    Clay_SDL3RendererData rendererData = {
        .renderer = renderer,
        .textEngine = textEngine,
        .fonts = fonts
    };
    
    // Create placeholder textures for watch areas
    for (int i = 0; i < globalUIState.watchAreaCount; i++) {
        WatchArea* area = &globalUIState.watchAreas[i];
        
        // Create a simple colored placeholder texture
        SDL_Surface* placeholder = SDL_CreateSurface(area->width, area->height, SDL_PIXELFORMAT_RGBA8888);
        if (placeholder) {
            // Fill with a neutral gray color (RGBA8888 format: 0x3C3C3CFF)
            SDL_FillSurfaceRect(placeholder, NULL, 0x3C3C3CFF);
            area->displayTexture = SDL_CreateTextureFromSurface(renderer, placeholder);
            SDL_DestroySurface(placeholder);
            printf("Created placeholder texture for watch area %s (%dx%d)\n", area->name, area->width, area->height);
        } else {
            printf("Failed to create placeholder texture for watch area %s\n", area->name);
        }
    }
    
    // Calculate minimum memory required for Clay
    size_t minMemory = Clay_MinMemorySize();
    printf("Minimum memory required: %zu bytes\n", minMemory);
    
    // Allocate memory for Clay
    void *memory = malloc(minMemory);
    if (!memory) {
        printf("Failed to allocate memory for Clay\n");
        TTF_DestroyRendererTextEngine(textEngine);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Create arena
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(minMemory, memory);
    
    // Set up layout dimensions (1000x600 window)
    Clay_Dimensions layoutDimensions = {
        .width = 1000.0f,
        .height = 600.0f
    };
    
    // Set up error handler
    Clay_ErrorHandler errorHandlerConfig = {
        .errorHandlerFunction = errorHandler,
        .userData = NULL
    };
    
    // Initialize Clay
    Clay_Context *context = Clay_Initialize(arena, layoutDimensions, errorHandlerConfig);
    if (!context) {
        printf("Failed to initialize Clay\n");
        free(memory);
        TTF_DestroyRendererTextEngine(textEngine);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Set text measurement function
    Clay_SetMeasureTextFunction(measureText, NULL);
    
    printf("Clay initialized successfully\n");
    
    // Main rendering loop
    bool running = true;
    Uint64 lastProcessTime = SDL_GetTicks();
    while (running) {
        // Process SDL events
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    running = false;
                    break;
                case SDL_EVENT_WINDOW_RESIZED:
                    // Update layout dimensions when window is resized
                    layoutDimensions.width = (float)event.window.data1;
                    layoutDimensions.height = (float)event.window.data2;
                    break;
                case SDL_EVENT_MOUSE_WHEEL:
                    // Mouse wheel events are now handled by system-wide hooks
                    // This SDL event is kept for UI interaction but not for triggering commands
                    break;
                case SDL_EVENT_TEXT_INPUT:
                case SDL_EVENT_KEY_DOWN:
                    // Handle text input events
                    HandleTextInput(&event, &globalUIState);
                    break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if (event.button.button == SDL_BUTTON_LEFT) {
                        // Handle text input click detection
                        HandleTextInputClick((float)event.button.x, (float)event.button.y, &globalUIState);
                    }
                    break;
            }
        }
        
        // Handle SDL input (keyboard state)
        HandleSDLInput();
        
        // Update text input state
        UpdateTextInput(&globalUIState);
        
        // Clear screen
        SDL_SetRenderDrawColor(renderer, 30, 30, 30, 255);
        SDL_RenderClear(renderer);
        
        // Start layout
        Clay_BeginLayout();
        
        // Render the main UI
        renderMainUI(&globalUIState);
        
        // End layout and get render commands
        Clay_RenderCommandArray renderCommands = Clay_EndLayout();
        
        // Calculate needed height and resize window on first frame
        static bool firstFrame = true;
        if (firstFrame) {
            int windowWidth, windowHeight;
            SDL_GetWindowSize(window, &windowWidth, &windowHeight);
            printf("Initial window size: %dx%d\n", windowWidth, windowHeight);
            printf("Layout dimensions: %.0fx%.0f\n", layoutDimensions.width, layoutDimensions.height);
            
            // Get the main container's actual height from Clay
            Clay_ElementData mainContainerData = Clay_GetElementData(CLAY_ID("main_container"));
            if (mainContainerData.found) {
                float neededHeight = mainContainerData.boundingBox.height + 40; // Add some padding
                int newHeight = (int)neededHeight;
                
                // Resize window to fit content
                SDL_SetWindowSize(window, windowWidth, newHeight);
                layoutDimensions.height = neededHeight;
                
                printf("Resized window to: %dx%d (needed height: %.0f)\n", windowWidth, newHeight, neededHeight);
                
                // Update Clay's internal layout dimensions
                Clay_SetLayoutDimensions(layoutDimensions);
                
                // Recompute layout with new dimensions
                Clay_BeginLayout();
                renderMainUI(&globalUIState);
                renderCommands = Clay_EndLayout();
            }
            
            firstFrame = false;
        }
        
        // Check for mouse interactions with UI elements
        static bool hooksToggleButtonPressed = false;
        static bool learningToggleButtonPressed = false;
        static bool reloadButtonPressed = false;
        static bool watchButtonPressed[10] = {false};
        float mouseX, mouseY;
        Uint32 mouseState = SDL_GetMouseState(&mouseX, &mouseY);
        bool leftButtonDown = mouseState & SDL_BUTTON_LMASK;
        
        // Handle hooks toggle button
        HandleButtonHover(CLAY_ID("hooks_toggle_button"), mouseX, mouseY, leftButtonDown, 
                         &hooksToggleButtonPressed, &globalUIState.hooksToggleButtonHovered,
                         NULL, ToggleHooks);
        
        // Handle learning toggle button
        HandleButtonHover(CLAY_ID("learning_toggle_button"), mouseX, mouseY, leftButtonDown, 
                         &learningToggleButtonPressed, &globalUIState.learningToggleButtonHovered,
                         NULL, ToggleLearning);
        
        // Handle reload button
        HandleButtonHover(CLAY_ID("reload_button"), mouseX, mouseY, leftButtonDown, 
                         &reloadButtonPressed, &globalUIState.reloadButtonHovered,
                         NULL, ReloadAllImages);
        
        // Handle watch area buttons
        for (int i = 0; i < globalUIState.watchAreaCount; i++) {
            Clay_ElementId buttonId = (i == 0) ? CLAY_ID("Top-Left-Button") : 
                                      (i == 1) ? CLAY_ID("Center-Button") : 
                                      CLAY_ID("Bottom-Right-Button");
            
            HandleButtonHover(buttonId, mouseX, mouseY, leftButtonDown,
                             &watchButtonPressed[i], &globalUIState.watchButtonHovered[i],
                             &globalUIState.watchAreas[i], NULL);
        }
        
        // Process all watch areas (only 5 times per second)
        Uint64 currentTime = SDL_GetTicks();
        if (currentTime - lastProcessTime >= MATCHCHECK_INTERVAL) { // 500ms = 2 times per second
            ProcessAllWatchAreas(&globalUIState, renderer);
            lastProcessTime = currentTime;
        }
        
        // Render using SDL
        SDL_Clay_RenderClayCommands(&rendererData, &renderCommands);
        
        // Present the rendered frame
        SDL_RenderPresent(renderer);
        
        // Small delay to prevent excessive CPU usage
        SDL_Delay(16); // ~60 FPS for rendering
    }
    
    printf("AutoScreen completed successfully!\n");
    
    // Clean up hooks
    DisableHooks();
    
    // Clean up
    CleanupWatchAreas(&globalUIState);
    free(memory);
    if (fonts[0]) {
        TTF_CloseFont(fonts[0]);
    }
    free(fonts);
    TTF_DestroyRendererTextEngine(textEngine);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    
    return 0;
}
