#ifndef IO_H
#define IO_H

#include <stdbool.h>
#include <SDL3/SDL.h>
#include "state.h"

#ifdef _WIN32
#include <windows.h>
#endif

// Global hook variables
extern bool hooksInitialized;
extern HHOOK mouseHook;
extern HHOOK keyboardHook;
extern HANDLE hookThread;
extern bool hookThreadRunning;

// Global capture folder name
extern char captureFolderName[256];

// Global profile folder name
extern char profileFolderName[256];

// Function declarations
void SendKeyCommand(char key, UINT modifierKey);
bool ParseKeyCommandFromFilename(const char* filename, char* key, UINT* modifierKey);
void EnableHooks(void);
void DisableHooks(void);
void ToggleHooks(void);
void ToggleLearning(void);
void ReloadAllImages(void);
bool RenameImageFile(WatchArea* area, int imageIndex, const char* newFilename);
void HandleSDLInput(void);
bool CheckHookCommand(HookCommand* command, WPARAM wParam, LPARAM lParam);
void ProcessHookCommand(HookCommand* command, WatchArea* area);
const char* GetHookCommandDescription(HookCommand* command);

// Windows hook functions
#ifdef _WIN32
LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK KeyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam);
DWORD WINAPI HookThreadProc(LPVOID lpParam);
#endif

// Screenshot functionality
#ifdef _WIN32
void CreateCaptureFolder(const char* folderName);
void GetTimestamp(char* buffer, size_t size);
void LogToNotes(const char* message);
void CaptureScreenSection(int x, int y, int width, int height, const char* filename);
void TakeScreenshot(void);
#endif

// Watch area functionality
void CreateProfileDirectory(void);
void CreateWatchFolder(int x, int y, int width, int height);
BYTE* CaptureWatchArea(WatchArea* area);
int CompareBitmaps(BYTE* pixels1, BYTE* pixels2, int width, int height, int skip);
int CompareBitmapsWithOffset(BYTE* pixels1, BYTE* pixels2, int width, int height, int skip, int offsetX, int offsetY);
int ReadBitmapFile(const char* filename, BYTE** pixelData, int* width, int* height);
int LoadWatchAreaImages(WatchArea* area);
void FreeWatchAreaImages(WatchArea* area);
int FindMatchingWatchImage(WatchArea* area, BYTE* currentPixels, int width, int height);
void SaveWatchImage(int x, int y, int width, int height, BYTE* imageData, const char* areaName);
void ProcessWatchArea(WatchArea* area, SDL_Renderer* renderer, bool isLearningEnabled);

// SDL texture creation
SDL_Texture* CreateTextureFromImageData(SDL_Renderer* renderer, BYTE* imageData, int width, int height);

#endif // IO_H
