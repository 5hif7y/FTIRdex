#include "theme.h"
#include "hexcolors.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
  #include <direct.h>
  #define make_dir(path) _mkdir(path)
#else
  #include <sys/stat.h>
  #define make_dir(path) mkdir(path, 0755)
#endif

extern int theme_light; // app_state.c

#define TWO_PI 6.28318530718f

#define THEME_TABLE { \
    { COLOR_DARK_BG,           "background",     "Fondo principal",    COLOR_DARK_BG,           COLOR_LIGHT_BG }, \
    { COLOR_DARK_HEADER,       "header",         "Cabecera",           COLOR_DARK_HEADER,       COLOR_LIGHT_HEADER }, \
    { COLOR_DARK_ZOOM_BG,      "zoom",           "Fondo de zoom",      COLOR_DARK_ZOOM_BG,      COLOR_LIGHT_ZOOM_BG }, \
    { COLOR_DARK_ACCENT,       "accent",         "Acento",             COLOR_DARK_ACCENT,       COLOR_LIGHT_ACCENT }, \
    { COLOR_DARK_HOVER,        "hover",          "Fila resaltada",     COLOR_DARK_HOVER,        COLOR_LIGHT_HOVER }, \
    { COLOR_DARK_BORDER,       "border",         "Borde",              COLOR_DARK_BORDER,       COLOR_LIGHT_BORDER }, \
    { COLOR_DARK_BORDER_INNER, "border_inner",   "Borde interior",     COLOR_DARK_BORDER_INNER, COLOR_LIGHT_BORDER_INNER }, \
    { COLOR_DARK_PANEL_ALT,    "panel",          "Panel alternado",    COLOR_DARK_PANEL_ALT,    COLOR_LIGHT_HEADER }, \
    { COLOR_WHITE,             "text",           "Texto principal",    COLOR_WHITE,             COLOR_LIGHT_TEXT_PRIMARY }, \
    { COLOR_TEXT_MUTED,        "text_secondary", "Texto secundario",   COLOR_TEXT_MUTED,        COLOR_LIGHT_TEXT_SECONDARY }, \
    { COLOR_TEXT_DARK,         "text_muted",     "Texto atenuado",     COLOR_TEXT_DARK,         COLOR_LIGHT_TEXT_MUTED }, \
    { COLOR_ALERT_GREEN,       "green",          "Verde (picos)",      COLOR_ALERT_GREEN_ALT,   COLOR_ALERT_GREEN_LIGHT }, \
    { COLOR_ALERT_RED,         "red",            "Rojo (alertas)",     COLOR_ALERT_RED_ALT,     COLOR_ALERT_RED_LIGHT }, \
    { COLOR_CYAN,              "cyan",           "Cian",               COLOR_CYAN,              COLOR_CYAN_LIGHT }, \
    { COLOR_YELLOW,            "yellow",         "Amarillo (avisos)",  COLOR_YELLOW,            0xFF0000FF }, \
    { COLOR_ORANGE,            "orange",         "Naranja (valles)",   COLOR_ORANGE,            0xFF005AFF }, \
    { COLOR_UI_GREEN_BTN,      "button_process", "Boton Procesar",     COLOR_UI_GREEN_BTN,      COLOR_UI_GREEN_BTN }, \
    { COLOR_UI_RED_BTN,        "button_delete",  "Boton Eliminar",     COLOR_UI_RED_BTN,        COLOR_UI_RED_BTN }, \
}

static const ThemeColor default_colors[] = THEME_TABLE;
ThemeColor theme_colors[] = THEME_TABLE;
const int ntheme_colors = (int)(sizeof(default_colors) / sizeof(default_colors[0]));

uint32_t get_theme_color(uint32_t color) {
    for (int i = 0; i < ntheme_colors; i++) {
        if (theme_colors[i].key == color) return theme_light ? theme_colors[i].light : theme_colors[i].dark;
    }
    return theme_light ? color ^ 0x00FFFFFF : color;
}

