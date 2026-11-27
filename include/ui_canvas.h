#ifndef CHIPTUNE_UI_CANVAS_H
#define CHIPTUNE_UI_CANVAS_H

#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* 0x00RRGGBB colors for Windows 32bpp DIB backbuffer */
#define UI_COL_BG        0x000F172Au
#define UI_COL_PANEL     0x001E293Bu
#define UI_COL_PANEL_ALT 0x00162032u
#define UI_COL_BORDER    0x00334155u
#define UI_COL_TEXT      0x00F8FAFCu
#define UI_COL_MUTED     0x0094A3B8u
#define UI_COL_CYAN      0x0038BDF8u
#define UI_COL_GREEN     0x0034D399u
#define UI_COL_AMBER     0x00FBBF24u
#define UI_COL_PURPLE    0x00C084FCu
#define UI_COL_GRID      0x001E293Bu

typedef struct {
    int x;
    int y;
    int w;
    int h;
} UiRect;

typedef struct {
    uint32_t *pixels;
    int width;
    int height;
} UiCanvas;

typedef void (*UiParamSetFn)(void *ctx, uint32_t param_id, double value);

static inline bool ui_rect_contains(UiRect r, int px, int py) {
    return px >= r.x && px < (r.x + r.w) && py >= r.y && py < (r.y + r.h);
}

static inline void ui_put_pixel(const UiCanvas *c, int x, int y, uint32_t color) {
    if (x >= 0 && x < c->width && y >= 0 && y < c->height) {
        c->pixels[y * c->width + x] = color;
    }
}

static inline void ui_fill_rect(const UiCanvas *c, UiRect r, uint32_t color) {
    int x0 = (r.x < 0) ? 0 : r.x;
    int y0 = (r.y < 0) ? 0 : r.y;
    int x1 = (r.x + r.w > c->width) ? c->width : (r.x + r.w);
    int y1 = (r.y + r.h > c->height) ? c->height : (r.y + r.h);
    for (int y = y0; y < y1; ++y) {
        uint32_t *row = c->pixels + y * c->width;
        for (int x = x0; x < x1; ++x) {
            row[x] = color;
        }
    }
}

static inline void ui_stroke_rect(const UiCanvas *c, UiRect r, uint32_t color) {
    ui_fill_rect(c, (UiRect){r.x, r.y, r.w, 1}, color);
    ui_fill_rect(c, (UiRect){r.x, r.y + r.h - 1, r.w, 1}, color);
    ui_fill_rect(c, (UiRect){r.x, r.y, 1, r.h}, color);
    ui_fill_rect(c, (UiRect){r.x + r.w - 1, r.y, 1, r.h}, color);
}

static inline void ui_draw_line(const UiCanvas *c, int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    for (;;) {
        ui_put_pixel(c, x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static inline void ui_fill_circle(const UiCanvas *c, int cx, int cy, int radius, uint32_t color) {
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx * dx + dy * dy <= radius * radius) {
                ui_put_pixel(c, cx + dx, cy + dy, color);
            }
        }
    }
}

