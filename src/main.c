/* ============================================================
 *  NovaOS — Main Entry Point
 *
 *  Supports two modes:
 *    ./novaos            — GUI desktop
 *    ./novaos --cli      — Headless terminal (stdin/stdout)
 *    ./novaos --help     — Usage info
 *    ./novaos --version  — Version info
 * ============================================================ */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#include "nova_api.h"
#include "renderer.h"
#include "window_manager.h"
#include "terminal.h"
#include "desktop.h"
#include "theme.h"

/* ============================================================
 *  Internal context (opaque to nova_api.h users)
 * ============================================================ */

struct NovaContext {
    NovaMode      mode;
    SDL_Window   *sdl_win;
    SDL_Renderer *sdl_rend;
    NovaRenderer  renderer;
    NovaWM        wm;
    NovaDesktop  *desktop;
    VfsNode      *fm_root;       /* Shared VFS for file manager */
    int           running;
    int           screen_w;
    int           screen_h;
};

/* ============================================================
 *  Terminal window callbacks
 * ============================================================ */

static void term_draw_cb(NovaWindow *win, NovaRenderer *nr, SDL_Rect client) {
    NovaTerm *t = (NovaTerm *)win->user_data;
    if (t) nova_term_render(t, nr, client);
}

static void term_event_cb(NovaWindow *win, SDL_Event *e, SDL_Rect client) {
    NovaTerm *t = (NovaTerm *)win->user_data;
    if (!t) return;
    switch (e->type) {
    case SDL_KEYDOWN:      nova_term_handle_key(t, &e->key);    break;
    case SDL_TEXTINPUT:    nova_term_handle_text(t, &e->text);  break;
    case SDL_MOUSEWHEEL:   nova_term_handle_wheel(t, &e->wheel); break;
    default: break;
    }
}

static void term_close_cb(NovaWindow *win) {
    NovaTerm *t = (NovaTerm *)win->user_data;
    if (t) nova_term_destroy(t);
    win->user_data = NULL;
}

/* ============================================================
 *  Open a new terminal window
 * ============================================================ */

static void open_terminal(void *ctx) {
    NovaContext *os = (NovaContext *)ctx;

    static int term_count = 0;
    int tx = 80  + term_count * 30;
    int ty = 60  + term_count * 20;
    int tw = 720;
    int th = 480;
    term_count = (term_count + 1) % 6;

    SDL_Rect wa = os->wm.work_area;
    if (tx + tw > wa.x + wa.w) tx = wa.x + 40;
    if (ty + th > wa.y + wa.h) ty = wa.y + 40;

    NovaWindow *win = nova_wm_open(&os->wm, "NovaTerm",
                                    tx, ty, tw, th,
                                    WTYPE_TERMINAL,
                                    term_draw_cb,
                                    term_event_cb,
                                    term_close_cb,
                                    NULL);
    if (!win) return;

    strncpy(win->icon_char, "T", 7);
    win->accent = nova_accent_teal();

    NovaTerm *t = nova_term_create(win);
    if (!t) { nova_wm_close(&os->wm, win->id); return; }
    win->user_data = t;

    nova_desktop_notify(os->desktop, "NovaTerm", "New terminal opened", "T");
}

/* ============================================================
 *  Text Editor (stub)
 * ============================================================ */

typedef struct {
    char  content[8192];
    int   len;
    int   scroll;
} EditorState;

