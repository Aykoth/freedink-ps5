#include <SDL.h>
extern void fd_checkpoint(const char *);
int PS5_Keyboard_Init(void) { fd_checkpoint("optional keyboard disabled for diagnostic\n"); return 0; }
int PS5_Keyboard_Open(void) { return 0; }
void PS5_Keyboard_Close(void) {}
void PS5_Keyboard_PumpEvents(void) {}
SDL_bool PS5_HasScreenKeyboardSupport(void *device) { (void)device; return SDL_FALSE; }
SDL_bool PS5_IsScreenKeyboardShown(void *device, void *window) { (void)device; (void)window; return SDL_FALSE; }
void PS5_ShowScreenKeyboard(void *device, void *window) { (void)device; (void)window; }
void PS5_HideScreenKeyboard(void *device, void *window) { (void)device; (void)window; }
