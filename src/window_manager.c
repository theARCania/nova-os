/* ============================================================
 *  NovaOS — Window Manager Implementation
 * ============================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "window_manager.h"

/* ---- Internal helpers ---- */

static NovaWindow *wm_find(NovaWM *wm, int id) {
    for (int i = 0; i < wm->count; i++)
        if (wm->windows[i]->id == id)
            return wm->windows[i];
    return NULL;
}

static int wm_zindex(NovaWM *wm, int id) {
    for (int i = 0; i < wm->count; i++)
        if (wm->zorder[i] == id)
            return i;
    return -1;
}

/* ---- Title bar layout helpers ---- */

static SDL_Rect btn_close_rect(NovaWindow *win) {
    return (SDL_Rect){ win->x + 12, win->y + NOVA_TITLEBAR_H / 2 - NOVA_BTN_RADIUS,
                       NOVA_BTN_RADIUS * 2, NOVA_BTN_RADIUS * 2 };
}

static SDL_Rect btn_min_rect(NovaWindow *win) {
    return (SDL_Rect){ win->x + 12 + NOVA_BTN_RADIUS * 2 + 8,
                       win->y + NOVA_TITLEBAR_H / 2 - NOVA_BTN_RADIUS,
                       NOVA_BTN_RADIUS * 2, NOVA_BTN_RADIUS * 2 };
}

static SDL_Rect btn_max_rect(NovaWindow *win) {
    return (SDL_Rect){ win->x + 12 + (NOVA_BTN_RADIUS * 2 + 8) * 2,
                       win->y + NOVA_TITLEBAR_H / 2 - NOVA_BTN_RADIUS,
                       NOVA_BTN_RADIUS * 2, NOVA_BTN_RADIUS * 2 };
}

/* ---- Hit testing within a window ---- */

static WMHitZone wm_hit_window(NovaWindow *win, int mx, int my) {
    if (win->state & WS_MINIMISED) return HIT_NONE;

    int x = win->x, y = win->y, w = win->w, h = win->h;
    int rz = NOVA_RESIZE_ZONE;

    if (mx < x - rz || mx > x + w + rz) return HIT_NONE;
    if (my < y - rz || my > y + h + rz) return HIT_NONE;

    int on_left  = (mx >= x - rz  && mx < x + rz);
    int on_right = (mx > x + w - rz && mx <= x + w + rz);
    int on_top   = (my >= y - rz  && my < y + rz);
    int on_bot   = (my > y + h - rz && my <= y + h + rz);

    if (on_top && on_left)  return HIT_RESIZE_NW;
    if (on_top && on_right) return HIT_RESIZE_NE;
    if (on_bot && on_left)  return HIT_RESIZE_SW;
    if (on_bot && on_right) return HIT_RESIZE_SE;
    if (on_top)             return HIT_RESIZE_N;
    if (on_bot)             return HIT_RESIZE_S;
    if (on_left)            return HIT_RESIZE_W;
    if (on_right)           return HIT_RESIZE_E;

    /* Title bar */
    if (mx >= x && mx < x + w && my >= y && my < y + NOVA_TITLEBAR_H) {
        SDL_Rect bc = btn_close_rect(win);
        SDL_Rect bm = btn_min_rect(win);
        SDL_Rect bx = btn_max_rect(win);
        if (mx >= bc.x && mx < bc.x + bc.w && my >= bc.y && my < bc.y + bc.h)
            return HIT_CLOSE;
        if (mx >= bm.x && mx < bm.x + bm.w && my >= bm.y && my < bm.y + bm.h)
            return HIT_MIN;
        if (mx >= bx.x && mx < bx.x + bx.w && my >= bx.y && my < bx.y + bx.h)
            return HIT_MAX;
        return HIT_TITLE;
    }

    /* Client */
    if (mx >= x && mx < x + w && my >= y + NOVA_TITLEBAR_H && my < y + h)
        return HIT_CLIENT;

    return HIT_NONE;
}