static void editor_draw_cb(NovaWindow *win, NovaRenderer *nr, SDL_Rect client) {
    EditorState *ed = (EditorState *)win->user_data;
    if (!ed) return;

    SDL_Renderer *r = nr->renderer;
    SDL_Color bg = {14, 18, 30, 255};
    nova_fill_rect(r, client.x, client.y, client.w, client.h, bg);

    /* Line numbers bar */
    SDL_Color lnbg = {18, 22, 38, 255};
    nova_fill_rect(r, client.x, client.y, 48, client.h, lnbg);
    SDL_Color lnborder = {40, 55, 90, 100};
    nova_fill_rect(r, client.x + 48, client.y, 1, client.h, lnborder);

    int line_h = 18;
    int pad_x  = 56;
    int line_num = 1 + ed->scroll;
    const char *ptr = ed->content;
    int y = client.y + 8;

    /* Skip to scroll position */
    for (int i = 0; i < ed->scroll && *ptr; i++) {
        while (*ptr && *ptr != '\n') ptr++;
        if (*ptr == '\n') ptr++;
    }

    while (*ptr && y < client.y + client.h - 22) {
        char ln_str[16];
        snprintf(ln_str, sizeof(ln_str), "%3d", line_num);
        SDL_Color ln_c = {60, 80, 130, 200};
        nova_draw_text(nr, FONT_MONO_SM, ln_str, client.x + 4, y, ln_c);

        const char *line_start = ptr;
        while (*ptr && *ptr != '\n') ptr++;

        if (ptr > line_start) {
            char linebuf[512];
            int linelen = (int)(ptr - line_start);
            if (linelen > 511) linelen = 511;
            memcpy(linebuf, line_start, linelen);
            linebuf[linelen] = '\0';

            SDL_Color text_c = {180, 200, 240, 255};
            if (linebuf[0] == '#')
                text_c = (SDL_Color){240, 180, 60, 255};
            else if (linebuf[0] == '/' && linebuf[1] == '/')
                text_c = (SDL_Color){80, 120, 80, 255};

            nova_draw_text_clipped(nr, FONT_MONO_SM, linebuf,
                                   client.x + pad_x, y,
                                   client.w - pad_x - 8, text_c);
        }

        if (*ptr == '\n') ptr++;
        y += line_h;
        line_num++;
    }

    /* Status bar */
    SDL_Color sbg = {20, 25, 44, 255};
    nova_fill_rect(r, client.x, client.y + client.h - 22, client.w, 22, sbg);
    SDL_Color stext = {100, 130, 190, 200};
    nova_draw_text(nr, FONT_UI_SMALL, "NovaEdit  |  C  |  UTF-8  |  LF",
                   client.x + 8, client.y + client.h - 16, stext);
}

static void editor_event_cb(NovaWindow *win, SDL_Event *e, SDL_Rect client) {
    EditorState *ed = (EditorState *)win->user_data;
    if (!ed) return;
    if (e->type == SDL_MOUSEWHEEL) {
        ed->scroll -= e->wheel.y * 2;
        if (ed->scroll < 0) ed->scroll = 0;
    }
    (void)client;
}

static void editor_close_cb(NovaWindow *win) {
    free(win->user_data);
    win->user_data = NULL;
}

static void open_editor(void *ctx) {
    NovaContext *os = (NovaContext *)ctx;
    static int ed_count = 0;
    int ex = 150 + ed_count * 30;
    int ey = 80  + ed_count * 20;
    ed_count = (ed_count + 1) % 4;

    NovaWindow *win = nova_wm_open(&os->wm, "NovaEdit - main.c",
                                    ex, ey, 680, 460,
                                    WTYPE_NORMAL,
                                    editor_draw_cb,
                                    editor_event_cb,
                                    editor_close_cb,
                                    NULL);
    if (!win) return;
    strncpy(win->icon_char, "E", 7);
    win->accent = nova_accent_purple();

    EditorState *ed = calloc(1, sizeof(EditorState));
    if (!ed) { nova_wm_close(&os->wm, win->id); return; }
    const char *sample =
        "/* NovaOS - Sample C File */\n"
        "#include <stdio.h>\n"
        "#include <stdlib.h>\n"
        "#include \"nova.h\"\n"
        "\n"
        "// Entry point\n"
        "int main(int argc, char *argv[]) {\n"
        "    NovaOS *os = nova_init(NOVA_MODE_GUI);\n"
        "    if (!os) return 1;\n"
        "\n"
        "    nova_run(os);\n"
        "    nova_shutdown(os);\n"
        "    return 0;\n"
        "}\n";
    strncpy(ed->content, sample, sizeof(ed->content) - 1);
    ed->content[sizeof(ed->content) - 1] = '\0';
    ed->len = (int)strlen(ed->content);
    win->user_data = ed;

    nova_desktop_notify(os->desktop, "NovaEdit", "Opened main.c", "E");
}

