#define CLAY_IMPLEMENTATION
#include "clay.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>
#include "sdl_render.c"

// Simple text measurement function
Clay_Dimensions measureText(Clay_StringSlice text, Clay_TextElementConfig *config, void *userData) {
    (void)config; (void)userData;
    float width = text.length * 8.0f;
    float height = 16.0f;
    return (Clay_Dimensions) { .width = width, .height = height };
}

// Error handler function
void errorHandler(Clay_ErrorData errorData) {
    printf("Clay Error: %.*s\n", (int)errorData.errorText.length, errorData.errorText.chars);
}

int main(int argc, char* argv[]) {
    // Initialize SDL
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("SDL could not initialize! SDL_Error: %s\n", SDL_GetError());
        return 1;
    }

    // SDL3_image doesn't need initialization

    // Initialize SDL_ttf
    if (!TTF_Init()) {
        printf("SDL_ttf could not initialize! TTF_Error: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    // Create window
    SDL_Window* window = SDL_CreateWindow("Clay SDL Image Test", 800, 600, SDL_WINDOW_RESIZABLE);
    if (!window) {
        printf("Window could not be created! SDL_Error: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // Create renderer
    SDL_Renderer* renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        printf("Renderer could not be created! SDL_Error: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // Load test images
    SDL_Texture* testImage1 = NULL;
    SDL_Texture* testImage2 = NULL;
    const char* imagePath1 = "test1.bmp";
    const char* imagePath2 = "test2.bmp";
    
    // Try to load the first image
    SDL_Surface* surface = IMG_Load(imagePath1);
    if (surface) {
        testImage1 = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);
        printf("Successfully loaded image: %s\n", imagePath1);
    } else {
        printf("Could not load image: %s\n", imagePath1);
        testImage1 = NULL;
    }
    
    // Try to load the second image
    surface = IMG_Load(imagePath2);
    if (surface) {
        testImage2 = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);
        printf("Successfully loaded image: %s\n", imagePath2);
    } else {
        printf("Could not load image: %s\n", imagePath2);
        testImage2 = NULL;
    }
    
    // Current image to display (will alternate)
    SDL_Texture* currentImage = testImage1;
    const char* currentImageName = imagePath1;

    // Calculate minimum memory required for Clay
    size_t minMemory = Clay_MinMemorySize();
    printf("Minimum memory required: %zu bytes\n", minMemory);
    
    // Allocate memory for Clay
    void *memory = malloc(minMemory);
    if (!memory) {
        printf("Failed to allocate memory for Clay\n");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Create arena
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(minMemory, memory);
    
    // Set up layout dimensions
    Clay_Dimensions layoutDimensions = {
        .width = 800.0f,
        .height = 600.0f
    };
    
    // Set up error handler
    Clay_ErrorHandler errorHandlerConfig = {
        .errorHandlerFunction = errorHandler,
        .userData = NULL
    };
    
    // Initialize Clay
    Clay_Context* clay = Clay_Initialize(arena, layoutDimensions, errorHandlerConfig);
    if (!clay) {
        printf("Failed to initialize Clay\n");
        free(memory);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Set text measurement function
    Clay_SetMeasureTextFunction(measureText, NULL);

    // Create text engine
    TTF_TextEngine *textEngine = TTF_CreateRendererTextEngine(renderer);
    if (!textEngine) {
        printf("Failed to create text engine: %s\n", SDL_GetError());
        free(memory);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Allocate space for fonts array
    TTF_Font **fonts = malloc(sizeof(TTF_Font*) * 1);
    if (!fonts) {
        printf("Failed to allocate memory for fonts array\n");
        TTF_DestroyRendererTextEngine(textEngine);
        free(memory);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
    // Load a default font
    fonts[0] = TTF_OpenFont("C:/Windows/Fonts/arial.ttf", 16);
    if (!fonts[0]) {
        fonts[0] = TTF_OpenFont("C:/Windows/Fonts/calibri.ttf", 16);
    }
    if (!fonts[0]) {
        fonts[0] = TTF_OpenFont("C:/Windows/Fonts/consola.ttf", 16);
    }
    if (!fonts[0]) {
        SDL_Log("Warning: Could not load any system fonts, text rendering will be skipped");
        fonts[0] = NULL;
    } else {
        SDL_Log("Successfully loaded default font");
    }

    // Create SDL renderer data
    Clay_SDL3RendererData rendererData = {
        .renderer = renderer,
        .textEngine = textEngine,
        .fonts = fonts
    };

    // Main loop
    bool running = true;
    SDL_Event event;
    Uint64 lastImageSwitch = SDL_GetTicks();
    const Uint64 IMAGE_SWITCH_INTERVAL = 1000; // 1 second in milliseconds
    
    while (running) {
        // Check if it's time to switch images
        Uint64 currentTime = SDL_GetTicks();
        if (currentTime - lastImageSwitch >= IMAGE_SWITCH_INTERVAL) {
            // Switch between images
            if (currentImage == testImage1) {
                currentImage = testImage2;
                currentImageName = imagePath2;
            } else {
                currentImage = testImage1;
                currentImageName = imagePath1;
            }
            lastImageSwitch = currentTime;
            printf("Switched to image: %s\n", currentImageName);
        }
        // Handle events
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    running = false;
                    break;
                case SDL_EVENT_WINDOW_RESIZED:
                    // Window was resized, we'll handle this in the next frame
                    break;
            }
        }

        // Clear screen
        SDL_SetRenderDrawColor(renderer, 30, 30, 35, 255);
        SDL_RenderClear(renderer);

        // Get window size
        int windowWidth, windowHeight;
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);

        // Update layout dimensions for window resizing
        Clay_SetLayoutDimensions((Clay_Dimensions){ .width = windowWidth, .height = windowHeight });
        
        // Begin Clay layout
        Clay_BeginLayout();
        
        // Create a simple layout with the image using CLAY macro
        CLAY({
            .id = CLAY_ID("root"),
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_FIXED(windowWidth),
                    .height = CLAY_SIZING_FIXED(windowHeight)
                },
                .padding = { 20, 20, 20, 20 },
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                .childGap = 20
            },
            .backgroundColor = { 30, 30, 35, 255 }
        }) {
            CLAY_TEXT(CLAY_STRING("Clay SDL Image Test"), CLAY_TEXT_CONFIG({
                .textColor = { 255, 255, 255, 255 },
                .fontSize = 24.0f
            }));
            
            // Create a container for the image
            CLAY({
                .id = CLAY_ID("image_container"),
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_FIXED(300),
                        .height = CLAY_SIZING_FIXED(200)
                    }
                },
                .backgroundColor = { 50, 50, 55, 255 },
                .cornerRadius = { 6, 6, 6, 6 },
                .image = currentImage ? (Clay_ImageElementConfig){ .imageData = currentImage } : (Clay_ImageElementConfig){ .imageData = NULL }
            }) {
                if (!currentImage) {
                    CLAY_TEXT(CLAY_STRING("No Image"), CLAY_TEXT_CONFIG({
                        .textColor = { 150, 150, 150, 255 },
                        .fontSize = 16.0f
                    }));
                }
            }
            
            // Display current image name
            char imageInfo[256];
            snprintf(imageInfo, sizeof(imageInfo), "Current: %s (switches every 1 second)", currentImageName);
            CLAY_TEXT(((Clay_String){ .length = strlen(imageInfo), .chars = imageInfo }), (CLAY_TEXT_CONFIG({
                .textColor = { 200, 200, 200, 255 },
                .fontSize = 14.0f
            })));
            
            CLAY_TEXT(CLAY_STRING("Image loaded and displayed using Clay + SDL"), CLAY_TEXT_CONFIG({
                .textColor = { 200, 200, 200, 255 },
                .fontSize = 16.0f
            }));
        }
        
        // End Clay layout and get render commands
        Clay_RenderCommandArray renderCommands = Clay_EndLayout();
        
        // Render the Clay elements
        SDL_Clay_RenderClayCommands(&rendererData, &renderCommands);

        // Present the rendered frame
        SDL_RenderPresent(renderer);

        // Small delay to prevent excessive CPU usage
        SDL_Delay(16); // ~60 FPS
    }

    // Cleanup
    if (testImage1) {
        SDL_DestroyTexture(testImage1);
    }
    if (testImage2) {
        SDL_DestroyTexture(testImage2);
    }
    if (fonts && fonts[0]) {
        TTF_CloseFont(fonts[0]);
    }
    free(fonts);
    TTF_DestroyRendererTextEngine(textEngine);
    free(memory);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();

    printf("Clay SDL Image Test completed successfully!\n");
    return 0;
}