/* ---- API ---- */

void nova_wm_init(NovaWM *wm, NovaRenderer *nr, SDL_Rect work_area) {
    memset(wm, 0, sizeof(*wm));
    wm->renderer  = nr;
    wm->work_area = work_area;
    wm->drag_win  = -1;
    wm->next_id   = 1;
}

void nova_wm_destroy(NovaWM *wm) {
    for (int i = 0; i < wm->count; i++) {
        free(wm->windows[i]);
        wm->windows[i] = NULL;
    }
    wm->count = 0;
}

NovaWindow *nova_wm_open(NovaWM *wm, const char *title,
                          int x, int y, int w, int h, WindowType type,
                          WMDrawCallback on_draw,
                          WMEventCallback on_event,
                          WMCloseCallback on_close,
                          void *user_data) {
    if (wm->count >= WM_MAX_WINDOWS) return NULL;

    NovaWindow *win = calloc(1, sizeof(NovaWindow));
    if (!win) return NULL;

    win->id = wm->next_id++;
    strncpy(win->title, title, WM_TITLE_MAX - 1);
    win->title[WM_TITLE_MAX - 1] = '\0';
    win->type      = type;
    win->state     = WS_NORMAL;
    win->x = x;  win->y = y;
    win->w = w;  win->h = h;
    win->on_draw   = on_draw;
    win->on_event  = on_event;
    win->on_close  = on_close;
    win->user_data = user_data;

    /* Default accent by type */
    switch (type) {
        case WTYPE_TERMINAL: win->accent = nova_accent_teal();  break;
        case WTYPE_DIALOG:   win->accent = nova_accent_amber(); break;
        default:             win->accent = nova_accent_blue();  break;
    }

    /* Default icon */
    strncpy(win->icon_char, (type == WTYPE_TERMINAL) ? "T" : "W", 7);
    win->icon_char[7] = '\0';

    wm->windows[wm->count] = win;
    wm->zorder[wm->count] = win->id;
    wm->count++;

    nova_wm_focus(wm, win->id);
    return win;
}

void nova_wm_close(NovaWM *wm, int id) {
    NovaWindow *win = wm_find(wm, id);
    if (!win) return;
    if (win->on_close) win->on_close(win);

    /* Remove from zorder */
    int zi = wm_zindex(wm, id);
    if (zi >= 0) {
        for (int i = zi; i < wm->count - 1; i++)
            wm->zorder[i] = wm->zorder[i + 1];
    }

    /* Find index in pointer array */
    int idx = -1;
    for (int i = 0; i < wm->count; i++) {
        if (wm->windows[i] == win) { idx = i; break; }
    }
    if (idx < 0) { wm->count--; free(win); return; }

    /* Free the window and shift pointers */
    free(win);
    for (int i = idx; i < wm->count - 1; i++)
        wm->windows[i] = wm->windows[i + 1];
    wm->windows[wm->count - 1] = NULL;
    wm->count--;

    /* Focus next */
    if (wm->count > 0) {
        int top_id = wm->zorder[wm->count - 1];
        nova_wm_focus(wm, top_id);
    }
}

void nova_wm_raise(NovaWM *wm, int id) {
    int zi = wm_zindex(wm, id);
    if (zi < 0 || zi == wm->count - 1) return;
    for (int i = zi; i < wm->count - 1; i++)
        wm->zorder[i] = wm->zorder[i + 1];
    wm->zorder[wm->count - 1] = id;
}

void nova_wm_focus(NovaWM *wm, int id) {
    for (int i = 0; i < wm->count; i++)
        wm->windows[i]->focused = (wm->windows[i]->id == id);
    nova_wm_raise(wm, id);
}