/* Compact 5x7 bitmap font (5 columns, 7 rows; LSB = top row) */
static inline void ui_glyph_5x7(char ch, uint8_t cols[5]) {
    unsigned char u = (unsigned char)toupper((unsigned char)ch);
    static const uint8_t empty[5] = {0, 0, 0, 0, 0};
    for (int i = 0; i < 5; ++i) cols[i] = empty[i];

    switch (u) {
        case '0': cols[0]=0x3E; cols[1]=0x51; cols[2]=0x49; cols[3]=0x45; cols[4]=0x3E; break;
        case '1': cols[0]=0x00; cols[1]=0x42; cols[2]=0x7F; cols[3]=0x40; cols[4]=0x00; break;
        case '2': cols[0]=0x42; cols[1]=0x61; cols[2]=0x51; cols[3]=0x49; cols[4]=0x46; break;
        case '3': cols[0]=0x21; cols[1]=0x41; cols[2]=0x45; cols[3]=0x4B; cols[4]=0x31; break;
        case '4': cols[0]=0x18; cols[1]=0x14; cols[2]=0x12; cols[3]=0x7F; cols[4]=0x10; break;
        case '5': cols[0]=0x27; cols[1]=0x45; cols[2]=0x45; cols[3]=0x45; cols[4]=0x39; break;
        case '6': cols[0]=0x3C; cols[1]=0x4A; cols[2]=0x49; cols[3]=0x49; cols[4]=0x30; break;
        case '7': cols[0]=0x01; cols[1]=0x71; cols[2]=0x09; cols[3]=0x05; cols[4]=0x03; break;
        case '8': cols[0]=0x36; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x36; break;
        case '9': cols[0]=0x06; cols[1]=0x49; cols[2]=0x49; cols[3]=0x29; cols[4]=0x1E; break;
        case 'A': cols[0]=0x7E; cols[1]=0x11; cols[2]=0x11; cols[3]=0x11; cols[4]=0x7E; break;
        case 'B': cols[0]=0x7F; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x36; break;
        case 'C': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x41; cols[3]=0x41; cols[4]=0x22; break;
        case 'D': cols[0]=0x7F; cols[1]=0x41; cols[2]=0x41; cols[3]=0x22; cols[4]=0x1C; break;
        case 'E': cols[0]=0x7F; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x41; break;
        case 'F': cols[0]=0x7F; cols[1]=0x09; cols[2]=0x09; cols[3]=0x09; cols[4]=0x01; break;
        case 'G': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x49; cols[3]=0x49; cols[4]=0x7A; break;
        case 'H': cols[0]=0x7F; cols[1]=0x08; cols[2]=0x08; cols[3]=0x08; cols[4]=0x7F; break;
        case 'I': cols[0]=0x00; cols[1]=0x41; cols[2]=0x7F; cols[3]=0x41; cols[4]=0x00; break;
        case 'J': cols[0]=0x20; cols[1]=0x40; cols[2]=0x41; cols[3]=0x3F; cols[4]=0x01; break;
        case 'K': cols[0]=0x7F; cols[1]=0x08; cols[2]=0x14; cols[3]=0x22; cols[4]=0x41; break;
        case 'L': cols[0]=0x7F; cols[1]=0x40; cols[2]=0x40; cols[3]=0x40; cols[4]=0x40; break;
        case 'M': cols[0]=0x7F; cols[1]=0x02; cols[2]=0x0C; cols[3]=0x02; cols[4]=0x7F; break;
        case 'N': cols[0]=0x7F; cols[1]=0x04; cols[2]=0x08; cols[3]=0x10; cols[4]=0x7F; break;
        case 'O': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x41; cols[3]=0x41; cols[4]=0x3E; break;
        case 'P': cols[0]=0x7F; cols[1]=0x09; cols[2]=0x09; cols[3]=0x09; cols[4]=0x06; break;
        case 'Q': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x51; cols[3]=0x21; cols[4]=0x5E; break;
        case 'R': cols[0]=0x7F; cols[1]=0x09; cols[2]=0x19; cols[3]=0x29; cols[4]=0x46; break;
        case 'S': cols[0]=0x46; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x31; break;
        case 'T': cols[0]=0x01; cols[1]=0x01; cols[2]=0x7F; cols[3]=0x01; cols[4]=0x01; break;
        case 'U': cols[0]=0x3F; cols[1]=0x40; cols[2]=0x40; cols[3]=0x40; cols[4]=0x3F; break;
        case 'V': cols[0]=0x1F; cols[1]=0x20; cols[2]=0x40; cols[3]=0x20; cols[4]=0x1F; break;
        case 'W': cols[0]=0x3F; cols[1]=0x40; cols[2]=0x38; cols[3]=0x40; cols[4]=0x3F; break;
        case 'X': cols[0]=0x63; cols[1]=0x14; cols[2]=0x08; cols[3]=0x14; cols[4]=0x63; break;
        case 'Y': cols[0]=0x07; cols[1]=0x08; cols[2]=0x70; cols[3]=0x08; cols[4]=0x07; break;
        case 'Z': cols[0]=0x61; cols[1]=0x51; cols[2]=0x49; cols[3]=0x45; cols[4]=0x43; break;
        case '.': cols[0]=0x00; cols[1]=0x60; cols[2]=0x60; cols[3]=0x00; cols[4]=0x00; break;
        case ':': cols[0]=0x00; cols[1]=0x36; cols[2]=0x36; cols[3]=0x00; cols[4]=0x00; break;
        case '-': cols[0]=0x08; cols[1]=0x08; cols[2]=0x08; cols[3]=0x08; cols[4]=0x08; break;
        case '+': cols[0]=0x08; cols[1]=0x08; cols[2]=0x3E; cols[3]=0x08; cols[4]=0x08; break;
        case '/': cols[0]=0x20; cols[1]=0x10; cols[2]=0x08; cols[3]=0x04; cols[4]=0x02; break;
        case '%': cols[0]=0x23; cols[1]=0x13; cols[2]=0x08; cols[3]=0x64; cols[4]=0x62; break;
        default:  break;
    }
}