/* ============================================================
 *  File Manager stub
 * ============================================================ */

typedef struct {
    VfsNode *root;
    VfsNode *cwd;
    int      hovered_item;
} FMState;

static void fm_draw_cb(NovaWindow *win, NovaRenderer *nr, SDL_Rect client) {
    FMState *fm = (FMState *)win->user_data;
    if (!fm) return;

    SDL_Renderer *r = nr->renderer;
    SDL_Color bg = {14, 18, 30, 255};
    nova_fill_rect(r, client.x, client.y, client.w, client.h, bg);

    /* Sidebar */
    SDL_Color sbar_bg = {16, 20, 36, 255};
    nova_fill_rect(r, client.x, client.y, 160, client.h, sbar_bg);
    SDL_Color sbar_border = {35, 48, 80, 100};
    nova_fill_rect(r, client.x + 160, client.y, 1, client.h, sbar_border);

    const char *places[] = {"Home", "Desktop", "Documents",
                              "Downloads", "Pictures", "Trash", NULL};
    int py = client.y + 12;
    for (int i = 0; places[i]; i++) {
        SDL_Color pc = {140, 160, 210, 200};
        nova_draw_text(nr, FONT_UI_SMALL, places[i],
                       client.x + 12, py, pc);
        py += 24;
    }

    /* Path bar */
    char path[512];
    vfs_path_string(fm->cwd, path, sizeof(path));
    SDL_Color pathbar_bg = {18, 22, 40, 255};
    nova_fill_rect(r, client.x + 162, client.y, client.w - 162, 36, pathbar_bg);
    SDL_Color pathbar_border = {35, 48, 80, 80};
    nova_fill_rect(r, client.x + 162, client.y + 35, client.w - 162, 1, pathbar_border);
    SDL_Color path_c = {160, 180, 230, 255};
    nova_draw_text_clipped(nr, FONT_UI_SMALL, path,
                           client.x + 170, client.y + 10,
                           client.w - 180, path_c);

    /* File grid */
    int grid_x = client.x + 170;
    int grid_y = client.y + 48;
    int col = 0;
    int item_w = 80, item_h = 80;
    int gap_x = 12, gap_y = 16;
    int cols = (client.w - 170) / (item_w + gap_x);
    if (cols < 1) cols = 1;

    for (int i = 0; i < fm->cwd->n_children; i++) {
        VfsNode *child = fm->cwd->children[i];
        int ix = grid_x + col * (item_w + gap_x);
        int iy = grid_y + (i / cols) * (item_h + gap_y);

        if (iy + item_h > client.y + client.h) break;

        if (fm->hovered_item == i) {
            SDL_Color hbg = {50, 80, 160, 60};
            nova_fill_rounded_rect(r, ix - 4, iy - 4, item_w + 8, item_h + 4,
                                   8, hbg);
        }

        const char *icon = child->type == VFS_DIR ? "D" : "F";
        SDL_Color ic = {200, 215, 248, 220};
        nova_draw_text_centered(nr, FONT_UI_LARGE, icon,
                                ix, iy, item_w, 44, ic);

        SDL_Color nc = {180, 200, 240, 220};
        nova_draw_text_centered(nr, FONT_UI_SMALL, child->name,
                                ix, iy + 46, item_w, 16, nc);

        col++;
        if (col >= cols) col = 0;
    }

    /* Status bar */
    SDL_Color sbg = {16, 20, 36, 255};
    nova_fill_rect(r, client.x, client.y + client.h - 22, client.w, 22, sbg);
    char status[128];
    snprintf(status, sizeof(status), "%d items", fm->cwd->n_children);
    SDL_Color sc = {90, 120, 180, 200};
    nova_draw_text(nr, FONT_UI_SMALL, status,
                   client.x + 170, client.y + client.h - 16, sc);
}

