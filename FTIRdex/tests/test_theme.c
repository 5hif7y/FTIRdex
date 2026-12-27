// Headless test of theme.c: colors, .ini file, HSV conversion and editor mouse
#include "theme.h"
#include "hexcolors.h"
#include <stdio.h>
#include <stdlib.h>

int theme_light = 0; // defined in app_state.c in the application

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static void write_file(const char* path, const char* text) {
    FILE* f = fopen(path, "w");
    if (!f) { failures++; return; }
    fputs(text, f);
    fclose(f);
}

int main(void) {
    const char* path = "test_theme.ini";

    // Defaults
    CHECK(get_theme_color(COLOR_DARK_BG) == COLOR_DARK_BG);
    CHECK(get_theme_color(COLOR_ALERT_GREEN) == COLOR_ALERT_GREEN_ALT);
    CHECK(get_theme_color(0xFF102030) == 0xFF102030);
    theme_light = 1;
    CHECK(get_theme_color(COLOR_WHITE) == COLOR_LIGHT_TEXT_PRIMARY);
    CHECK(get_theme_color(0xFF102030) == 0xFFEFDFCF);
    theme_light = 0;

    // Two keys with the same value would make the second one unreachable
    for (int i = 0; i < ntheme_colors; i++)
        for (int j = i + 1; j < ntheme_colors; j++) CHECK(theme_colors[i].key != theme_colors[j].key);

    // Save, reset and load
    theme_colors[0].dark = 0xFF123456;
    theme_colors[ntheme_colors - 1].light = 0xFF00000A;
    CHECK(theme_save(path));
    theme_reset();
    CHECK(theme_colors[0].dark == COLOR_DARK_BG);
    CHECK(theme_load(path));
    CHECK(theme_colors[0].dark == 0xFF123456);
    CHECK(theme_colors[ntheme_colors - 1].light == 0xFF00000A);

    // Unknown names, broken lines and long lines are ignored
    theme_reset();
    write_file(path, "[theme]\n; x\nbackground = zz, 1\nheader = 112233\nno_such_color = 1, 2\n"
                     "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa = 1, 2\n"
                     "accent=ABCDEF,012345\n");
    CHECK(theme_load(path));
    CHECK(theme_colors[0].dark == COLOR_DARK_BG);
    CHECK(theme_colors[1].dark == COLOR_DARK_HEADER);
    CHECK(theme_colors[3].dark == 0xFFABCDEF && theme_colors[3].light == 0xFF012345);
    remove(path);
    CHECK(!theme_load(path));

    // RGB -> HSV -> RGB gives back the same color
    int worst = 0;
    for (int r = 0; r < 256; r += 5) for (int g = 0; g < 256; g += 5) for (int b = 0; b < 256; b += 5) {
        float h, s, v;
        rgb_to_hsv(0xFF000000u | r << 16 | g << 8 | b, &h, &s, &v);
        uint32_t c = hsv_to_rgb(h, s, v);
        int e = abs((int)(c >> 16 & 255) - r) + abs((int)(c >> 8 & 255) - g) + abs((int)(c & 255) - b);
        if (e > worst) worst = e;
    }
    CHECK(worst == 0);

    // Editor: outside closes it, moving without a drag changes nothing
    theme_reset();
    theme_editor_open(0);
    CHECK(!theme_editor_mouse_down(2, 2, 1100, 750));
    CHECK(theme_editor_mouse_down(200, 100, 1100, 750));
    CHECK(!theme_editor_mouse_move(600, 300, 1100, 750));
    CHECK(theme_colors[0].dark == COLOR_DARK_BG);

    puts(failures ? "FAILED" : "OK");
    return failures != 0;
}
