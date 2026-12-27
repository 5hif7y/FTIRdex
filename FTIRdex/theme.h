#ifndef THEME_H
#define THEME_H

#include "gw.h"
#include <stdint.h>

// Interface colors, one for dark mode and one for light mode. The rest of the
// code keeps drawing with the COLOR_* constants of hexcolors.h, which are the
// keys of this table.
typedef struct {
    uint32_t key;      // COLOR_* constant
    const char* id;    // name in the .ini file
    const char* label; // name in the editor
    uint32_t dark;
    uint32_t light;
} ThemeColor;

extern ThemeColor theme_colors[];
extern const int ntheme_colors;

// Color to show for a COLOR_* constant in the current mode. Colors that are
// not in the table are returned as they are in dark mode, inverted in light mode.
uint32_t get_theme_color(uint32_t color);

void theme_reset(void);
int theme_load(const char* path); // 1 if the file could be read
int theme_save(const char* path); // 1 if the file could be written

// Per-user file: %APPDATA%\FTIRdex\theme.ini, or ~/.config/FTIRdex/theme.ini
const char* theme_user_path(void);

uint32_t hsv_to_rgb(float h, float s, float v); // each in 0..1
void rgb_to_hsv(uint32_t rgb, float* h, float* s, float* v);

// Editor (zoom_mode 5)
void theme_editor_open(int light);
void theme_editor_draw(GW_Window* win, GW_Font* font, int w, int h);
// 0 if the click was outside of the editor
int theme_editor_mouse_down(int x, int y, int w, int h);
// 1 if something changed and has to be drawn again
int theme_editor_mouse_move(int x, int y, int w, int h);
// Ends the drag and saves the theme if it changed
void theme_editor_mouse_up(void);

#endif // THEME_H
