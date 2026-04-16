/* ============================================================
 *  NovaOS — Desktop Environment Implementation
 * ============================================================ */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <math.h>

#include "desktop.h"
#include "theme.h"

/* ============================================================
 *  Notification system
 * ============================================================ */

void nova_desktop_notify(NovaDesktop *d, const char *title,
                          const char *body, const char *icon) {
    if (!d) return;
    int slot = -1;
    for (int i = 0; i < NOTIF_MAX; i++) {
        if (!d->notifs[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        slot = 0;
        Uint32 oldest = d->notifs[0].created_at;
        for (int i = 1; i < NOTIF_MAX; i++) {
            if (d->notifs[i].created_at < oldest) {
                oldest = d->notifs[i].created_at;
                slot   = i;
            }
        }
    }
    Notification *n = &d->notifs[slot];
    strncpy(n->title, title, 63); n->title[63] = '\0';
    strncpy(n->body,  body,  127); n->body[127] = '\0';
    strncpy(n->icon,  icon ? icon : "!", 7); n->icon[7] = '\0';
    n->created_at = d->tick;
    n->opacity    = 0.0f;
    n->active     = 1;
}

static void notif_update(NovaDesktop *d) {
    for (int i = 0; i < NOTIF_MAX; i++) {
        Notification *n = &d->notifs[i];
        if (!n->active) continue;
        Uint32 age = d->tick - n->created_at;
        if (age > (Uint32)NOTIF_LIFE) {
            n->active = 0;
        } else if (age < 200) {
            n->opacity = (float)age / 200.0f;
        } else if (age > (Uint32)(NOTIF_LIFE - 400)) {
            n->opacity = (float)(NOTIF_LIFE - (int)age) / 400.0f;
        } else {
            n->opacity = 1.0f;
        }
    }
}

static void notif_render(NovaDesktop *d) {
    NovaRenderer *nr = d->nr;
    SDL_Renderer *r  = nr->renderer;

    int notif_w = 300;
    int notif_h = 68;
    int notif_pad = 8;
    int base_x = d->screen_w - notif_w - 16;
    int base_y = 16;

    int shown = 0;
    for (int i = 0; i < NOTIF_MAX; i++) {
        Notification *n = &d->notifs[i];
        if (!n->active || n->opacity <= 0.01f) continue;

        int ny = base_y + shown * (notif_h + notif_pad);
        Uint8 alpha = (Uint8)(n->opacity * 220);

        nova_draw_shadow(r, base_x, ny, notif_w, notif_h, 6,
                         (int)(40 * n->opacity));

        SDL_Color bg = {22, 28, 46, alpha};
        nova_fill_rounded_rect(r, base_x, ny, notif_w, notif_h,
                               NOVA_CORNER_RADIUS, bg);

        SDL_Color accent = {80, 160, 255, alpha};
        nova_fill_rounded_rect(r, base_x, ny, 3, notif_h, 2, accent);

        SDL_Color border = {60, 80, 130, (Uint8)(100 * n->opacity)};
        nova_draw_rounded_rect(r, base_x, ny, notif_w, notif_h,
                               NOVA_CORNER_RADIUS, border);

        SDL_Color icon_c = {200, 220, 255, alpha};
        nova_draw_text(nr, FONT_UI_NORMAL, n->icon,
                       base_x + 14, ny + 10, icon_c);

        SDL_Color title_c = {220, 228, 248, alpha};
        nova_draw_text_clipped(nr, FONT_UI_BOLD, n->title,
                               base_x + 38, ny + 10,
                               notif_w - 50, title_c);

        SDL_Color body_c = {140, 158, 200, alpha};
        nova_draw_text_clipped(nr, FONT_UI_SMALL, n->body,
                               base_x + 38, ny + 32,
                               notif_w - 50, body_c);

        shown++;
    }
}

/* ============================================================
 *  Taskbar
 * ============================================================ */

void nova_taskbar_sync(NovaDesktop *d) {
    Taskbar *tb = &d->taskbar;
    tb->count = 0;
    int x = 60;

    NovaWM *wm = d->wm;
    for (int i = 0; i < wm->count; i++) {
        NovaWindow *win = wm->windows[i];
        if (win->type == WTYPE_PANEL || win->type == WTYPE_POPUP) continue;
        if (tb->count >= TASKBAR_BTN_MAX) break;

        TaskbarButton *btn = &tb->buttons[tb->count];
        btn->win_id    = win->id;
        strncpy(btn->label, win->title, WM_TITLE_MAX - 1);
        btn->label[WM_TITLE_MAX - 1] = '\0';
        strncpy(btn->icon, win->icon_char, 7);
        btn->icon[7] = '\0';
        btn->x         = x;
        btn->active    = win->focused;
        btn->minimised = (win->state & WS_MINIMISED) != 0;
        tb->count++;
        x += TASKBAR_BTN_W + 4;
    }

    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (lt) {
        strftime(tb->clock_str, sizeof(tb->clock_str), "%H:%M", lt);
        strftime(tb->date_str,  sizeof(tb->date_str),  "%a %d %b", lt);
    }

    tb->volume  = 75;
    tb->network = 4;
    tb->battery = 82;
}

static void taskbar_render(NovaDesktop *d) {
    NovaRenderer *nr = d->nr;
    SDL_Renderer *r  = nr->renderer;
    Taskbar *tb = &d->taskbar;

    int ty = d->screen_h - NOVA_TASKBAR_H;
    int tw = d->screen_w;

    SDL_Color tbg = nova_taskbar_bg();
    nova_fill_rect(r, 0, ty, tw, NOVA_TASKBAR_H, tbg);

    SDL_Color topborder = {40, 55, 90, 100};
    nova_fill_rect(r, 0, ty, tw, 1, topborder);

    /* Launcher button */
    int launcher_active = d->launcher.visible;
    SDL_Color lbtn_bg = launcher_active
        ? (SDL_Color){80, 130, 255, 200}
        : (SDL_Color){35, 45, 75, 180};
    nova_fill_rounded_rect(r, 8, ty + 6, 44, NOVA_TASKBAR_H - 12, 6, lbtn_bg);
    nova_draw_text_centered(nr, FONT_UI_NORMAL, "#",
                            8, ty + 6, 44, NOVA_TASKBAR_H - 12,
                            (SDL_Color){200, 215, 255, 255});

    /* Window buttons */
    for (int i = 0; i < tb->count; i++) {
        TaskbarButton *btn = &tb->buttons[i];
        int bx = btn->x;
        int bw = TASKBAR_BTN_W + 20;

        SDL_Color bbg;
        if (btn->active)
            bbg = (SDL_Color){60, 100, 200, 160};
        else if (btn->hover)
            bbg = (SDL_Color){40, 55, 90, 140};
        else
            bbg = (SDL_Color){25, 32, 55, 120};

        nova_fill_rounded_rect(r, bx, ty + 5, bw, NOVA_TASKBAR_H - 10, 6, bbg);

        if (btn->active) {
            SDL_Color ab = {80, 140, 255, 200};
            nova_draw_rounded_rect(r, bx, ty + 5, bw, NOVA_TASKBAR_H - 10, 6, ab);
        }

        SDL_Color ic = btn->minimised
            ? (SDL_Color){120, 140, 190, 200}
            : (SDL_Color){200, 215, 248, 255};
        nova_draw_text(nr, FONT_UI_NORMAL, btn->icon, bx + 4, ty + 10, ic);

        SDL_Color lc = btn->active
            ? (SDL_Color){220, 230, 255, 255}
            : (SDL_Color){140, 160, 200, 200};
        nova_draw_text_clipped(nr, FONT_UI_SMALL, btn->label,
                               bx + 26, ty + 14, bw - 30, lc);

        if (btn->active) {
            SDL_Color dot = {100, 160, 255, 255};
            nova_fill_circle(r, bx + bw / 2, ty + NOVA_TASKBAR_H - 4, 2, dot);
        }
    }

    /* System tray — right side */
    int tray_x = tw - 120;
    SDL_Color tray_c = {150, 170, 220, 200};
    char batt_str[16];
    snprintf(batt_str, sizeof(batt_str), "BAT %d%%", tb->battery);
    nova_draw_text(nr, FONT_UI_SMALL, batt_str, tray_x, ty + 6, tray_c);

    /* Clock */
    SDL_Color clock_c = nova_text_primary();
    nova_draw_text_centered(nr, FONT_UI_BOLD, tb->clock_str,
                            tw - 70, ty + 2, 62, 24, clock_c);
    SDL_Color date_c = nova_text_secondary();
    nova_draw_text_centered(nr, FONT_UI_SMALL, tb->date_str,
                            tw - 70, ty + 26, 62, 18, date_c);
}

/* ============================================================
 *  App Launcher
 * ============================================================ */

void nova_launcher_add_app(NovaDesktop *d, const char *name,
                            const char *icon, SDL_Color color,
                            void (*on_launch)(void *), void *ctx) {
    AppLauncher *l = &d->launcher;
    if (l->count >= LAUNCHER_MAX_APPS) return;
    LauncherApp *app = &l->apps[l->count++];
    strncpy(app->name, name, 63); app->name[63] = '\0';
    strncpy(app->icon, icon, 7); app->icon[7] = '\0';
    app->color     = color;
    app->on_launch = on_launch;
    app->ctx       = ctx;
}

void nova_launcher_toggle(NovaDesktop *d) {
    d->launcher.visible = !d->launcher.visible;
}

static void launcher_render(NovaDesktop *d) {
    AppLauncher *l = &d->launcher;
    if (!l->visible) return;

    NovaRenderer *nr = d->nr;
    SDL_Renderer *r  = nr->renderer;

    int lw = 420;
    int lh = (int)(d->screen_h * 0.85f) - NOVA_TASKBAR_H;
    int lx = (d->screen_w - lw) / 2;
    int ly = (d->screen_h - NOVA_TASKBAR_H - lh) / 2;

    /* Backdrop */
    SDL_Color backdrop = {0, 0, 0, 120};
    nova_fill_rect(r, 0, 0, d->screen_w, d->screen_h - NOVA_TASKBAR_H, backdrop);

    /* Launcher panel */
    SDL_Color panel_bg = {14, 18, 32, 240};
    nova_fill_rounded_rect(r, lx, ly, lw, lh, 12, panel_bg);
    SDL_Color panel_border = {60, 80, 130, 120};
    nova_draw_rounded_rect(r, lx, ly, lw, lh, 12, panel_border);

    /* Header */
    SDL_Color header_c = {220, 228, 255, 255};
    nova_draw_text_centered(nr, FONT_UI_LARGE, "Applications",
                            lx, ly + 12, lw, 28, header_c);

    /* Search box */
    int sx = lx + 16, sy = ly + 50, sw = lw - 32, sh = 34;
    SDL_Color sbg = {22, 28, 50, 240};
    nova_fill_rounded_rect(r, sx, sy, sw, sh, 8, sbg);
    SDL_Color sborder = l->search_focused
        ? (SDL_Color){80, 140, 255, 240}
        : (SDL_Color){50, 65, 100, 120};
    nova_draw_rounded_rect(r, sx, sy, sw, sh, 8, sborder);

    if (l->search_len > 0) {
        SDL_Color search_text_c = {200, 215, 248, 255};
        nova_draw_text_clipped(nr, FONT_UI_NORMAL, l->search,
                               sx + 10, sy + 8, sw - 20, search_text_c);
    } else {
        SDL_Color placeholder_c = {70, 90, 140, 255};
        nova_draw_text(nr, FONT_UI_NORMAL, "Search apps...",
                       sx + 10, sy + 8, placeholder_c);
    }

    /* App grid */
    int grid_x = lx + 16;
    int grid_y = ly + 98;
    int icon_sz = LAUNCHER_ICON_W;
    int icon_gap = 8;
    int col = 0, row_ = 0;

    nova_push_clip(nr, lx, grid_y, lw, lh - 110);

    for (int i = 0; i < l->count; i++) {
        LauncherApp *app = &l->apps[i];

        /* Filter by search */
        if (l->search_len > 0) {
            char lower_name[64], lower_search[128];
            size_t nlen = strlen(app->name);
            for (size_t j = 0; j < nlen && j < 63; j++)
                lower_name[j] = (char)tolower((unsigned char)app->name[j]);
            lower_name[nlen < 63 ? nlen : 63] = '\0';
            for (int j = 0; j < l->search_len && j < 127; j++)
                lower_search[j] = (char)tolower((unsigned char)l->search[j]);
            lower_search[l->search_len < 127 ? l->search_len : 127] = '\0';
            if (!strstr(lower_name, lower_search)) continue;
        }

        int ix = grid_x + col * (icon_sz + icon_gap);
        int iy = grid_y + row_ * (icon_sz + icon_gap + 14);

        int hovered = (l->hovered == i);
        SDL_Color icon_bg = app->color;
        icon_bg.a = hovered ? 230 : 180;
        nova_fill_rounded_rect(r, ix, iy, icon_sz - 4, icon_sz - 4, 14, icon_bg);

        if (hovered) {
            SDL_Color hover_border = {200, 220, 255, 150};
            nova_draw_rounded_rect(r, ix, iy, icon_sz - 4, icon_sz - 4, 14,
                                   hover_border);
        }

        SDL_Color emoji_c = {255, 255, 255, 255};
        nova_draw_text_centered(nr, FONT_UI_LARGE, app->icon,
                                ix, iy, icon_sz - 4, icon_sz - 4, emoji_c);

        SDL_Color lc = {180, 200, 240, 255};
        nova_draw_text_centered(nr, FONT_UI_SMALL, app->name,
                                ix - 4, iy + icon_sz - 2,
                                icon_sz + 4, 16, lc);

        col++;
        if (col >= LAUNCHER_COLS) { col = 0; row_++; }
    }
    nova_pop_clip(nr);
}

/* ============================================================
 *  Context Menu
 * ============================================================ */

void nova_ctx_menu_show(NovaDesktop *d, int x, int y) {
    ContextMenu *m = &d->ctx_menu;
    m->visible = 1;
    m->x       = x;
    m->y       = y;
    m->hovered = -1;
    m->item_h  = 28;
    m->width   = 200;
}

void nova_ctx_menu_hide(NovaDesktop *d) {
    d->ctx_menu.visible = 0;
}

static void ctx_menu_render(NovaDesktop *d) {
    ContextMenu *m = &d->ctx_menu;
    if (!m->visible) return;

    NovaRenderer *nr = d->nr;
    SDL_Renderer *r  = nr->renderer;

    int total_h = 0;
    for (int i = 0; i < m->count; i++) {
        if (m->items[i].separator) total_h += 8;
        total_h += m->item_h;
    }
    total_h += 8;

    int mx = m->x, my = m->y;
    if (mx + m->width > d->screen_w) mx = d->screen_w - m->width;
    if (my + total_h > d->screen_h - NOVA_TASKBAR_H)
        my = d->screen_h - NOVA_TASKBAR_H - total_h;

    nova_draw_shadow(r, mx, my, m->width, total_h, 8, 60);

    SDL_Color mbg = {18, 22, 40, 240};
    nova_fill_rounded_rect(r, mx, my, m->width, total_h, 8, mbg);
    SDL_Color mborder = {55, 72, 110, 120};
    nova_draw_rounded_rect(r, mx, my, m->width, total_h, 8, mborder);

    int cy = my + 4;
    for (int i = 0; i < m->count; i++) {
        CtxMenuItem *item = &m->items[i];

        if (item->separator) {
            SDL_Color sep = {50, 65, 100, 80};
            nova_fill_rect(r, mx + 8, cy + 3, m->width - 16, 1, sep);
            cy += 8;
        }

        int hov = (m->hovered == i && !item->disabled);
        if (hov) {
            SDL_Color hbg = {50, 80, 160, 160};
            nova_fill_rounded_rect(r, mx + 4, cy, m->width - 8,
                                   m->item_h - 2, 6, hbg);
        }

        SDL_Color text_c = item->disabled
            ? (SDL_Color){70, 90, 130, 180}
            : (SDL_Color){200, 215, 248, 255};
        nova_draw_text(nr, FONT_UI_NORMAL, item->label,
                       mx + 16, cy + 6, text_c);
        cy += m->item_h;
    }
}

/* ============================================================
 *  Desktop icons
 * ============================================================ */

void nova_desktop_add_icon(NovaDesktop *d, const char *label,
                            const char *icon_emoji, SDL_Color color,
                            void (*on_activate)(void *), void *ctx) {
    if (d->icon_count >= DESKTOP_MAX_ICONS) return;
    DesktopIcon *ic = &d->icons[d->icon_count];
    strncpy(ic->label, label, 63); ic->label[63] = '\0';
    strncpy(ic->icon_emoji, icon_emoji, 7); ic->icon_emoji[7] = '\0';
    ic->icon_color  = color;
    ic->on_activate = on_activate;
    ic->ctx         = ctx;

    int col_idx = d->icon_count / 6;
    int row_idx = d->icon_count % 6;
    ic->x = d->screen_w - DESKTOP_ICON_W - 20 - col_idx * (DESKTOP_ICON_W + 10);
    ic->y = 20 + row_idx * (DESKTOP_ICON_H + 8);

    d->icon_count++;
}

static void icons_render(NovaDesktop *d) {
    NovaRenderer *nr = d->nr;
    SDL_Renderer *r  = nr->renderer;

    for (int i = 0; i < d->icon_count; i++) {
        DesktopIcon *ic = &d->icons[i];
        int ix = ic->x, iy = ic->y;
        int iw = DESKTOP_ICON_W;

        if (ic->selected) {
            SDL_Color sel = {80, 140, 255, 50};
            nova_fill_rounded_rect(r, ix - 4, iy - 4, iw + 8, DESKTOP_ICON_H + 8,
                                   10, sel);
        }

        SDL_Color ibg = ic->hover
            ? nova_color_lerp(ic->icon_color, (SDL_Color){255, 255, 255, 220}, 0.15f)
            : ic->icon_color;
        ibg.a = ic->hover ? 220 : 180;
        nova_fill_rounded_rect(r, ix + 8, iy, iw - 16, iw - 16, 14, ibg);

        if (ic->hover) {
            SDL_Color hb = {200, 215, 255, 140};
            nova_draw_rounded_rect(r, ix + 8, iy, iw - 16, iw - 16, 14, hb);
        }

        SDL_Color ec = {255, 255, 255, 255};
        nova_draw_text_centered(nr, FONT_UI_LARGE, ic->icon_emoji,
                                ix + 8, iy, iw - 16, iw - 16, ec);

        SDL_Color lc = {220, 228, 255, 220};
        nova_draw_text_centered(nr, FONT_UI_SMALL, ic->label,
                                ix, iy + iw - 15, iw, 16, lc);
    }
}

/* ============================================================
 *  Main Desktop API
 * ============================================================ */

NovaDesktop *nova_desktop_create(NovaRenderer *nr, NovaWM *wm,
                                  int screen_w, int screen_h) {
    NovaDesktop *d = calloc(1, sizeof(NovaDesktop));
    if (!d) return NULL;
    d->nr        = nr;
    d->wm        = wm;
    d->screen_w  = screen_w;
    d->screen_h  = screen_h;

    /* Default context menu items */
    ContextMenu *m = &d->ctx_menu;
    m->count = 0;

    CtxMenuItem *item;
    item = &m->items[m->count++];
    strncpy(item->label, "New Terminal", 63); item->label[63] = '\0';

    item = &m->items[m->count++];
    strncpy(item->label, "New Folder", 63); item->label[63] = '\0';

    item = &m->items[m->count++];
    item->separator = 1;
    strncpy(item->label, "Display Settings", 63); item->label[63] = '\0';

    item = &m->items[m->count++];
    strncpy(item->label, "System Info", 63); item->label[63] = '\0';

    return d;
}

void nova_desktop_destroy(NovaDesktop *d) {
    free(d);
}

void nova_desktop_update(NovaDesktop *d) {
    d->tick = SDL_GetTicks();
    notif_update(d);
    nova_taskbar_sync(d);
}

void nova_desktop_render(NovaDesktop *d) {
    SDL_Renderer *r = d->nr->renderer;

    /* Simple gradient background */
    nova_draw_desktop_bg(r, d->screen_w, d->screen_h - NOVA_TASKBAR_H);

    icons_render(d);
    nova_wm_render(d->wm);
    taskbar_render(d);
    launcher_render(d);
    ctx_menu_render(d);
    notif_render(d);
}

void nova_desktop_handle_event(NovaDesktop *d, SDL_Event *e) {
    AppLauncher *l = &d->launcher;
    ContextMenu *m = &d->ctx_menu;
    Taskbar     *tb = &d->taskbar;

    switch (e->type) {
    case SDL_MOUSEMOTION: {
        int mx = e->motion.x, my = e->motion.y;

        for (int i = 0; i < d->icon_count; i++) {
            DesktopIcon *ic = &d->icons[i];
            ic->hover = (mx >= ic->x && mx < ic->x + DESKTOP_ICON_W &&
                         my >= ic->y && my < ic->y + DESKTOP_ICON_H);
        }

        int ty = d->screen_h - NOVA_TASKBAR_H;
        for (int i = 0; i < tb->count; i++) {
            TaskbarButton *btn = &tb->buttons[i];
            btn->hover = (mx >= btn->x && mx < btn->x + TASKBAR_BTN_W + 20 &&
                          my >= ty);
        }

        if (l->visible) {
            int lw = 420;
            int lh = (int)(d->screen_h * 0.85f) - NOVA_TASKBAR_H;
            int lx = (d->screen_w - lw) / 2;
            int ly = (d->screen_h - NOVA_TASKBAR_H - lh) / 2;
            int grid_x = lx + 16;
            int grid_y = ly + 98;
            int icon_sz = LAUNCHER_ICON_W;
            int icon_gap = 8;

            l->hovered = -1;
            for (int i = 0; i < l->count; i++) {
                int c = i % LAUNCHER_COLS;
                int r_ = i / LAUNCHER_COLS;
                int ix = grid_x + c * (icon_sz + icon_gap);
                int iy = grid_y + r_ * (icon_sz + icon_gap + 14);
                if (mx >= ix && mx < ix + icon_sz - 4 &&
                    my >= iy && my < iy + icon_sz - 4) {
                    l->hovered = i;
                    break;
                }
            }
        }

        if (m->visible) {
            int total_h = 0;
            for (int i = 0; i < m->count; i++) {
                if (m->items[i].separator) total_h += 8;
                total_h += m->item_h;
            }
            int mx_ = m->x > d->screen_w - m->width ? d->screen_w - m->width : m->x;
            int my_ = m->y;
            if (my_ + total_h > d->screen_h - NOVA_TASKBAR_H)
                my_ = d->screen_h - NOVA_TASKBAR_H - total_h;
            int cy = my_ + 4;
            m->hovered = -1;
            for (int i = 0; i < m->count; i++) {
                if (m->items[i].separator) { cy += 8; }
                if (m->items[i].label[0] == '\0') { cy += m->item_h; continue; }
                if (mx >= mx_ + 4 && mx < mx_ + m->width - 4 &&
                    my >= cy && my < cy + m->item_h)
                    m->hovered = i;
                cy += m->item_h;
            }
        }
        break;
    }

    case SDL_MOUSEBUTTONDOWN: {
        int mx = e->button.x, my = e->button.y;
        int ty = d->screen_h - NOVA_TASKBAR_H;

        /* Launcher button */
        if (mx >= 8 && mx < 52 && my >= ty) {
            nova_launcher_toggle(d);
            break;
        }

        /* Taskbar window buttons */
        if (my >= ty) {
            for (int i = 0; i < tb->count; i++) {
                TaskbarButton *btn = &tb->buttons[i];
                if (mx >= btn->x && mx < btn->x + TASKBAR_BTN_W + 20) {
                    NovaWindow *win = NULL;
                    for (int j = 0; j < d->wm->count; j++)
                        if (d->wm->windows[j]->id == btn->win_id) {
                            win = d->wm->windows[j];
                            break;
                        }
                    if (win) {
                        if (win->state & WS_MINIMISED)
                            nova_wm_restore(d->wm, win->id);
                        else if (win->focused)
                            nova_wm_minimize(d->wm, win->id);
                        else
                            nova_wm_focus(d->wm, win->id);
                    }
                    break;
                }
            }
            break;
        }

        /* Close launcher if clicking outside */
        if (l->visible) {
            int lw = 420;
            int lh = (int)(d->screen_h * 0.85f) - NOVA_TASKBAR_H;
            int lx = (d->screen_w - lw) / 2;
            int ly = (d->screen_h - NOVA_TASKBAR_H - lh) / 2;
            if (!(mx >= lx && mx < lx + lw && my >= ly && my < ly + lh)) {
                l->visible = 0;
            } else {
                if (l->hovered >= 0 && l->hovered < l->count) {
                    LauncherApp *app = &l->apps[l->hovered];
                    if (app->on_launch) app->on_launch(app->ctx);
                    l->visible = 0;
                }
                int sx = lx + 16, sy = ly + 50, sw = lw - 32, sh = 34;
                l->search_focused = (mx >= sx && mx < sx + sw &&
                                     my >= sy && my < sy + sh);
            }
            break;
        }

        /* Context menu click */
        if (m->visible) {
            if (m->hovered >= 0) {
                CtxMenuItem *item = &m->items[m->hovered];
                if (item->action) item->action(item->ctx);
            }
            nova_ctx_menu_hide(d);
            break;
        }

        /* Desktop right-click */
        if (e->button.button == SDL_BUTTON_RIGHT) {
            WMHitZone zone;
            NovaWindow *win = nova_wm_hit_test(d->wm, mx, my, &zone);
            if (!win) {
                nova_ctx_menu_show(d, mx, my);
            }
            break;
        }

        /* Desktop icon double-click */
        if (e->button.button == SDL_BUTTON_LEFT && e->button.clicks == 2) {
            for (int i = 0; i < d->icon_count; i++) {
                DesktopIcon *ic = &d->icons[i];
                if (mx >= ic->x && mx < ic->x + DESKTOP_ICON_W &&
                    my >= ic->y && my < ic->y + DESKTOP_ICON_H) {
                    if (ic->on_activate) ic->on_activate(ic->ctx);
                    break;
                }
            }
        }

        break;
    }

    case SDL_TEXTINPUT: {
        if (l->visible && l->search_focused) {
            int len = (int)strlen(e->text.text);
            if (l->search_len + len < (int)sizeof(l->search) - 1) {
                strncat(l->search, e->text.text, sizeof(l->search) - l->search_len - 1);
                l->search_len += len;
            }
        }
        break;
    }

    case SDL_KEYDOWN: {
        if (l->visible && l->search_focused) {
            if (e->key.keysym.sym == SDLK_BACKSPACE && l->search_len > 0) {
                l->search[--l->search_len] = '\0';
            } else if (e->key.keysym.sym == SDLK_ESCAPE) {
                l->visible = 0;
            }
        } else if (e->key.keysym.sym == SDLK_ESCAPE) {
            l->visible = 0;
            nova_ctx_menu_hide(d);
        }
        break;
    }
    }
}