void theme_reset(void) {
    memcpy(theme_colors, default_colors, sizeof(default_colors));
}

int theme_load(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char id[32];
        unsigned int dark, light;
        if (sscanf(line, " %31[a-z_] = %6x , %6x", id, &dark, &light) != 3) continue;
        for (int i = 0; i < ntheme_colors; i++) {
            if (strcmp(theme_colors[i].id, id) == 0) {
                theme_colors[i].dark = 0xFF000000u | dark;
                theme_colors[i].light = 0xFF000000u | light;
            }
        }
    }
    fclose(f);
    return 1;
}

int theme_save(const char* path) {
    FILE* f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "; FTIRdex theme: name = dark, light (RRGGBB)\n[theme]\n");
    for (int i = 0; i < ntheme_colors; i++) {
        fprintf(f, "%s = %06X, %06X\n", theme_colors[i].id,
                (unsigned)(theme_colors[i].dark & 0xFFFFFF), (unsigned)(theme_colors[i].light & 0xFFFFFF));
    }
    return fclose(f) == 0;
}

const char* theme_user_path(void) {
    static char path[512] = "";
    if (path[0]) return path;
    char dir[480];
#ifdef _WIN32
    const char* base = getenv("APPDATA");
    snprintf(dir, sizeof(dir), "%s/FTIRdex", base ? base : ".");
#else
    const char* base = getenv("HOME");
    snprintf(dir, sizeof(dir), "%s/.config", base ? base : ".");
    make_dir(dir);
    snprintf(dir, sizeof(dir), "%s/.config/FTIRdex", base ? base : ".");
#endif
    make_dir(dir);
    snprintf(path, sizeof(path), "%s/theme.ini", dir);
    return path;
}

uint32_t hsv_to_rgb(float h, float s, float v) {
    float c[3];
    for (int i = 0; i < 3; i++) {
        // Distance in hue to red, green and blue
        float d = h * 6.0f - 2.0f * i;
        if (d > 3.0f) d -= 6.0f;
        if (d < -3.0f) d += 6.0f;
        float k = 2.0f - fabsf(d);
        if (k < 0.0f) k = 0.0f;
        if (k > 1.0f) k = 1.0f;
        c[i] = v * (1.0f - s + s * k);
    }
    return 0xFF000000u | ((uint32_t)(c[0] * 255.0f + 0.5f) << 16) | ((uint32_t)(c[1] * 255.0f + 0.5f) << 8) | (uint32_t)(c[2] * 255.0f + 0.5f);
}

void rgb_to_hsv(uint32_t rgb, float* h, float* s, float* v) {
    float r = ((rgb >> 16) & 0xFF) / 255.0f, g = ((rgb >> 8) & 0xFF) / 255.0f, b = (rgb & 0xFF) / 255.0f;
    float max = r > g ? (r > b ? r : b) : (g > b ? g : b);
    float min = r < g ? (r < b ? r : b) : (g < b ? g : b);
    float d = max - min;
    *v = max;
    *s = max > 0.0f ? d / max : 0.0f;
    if (d <= 0.0f) *h = 0.0f;
    else if (max == r) *h = (g - b) / d / 6.0f;
    else if (max == g) *h = ((b - r) / d + 2.0f) / 6.0f;
    else *h = ((r - g) / d + 4.0f) / 6.0f;
    if (*h < 0.0f) *h += 1.0f;
}

// ---------------------------------------------------------------------------
// Editor: a table with the colors on the left, a color wheel on the right
// ---------------------------------------------------------------------------
enum { DRAG_NONE, DRAG_WHEEL, DRAG_SLIDER };

static int selected = 0, selected_light = 0, dragging = DRAG_NONE, dirty = 0;
static float hue = 0.0f, sat = 0.0f, val = 1.0f;