void nova_wm_minimize(NovaWM *wm, int id) {
    NovaWindow *win = wm_find(wm, id);
    if (!win || (win->state & WS_MINIMISED)) return;
    win->state |= WS_MINIMISED;
    win->state &= ~WS_MAXIMISED;
    for (int i = wm->count - 2; i >= 0; i--) {
        NovaWindow *w2 = wm_find(wm, wm->zorder[i]);
        if (w2 && !(w2->state & WS_MINIMISED)) {
            nova_wm_focus(wm, wm->zorder[i]);
            break;
        }
    }
}

void nova_wm_restore(NovaWM *wm, int id) {
    NovaWindow *win = wm_find(wm, id);
    if (!win) return;
    if (win->state & WS_MAXIMISED) {
        win->x = win->saved_x; win->y = win->saved_y;
        win->w = win->saved_w; win->h = win->saved_h;
    }
    win->state &= ~(WS_MINIMISED | WS_MAXIMISED);
    nova_wm_focus(wm, id);
}

void nova_wm_toggle_maximize(NovaWM *wm, int id) {
    NovaWindow *win = wm_find(wm, id);
    if (!win) return;
    if (win->state & WS_MAXIMISED) {
        win->x = win->saved_x; win->y = win->saved_y;
        win->w = win->saved_w; win->h = win->saved_h;
        win->state &= ~WS_MAXIMISED;
    } else {
        win->saved_x = win->x; win->saved_y = win->y;
        win->saved_w = win->w; win->saved_h = win->h;
        win->x = wm->work_area.x;
        win->y = wm->work_area.y;
        win->w = wm->work_area.w;
        win->h = wm->work_area.h;
        win->state |= WS_MAXIMISED;
    }
}

NovaWindow *nova_wm_hit_test(NovaWM *wm, int mx, int my, WMHitZone *zone) {
    for (int i = wm->count - 1; i >= 0; i--) {
        NovaWindow *win = wm_find(wm, wm->zorder[i]);
        if (!win || (win->state & WS_MINIMISED)) continue;
        WMHitZone z = wm_hit_window(win, mx, my);
        if (z != HIT_NONE) {
            if (zone) *zone = z;
            return win;
        }
    }
    if (zone) *zone = HIT_NONE;
    return NULL;
}

SDL_Rect nova_wm_client_rect(NovaWindow *win) {
    return (SDL_Rect){
        win->x + NOVA_BORDER_W,
        win->y + NOVA_TITLEBAR_H,
        win->w - NOVA_BORDER_W * 2,
        win->h - NOVA_TITLEBAR_H - NOVA_BORDER_W
    };
}

NovaWindow *nova_wm_focused(NovaWM *wm) {
    if (wm->count == 0) return NULL;
    return wm_find(wm, wm->zorder[wm->count - 1]);
}

/* ---- Render ---- */

