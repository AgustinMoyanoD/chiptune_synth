#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>

#include "effect_view.h"
#include "envelope_view.h"
#include "gui.h"
#include "oscillator_view.h"
#include "preset_view.h"
#include "ui_canvas.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Shared plugin state layout accessed by gui_win32.c (defined in clap_plugin.c). */
typedef struct {
    clap_plugin_t plugin;
    const clap_host_t *host;
    Synth synth;
    OscScopeBuffer scope;
    UiParamQueue ui_to_audio;
    ChiptuneGui *gui;
    double sample_rate;
    bool active;
    int current_preset;
} ChiptuneClapPluginState;

struct ChiptuneGui {
    ChiptuneClapPluginState *plug;
    HWND hwnd;
    HBITMAP dib;
    HDC mem_dc;
    uint32_t *pixels;
    uint32_t width;
    uint32_t height;
    bool is_floating;

    PresetViewState preset_state;
    OscillatorViewState osc_state;
    EnvelopeViewState env_state;
    EffectViewState fx_state;
};

static const char *k_wnd_class_name = "ChiptuneSynthClapGuiClass";

static void gui_layout_rects(uint32_t w, uint32_t h, UiRect *preset_r,
                             UiRect *osc_r, UiRect *env_r, UiRect *fx_r) {
    (void)h;
    int pad = 12;
    int inner_w = (int)w - pad * 2;
    *preset_r = (UiRect){pad, 8, inner_w, 36};
    *osc_r    = (UiRect){pad, 52, inner_w, 182};
    *env_r    = (UiRect){pad, 244, inner_w, 160};
    *fx_r     = (UiRect){pad, 414, inner_w, 156};
}

static void gui_on_param_change(void *ctx, uint32_t param_id, double value) {
    ChiptuneGui *gui = (ChiptuneGui *)ctx;
    if (gui == NULL || gui->plug == NULL) {
        return;
    }

    ui_param_queue_push(&gui->plug->ui_to_audio, param_id, value);

    const clap_host_t *host = gui->plug->host;
    if (host != NULL && host->get_extension != NULL) {
        const clap_host_params_t *hp =
            (const clap_host_params_t *)host->get_extension(host, CLAP_EXT_PARAMS);
        if (hp != NULL && hp->request_flush != NULL) {
            hp->request_flush(host);
        }
    }
}

static void gui_render(ChiptuneGui *gui) {
    if (gui == NULL || gui->pixels == NULL || gui->plug == NULL) {
        return;
    }

    UiCanvas canvas = {
        .pixels = gui->pixels,
        .width = (int)gui->width,
        .height = (int)gui->height
    };

    ui_fill_rect(&canvas, (UiRect){0, 0, canvas.width, canvas.height}, UI_COL_BG);

    UiRect preset_r, osc_r, env_r, fx_r;
    gui_layout_rects(gui->width, gui->height, &preset_r, &osc_r, &env_r, &fx_r);

    preset_view_draw(&canvas, preset_r, &gui->preset_state);
    oscillator_view_draw(&canvas, osc_r, &gui->plug->synth, &gui->plug->scope);
    envelope_view_draw(&canvas, env_r, &gui->plug->synth);
    effect_view_draw(&canvas, fx_r, &gui->plug->synth);
    preset_view_draw_dropdown(&canvas, preset_r, &gui->preset_state);
}

static void gui_handle_mouse(ChiptuneGui *gui, int mx, int my, bool down, bool move) {
    if (gui == NULL || gui->plug == NULL) {
        return;
    }

    UiRect preset_r, osc_r, env_r, fx_r;
    gui_layout_rects(gui->width, gui->height, &preset_r, &osc_r, &env_r, &fx_r);

    bool dirty = false;
    if (!move && down) {
        bool consumed = false;
        dirty |= preset_view_mouse(&gui->preset_state, preset_r, &gui->plug->synth,
                                   mx, my, down, gui_on_param_change, gui, &consumed);
        if (consumed) {
            if (gui->hwnd != NULL) {
                if (gui->preset_state.editing_name) {
                    SetFocus(gui->hwnd);
                }
                InvalidateRect(gui->hwnd, NULL, FALSE);
            }
            return;
        }
    }

    dirty |= oscillator_view_mouse(&gui->osc_state, osc_r, &gui->plug->synth,
                                   mx, my, down, move, gui_on_param_change, gui);
    dirty |= envelope_view_mouse(&gui->env_state, env_r, &gui->plug->synth,
                                 mx, my, down, move, gui_on_param_change, gui);
    dirty |= effect_view_mouse(&gui->fx_state, fx_r, &gui->plug->synth,
                               mx, my, down, move, gui_on_param_change, gui);

    if (dirty && gui->hwnd != NULL) {
        InvalidateRect(gui->hwnd, NULL, FALSE);
    }
}

