#ifndef NOVA_RENDERER_H
#define NOVA_RENDERER_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include "theme.h"

/* ============================================================
 *  NovaOS — Renderer
 *  Low-level drawing primitives used by all subsystems
 * ============================================================ */

#define NOVA_MAX_FONTS   8
#define NOVA_MAX_CLIPS   64

typedef enum {
    FONT_UI_SMALL  = 0,
    FONT_UI_NORMAL = 1,
    FONT_UI_LARGE  = 2,
    FONT_UI_TITLE  = 3,
    FONT_MONO_SM   = 4,
    FONT_MONO_MD   = 5,
    FONT_MONO_LG   = 6,
    FONT_UI_BOLD   = 7
} NovaFontID;

/* Global renderer state */
typedef struct {
    SDL_Renderer *renderer;
    TTF_Font     *fonts[NOVA_MAX_FONTS];
    int           screen_w;
    int           screen_h;
    /* Clip stack (owned by renderer, not global) */
    SDL_Rect      clip_stack[NOVA_MAX_CLIPS];
    int           clip_sp;
} NovaRenderer;

/* Initialise / tear down */
int  nova_renderer_init(NovaRenderer *nr, SDL_Renderer *r, int w, int h);
void nova_renderer_destroy(NovaRenderer *nr);

/* ---- Primitives ---- */

void nova_set_color(SDL_Renderer *r, SDL_Color c);
void nova_fill_rect(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c);
void nova_draw_rect(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c);

void nova_fill_rounded_rect(SDL_Renderer *r, int x, int y, int w, int h,
                             int radius, SDL_Color c);
void nova_draw_rounded_rect(SDL_Renderer *r, int x, int y, int w, int h,
                             int radius, SDL_Color c);

void nova_fill_gradient_v(SDL_Renderer *r, int x, int y, int w, int h,
                           SDL_Color top, SDL_Color bot);

void nova_fill_circle(SDL_Renderer *r, int cx, int cy, int radius, SDL_Color c);

void nova_draw_line(SDL_Renderer *r, int x1, int y1, int x2, int y2,
                    SDL_Color c);

void nova_draw_shadow(SDL_Renderer *r, int x, int y, int w, int h,
                      int spread, int alpha);

/* ---- Text ---- */

int nova_draw_text(NovaRenderer *nr, NovaFontID fid,
                   const char *text, int x, int y, SDL_Color c);

int nova_draw_text_clipped(NovaRenderer *nr, NovaFontID fid,
                           const char *text, int x, int y, int max_w,
                           SDL_Color c);

void nova_measure_text(NovaRenderer *nr, NovaFontID fid,
                       const char *text, int *w, int *h);

void nova_draw_text_centered(NovaRenderer *nr, NovaFontID fid,
                             const char *text,
                             int rx, int ry, int rw, int rh,
                             SDL_Color c);

/* ---- Clipping ---- */
void nova_push_clip(NovaRenderer *nr, int x, int y, int w, int h);
void nova_pop_clip(NovaRenderer *nr);

/* ---- Misc ---- */

SDL_Color nova_color_lerp(SDL_Color a, SDL_Color b, float t);
SDL_Color nova_color_alpha(SDL_Color c, int alpha);

/* Draw simple background (solid gradient, no animation) */
void nova_draw_desktop_bg(SDL_Renderer *r, int w, int h);

#endif /* NOVA_RENDERER_H */