static void wm_render_titlebar(NovaWM *wm, NovaWindow *win) {
    NovaRenderer *nr = wm->renderer;
    SDL_Renderer *r  = nr->renderer;
    int focused      = win->focused;

    int x = win->x;
    int y = win->y;

    /* Titlebar background */
    SDL_Color tb_top = focused ? (SDL_Color)NOVA_TITLEBAR_START
                               : (SDL_Color){18, 22, 36, 255};
    SDL_Color tb_bot = (SDL_Color)NOVA_TITLEBAR_END;
    nova_fill_gradient_v(r, x, y, win->w, NOVA_TITLEBAR_H, tb_top, tb_bot);

    /* Accent bar (top edge) */
    SDL_Color accent = focused ? win->accent : (SDL_Color){40, 52, 80, 255};
    accent.a = focused ? 200 : 80;
    nova_fill_rect(r, x, y, win->w, 2, accent);

    /* Window control buttons */
    SDL_Rect bc = btn_close_rect(win);
    SDL_Rect bm = btn_min_rect(win);
    SDL_Rect bx = btn_max_rect(win);

    SDL_Color close_c = win->btn_close_hover ? (SDL_Color){255, 100, 100, 255}
                                             : (SDL_Color)NOVA_BTN_CLOSE_C;
    SDL_Color min_c   = win->btn_min_hover   ? (SDL_Color){255, 210, 80, 255}
                                             : (SDL_Color)NOVA_BTN_MIN_C;
    SDL_Color max_c   = win->btn_max_hover   ? (SDL_Color){80, 230, 80, 255}
                                             : (SDL_Color)NOVA_BTN_MAX_C;

    if (!focused) {
        close_c.r = close_c.r * 2 / 3; close_c.g = close_c.g * 2 / 3; close_c.b = close_c.b * 2 / 3;
        min_c.r   = min_c.r * 2 / 3;   min_c.g   = min_c.g * 2 / 3;   min_c.b   = min_c.b * 2 / 3;
        max_c.r   = max_c.r * 2 / 3;   max_c.g   = max_c.g * 2 / 3;   max_c.b   = max_c.b * 2 / 3;
    }

    nova_fill_circle(r, bc.x + NOVA_BTN_RADIUS, bc.y + NOVA_BTN_RADIUS, NOVA_BTN_RADIUS, close_c);
    nova_fill_circle(r, bm.x + NOVA_BTN_RADIUS, bm.y + NOVA_BTN_RADIUS, NOVA_BTN_RADIUS, min_c);
    nova_fill_circle(r, bx.x + NOVA_BTN_RADIUS, bx.y + NOVA_BTN_RADIUS, NOVA_BTN_RADIUS, max_c);

    /* Icons on buttons when hovered */
    if (win->btn_close_hover)
        nova_draw_text_centered(nr, FONT_UI_SMALL, "x",
            bc.x, bc.y, bc.w, bc.h, (SDL_Color){20, 10, 10, 255});
    if (win->btn_min_hover)
        nova_draw_text_centered(nr, FONT_UI_SMALL, "-",
            bm.x, bm.y, bm.w, bm.h, (SDL_Color){30, 20, 10, 255});
    if (win->btn_max_hover)
        nova_draw_text_centered(nr, FONT_UI_SMALL, "+",
            bx.x, bx.y, bx.w, bx.h, (SDL_Color){10, 30, 10, 255});

    /* Title text */
    SDL_Color title_c = focused ? nova_text_primary() : nova_text_muted();
    int title_x = x + 12 + NOVA_BTN_RADIUS * 6 + 28;
    int title_y = y + (NOVA_TITLEBAR_H - 14) / 2;
    nova_draw_text_clipped(nr, FONT_UI_TITLE, win->title,
                           title_x, title_y,
                           win->w - title_x - 8, title_c);

    /* Bottom separator */
    SDL_Color sep = {40, 55, 90, 120};
    nova_fill_rect(r, x, y + NOVA_TITLEBAR_H - 1, win->w, 1, sep);
}

static void wm_render_window(NovaWM *wm, NovaWindow *win) {
    if (win->state & WS_MINIMISED) return;

    NovaRenderer *nr = wm->renderer;
    SDL_Renderer *r  = nr->renderer;

    /* Drop shadow */
    nova_draw_shadow(r, win->x, win->y, win->w, win->h,
                     NOVA_SHADOW_SPREAD, NOVA_SHADOW_ALPHA);

    /* Window body */
    SDL_Color body = nova_bg_surface();
    nova_fill_rounded_rect(r, win->x, win->y, win->w, win->h,
                           NOVA_CORNER_RADIUS, body);

    /* Border */
    SDL_Color border = win->focused ? nova_border_focus() : nova_border_default();
    nova_draw_rounded_rect(r, win->x, win->y, win->w, win->h,
                           NOVA_CORNER_RADIUS, border);

    /* Title bar */
    wm_render_titlebar(wm, win);

    /* Client area */
    SDL_Rect client = nova_wm_client_rect(win);
    if (client.w > 0 && client.h > 0) {
        nova_push_clip(nr, client.x, client.y, client.w, client.h);
        if (win->on_draw) win->on_draw(win, nr, client);
        nova_pop_clip(nr);
    }
}