static LRESULT CALLBACK gui_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ChiptuneGui *gui = (ChiptuneGui *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_TIMER:
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (gui != NULL && gui->mem_dc != NULL) {
                gui_render(gui);
                BitBlt(hdc, 0, 0, (int)gui->width, (int)gui->height, gui->mem_dc, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_LBUTTONDOWN:
            SetCapture(hwnd);
            gui_handle_mouse(gui, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true, false);
            return 0;

        case WM_MOUSEMOVE:
            if (wParam & MK_LBUTTON) {
                gui_handle_mouse(gui, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true, true);
            }
            return 0;

        case WM_LBUTTONUP:
            ReleaseCapture();
            gui_handle_mouse(gui, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), false, false);
            return 0;

        case WM_KEYDOWN:
            if (gui != NULL && gui->plug != NULL) {
                bool handled = false;
                if (wParam == VK_RETURN) {
                    handled = preset_view_key(&gui->preset_state, &gui->plug->synth, 0u, true, false, false);
                } else if (wParam == VK_ESCAPE) {
                    handled = preset_view_key(&gui->preset_state, &gui->plug->synth, 0u, false, true, false);
                } else if (wParam == VK_BACK) {
                    handled = preset_view_key(&gui->preset_state, &gui->plug->synth, 0u, false, false, true);
                }
                if (handled) {
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            return DefWindowProcA(hwnd, msg, wParam, lParam);

        case WM_CHAR:
            if (gui != NULL && gui->plug != NULL && wParam >= 32u && wParam < 127u) {
                if (preset_view_key(&gui->preset_state, &gui->plug->synth,
                                    (unsigned int)wParam, false, false, false)) {
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            return DefWindowProcA(hwnd, msg, wParam, lParam);

        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
}

static void gui_register_class(void) {
    WNDCLASSEXA wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = gui_wnd_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = k_wnd_class_name;
    RegisterClassExA(&wc);
}

static bool gui_alloc_backbuffer(ChiptuneGui *gui, uint32_t w, uint32_t h) {
    if (gui->dib != NULL) {
        DeleteObject(gui->dib);
        gui->dib = NULL;
    }
    if (gui->mem_dc != NULL) {
        DeleteDC(gui->mem_dc);
        gui->mem_dc = NULL;
    }

    HDC screen_dc = GetDC(NULL);
    gui->mem_dc = CreateCompatibleDC(screen_dc);
    ReleaseDC(NULL, screen_dc);
    if (gui->mem_dc == NULL) {
        return false;
    }

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = (LONG)w;
    bmi.bmiHeader.biHeight = -(LONG)h; /* top-down */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void *bits = NULL;
    gui->dib = CreateDIBSection(gui->mem_dc, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (gui->dib == NULL || bits == NULL) {
        DeleteDC(gui->mem_dc);
        gui->mem_dc = NULL;
        return false;
    }

    SelectObject(gui->mem_dc, gui->dib);
    gui->pixels = (uint32_t *)bits;
    gui->width = w;
    gui->height = h;
    return true;
}

/* ---------------- CLAP GUI Extension Callbacks ---------------- */

static bool gui_is_api_supported(const clap_plugin_t *plugin, const char *api, bool is_floating) {
    (void)plugin;
    (void)is_floating;
    return api != NULL && strcmp(api, CLAP_WINDOW_API_WIN32) == 0;
}

static bool gui_get_preferred_api(const clap_plugin_t *plugin, const char **api, bool *is_floating) {
    (void)plugin;
    *api = CLAP_WINDOW_API_WIN32;
    *is_floating = false;
    return true;
}

static bool gui_create(const clap_plugin_t *plugin, const char *api, bool is_floating) {
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug == NULL || !gui_is_api_supported(plugin, api, is_floating)) {
        return false;
    }

    if (plug->gui != NULL) {
        return true;
    }

    ChiptuneGui *gui = (ChiptuneGui *)calloc(1u, sizeof(*gui));
    if (gui == NULL) {
        return false;
    }

    gui->plug = plug;
    gui->is_floating = is_floating;
    preset_view_init(&gui->preset_state);
    oscillator_view_init(&gui->osc_state);
    envelope_view_init(&gui->env_state);
    effect_view_init(&gui->fx_state);

    if (!gui_alloc_backbuffer(gui, GUI_DEFAULT_WIDTH, GUI_DEFAULT_HEIGHT)) {
        free(gui);
        return false;
    }

    gui_register_class();

    DWORD style = is_floating ? WS_OVERLAPPEDWINDOW : WS_POPUP;
    gui->hwnd = CreateWindowExA(0, k_wnd_class_name, "Chiptune Synth", style,
                                0, 0, (int)gui->width, (int)gui->height,
                                NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (gui->hwnd == NULL) {
        if (gui->dib) DeleteObject(gui->dib);
        if (gui->mem_dc) DeleteDC(gui->mem_dc);
        free(gui);
        return false;
    }

    SetWindowLongPtrA(gui->hwnd, GWLP_USERDATA, (LONG_PTR)gui);
    SetTimer(gui->hwnd, 1u, 16u, NULL);
    plug->gui = gui;
    return true;
}

static void gui_destroy(const clap_plugin_t *plugin) {
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug == NULL || plug->gui == NULL) {
        return;
    }

    ChiptuneGui *gui = plug->gui;
    if (gui->hwnd != NULL) {
        KillTimer(gui->hwnd, 1u);
        DestroyWindow(gui->hwnd);
        gui->hwnd = NULL;
    }
    if (gui->dib != NULL) {
        DeleteObject(gui->dib);
    }
    if (gui->mem_dc != NULL) {
        DeleteDC(gui->mem_dc);
    }
    free(gui);
    plug->gui = NULL;
}

static bool gui_set_scale(const clap_plugin_t *plugin, double scale) {
    (void)plugin;
    (void)scale;
    return false;
}

static bool gui_get_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height) {
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug == NULL || plug->gui == NULL || width == NULL || height == NULL) {
        return false;
    }
    *width = plug->gui->width;
    *height = plug->gui->height;
    return true;
}

static bool gui_can_resize(const clap_plugin_t *plugin) {
    (void)plugin;
    return false;
}

static bool gui_get_resize_hints(const clap_plugin_t *plugin, clap_gui_resize_hints_t *hints) {
    (void)plugin;
    (void)hints;
    return false;
}

static bool gui_adjust_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height) {
    (void)plugin;
    if (width != NULL) *width = GUI_DEFAULT_WIDTH;
    if (height != NULL) *height = GUI_DEFAULT_HEIGHT;
    return true;
}

static bool gui_set_size(const clap_plugin_t *plugin, uint32_t width, uint32_t height) {
    (void)width;
    (void)height;
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug == NULL || plug->gui == NULL) {
        return false;
    }
    SetWindowPos(plug->gui->hwnd, NULL, 0, 0, (int)plug->gui->width, (int)plug->gui->height,
                 SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
    return true;
}

static bool gui_set_parent(const clap_plugin_t *plugin, const clap_window_t *window) {
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug == NULL || plug->gui == NULL || window == NULL ||
        strcmp(window->api, CLAP_WINDOW_API_WIN32) != 0) {
        return false;
    }

    HWND parent = (HWND)window->win32;
    SetParent(plug->gui->hwnd, parent);
    SetWindowLongPtrA(plug->gui->hwnd, GWL_STYLE, (LONG_PTR)(WS_CHILD | WS_VISIBLE));
    SetWindowPos(plug->gui->hwnd, NULL, 0, 0, (int)plug->gui->width, (int)plug->gui->height,
                 SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    return true;
}

static bool gui_set_transient(const clap_plugin_t *plugin, const clap_window_t *window) {
    (void)plugin;
    (void)window;
    return false;
}

static void gui_suggest_title(const clap_plugin_t *plugin, const char *title) {
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug != NULL && plug->gui != NULL && plug->gui->hwnd != NULL && title != NULL) {
        SetWindowTextA(plug->gui->hwnd, title);
    }
}

static bool gui_show(const clap_plugin_t *plugin) {
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug == NULL || plug->gui == NULL || plug->gui->hwnd == NULL) {
        return false;
    }
    ShowWindow(plug->gui->hwnd, SW_SHOW);
    InvalidateRect(plug->gui->hwnd, NULL, FALSE);
    return true;
}

static bool gui_hide(const clap_plugin_t *plugin) {
    ChiptuneClapPluginState *plug = (ChiptuneClapPluginState *)plugin->plugin_data;
    if (plug == NULL || plug->gui == NULL || plug->gui->hwnd == NULL) {
        return false;
    }
    ShowWindow(plug->gui->hwnd, SW_HIDE);
    return true;
}

static const clap_plugin_gui_t s_gui_ext = {
    .is_api_supported = gui_is_api_supported,
    .get_preferred_api = gui_get_preferred_api,
    .create = gui_create,
    .destroy = gui_destroy,
    .set_scale = gui_set_scale,
    .get_size = gui_get_size,
    .can_resize = gui_can_resize,
    .get_resize_hints = gui_get_resize_hints,
    .adjust_size = gui_adjust_size,
    .set_size = gui_set_size,
    .set_parent = gui_set_parent,
    .set_transient = gui_set_transient,
    .suggest_title = gui_suggest_title,
    .show = gui_show,
    .hide = gui_hide
};

const clap_plugin_gui_t *chiptune_gui_extension(void) {
    return &s_gui_ext;
}
