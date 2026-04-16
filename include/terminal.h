#ifndef NOVA_TERMINAL_H
#define NOVA_TERMINAL_H

#include <SDL2/SDL.h>
#include "renderer.h"
#include "window_manager.h"

/* ============================================================
 *  NovaOS — Terminal Emulator  (NovaTerm)
 *  Features:
 *    - Scrollback buffer (2000 lines)
 *    - Command history (200 entries)
 *    - Tab-completion for filesystem
 *    - Cursor blink
 *    - 16-colour ANSI palette
 *    - Built-in command interpreter:
 *        ls, cd, pwd, echo, cat, mkdir, rm, rmdir,
 *        clear, help, date, uname, ps, neofetch, exit
 * ============================================================ */

#define TERM_COLS_MAX        512
#define TERM_ROWS_MAX        200
#define TERM_SCROLLBACK      2000
#define TERM_HISTORY_MAX     200
#define TERM_CMD_MAX         4096
#define TERM_TAB_STOPS       8
#define TERM_BLINK_MS        530

/* ANSI colour indices */
#define ANSI_BLACK    0
#define ANSI_RED      1
#define ANSI_GREEN    2
#define ANSI_YELLOW   3
#define ANSI_BLUE     4
#define ANSI_MAGENTA  5
#define ANSI_CYAN     6
#define ANSI_WHITE    7
#define ANSI_BRIGHT   8

/* Cell attributes */
#define ATTR_BOLD      (1 << 0)
#define ATTR_UNDERLINE (1 << 1)
#define ATTR_REVERSE   (1 << 2)
#define ATTR_DIM       (1 << 3)

typedef struct {
    Uint32 codepoint;
    Uint8  fg;
    Uint8  bg;            /* 0xFF = transparent */
    Uint8  attr;
} TermCell;

typedef struct {
    TermCell *cells;
    int       len;
    int       cap;
} TermLine;

/* Simple virtual filesystem node */
#define VFS_NAME_MAX  64
#define VFS_MAX_CHILD 64
typedef enum { VFS_DIR, VFS_FILE } VfsType;

typedef struct VfsNode {
    char             name[VFS_NAME_MAX];
    VfsType          type;
    char            *content;
    struct VfsNode  *children[VFS_MAX_CHILD];
    int              n_children;
    struct VfsNode  *parent;
} VfsNode;

/* Terminal state */
typedef struct {
    TermLine  lines[TERM_SCROLLBACK];
    int       line_count;
    int       scroll_top;

    int       cols;
    int       rows;

    int       cur_col;
    int       cursor_visible;
    Uint32    last_blink;
    int       blink_state;

    char      input_buf[TERM_CMD_MAX];
    int       input_len;
    int       input_cursor;

    char      history[TERM_HISTORY_MAX][TERM_CMD_MAX];
    int       history_count;
    int       history_pos;

    VfsNode  *fs_root;
    VfsNode  *fs_cwd;

    SDL_Color palette[16];

    Uint8     cur_fg;
    Uint8     cur_bg;
    Uint8     cur_attr;

    int       cell_w;
    int       cell_h;
    int       pad_x;
    int       pad_y;

    char      username[32];
    char      hostname[32];

    NovaWindow *window;
} NovaTerm;

/* ---- Lifecycle ---- */
NovaTerm *nova_term_create(NovaWindow *win);
void      nova_term_destroy(NovaTerm *t);

/* ---- Rendering ---- */
void nova_term_render(NovaTerm *t, NovaRenderer *nr, SDL_Rect viewport);

/* ---- Input ---- */
void nova_term_handle_key(NovaTerm *t, SDL_KeyboardEvent *e);
void nova_term_handle_text(NovaTerm *t, SDL_TextInputEvent *e);
void nova_term_handle_wheel(NovaTerm *t, SDL_MouseWheelEvent *e);

/* ---- Per-frame update (blink) ---- */
void nova_term_update(NovaTerm *t);

/* ---- Output helpers ---- */
void nova_term_write(NovaTerm *t, const char *text);
void nova_term_writeln(NovaTerm *t, const char *text);
void nova_term_write_color(NovaTerm *t, const char *text, Uint8 fg);
void nova_term_newline(NovaTerm *t);
void nova_term_clear(NovaTerm *t);

/* ---- VFS helpers ---- */
VfsNode *vfs_make_root(void);
VfsNode *vfs_find_child(VfsNode *dir, const char *name);
VfsNode *vfs_resolve(VfsNode *cwd, VfsNode *root, const char *path);
void     vfs_path_string(VfsNode *node, char *buf, int bufsz);
void     vfs_free_tree(VfsNode *node);

/* ---- CLI mode (no SDL, stdin/stdout) ---- */
void nova_cli_run(void);

#endif /* NOVA_TERMINAL_H */