static void fm_event_cb(NovaWindow *win, SDL_Event *e, SDL_Rect client) {
    FMState *fm = (FMState *)win->user_data;
    if (!fm) return;
    if (e->type == SDL_MOUSEMOTION) {
        int mx = e->motion.x, my = e->motion.y;
        int grid_x = client.x + 170;
        int grid_y = client.y + 48;
        int item_w = 80, item_h = 80;
        int gap_x = 12, gap_y = 16;
        int cols = (client.w - 170) / (item_w + gap_x);
        if (cols < 1) cols = 1;
        fm->hovered_item = -1;
        for (int i = 0; i < fm->cwd->n_children; i++) {
            int ix = grid_x + (i % cols) * (item_w + gap_x);
            int iy = grid_y + (i / cols) * (item_h + gap_y);
            if (mx >= ix - 4 && mx < ix + item_w + 4 &&
                my >= iy - 4 && my < iy + item_h + 4) {
                fm->hovered_item = i;
                break;
            }
        }
    }
    if (e->type == SDL_MOUSEBUTTONDOWN && e->button.clicks == 2) {
        if (fm->hovered_item >= 0 && fm->hovered_item < fm->cwd->n_children) {
            VfsNode *child = fm->cwd->children[fm->hovered_item];
            if (child->type == VFS_DIR) {
                fm->cwd = child;
                fm->hovered_item = -1;
            }
        }
    }
}

static void fm_close_cb(NovaWindow *win) {
    free(win->user_data);
    win->user_data = NULL;
}

static void open_file_manager(void *ctx) {
    NovaContext *os = (NovaContext *)ctx;
    static int fm_count = 0;
    int fx = 120 + fm_count * 24;
    int fy = 60  + fm_count * 16;
    fm_count = (fm_count + 1) % 4;

    NovaWindow *win = nova_wm_open(&os->wm, "Files",
                                    fx, fy, 700, 480,
                                    WTYPE_NORMAL,
                                    fm_draw_cb,
                                    fm_event_cb,
                                    fm_close_cb,
                                    NULL);
    if (!win) return;
    strncpy(win->icon_char, "F", 7);
    win->accent = nova_accent_amber();

    FMState *fm = calloc(1, sizeof(FMState));
    if (!fm) { nova_wm_close(&os->wm, win->id); return; }
    fm->root = os->fm_root;
    fm->cwd  = vfs_resolve(os->fm_root, os->fm_root, "/home/novauser");
    if (!fm->cwd) fm->cwd = os->fm_root;
    fm->hovered_item = -1;
    win->user_data = fm;

    nova_desktop_notify(os->desktop, "Files", "Opened file manager", "F");
}

/* ============================================================
 *  About dialog
 * ============================================================ */

static void about_draw_cb(NovaWindow *win, NovaRenderer *nr, SDL_Rect client) {
    SDL_Renderer *r = nr->renderer;
    (void)win;

    SDL_Color top = {16, 20, 38, 255};
    SDL_Color bot = {10, 14, 28, 255};
    nova_fill_gradient_v(r, client.x, client.y, client.w, client.h, top, bot);

    SDL_Color logo_c = {100, 180, 255, 255};
    nova_draw_text_centered(nr, FONT_UI_LARGE, "NovaOS",
                            client.x, client.y + 20, client.w, 32, logo_c);

    SDL_Color ver_c = {80, 120, 200, 220};
    nova_draw_text_centered(nr, FONT_UI_SMALL, "Version 1.0.0",
                            client.x, client.y + 58, client.w, 18, ver_c);

    SDL_Color div_c = {40, 60, 100, 100};
    nova_fill_rect(r, client.x + 20, client.y + 84, client.w - 40, 1, div_c);

    const char *labels[] = {"Kernel:", "Desktop:", "WM:", "Shell:",
                              "Theme:", NULL};
    const char *values[] = {"nova-1.0.0", "NovaDesktop 1.0", "NovaWM",
                              "NovaTerm", "Midnight Aurora", NULL};

    int gy = client.y + 100;
    for (int i = 0; labels[i]; i++) {
        SDL_Color lc = {100, 130, 200, 200};
        SDL_Color vc = {180, 200, 240, 230};
        nova_draw_text(nr, FONT_UI_SMALL, labels[i], client.x + 30, gy, lc);
        nova_draw_text(nr, FONT_UI_SMALL, values[i], client.x + 140, gy, vc);
        gy += 22;
    }

    SDL_Color fc = {60, 80, 130, 180};
    nova_draw_text_centered(nr, FONT_UI_SMALL, "NovaOS Project",
                            client.x, client.y + client.h - 24,
                            client.w, 18, fc);
}