// Shared by the drawing and the mouse, so that they cannot disagree
typedef struct {
    int x, y, w, h;               // panel
    int rows_y, row_h;            // table
    int dark_x, light_x, cell_w, cell_h;
    int radius, cx, cy;           // wheel
    int sx, sy, sw, sh;           // brightness slider
    int bx, by, bw, bh;           // reset button
} Layout;

static Layout layout(int w, int h) {
    Layout l;
    l.w = w < 760 ? w - 20 : 740;
    l.x = (w - l.w) / 2;
    l.y = 90;
    l.h = h - l.y - 20;
    if (l.h > 540) l.h = 540;
    l.row_h = (l.h - 60) / ntheme_colors;
    if (l.row_h < 12) l.row_h = 12;
    l.rows_y = l.y + 45;
    l.dark_x = l.x + 180;
    l.light_x = l.x + 250;
    l.cell_w = 40;
    l.cell_h = l.row_h - 5;
    int room = l.w - 330 - 80;
    l.radius = room / 2;
    if (l.radius > 120) l.radius = 120;
    if (l.radius > (l.h - 110) / 2) l.radius = (l.h - 110) / 2;
    if (l.radius < 20) l.radius = 20;
    l.cx = l.x + 330 + l.radius;
    l.cy = l.y + 45 + l.radius;
    l.sx = l.cx + l.radius + 25;
    l.sy = l.cy - l.radius;
    l.sw = 25;
    l.sh = 2 * l.radius;
    l.bx = l.cx - l.radius;
    l.by = l.sy + l.sh + 25;
    l.bw = 2 * l.radius + 50;
    l.bh = 26;
    return l;
}

