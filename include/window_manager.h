#ifndef NOVA_WINDOW_MANAGER_H
#define NOVA_WINDOW_MANAGER_H

#include <SDL2/SDL.h>
#include "renderer.h"
#include "theme.h"

/* ============================================================
 *  NovaOS — Window Manager
 *  Manages a stack of windows with chrome:
 *  drag, resize, minimise, maximise, close, focus, z-order
 * ============================================================ */

#define WM_MAX_WINDOWS     32
#define WM_TITLE_MAX       128
#define WM_MIN_WIDTH       200
#define WM_MIN_HEIGHT      120

/* Window state flags */
typedef enum {
    WS_NORMAL     = 0,
    WS_MINIMISED  = 1 << 0,
    WS_MAXIMISED  = 1 << 1,
} WindowState;

/* Hit-test zones */
typedef enum {
    HIT_NONE = 0,
    HIT_TITLE,
    HIT_CLOSE,
    HIT_MIN,
    HIT_MAX,
    HIT_RESIZE_N,
    HIT_RESIZE_S,
    HIT_RESIZE_E,
    HIT_RESIZE_W,
    HIT_RESIZE_NE,
    HIT_RESIZE_NW,
    HIT_RESIZE_SE,
    HIT_RESIZE_SW,
    HIT_CLIENT
} WMHitZone;

/* Window type / category */
typedef enum {
    WTYPE_NORMAL   = 0,
    WTYPE_TERMINAL,
    WTYPE_DIALOG,
    WTYPE_PANEL,
    WTYPE_POPUP
} WindowType;

/* Callback signatures */
struct NovaWindow;
typedef void (*WMDrawCallback)(struct NovaWindow *win, NovaRenderer *nr,
                               SDL_Rect client);
typedef void (*WMEventCallback)(struct NovaWindow *win, SDL_Event *e,
                                SDL_Rect client);
typedef void (*WMCloseCallback)(struct NovaWindow *win);

/* ---- Window descriptor ---- */
typedef struct NovaWindow {
    int          id;
    char         title[WM_TITLE_MAX];
    WindowType   type;
    WindowState  state;

    /* Geometry (screen coordinates, including chrome) */
    int  x, y, w, h;

    /* Saved geometry for restore from maximised */
    int  saved_x, saved_y, saved_w, saved_h;

    /* Client area content rendered via callback */
    WMDrawCallback  on_draw;
    WMEventCallback on_event;
    WMCloseCallback on_close;
    void            *user_data;

    /* State for button hover */
    int btn_close_hover;
    int btn_min_hover;
    int btn_max_hover;

    /* Focus */
    int focused;

    /* Taskbar icon emoji / glyph */
    char icon_char[8];

    /* Tint for titlebar gradient accent */
    SDL_Color accent;

} NovaWindow;

/* ---- Window Manager context ---- */
typedef struct {
    NovaWindow  *windows[WM_MAX_WINDOWS];
    int          count;
    int          next_id;

    /* Z-order (index into windows[], front = last) */
    int          zorder[WM_MAX_WINDOWS];

    /* Drag / resize state */
    int          drag_win;          /* -1 = none */
    WMHitZone    drag_zone;
    int          drag_ox, drag_oy;
    int          drag_orig_x, drag_orig_y, drag_orig_w, drag_orig_h;

    /* Snap zones */
    int          snap_preview_active;
    SDL_Rect     snap_preview;

    /* Screen bounds (excluding taskbar) */
    SDL_Rect     work_area;

    NovaRenderer *renderer;
} NovaWM;

/* ---- API ---- */

void nova_wm_init(NovaWM *wm, NovaRenderer *nr, SDL_Rect work_area);
void nova_wm_destroy(NovaWM *wm);

NovaWindow *nova_wm_open(NovaWM *wm, const char *title, int x, int y,
                          int w, int h, WindowType type,
                          WMDrawCallback on_draw,
                          WMEventCallback on_event,
                          WMCloseCallback on_close,
                          void *user_data);

void nova_wm_close(NovaWM *wm, int id);
void nova_wm_raise(NovaWM *wm, int id);
void nova_wm_focus(NovaWM *wm, int id);
void nova_wm_minimize(NovaWM *wm, int id);
void nova_wm_restore(NovaWM *wm, int id);
void nova_wm_toggle_maximize(NovaWM *wm, int id);

NovaWindow *nova_wm_hit_test(NovaWM *wm, int mx, int my, WMHitZone *zone);
SDL_Rect nova_wm_client_rect(NovaWindow *win);
void nova_wm_render(NovaWM *wm);
void nova_wm_handle_event(NovaWM *wm, SDL_Event *e);
NovaWindow *nova_wm_focused(NovaWM *wm);

#endif /* NOVA_WINDOW_MANAGER_H */
