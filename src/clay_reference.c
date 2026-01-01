#define CLAY_IMPLEMENTATION
#include "clay.h"
#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>
#include "sdl_render.c"

// Simple text measurement function
Clay_Dimensions measureText(Clay_StringSlice text, Clay_TextElementConfig *config, void *userData) {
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

int main(int argc, char* argv[]) {
    printf("Starting AutoScreen Application with SDL3\n");
    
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
    
    // SDL3_image doesn't need initialization
    
    // Create window
    SDL_Window *window = SDL_CreateWindow("AutoScreen", 800, 600, SDL_WINDOW_RESIZABLE);
    if (!window) {
        printf("Failed to create window: %s\n", SDL_GetError());
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    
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
    
    // Set up layout dimensions (800x600 window)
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
    
    // Main loop
    bool running = true;
    while (running) {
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
            }
        }
        
        // Clear screen
        SDL_SetRenderDrawColor(renderer, 30, 30, 30, 255);
        SDL_RenderClear(renderer);
        
        // Start layout
        Clay_BeginLayout();
        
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
            CLAY({
                .id = CLAY_ID("header"),
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_GROW(0),
                        .height = CLAY_SIZING_FIXED(80)
                    },
                    .padding = { 20, 20, 20, 20 },
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                    .childGap = 8
                },
                .backgroundColor = { 45, 45, 50, 255 },
                .cornerRadius = { 12, 12, 12, 12 }
            }) {
                CLAY_TEXT(CLAY_STRING("AutoScreen Application"), CLAY_TEXT_CONFIG({
                    .textColor = { 255, 255, 255, 255 },
                    .fontSize = 28.0f
                }));
                CLAY_TEXT(CLAY_STRING("Modern UI with SDL3 & Clay Library"), CLAY_TEXT_CONFIG({
                    .textColor = { 180, 180, 200, 255 },
                    .fontSize = 16.0f
                }));
            }
            
            // Content area with side-by-side layout
            CLAY({
                .id = CLAY_ID("content_area"),
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_GROW(0),
                        .height = CLAY_SIZING_GROW(0)
                    },
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                    .childGap = 20
                }
            }) {
                // Left panel - Controls
                CLAY({
                    .id = CLAY_ID("left_panel"),
                    .layout = {
                        .sizing = {
                            .width = CLAY_SIZING_FIXED(250),
                            .height = CLAY_SIZING_GROW(0)
                        },
                        .padding = { 20, 20, 20, 20 },
                        .layoutDirection = CLAY_TOP_TO_BOTTOM,
                        .childGap = 15
                    },
                    .backgroundColor = { 40, 40, 45, 255 },
                    .cornerRadius = { 12, 12, 12, 12 }
                }) {
                    CLAY_TEXT(CLAY_STRING("Controls"), CLAY_TEXT_CONFIG({
                        .textColor = { 255, 255, 255, 255 },
                        .fontSize = 20.0f
                    }));
                    
                    // Button 1
                    CLAY({
                        .id = CLAY_ID("button_1"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_GROW(0),
                                .height = CLAY_SIZING_FIXED(45)
                            },
                            .padding = { 15, 15, 15, 15 }
                        },
                        .backgroundColor = { 70, 130, 180, 255 }, // Steel blue
                        .cornerRadius = { 8, 8, 8, 8 }
                    }) {
                        CLAY_TEXT(CLAY_STRING("Primary Action"), CLAY_TEXT_CONFIG({
                            .textColor = { 255, 255, 255, 255 },
                            .fontSize = 16.0f
                        }));
                    }
                    
                    // Button 2
                    CLAY({
                        .id = CLAY_ID("button_2"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_GROW(0),
                                .height = CLAY_SIZING_FIXED(45)
                            },
                            .padding = { 15, 15, 15, 15 }
                        },
                        .backgroundColor = { 60, 60, 65, 255 }, // Dark gray
                        .cornerRadius = { 8, 8, 8, 8 }
                    }) {
                        CLAY_TEXT(CLAY_STRING("Secondary Action"), CLAY_TEXT_CONFIG({
                            .textColor = { 200, 200, 200, 255 },
                            .fontSize = 16.0f
                        }));
                    }
                    
                    // Info card
                    CLAY({
                        .id = CLAY_ID("info_card"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_GROW(0),
                                .height = CLAY_SIZING_FIXED(120)
                            },
                            .padding = { 15, 15, 15, 15 },
                            .layoutDirection = CLAY_TOP_TO_BOTTOM,
                            .childGap = 8
                        },
                        .backgroundColor = { 50, 50, 55, 255 },
                        .cornerRadius = { 8, 8, 8, 8 }
                    }) {
                        CLAY_TEXT(CLAY_STRING("Status"), CLAY_TEXT_CONFIG({
                            .textColor = { 255, 255, 255, 255 },
                            .fontSize = 14.0f
                        }));
                        CLAY_TEXT(CLAY_STRING("Application running"), CLAY_TEXT_CONFIG({
                            .textColor = { 100, 200, 100, 255 },
                            .fontSize = 12.0f
                        }));
                        CLAY_TEXT(CLAY_STRING("FPS: 60"), CLAY_TEXT_CONFIG({
                            .textColor = { 200, 200, 100, 255 },
                            .fontSize = 12.0f
                        }));
                    }
                }
                
                // Right panel - Content
                CLAY({
                    .id = CLAY_ID("right_panel"),
                    .layout = {
                        .sizing = {
                            .width = CLAY_SIZING_GROW(0),
                            .height = CLAY_SIZING_GROW(0)
                        },
                        .padding = { 20, 20, 20, 20 },
                        .layoutDirection = CLAY_TOP_TO_BOTTOM,
                        .childGap = 20
                    },
                    .backgroundColor = { 35, 35, 40, 255 },
                    .cornerRadius = { 12, 12, 12, 12 }
                }) {
                    CLAY_TEXT(CLAY_STRING("Content Area"), CLAY_TEXT_CONFIG({
                        .textColor = { 255, 255, 255, 255 },
                        .fontSize = 20.0f
                    }));
                    
                    // Feature showcase cards
                    CLAY({
                        .id = CLAY_ID("feature_cards"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_GROW(0),
                                .height = CLAY_SIZING_GROW(0)
                            },
                            .layoutDirection = CLAY_LEFT_TO_RIGHT,
                            .childGap = 15
                        }
                    }) {
                        // Card 1
                        CLAY({
                            .id = CLAY_ID("card_1"),
                            .layout = {
                                .sizing = {
                                    .width = CLAY_SIZING_GROW(0),
                                    .height = CLAY_SIZING_FIXED(150)
                                },
                                .padding = { 20, 20, 20, 20 },
                                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                                .childGap = 10
                            },
                            .backgroundColor = { 80, 60, 120, 255 }, // Purple
                            .cornerRadius = { 10, 10, 10, 10 }
                        }) {
                            CLAY_TEXT(CLAY_STRING("Feature 1"), CLAY_TEXT_CONFIG({
                                .textColor = { 255, 255, 255, 255 },
                                .fontSize = 18.0f
                            }));
                            CLAY_TEXT(CLAY_STRING("Advanced rendering"), CLAY_TEXT_CONFIG({
                                .textColor = { 220, 220, 255, 255 },
                                .fontSize = 14.0f
                            }));
                        }
                        
                        // Card 2
                        CLAY({
                            .id = CLAY_ID("card_2"),
                            .layout = {
                                .sizing = {
                                    .width = CLAY_SIZING_GROW(0),
                                    .height = CLAY_SIZING_FIXED(150)
                                },
                                .padding = { 20, 20, 20, 20 },
                                .layoutDirection = CLAY_TOP_TO_BOTTOM,
                                .childGap = 10
                            },
                            .backgroundColor = { 60, 120, 80, 255 }, // Green
                            .cornerRadius = { 10, 10, 10, 10 }
                        }) {
                            CLAY_TEXT(CLAY_STRING("Feature 2"), CLAY_TEXT_CONFIG({
                                .textColor = { 255, 255, 255, 255 },
                                .fontSize = 18.0f
                            }));
                            CLAY_TEXT(CLAY_STRING("Responsive layout"), CLAY_TEXT_CONFIG({
                                .textColor = { 220, 255, 220, 255 },
                                .fontSize = 14.0f
                            }));
                        }
                    }
                    
                    // Bottom section
                    CLAY({
                        .id = CLAY_ID("bottom_section"),
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_GROW(0),
                                .height = CLAY_SIZING_FIXED(80)
                            },
                            .padding = { 20, 20, 20, 20 },
                            .layoutDirection = CLAY_LEFT_TO_RIGHT,
                            .childGap = 15
                        },
                        .backgroundColor = { 45, 45, 50, 255 },
                        .cornerRadius = { 8, 8, 8, 8 }
                    }) {
                        CLAY_TEXT(CLAY_STRING("Ready to build amazing UIs!"), CLAY_TEXT_CONFIG({
                            .textColor = { 255, 255, 255, 255 },
                            .fontSize = 16.0f
                        }));
                    }
                }
            }
        }
        
        // End layout and get render commands
        Clay_RenderCommandArray renderCommands = Clay_EndLayout();
        
        // Render using SDL
        SDL_Clay_RenderClayCommands(&rendererData, &renderCommands);
        
        // Present the rendered frame
        SDL_RenderPresent(renderer);
        
        // Small delay to prevent excessive CPU usage
        SDL_Delay(16); // ~60 FPS
    }
    
    printf("Clay demo completed successfully!\n");
    
    // Clean up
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