static void about_event_cb(NovaWindow *win, SDL_Event *e, SDL_Rect client) {
    (void)win; (void)e; (void)client;
}

static void about_close_cb(NovaWindow *win) {
    (void)win;
}

static void open_about(void *ctx) {
    NovaContext *os = (NovaContext *)ctx;
    NovaWindow *win = nova_wm_open(&os->wm, "About NovaOS",
                                    os->screen_w / 2 - 200,
                                    os->screen_h / 2 - 200,
                                    400, 340,
                                    WTYPE_DIALOG,
                                    about_draw_cb,
                                    about_event_cb,
                                    about_close_cb,
                                    NULL);
    if (!win) return;
    strncpy(win->icon_char, "i", 7);
    win->accent = nova_accent_blue();
}

/* ============================================================
 *  Public API implementation (nova_api.h)
 * ============================================================ */

const char *nova_error_string(NovaError err) {
    switch (err) {
        case NOVA_OK:           return "No error";
        case NOVA_ERR_INIT:     return "SDL initialization failed";
        case NOVA_ERR_WINDOW:   return "Could not create window";
        case NOVA_ERR_RENDERER: return "Could not create renderer";
        case NOVA_ERR_FONT:     return "No fonts found";
        case NOVA_ERR_ALLOC:    return "Memory allocation failed";
    }
    return "Unknown error";
}