void nova_wm_render(NovaWM *wm) {
    for (int i = 0; i < wm->count; i++) {
        NovaWindow *win = wm_find(wm, wm->zorder[i]);
        if (win) wm_render_window(wm, win);
    }

    /* Snap preview */
    if (wm->snap_preview_active) {
        SDL_Color snap = {80, 140, 255, 30};
        SDL_Color snap_b = {80, 140, 255, 100};
        nova_fill_rounded_rect(wm->renderer->renderer,
            wm->snap_preview.x, wm->snap_preview.y,
            wm->snap_preview.w, wm->snap_preview.h,
            NOVA_CORNER_RADIUS, snap);
        nova_draw_rounded_rect(wm->renderer->renderer,
            wm->snap_preview.x, wm->snap_preview.y,
            wm->snap_preview.w, wm->snap_preview.h,
            NOVA_CORNER_RADIUS, snap_b);
    }
}

/* ---- Event handling ---- */

static void wm_update_btn_hover(NovaWM *wm, int mx, int my) {
    for (int i = 0; i < wm->count; i++) {
        NovaWindow *win = wm->windows[i];
        SDL_Rect bc = btn_close_rect(win);
        SDL_Rect bm = btn_min_rect(win);
        SDL_Rect bx = btn_max_rect(win);
        SDL_Point pt = {mx, my};
        win->btn_close_hover = SDL_PointInRect(&pt, &bc);
        win->btn_min_hover   = SDL_PointInRect(&pt, &bm);
        win->btn_max_hover   = SDL_PointInRect(&pt, &bx);
    }
}

