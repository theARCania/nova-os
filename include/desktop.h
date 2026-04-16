#ifndef NOVA_DESKTOP_H
#define NOVA_DESKTOP_H

#include <SDL2/SDL.h>
#include "renderer.h"
#include "window_manager.h"

/* ============================================================
 *  NovaOS — Desktop Environment
 *  • Desktop icons with double click
 *  • Right-click context menu
 *  • Taskbar with clock, system tray, app launcher button
 *  • App launcher
 *  • Notification system
 * ============================================================ */

/* ---- Desktop Icons ---- */
#define DESKTOP_MAX_ICONS  24
#define DESKTOP_ICON_W     80
#define DESKTOP_ICON_H     90

typedef struct {
    char    label[64];
    char    icon_emoji[8];
    SDL_Color icon_color;
    int     x, y;
    int     hover;
    int     selected;
    void  (*on_activate)(void *ctx);
    void   *ctx;
} DesktopIcon;

/* ---- Context Menu ---- */
#define CTX_MAX_ITEMS  16
typedef struct {
    char  label[64];
    void (*action)(void *ctx);
    void *ctx;
    int   separator;
    int   disabled;
} CtxMenuItem;

typedef struct {
    int          visible;
    int          x, y;
    CtxMenuItem  items[CTX_MAX_ITEMS];
    int          count;
    int          hovered;
    int          item_h;
    int          width;
} ContextMenu;

/* ---- Notifications ---- */
#define NOTIF_MAX    6
#define NOTIF_LIFE   4000

typedef struct {
    char    title[64];
    char    body[128];
    char    icon[8];
    Uint32  created_at;
    float   opacity;
    int     active;
} Notification;

/* ---- Taskbar ---- */
#define TASKBAR_BTN_MAX   32
#define TASKBAR_BTN_W     48

typedef struct {
    int         win_id;
    char        label[WM_TITLE_MAX];
    char        icon[8];
    int         x;
    int         hover;
    int         active;
    int         minimised;
} TaskbarButton;

typedef struct {
    TaskbarButton buttons[TASKBAR_BTN_MAX];
    int           count;
    char          clock_str[16];
    char          date_str[32];
    int           volume;
    int           network;
    int           battery;
} Taskbar;

/* ---- App Launcher ---- */
#define LAUNCHER_MAX_APPS  20
#define LAUNCHER_COLS       4
#define LAUNCHER_ICON_W    90
#define LAUNCHER_ICON_H    90

typedef struct {
    char    name[64];
    char    icon[8];
    SDL_Color color;
    void  (*on_launch)(void *ctx);
    void   *ctx;
} LauncherApp;

typedef struct {
    int          visible;
    LauncherApp  apps[LAUNCHER_MAX_APPS];
    int          count;
    int          hovered;
    char         search[128];
    int          search_len;
    int          search_focused;
} AppLauncher;

/* ---- Desktop context ---- */
typedef struct NovaDesktop {
    NovaRenderer *nr;
    NovaWM       *wm;

    DesktopIcon  icons[DESKTOP_MAX_ICONS];
    int          icon_count;

    ContextMenu  ctx_menu;
    Taskbar      taskbar;
    AppLauncher  launcher;
    Notification notifs[NOTIF_MAX];

    Uint32       tick;
    int          screen_w, screen_h;
} NovaDesktop;

/* ---- API ---- */

NovaDesktop *nova_desktop_create(NovaRenderer *nr, NovaWM *wm,
                                  int screen_w, int screen_h);
void         nova_desktop_destroy(NovaDesktop *d);

void nova_desktop_update(NovaDesktop *d);
void nova_desktop_render(NovaDesktop *d);
void nova_desktop_handle_event(NovaDesktop *d, SDL_Event *e);

void nova_desktop_add_icon(NovaDesktop *d, const char *label,
                            const char *icon_emoji, SDL_Color color,
                            void (*on_activate)(void *), void *ctx);

void nova_desktop_notify(NovaDesktop *d, const char *title,
                          const char *body, const char *icon);

void nova_taskbar_sync(NovaDesktop *d);

void nova_launcher_add_app(NovaDesktop *d, const char *name,
                            const char *icon, SDL_Color color,
                            void (*on_launch)(void *), void *ctx);
void nova_launcher_toggle(NovaDesktop *d);

void nova_ctx_menu_show(NovaDesktop *d, int x, int y);
void nova_ctx_menu_hide(NovaDesktop *d);

#endif /* NOVA_DESKTOP_H */