static int inside(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static uint32_t* selected_color(void) {
    return selected_light ? &theme_colors[selected].light : &theme_colors[selected].dark;
}

static void select_color(int i, int light) {
    selected = i;
    selected_light = light;
    rgb_to_hsv(*selected_color(), &hue, &sat, &val);
}

void theme_editor_open(int light) {
    dragging = DRAG_NONE;
    select_color(0, light);
}

static void pick(const Layout* l, int x, int y) {
    if (dragging == DRAG_WHEEL) {
        float dx = (float)(x - l->cx), dy = (float)(y - l->cy);
        hue = atan2f(dy, dx) / TWO_PI;
        if (hue < 0.0f) hue += 1.0f;
        sat = sqrtf(dx * dx + dy * dy) / l->radius;
        if (sat > 1.0f) sat = 1.0f;
    } else {
        val = 1.0f - (float)(y - l->sy) / l->sh;
        if (val < 0.0f) val = 0.0f;
        if (val > 1.0f) val = 1.0f;
    }
    *selected_color() = hsv_to_rgb(hue, sat, val);
    dirty = 1;
}

int theme_editor_mouse_down(int x, int y, int w, int h) {
    Layout l = layout(w, h);
    if (!inside(x, y, l.x, l.y, l.w, l.h)) return 0;

    for (int i = 0; i < ntheme_colors; i++) {
        int ry = l.rows_y + i * l.row_h;
        if (inside(x, y, l.dark_x, ry, l.cell_w, l.cell_h)) select_color(i, 0);
        if (inside(x, y, l.light_x, ry, l.cell_w, l.cell_h)) select_color(i, 1);
    }
    int dx = x - l.cx, dy = y - l.cy;
    if (dx * dx + dy * dy <= l.radius * l.radius) dragging = DRAG_WHEEL;
    else if (inside(x, y, l.sx, l.sy, l.sw, l.sh)) dragging = DRAG_SLIDER;
    if (dragging) pick(&l, x, y);

    if (inside(x, y, l.bx, l.by, l.bw, l.bh)) {
        theme_reset();
        select_color(selected, selected_light);
        dirty = 1;
    }
    return 1;
}

int theme_editor_mouse_move(int x, int y, int w, int h) {
    if (!dragging) return 0;
    Layout l = layout(w, h);
    pick(&l, x, y);
    return 1;
}

void theme_editor_mouse_up(void) {
    dragging = DRAG_NONE;
    if (dirty && theme_save(theme_user_path())) dirty = 0;
}

static void text(GW_Window* win, GW_Font* font, int x, int y, const char* utf8, uint32_t color) {
    wchar_t wide[128] = {0};
    GW_UTF8ToWide(utf8, wide, 128);
    GW_DrawText(win, font, x, y, wide, get_theme_color(color));
}

void theme_editor_draw(GW_Window* win, GW_Font* font, int w, int h) {
    Layout l = layout(w, h);

    GW_Clear(win, get_theme_color(COLOR_DARK_ZOOM_BG));
    text(win, font, l.x, 55, "Editor de temas (click izquierdo fuera del panel para salir)", COLOR_DARK_ACCENT);
    GW_FillRect(win, l.x, l.y, l.w, l.h, get_theme_color(COLOR_DARK_BG));
    GW_DrawRect(win, l.x, l.y, l.w, l.h, get_theme_color(COLOR_DARK_BORDER));

    text(win, font, l.x + 15, l.y + 15, "Entidad", COLOR_WHITE);
    text(win, font, l.dark_x, l.y + 15, "Oscuro", COLOR_WHITE);
    text(win, font, l.light_x, l.y + 15, "Claro", COLOR_WHITE);
    for (int i = 0; i < ntheme_colors; i++) {
        int y = l.rows_y + i * l.row_h;
        text(win, font, l.x + 15, y, theme_colors[i].label, i == selected ? COLOR_WHITE : COLOR_TEXT_MUTED);
        for (int light = 0; light < 2; light++) {
            int x = light ? l.light_x : l.dark_x;
            int on = i == selected && light == selected_light;
            GW_FillRect(win, x, y, l.cell_w, l.cell_h, light ? theme_colors[i].light : theme_colors[i].dark);
            GW_DrawRect(win, x, y, l.cell_w, l.cell_h, get_theme_color(COLOR_DARK_BORDER_INNER));
            if (on) GW_DrawRect(win, x - 2, y - 2, l.cell_w + 4, l.cell_h + 4, get_theme_color(COLOR_DARK_ACCENT));
        }
    }

    for (int dy = -l.radius; dy <= l.radius; dy++) {
        for (int dx = -l.radius; dx <= l.radius; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 > l.radius * l.radius) continue;
            float a = atan2f((float)dy, (float)dx) / TWO_PI;
            if (a < 0.0f) a += 1.0f;
            GW_DrawPixel(win, l.cx + dx, l.cy + dy, hsv_to_rgb(a, sqrtf((float)d2) / l.radius, val));
        }
    }
    int mx = l.cx + (int)(cosf(hue * TWO_PI) * sat * l.radius);
    int my = l.cy + (int)(sinf(hue * TWO_PI) * sat * l.radius);
    GW_DrawRect(win, mx - 4, my - 4, 9, 9, 0xFF000000);
    GW_DrawRect(win, mx - 3, my - 3, 7, 7, 0xFFFFFFFF);

    for (int i = 0; i < l.sh; i++) {
        GW_FillRect(win, l.sx, l.sy + i, l.sw, 1, hsv_to_rgb(hue, sat, 1.0f - (float)i / l.sh));
    }
    int ty = l.sy + (int)((1.0f - val) * l.sh);
    GW_FillRect(win, l.sx - 3, ty - 2, l.sw + 6, 5, get_theme_color(COLOR_WHITE));

    GW_FillRect(win, l.bx, l.by, l.bw, l.bh, get_theme_color(COLOR_DARK_HEADER));
    GW_DrawRect(win, l.bx, l.by, l.bw, l.bh, get_theme_color(COLOR_DARK_BORDER));
    text(win, font, l.bx + 10, l.by + 5, "Restaurar colores originales", COLOR_WHITE);

    GW_Present(win);
}