void nova_wm_handle_event(NovaWM *wm, SDL_Event *e) {
    switch (e->type) {
    case SDL_MOUSEMOTION: {
        int mx = e->motion.x, my = e->motion.y;
        wm_update_btn_hover(wm, mx, my);

        if (wm->drag_win >= 0) {
            NovaWindow *win = wm_find(wm, wm->drag_win);
            if (!win) { wm->drag_win = -1; break; }

            if (wm->drag_zone == HIT_TITLE) {
                int nx = mx - wm->drag_ox;
                int ny = my - wm->drag_oy;

                SDL_Rect wa = wm->work_area;
                wm->snap_preview_active = 0;
                if (my <= wa.y + 2) {
                    wm->snap_preview = wa;
                    wm->snap_preview_active = 1;
                } else if (mx <= wa.x + 8) {
                    wm->snap_preview = (SDL_Rect){wa.x, wa.y, wa.w / 2, wa.h};
                    wm->snap_preview_active = 1;
                } else if (mx >= wa.x + wa.w - 8) {
                    wm->snap_preview = (SDL_Rect){wa.x + wa.w / 2, wa.y, wa.w / 2, wa.h};
                    wm->snap_preview_active = 1;
                }

                win->x = nx; win->y = ny;
            } else {
                /* Resize */
                int dx = mx - wm->drag_ox;
                int dy = my - wm->drag_oy;
                int ox = wm->drag_orig_x, oy = wm->drag_orig_y;
                int ow = wm->drag_orig_w, oh = wm->drag_orig_h;

                switch (wm->drag_zone) {
                case HIT_RESIZE_E:
                    win->w = ow + dx; break;
                case HIT_RESIZE_S:
                    win->h = oh + dy; break;
                case HIT_RESIZE_W:
                    win->x = ox + dx; win->w = ow - dx; break;
                case HIT_RESIZE_N:
                    win->y = oy + dy; win->h = oh - dy; break;
                case HIT_RESIZE_SE:
                    win->w = ow + dx; win->h = oh + dy; break;
                case HIT_RESIZE_SW:
                    win->x = ox + dx; win->w = ow - dx; win->h = oh + dy; break;
                case HIT_RESIZE_NE:
                    win->y = oy + dy; win->w = ow + dx; win->h = oh - dy; break;
                case HIT_RESIZE_NW:
                    win->x = ox + dx; win->y = oy + dy;
                    win->w = ow - dx; win->h = oh - dy; break;
                default: break;
                }
                if (win->w < WM_MIN_WIDTH)  { win->x = ox + ow - WM_MIN_WIDTH;  win->w = WM_MIN_WIDTH; }
                if (win->h < WM_MIN_HEIGHT) { win->y = oy + oh - WM_MIN_HEIGHT; win->h = WM_MIN_HEIGHT; }
            }
        }
        break;
    }

    case SDL_MOUSEBUTTONDOWN: {
        int mx = e->button.x, my = e->button.y;

        if (e->button.button == SDL_BUTTON_LEFT) {
            WMHitZone zone;
            NovaWindow *win = nova_wm_hit_test(wm, mx, my, &zone);
            if (!win) break;

            nova_wm_focus(wm, win->id);

            if (zone == HIT_CLOSE) {
                nova_wm_close(wm, win->id);
            } else if (zone == HIT_MIN) {
                nova_wm_minimize(wm, win->id);
            } else if (zone == HIT_MAX) {
                nova_wm_toggle_maximize(wm, win->id);
            } else if (zone == HIT_TITLE) {
                if (e->button.clicks == 2) {
                    nova_wm_toggle_maximize(wm, win->id);
                } else {
                    wm->drag_win  = win->id;
                    wm->drag_zone = HIT_TITLE;
                    wm->drag_ox   = mx - win->x;
                    wm->drag_oy   = my - win->y;
                }
            } else if (zone >= HIT_RESIZE_N && zone <= HIT_RESIZE_SW) {
                wm->drag_win      = win->id;
                wm->drag_zone     = zone;
                wm->drag_ox       = mx;
                wm->drag_oy       = my;
                wm->drag_orig_x   = win->x;
                wm->drag_orig_y   = win->y;
                wm->drag_orig_w   = win->w;
                wm->drag_orig_h   = win->h;
            } else if (zone == HIT_CLIENT && win->on_event) {
                SDL_Rect client = nova_wm_client_rect(win);
                win->on_event(win, e, client);
            }
        }
        break;
    }

    case SDL_MOUSEBUTTONUP: {
        if (e->button.button == SDL_BUTTON_LEFT && wm->drag_win >= 0) {
            NovaWindow *win = wm_find(wm, wm->drag_win);
            if (win && wm->snap_preview_active) {
                if (!(win->state & WS_MAXIMISED)) {
                    win->saved_x = win->x; win->saved_y = win->y;
                    win->saved_w = win->w; win->saved_h = win->h;
                }
                win->x = wm->snap_preview.x;
                win->y = wm->snap_preview.y;
                win->w = wm->snap_preview.w;
                win->h = wm->snap_preview.h;
                win->state |= WS_MAXIMISED;
            }
            wm->drag_win = -1;
            wm->snap_preview_active = 0;
        }
        WMHitZone zone;
        NovaWindow *win = nova_wm_hit_test(wm, e->button.x, e->button.y, &zone);
        if (win && zone == HIT_CLIENT && win->on_event) {
            SDL_Rect client = nova_wm_client_rect(win);
            win->on_event(win, e, client);
        }
        break;
    }

    case SDL_KEYDOWN:
    case SDL_TEXTINPUT: {
        NovaWindow *focused_win = nova_wm_focused(wm);
        if (focused_win && focused_win->on_event) {
            SDL_Rect client = nova_wm_client_rect(focused_win);
            focused_win->on_event(focused_win, e, client);
        }
        break;
    }

    case SDL_MOUSEWHEEL: {
        int mx, my;
        SDL_GetMouseState(&mx, &my);
        WMHitZone zone;
        NovaWindow *win = nova_wm_hit_test(wm, mx, my, &zone);
        if (win && win->on_event) {
            SDL_Rect client = nova_wm_client_rect(win);
            win->on_event(win, e, client);
        }
        break;
    }
    }
}
