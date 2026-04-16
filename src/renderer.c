/* ============================================================
 *  NovaOS — Renderer Implementation
 * ============================================================ */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "renderer.h"

/* ---- Font loading helpers ---- */

static const char *FONT_PATHS_REGULAR[] = {
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
    "/usr/share/fonts/liberation-sans-fonts/LiberationSans-Regular.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
    "/usr/share/fonts/google-noto-fonts/NotoSans-Regular.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
    NULL
};

static const char *FONT_PATHS_MONO[] = {
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/dejavu-sans-mono-fonts/DejaVuSansMono.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    "/usr/share/fonts/liberation-mono-fonts/LiberationMono-Regular.ttf",
    "/usr/share/fonts/truetype/freefont/FreeMono.ttf",
    "/usr/share/fonts/truetype/ubuntu/UbuntuMono-R.ttf",
    "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
    NULL
};

static const char *FONT_PATHS_BOLD[] = {
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
    "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    "/usr/share/fonts/liberation-sans-fonts/LiberationSans-Bold.ttf",
    "/usr/share/fonts/truetype/ubuntu/Ubuntu-B.ttf",
    NULL
};

static TTF_Font *load_font_from_list(const char **paths, int size) {
    for (int i = 0; paths[i]; i++) {
        TTF_Font *f = TTF_OpenFont(paths[i], size);
        if (f) return f;
    }
    return NULL;
}

/* ---- Init / Destroy ---- */

int nova_renderer_init(NovaRenderer *nr, SDL_Renderer *r, int w, int h) {
    memset(nr, 0, sizeof(*nr));
    nr->renderer = r;
    nr->screen_w = w;
    nr->screen_h = h;

    if (TTF_Init() < 0) {
        fprintf(stderr, "NovaOS: TTF_Init failed: %s\n", TTF_GetError());
        return -1;
    }

    nr->fonts[FONT_UI_SMALL]  = load_font_from_list(FONT_PATHS_REGULAR, NOVA_FONT_SM);
    nr->fonts[FONT_UI_NORMAL] = load_font_from_list(FONT_PATHS_REGULAR, NOVA_FONT_MD);
    nr->fonts[FONT_UI_LARGE]  = load_font_from_list(FONT_PATHS_REGULAR, NOVA_FONT_LG);
    nr->fonts[FONT_UI_TITLE]  = load_font_from_list(FONT_PATHS_REGULAR, NOVA_FONT_TITLE);
    nr->fonts[FONT_MONO_SM]   = load_font_from_list(FONT_PATHS_MONO, NOVA_FONT_SM);
    nr->fonts[FONT_MONO_MD]   = load_font_from_list(FONT_PATHS_MONO, NOVA_FONT_MD);
    nr->fonts[FONT_MONO_LG]   = load_font_from_list(FONT_PATHS_MONO, NOVA_FONT_LG);
    nr->fonts[FONT_UI_BOLD]   = load_font_from_list(FONT_PATHS_BOLD, NOVA_FONT_TITLE);

    /* Fallback: reuse normal font for any slot that failed */
    for (int i = 0; i < NOVA_MAX_FONTS; i++) {
        if (!nr->fonts[i] && nr->fonts[FONT_UI_NORMAL])
            nr->fonts[i] = nr->fonts[FONT_UI_NORMAL];
    }

    if (!nr->fonts[FONT_UI_NORMAL]) {
        fprintf(stderr, "NovaOS: Could not load any fonts!\n");
        return -1;
    }

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    return 0;
}

void nova_renderer_destroy(NovaRenderer *nr) {
    /* Close fonts, avoiding double-free of shared pointers */
    for (int i = 0; i < NOVA_MAX_FONTS; i++) {
        if (nr->fonts[i]) {
            for (int j = i + 1; j < NOVA_MAX_FONTS; j++) {
                if (nr->fonts[j] == nr->fonts[i])
                    nr->fonts[j] = NULL;
            }
            TTF_CloseFont(nr->fonts[i]);
            nr->fonts[i] = NULL;
        }
    }
    TTF_Quit();
}

/* ---- Colour helper ---- */

void nova_set_color(SDL_Renderer *r, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
}

/* ---- Rectangle ---- */

void nova_fill_rect(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c) {
    nova_set_color(r, c);
    SDL_Rect rect = {x, y, w, h};
    SDL_RenderFillRect(r, &rect);
}

void nova_draw_rect(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c) {
    nova_set_color(r, c);
    SDL_Rect rect = {x, y, w, h};
    SDL_RenderDrawRect(r, &rect);
}

/* ---- Circle via scanlines ---- */