static inline void ui_draw_text(const UiCanvas *c, int x, int y, const char *text,
                                uint32_t color, int scale) {
    if (text == NULL || scale < 1) {
        return;
    }
    int cur_x = x;
    for (const char *p = text; *p != '\0'; ++p) {
        uint8_t cols[5];
        ui_glyph_5x7(*p, cols);
        for (int col = 0; col < 5; ++col) {
            for (int row = 0; row < 7; ++row) {
                if (cols[col] & (1u << row)) {
                    ui_fill_rect(c, (UiRect){cur_x + col * scale, y + row * scale, scale, scale}, color);
                }
            }
        }
        cur_x += 6 * scale;
    }
}

static inline void ui_draw_slider(const UiCanvas *c, UiRect track, double norm_val,
                                  uint32_t fill_col, const char *label, const char *val_text) {
    if (norm_val < 0.0) norm_val = 0.0;
    if (norm_val > 1.0) norm_val = 1.0;

    if (label != NULL) {
        ui_draw_text(c, track.x, track.y - 12, label, UI_COL_MUTED, 1);
    }
    if (val_text != NULL) {
        int tx = track.x + track.w - (int)strlen(val_text) * 6;
        ui_draw_text(c, tx, track.y - 12, val_text, UI_COL_TEXT, 1);
    }

    ui_fill_rect(c, track, UI_COL_BG);
    ui_stroke_rect(c, track, UI_COL_BORDER);

    int fill_w = (int)((double)(track.w - 2) * norm_val);
    if (fill_w > 0) {
        ui_fill_rect(c, (UiRect){track.x + 1, track.y + 1, fill_w, track.h - 2}, fill_col);
    }
    int knob_x = track.x + 1 + fill_w - 3;
    ui_fill_rect(c, (UiRect){knob_x, track.y - 2, 6, track.h + 4}, UI_COL_TEXT);
}

static inline void ui_draw_toggle(const UiCanvas *c, UiRect r, bool active,
                                  const char *text, uint32_t active_col) {
    ui_fill_rect(c, r, active ? active_col : UI_COL_BG);
    ui_stroke_rect(c, r, active ? active_col : UI_COL_BORDER);
    int text_w = (int)strlen(text) * 6;
    int tx = r.x + (r.w - text_w) / 2;
    int ty = r.y + (r.h - 7) / 2;
    ui_draw_text(c, tx, ty, text, active ? UI_COL_BG : UI_COL_MUTED, 1);
}

#endif /* CHIPTUNE_UI_CANVAS_H */