NovaContext *nova_init(NovaMode mode) {
    NovaContext *ctx = calloc(1, sizeof(NovaContext));
    if (!ctx) return NULL;
    ctx->mode = mode;

    if (mode == NOVA_MODE_CLI)
        return ctx;  /* CLI mode needs no SDL */

    /* SDL init */
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) < 0) {
        fprintf(stderr, "NovaOS: SDL_Init: %s\n", SDL_GetError());
        free(ctx);
        return NULL;
    }

    /* Window size */
    SDL_DisplayMode dm;
    SDL_GetCurrentDisplayMode(0, &dm);
    ctx->screen_w = dm.w;
    ctx->screen_h = dm.h;
    if (ctx->screen_w <= 0) ctx->screen_w = 1280;
    if (ctx->screen_h <= 0) ctx->screen_h = 800;

    const char *win_mode = getenv("NOVA_WINDOWED");
    Uint32 flags = win_mode ? SDL_WINDOW_RESIZABLE
                            : SDL_WINDOW_FULLSCREEN_DESKTOP;
    if (win_mode) {
        ctx->screen_w = 1280;
        ctx->screen_h = 800;
    }

    ctx->sdl_win = SDL_CreateWindow(
        "NovaOS 1.0",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        ctx->screen_w, ctx->screen_h, flags);
    if (!ctx->sdl_win) {
        fprintf(stderr, "NovaOS: SDL_CreateWindow: %s\n", SDL_GetError());
        SDL_Quit();
        free(ctx);
        return NULL;
    }

    ctx->sdl_rend = SDL_CreateRenderer(
        ctx->sdl_win, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ctx->sdl_rend) {
        ctx->sdl_rend = SDL_CreateRenderer(ctx->sdl_win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!ctx->sdl_rend) {
        fprintf(stderr, "NovaOS: SDL_CreateRenderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(ctx->sdl_win);
        SDL_Quit();
        free(ctx);
        return NULL;
    }

    SDL_GetWindowSize(ctx->sdl_win, &ctx->screen_w, &ctx->screen_h);
    SDL_SetRenderDrawBlendMode(ctx->sdl_rend, SDL_BLENDMODE_BLEND);
    SDL_StartTextInput();

    /* Renderer */
    if (nova_renderer_init(&ctx->renderer, ctx->sdl_rend,
                           ctx->screen_w, ctx->screen_h) < 0) {
        SDL_DestroyRenderer(ctx->sdl_rend);
        SDL_DestroyWindow(ctx->sdl_win);
        SDL_Quit();
        free(ctx);
        return NULL;
    }

    /* WM */
    SDL_Rect work = {0, 0, ctx->screen_w, ctx->screen_h - NOVA_TASKBAR_H};
    nova_wm_init(&ctx->wm, &ctx->renderer, work);

    /* Desktop */
    ctx->desktop = nova_desktop_create(&ctx->renderer, &ctx->wm,
                                        ctx->screen_w, ctx->screen_h);
    if (!ctx->desktop) {
        nova_renderer_destroy(&ctx->renderer);
        SDL_DestroyRenderer(ctx->sdl_rend);
        SDL_DestroyWindow(ctx->sdl_win);
        SDL_Quit();
        free(ctx);
        return NULL;
    }

    /* Shared VFS */
    ctx->fm_root = vfs_make_root();

    /* Desktop icons */
    nova_desktop_add_icon(ctx->desktop, "Terminal",
        "T", NOVA_COLOR(40, 140, 140, 200), open_terminal, ctx);
    nova_desktop_add_icon(ctx->desktop, "Editor",
        "E", NOVA_COLOR(120, 60, 200, 200), open_editor, ctx);
    nova_desktop_add_icon(ctx->desktop, "Files",
        "F", NOVA_COLOR(200, 140, 40, 200), open_file_manager, ctx);
    nova_desktop_add_icon(ctx->desktop, "About",
        "i", NOVA_COLOR(40, 100, 200, 200), open_about, ctx);

    /* Launcher entries */
    nova_launcher_add_app(ctx->desktop, "Terminal",
        "T", NOVA_COLOR(40, 140, 140, 220), open_terminal, ctx);
    nova_launcher_add_app(ctx->desktop, "Editor",
        "E", NOVA_COLOR(120, 60, 200, 220), open_editor, ctx);
    nova_launcher_add_app(ctx->desktop, "Files",
        "F", NOVA_COLOR(200, 140, 40, 220), open_file_manager, ctx);
    nova_launcher_add_app(ctx->desktop, "About",
        "i", NOVA_COLOR(40, 100, 200, 220), open_about, ctx);
    nova_launcher_add_app(ctx->desktop, "Settings",
        "S", NOVA_COLOR(80, 80, 80, 220), NULL, NULL);

    /* Boot notification */
    nova_desktop_notify(ctx->desktop, "Welcome to NovaOS",
                        "v1.0.0", "!");

    /* Open terminal by default */
    open_terminal(ctx);

    ctx->running = 1;
    return ctx;
}

int nova_run(NovaContext *ctx) {
    if (!ctx) return -1;

    if (ctx->mode == NOVA_MODE_CLI) {
        nova_cli_run();
        return 0;
    }

    const int FRAME_MS = 1000 / NOVA_TARGET_FPS;

    while (ctx->running) {
        Uint32 frame_start = SDL_GetTicks();

        /* Event processing */
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT ||
               (e.type == SDL_KEYDOWN &&
                e.key.keysym.sym == SDLK_q &&
                (e.key.keysym.mod & KMOD_ALT))) {
                ctx->running = 0;
                break;
            }
            if (e.type == SDL_WINDOWEVENT &&
                e.window.event == SDL_WINDOWEVENT_RESIZED) {
                SDL_GetWindowSize(ctx->sdl_win, &ctx->screen_w, &ctx->screen_h);
                ctx->renderer.screen_w = ctx->screen_w;
                ctx->renderer.screen_h = ctx->screen_h;
                ctx->desktop->screen_w = ctx->screen_w;
                ctx->desktop->screen_h = ctx->screen_h;
                SDL_Rect wa = {0, 0, ctx->screen_w, ctx->screen_h - NOVA_TASKBAR_H};
                ctx->wm.work_area = wa;
            }

            nova_desktop_handle_event(ctx->desktop, &e);
            nova_wm_handle_event(&ctx->wm, &e);
        }

        /* Update terminal blink states */
        for (int i = 0; i < ctx->wm.count; i++) {
            NovaWindow *win = ctx->wm.windows[i];
            if (win->type == WTYPE_TERMINAL && win->user_data)
                nova_term_update((NovaTerm *)win->user_data);
        }

        nova_desktop_update(ctx->desktop);

        /* Render */
        SDL_SetRenderDrawColor(ctx->sdl_rend, 8, 10, 18, 255);
        SDL_RenderClear(ctx->sdl_rend);
        nova_desktop_render(ctx->desktop);
        SDL_RenderPresent(ctx->sdl_rend);

        /* Frame pacing */
        Uint32 elapsed = SDL_GetTicks() - frame_start;
        if (elapsed < (Uint32)FRAME_MS)
            SDL_Delay(FRAME_MS - elapsed);
    }

    return 0;
}