void nova_fill_circle(SDL_Renderer *r, int cx, int cy, int radius, SDL_Color c) {
    nova_set_color(r, c);
    for (int dy = -radius; dy <= radius; dy++) {
        int dx = (int)sqrt((double)(radius * radius - dy * dy));
        SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

/* ---- Rounded rectangle ---- */

void nova_fill_rounded_rect(SDL_Renderer *r, int x, int y, int w, int h,
                             int rad, SDL_Color c) {
    if (rad < 1) { nova_fill_rect(r, x, y, w, h, c); return; }
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;

    nova_set_color(r, c);

    /* Centre strip */
    SDL_Rect centre = {x + rad, y, w - 2 * rad, h};
    SDL_RenderFillRect(r, &centre);
    /* Left strip */
    SDL_Rect left = {x, y + rad, rad, h - 2 * rad};
    SDL_RenderFillRect(r, &left);
    /* Right strip */
    SDL_Rect right = {x + w - rad, y + rad, rad, h - 2 * rad};
    SDL_RenderFillRect(r, &right);

    /* Four quarter-circles */
    int corners[4][2] = {
        {x + rad,     y + rad},
        {x + w - rad, y + rad},
        {x + rad,     y + h - rad},
        {x + w - rad, y + h - rad}
    };
    for (int q = 0; q < 4; q++) {
        int ccx = corners[q][0];
        int ccy = corners[q][1];
        for (int dy = 0; dy < rad; dy++) {
            int dx = (int)sqrt((double)(rad * rad - dy * dy));
            int row_y = (q < 2) ? ccy - dy : ccy + dy;
            int lx    = (q % 2 == 0) ? ccx - dx : ccx;
            int rx    = (q % 2 == 0) ? ccx      : ccx + dx;
            SDL_RenderDrawLine(r, lx, row_y, rx, row_y);
        }
    }
}

void nova_draw_rounded_rect(SDL_Renderer *r, int x, int y, int w, int h,
                             int rad, SDL_Color c) {
    nova_set_color(r, c);
    if (rad < 1) { nova_draw_rect(r, x, y, w, h, c); return; }

    /* Horizontal lines */
    SDL_RenderDrawLine(r, x + rad, y,       x + w - rad, y);
    SDL_RenderDrawLine(r, x + rad, y + h - 1, x + w - rad, y + h - 1);
    /* Vertical lines */
    SDL_RenderDrawLine(r, x,       y + rad, x,           y + h - rad);
    SDL_RenderDrawLine(r, x + w - 1, y + rad, x + w - 1, y + h - rad);

    /* Corners using midpoint circle */
    int f = 1 - rad, ddx = 0, ddy = -2 * rad, px = 0, py = rad;
    int cx_[4] = {x + w - rad - 1, x + rad, x + w - rad - 1, x + rad};
    int cy_[4] = {y + rad,         y + rad, y + h - rad - 1, y + h - rad - 1};

    while (px <= py) {
        for (int q = 0; q < 4; q++) {
            int sx = (q % 2 == 0) ? 1 : -1;
            int sy = (q < 2) ? -1 : 1;
            SDL_RenderDrawPoint(r, cx_[q] + sx * px, cy_[q] + sy * py);
            SDL_RenderDrawPoint(r, cx_[q] + sx * py, cy_[q] + sy * px);
        }
        if (f >= 0) { py--; ddy += 2; f += ddy; }
        px++; ddx += 2; f += ddx + 1;
    }
}

/* ---- Gradient fill (vertical) ---- */

void nova_fill_gradient_v(SDL_Renderer *r, int x, int y, int w, int h,
                           SDL_Color top, SDL_Color bot) {
    for (int i = 0; i < h; i++) {
        float t = (float)i / (float)(h > 1 ? h - 1 : 1);
        SDL_Color c = nova_color_lerp(top, bot, t);
        nova_set_color(r, c);
        SDL_RenderDrawLine(r, x, y + i, x + w - 1, y + i);
    }
}

/* ---- Line ---- */

void nova_draw_line(SDL_Renderer *r, int x1, int y1, int x2, int y2,
                    SDL_Color c) {
    nova_set_color(r, c);
    SDL_RenderDrawLine(r, x1, y1, x2, y2);
}

/* ---- Drop shadow ---- */

void nova_draw_shadow(SDL_Renderer *r, int x, int y, int w, int h,
                      int spread, int alpha) {
    for (int i = spread; i > 0; i--) {
        int a = alpha * (spread - i + 1) / spread;
        SDL_Color sc = {0, 0, 0, (Uint8)a};
        nova_fill_rounded_rect(r,
            x + i, y + i,
            w + (spread - i) * 2, h + (spread - i) * 2,
            NOVA_CORNER_RADIUS + i, sc);
    }
}

/* ---- Text ---- */

int nova_draw_text(NovaRenderer *nr, NovaFontID fid,
                   const char *text, int x, int y, SDL_Color c) {
    if (!text || !text[0]) return 0;
    TTF_Font *f = nr->fonts[fid];
    if (!f) return 0;

    SDL_Surface *surf = TTF_RenderUTF8_Blended(f, text, c);
    if (!surf) return 0;

    SDL_Texture *tex = SDL_CreateTextureFromSurface(nr->renderer, surf);
    int tw = surf->w, th = surf->h;
    SDL_FreeSurface(surf);
    if (!tex) return 0;

    SDL_Rect dst = {x, y, tw, th};
    SDL_RenderCopy(nr->renderer, tex, NULL, &dst);
    SDL_DestroyTexture(tex);
    return tw;
}

int nova_draw_text_clipped(NovaRenderer *nr, NovaFontID fid,
                           const char *text, int x, int y, int max_w,
                           SDL_Color c) {
    if (!text || !text[0] || max_w <= 0) return 0;
    TTF_Font *f = nr->fonts[fid];
    if (!f) return 0;

    int tw, th;
    TTF_SizeUTF8(f, text, &tw, &th);

    if (tw <= max_w)
        return nova_draw_text(nr, fid, text, x, y, c);

    /* Find truncation point */
    char buf[1024];
    strncpy(buf, text, sizeof(buf) - 4);
    buf[sizeof(buf) - 4] = '\0';

    int ellipsis_w;
    TTF_SizeUTF8(f, "...", &ellipsis_w, &th);
    int target = max_w - ellipsis_w;

    int len = (int)strlen(buf);
    while (len > 0) {
        buf[len] = '\0';
        TTF_SizeUTF8(f, buf, &tw, &th);
        if (tw <= target) break;
        len--;
    }
    strncat(buf, "...", sizeof(buf) - strlen(buf) - 1);
    return nova_draw_text(nr, fid, buf, x, y, c);
}

void nova_measure_text(NovaRenderer *nr, NovaFontID fid,
                       const char *text, int *w, int *h) {
    *w = 0; *h = 0;
    if (!text || !text[0]) return;
    TTF_Font *f = nr->fonts[fid];
    if (!f) return;
    TTF_SizeUTF8(f, text, w, h);
}

void nova_draw_text_centered(NovaRenderer *nr, NovaFontID fid,
                             const char *text,
                             int rx, int ry, int rw, int rh,
                             SDL_Color c) {
    int tw, th;
    nova_measure_text(nr, fid, text, &tw, &th);
    int x = rx + (rw - tw) / 2;
    int y = ry + (rh - th) / 2;
    nova_draw_text(nr, fid, text, x, y, c);
}

/* ---- Clipping (instance-scoped, not global) ---- */

void nova_push_clip(NovaRenderer *nr, int x, int y, int w, int h) {
    SDL_Rect rect = {x, y, w, h};
    if (nr->clip_sp < NOVA_MAX_CLIPS)
        nr->clip_stack[nr->clip_sp++] = rect;
    SDL_RenderSetClipRect(nr->renderer, &rect);
}

void nova_pop_clip(NovaRenderer *nr) {
    if (nr->clip_sp > 0) nr->clip_sp--;
    if (nr->clip_sp > 0)
        SDL_RenderSetClipRect(nr->renderer, &nr->clip_stack[nr->clip_sp - 1]);
    else
        SDL_RenderSetClipRect(nr->renderer, NULL);
}

/* ---- Colour utilities ---- */

SDL_Color nova_color_lerp(SDL_Color a, SDL_Color b, float t) {
    return (SDL_Color){
        (Uint8)(a.r + (b.r - a.r) * t),
        (Uint8)(a.g + (b.g - a.g) * t),
        (Uint8)(a.b + (b.b - a.b) * t),
        (Uint8)(a.a + (b.a - a.a) * t)
    };
}

SDL_Color nova_color_alpha(SDL_Color c, int alpha) {
    c.a = (Uint8)(c.a * alpha / 255);
    return c;
}

/* ---- Simple desktop background (solid gradient, no animations) ---- */

void nova_draw_desktop_bg(SDL_Renderer *r, int w, int h) {
    SDL_Color top = {8, 12, 24, 255};
    SDL_Color bot = {14, 18, 34, 255};
    for (int i = 0; i < h; i++) {
        float t = (float)i / (float)(h > 1 ? h - 1 : 1);
        SDL_Color c = {
            (Uint8)(top.r + (bot.r - top.r) * t),
            (Uint8)(top.g + (bot.g - top.g) * t),
            (Uint8)(top.b + (bot.b - top.b) * t),
            255
        };
        SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 255);
        SDL_RenderDrawLine(r, 0, i, w - 1, i);
    }
}