void nova_shutdown(NovaContext *ctx) {
    if (!ctx) return;

    if (ctx->mode == NOVA_MODE_GUI) {
        SDL_StopTextInput();

        while (ctx->wm.count > 0)
            nova_wm_close(&ctx->wm, ctx->wm.windows[0]->id);

        nova_desktop_destroy(ctx->desktop);
        nova_wm_destroy(&ctx->wm);

        if (ctx->fm_root) vfs_free_tree(ctx->fm_root);

        nova_renderer_destroy(&ctx->renderer);

        if (ctx->sdl_rend) SDL_DestroyRenderer(ctx->sdl_rend);
        if (ctx->sdl_win)  SDL_DestroyWindow(ctx->sdl_win);
        SDL_Quit();
    }

    free(ctx);
}

int nova_register_app(NovaContext *ctx, const char *name,
                      const char *icon, NovaAppCallback callback,
                      void *user_data) {
    if (!ctx || ctx->mode != NOVA_MODE_GUI || !ctx->desktop)
        return NOVA_ERR_INIT;

    nova_desktop_add_icon(ctx->desktop, name, icon,
                          NOVA_COLOR(80, 120, 200, 200),
                          callback, user_data);
    nova_launcher_add_app(ctx->desktop, name, icon,
                          NOVA_COLOR(80, 120, 200, 220),
                          callback, user_data);
    return NOVA_OK;
}

void nova_notify(NovaContext *ctx, const char *title, const char *body) {
    if (!ctx || !ctx->desktop) return;
    nova_desktop_notify(ctx->desktop, title, body, "!");
}

/* ============================================================
 *  main()
 * ============================================================ */

static void print_usage(void) {
    printf("Usage: novaos [OPTIONS]\n\n");
    printf("Options:\n");
    printf("  --cli       Run in headless CLI mode (stdin/stdout)\n");
    printf("  --help      Show this help message\n");
    printf("  --version   Show version\n\n");
    printf("Environment:\n");
    printf("  NOVA_WINDOWED=1   Run GUI in 1280x800 window\n");
}

int main(int argc, char *argv[]) {
    NovaMode mode = NOVA_MODE_GUI;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--cli") == 0) {
            mode = NOVA_MODE_CLI;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage();
            return 0;
        } else if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0) {
            printf("NovaOS 1.0.0\n");
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage();
            return 1;
        }
    }

    NovaContext *ctx = nova_init(mode);
    if (!ctx) {
        fprintf(stderr, "NovaOS: initialization failed\n");
        return 1;
    }

    int ret = nova_run(ctx);
    nova_shutdown(ctx);
    return ret;
}
