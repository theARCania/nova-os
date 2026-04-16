/* ============================================================
 *  NovaOS — Terminal Emulator: VFS + Command Interpreter
 * ============================================================ */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <math.h>

#include "terminal.h"
#include "theme.h"

/* ============================================================
 *  VFS — Virtual Filesystem
 * ============================================================ */

static VfsNode *vfs_alloc(const char *name, VfsType type) {
    VfsNode *n = calloc(1, sizeof(VfsNode));
    if (!n) return NULL;
    strncpy(n->name, name, VFS_NAME_MAX - 1);
    n->name[VFS_NAME_MAX - 1] = '\0';
    n->type = type;
    return n;
}

static VfsNode *vfs_add_child(VfsNode *parent, VfsNode *child) {
    if (!parent || !child) return NULL;
    if (parent->n_children >= VFS_MAX_CHILD) return NULL;
    parent->children[parent->n_children++] = child;
    child->parent = parent;
    return child;
}

static VfsNode *vfs_add_file(VfsNode *parent, const char *name,
                              const char *content) {
    VfsNode *n = vfs_alloc(name, VFS_FILE);
    if (!n) return NULL;
    n->content = strdup(content ? content : "");
    if (!n->content) { free(n); return NULL; }
    return vfs_add_child(parent, n);
}

static VfsNode *vfs_add_dir(VfsNode *parent, const char *name) {
    VfsNode *n = vfs_alloc(name, VFS_DIR);
    if (!n) return NULL;
    if (parent) return vfs_add_child(parent, n);
    return n;
}

VfsNode *vfs_make_root(void) {
    VfsNode *root = vfs_add_dir(NULL, "/");
    if (!root) return NULL;

    VfsNode *home = vfs_add_dir(root, "home");
    VfsNode *user = vfs_add_dir(home, "novauser");
    VfsNode *docs = vfs_add_dir(user, "Documents");
    vfs_add_dir(user, "Downloads");
    vfs_add_dir(user, "Pictures");
    VfsNode *proj = vfs_add_dir(user, "Projects");
    VfsNode *novaproj = vfs_add_dir(proj, "novaos");
    VfsNode *etc  = vfs_add_dir(root, "etc");
    vfs_add_dir(root, "usr");
    vfs_add_dir(root, "bin");
    vfs_add_dir(root, "var");
    vfs_add_dir(root, "tmp");

    vfs_add_file(user, "README.md",
        "# Welcome to NovaOS\n\n"
        "NovaOS is a lightweight desktop environment.\n\n"
        "## Quick Start\n"
        "- Type `help` to see available commands\n"
        "- Type `ls` to list directory contents\n"
        "- Type `neofetch` for system information\n");

    vfs_add_file(user, ".bashrc",
        "# NovaOS Shell Configuration\n"
        "export PATH=/usr/bin:/bin:/usr/local/bin\n"
        "export PS1='\\u@\\h:\\w$ '\n"
        "alias ll='ls -la'\n"
        "alias cls='clear'\n");

    vfs_add_file(docs, "notes.txt",
        "Meeting notes:\n"
        "- Review Q4 roadmap\n"
        "- Design system updates\n"
        "- Terminal feature requests\n");

    vfs_add_file(docs, "todo.txt",
        "TODO:\n"
        "[x] Setup NovaOS\n"
        "[ ] Customize theme\n"
        "[ ] Install packages\n"
        "[ ] Write documentation\n");

    vfs_add_file(novaproj, "main.c",
        "/* NovaOS Main Entry Point */\n"
        "#include \"nova.h\"\n\n"
        "int main(int argc, char *argv[]) {\n"
        "    return nova_main(argc, argv);\n"
        "}\n");

    vfs_add_file(novaproj, "Makefile",
        "CC = gcc\n"
        "CFLAGS = -O2 -Wall\n"
        "LIBS = -lSDL2 -lSDL2_ttf -lm\n\n"
        "all: novaos\n\n"
        "novaos: main.c\n"
        "\t$(CC) $(CFLAGS) -o $@ $^ $(LIBS)\n");

    vfs_add_file(etc, "hostname", "novaos-machine");
    vfs_add_file(etc, "os-release",
        "NAME=\"NovaOS\"\n"
        "VERSION=\"1.0.0\"\n"
        "ID=novaos\n"
        "PRETTY_NAME=\"NovaOS 1.0.0 (Aurora)\"\n");

    return root;
}

VfsNode *vfs_find_child(VfsNode *dir, const char *name) {
    if (!dir || dir->type != VFS_DIR) return NULL;
    for (int i = 0; i < dir->n_children; i++)
        if (strcmp(dir->children[i]->name, name) == 0)
            return dir->children[i];
    return NULL;
}

VfsNode *vfs_resolve(VfsNode *cwd, VfsNode *root, const char *path) {
    if (!path || !path[0]) return cwd;

    VfsNode *cur = (path[0] == '/') ? root : cwd;
    char buf[1024];
    strncpy(buf, path, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *saveptr = NULL;
    char *token = strtok_r(buf, "/", &saveptr);
    while (token) {
        if (strcmp(token, ".") == 0) {
            /* stay */
        } else if (strcmp(token, "..") == 0) {
            if (cur->parent) cur = cur->parent;
        } else {
            VfsNode *child = vfs_find_child(cur, token);
            if (!child) return NULL;
            cur = child;
        }
        token = strtok_r(NULL, "/", &saveptr);
    }
    return cur;
}

void vfs_path_string(VfsNode *node, char *buf, int bufsz) {
    char parts[64][VFS_NAME_MAX];
    int depth = 0;
    VfsNode *cur = node;
    while (cur && cur->parent) {
        snprintf(parts[depth], VFS_NAME_MAX, "%s", cur->name);
        depth++;
        cur = cur->parent;
        if (depth >= 63) break;
    }
    if (depth == 0) { strncpy(buf, "/", bufsz); buf[bufsz - 1] = '\0'; return; }
    buf[0] = '\0';
    for (int i = depth - 1; i >= 0; i--) {
        strncat(buf, "/", bufsz - strlen(buf) - 1);
        strncat(buf, parts[i], bufsz - strlen(buf) - 1);
    }
}

void vfs_free_tree(VfsNode *node) {
    if (!node) return;
    for (int i = 0; i < node->n_children; i++)
        vfs_free_tree(node->children[i]);
    free(node->content);
    free(node);
}

/* ============================================================
 *  Terminal Line Buffer
 * ============================================================ */

static void term_ensure_line(NovaTerm *t, int idx) {
    if (idx < 0 || idx >= TERM_SCROLLBACK) return;
    TermLine *ln = &t->lines[idx];
    if (!ln->cells) {
        ln->cap   = 80;
        ln->cells = calloc(ln->cap, sizeof(TermCell));
        ln->len   = 0;
    }
}

static void term_push_line(NovaTerm *t) {
    if (t->line_count < TERM_SCROLLBACK) {
        term_ensure_line(t, t->line_count);
        t->line_count++;
    } else {
        free(t->lines[0].cells);
        memmove(&t->lines[0], &t->lines[1],
                sizeof(TermLine) * (TERM_SCROLLBACK - 1));
        memset(&t->lines[TERM_SCROLLBACK - 1], 0, sizeof(TermLine));
        term_ensure_line(t, TERM_SCROLLBACK - 1);
        t->line_count = TERM_SCROLLBACK;
    }
}

static TermLine *term_current_line(NovaTerm *t) {
    int idx = t->line_count - 1;
    if (idx < 0) { term_push_line(t); idx = 0; }
    return &t->lines[idx];
}

static void term_put_char(NovaTerm *t, Uint32 cp, Uint8 fg, Uint8 bg, Uint8 attr) {
    TermLine *ln = term_current_line(t);
    if (t->cur_col >= ln->cap) {
        int new_cap = ln->cap * 2;
        TermCell *new_cells = realloc(ln->cells, new_cap * sizeof(TermCell));
        if (!new_cells) return;
        ln->cells = new_cells;
        memset(&ln->cells[ln->cap], 0, (new_cap - ln->cap) * sizeof(TermCell));
        ln->cap = new_cap;
    }
    while (ln->len < t->cur_col) {
        ln->cells[ln->len++] = (TermCell){' ', fg, 0xFF, 0};
    }
    ln->cells[t->cur_col] = (TermCell){cp, fg, bg, attr};
    if (t->cur_col >= ln->len) ln->len = t->cur_col + 1;
    t->cur_col++;
}

/* ============================================================
 *  Write text to terminal
 * ============================================================ */

void nova_term_write(NovaTerm *t, const char *text) {
    if (!text) return;
    while (*text) {
        char c = *text++;
        if (c == '\n') {
            term_push_line(t);
            t->cur_col = 0;
            if (t->line_count > t->rows)
                t->scroll_top = t->line_count - t->rows;
        } else if (c == '\r') {
            t->cur_col = 0;
        } else if (c == '\t') {
            int next = (t->cur_col / TERM_TAB_STOPS + 1) * TERM_TAB_STOPS;
            while (t->cur_col < next)
                term_put_char(t, ' ', t->cur_fg, t->cur_bg, t->cur_attr);
        } else {
            term_put_char(t, (Uint8)c, t->cur_fg, t->cur_bg, t->cur_attr);
        }
    }
}

void nova_term_writeln(NovaTerm *t, const char *text) {
    nova_term_write(t, text);
    nova_term_write(t, "\n");
}

void nova_term_write_color(NovaTerm *t, const char *text, Uint8 fg) {
    Uint8 old = t->cur_fg;
    t->cur_fg = fg;
    nova_term_write(t, text);
    t->cur_fg = old;
}

void nova_term_newline(NovaTerm *t) {
    nova_term_write(t, "\n");
}

void nova_term_clear(NovaTerm *t) {
    for (int i = 0; i < t->line_count; i++) {
        free(t->lines[i].cells);
        memset(&t->lines[i], 0, sizeof(TermLine));
    }
    t->line_count = 0;
    t->cur_col    = 0;
    t->scroll_top = 0;
    term_push_line(t);
}

/* ============================================================
 *  ANSI colour palette
 * ============================================================ */

static void term_init_palette(NovaTerm *t) {
    t->palette[0]  = (SDL_Color){  18,  20,  36, 255 };
    t->palette[1]  = (SDL_Color){ 232,  80,  80, 255 };
    t->palette[2]  = (SDL_Color){  90, 210, 130, 255 };
    t->palette[3]  = (SDL_Color){ 240, 190,  60, 255 };
    t->palette[4]  = (SDL_Color){  80, 150, 255, 255 };
    t->palette[5]  = (SDL_Color){ 190, 100, 230, 255 };
    t->palette[6]  = (SDL_Color){  60, 200, 200, 255 };
    t->palette[7]  = (SDL_Color){ 200, 210, 240, 255 };
    t->palette[8]  = (SDL_Color){  50,  60,  90, 255 };
    t->palette[9]  = (SDL_Color){ 255, 120, 120, 255 };
    t->palette[10] = (SDL_Color){ 130, 240, 170, 255 };
    t->palette[11] = (SDL_Color){ 255, 220, 100, 255 };
    t->palette[12] = (SDL_Color){ 120, 180, 255, 255 };
    t->palette[13] = (SDL_Color){ 220, 140, 255, 255 };
    t->palette[14] = (SDL_Color){ 100, 230, 230, 255 };
    t->palette[15] = (SDL_Color){ 230, 235, 255, 255 };
}

/* ============================================================
 *  Built-in commands
 * ============================================================ */

static void term_print_prompt(NovaTerm *t);

static void cmd_ls(NovaTerm *t, char *args) {
    VfsNode *dir = t->fs_cwd;
    if (args && args[0]) {
        dir = vfs_resolve(t->fs_cwd, t->fs_root, args);
        if (!dir) {
            nova_term_write_color(t, "ls: cannot access '", ANSI_RED);
            nova_term_write_color(t, args, ANSI_RED);
            nova_term_write_color(t, "': No such file or directory\n", ANSI_RED);
            return;
        }
    }
    if (dir->type != VFS_DIR) {
        nova_term_writeln(t, dir->name);
        return;
    }

    int col = 0;
    for (int i = 0; i < dir->n_children; i++) {
        VfsNode *child = dir->children[i];
        if (child->type == VFS_DIR) {
            t->cur_fg = ANSI_BLUE + ANSI_BRIGHT;
            nova_term_write(t, child->name);
            nova_term_write(t, "/");
            t->cur_fg = 7;
        } else {
            nova_term_write(t, child->name);
        }
        col++;
        if (col % 3 == 0)
            nova_term_write(t, "\n");
        else
            nova_term_write(t, "  ");
    }
    if (col % 3 != 0) nova_term_write(t, "\n");
}

static void cmd_cd(NovaTerm *t, char *args) {
    if (!args || !args[0] || strcmp(args, "~") == 0) {
        VfsNode *home = vfs_resolve(t->fs_root, t->fs_root, "/home/novauser");
        if (home) t->fs_cwd = home;
        return;
    }
    VfsNode *target = vfs_resolve(t->fs_cwd, t->fs_root, args);
    if (!target) {
        nova_term_write_color(t, "cd: ", ANSI_RED);
        nova_term_write_color(t, args, ANSI_RED);
        nova_term_write_color(t, ": No such file or directory\n", ANSI_RED);
        return;
    }
    if (target->type != VFS_DIR) {
        nova_term_write_color(t, "cd: not a directory: ", ANSI_RED);
        nova_term_write_color(t, args, ANSI_RED);
        nova_term_write(t, "\n");
        return;
    }
    t->fs_cwd = target;
}

static void cmd_pwd(NovaTerm *t) {
    char path[512];
    vfs_path_string(t->fs_cwd, path, sizeof(path));
    nova_term_writeln(t, path);
}

static void cmd_cat(NovaTerm *t, char *args) {
    if (!args || !args[0]) {
        nova_term_writeln(t, "Usage: cat <file>");
        return;
    }
    VfsNode *node = vfs_resolve(t->fs_cwd, t->fs_root, args);
    if (!node) {
        nova_term_write_color(t, "cat: ", ANSI_RED);
        nova_term_write_color(t, args, ANSI_RED);
        nova_term_write_color(t, ": No such file or directory\n", ANSI_RED);
        return;
    }
    if (node->type == VFS_DIR) {
        nova_term_write_color(t, "cat: ", ANSI_RED);
        nova_term_write_color(t, args, ANSI_RED);
        nova_term_write_color(t, ": Is a directory\n", ANSI_RED);
        return;
    }
    nova_term_writeln(t, node->content ? node->content : "");
}

static void cmd_mkdir(NovaTerm *t, char *args) {
    if (!args || !args[0]) {
        nova_term_writeln(t, "Usage: mkdir <dirname>");
        return;
    }
    if (vfs_find_child(t->fs_cwd, args)) {
        nova_term_write_color(t, "mkdir: cannot create directory '", ANSI_RED);
        nova_term_write_color(t, args, ANSI_RED);
        nova_term_write_color(t, "': File exists\n", ANSI_RED);
        return;
    }
    if (!vfs_add_dir(t->fs_cwd, args))
        nova_term_writeln(t, "mkdir: failed");
}

static void cmd_touch(NovaTerm *t, char *args) {
    if (!args || !args[0]) {
        nova_term_writeln(t, "Usage: touch <filename>");
        return;
    }
    if (vfs_find_child(t->fs_cwd, args)) return;
    vfs_add_file(t->fs_cwd, args, "");
}

static void cmd_rm(NovaTerm *t, char *args) {
    if (!args || !args[0]) {
        nova_term_writeln(t, "Usage: rm <file>");
        return;
    }
    VfsNode *target = vfs_find_child(t->fs_cwd, args);
    if (!target) {
        nova_term_write_color(t, "rm: cannot remove '", ANSI_RED);
        nova_term_write_color(t, args, ANSI_RED);
        nova_term_write_color(t, "': No such file or directory\n", ANSI_RED);
        return;
    }
    VfsNode *parent = t->fs_cwd;
    for (int i = 0; i < parent->n_children; i++) {
        if (parent->children[i] == target) {
            vfs_free_tree(target);
            for (int j = i; j < parent->n_children - 1; j++)
                parent->children[j] = parent->children[j + 1];
            parent->n_children--;
            return;
        }
    }
}

static void cmd_echo(NovaTerm *t, char *args) {
    nova_term_writeln(t, args ? args : "");
}

static void cmd_date(NovaTerm *t) {
    time_t now = time(NULL);
    char buf[64];
    struct tm *lt = localtime(&now);
    if (lt)
        strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Z %Y", lt);
    else
        strncpy(buf, "(unknown)", sizeof(buf));
    nova_term_writeln(t, buf);
}

static void cmd_uname(NovaTerm *t) {
    nova_term_writeln(t, "NovaOS 1.0.0 x86_64");
}

static void cmd_whoami(NovaTerm *t) {
    nova_term_writeln(t, t->username);
}

static void cmd_hostname_cmd(NovaTerm *t) {
    nova_term_writeln(t, t->hostname);
}

static void cmd_ps(NovaTerm *t) {
    t->cur_fg = ANSI_WHITE + ANSI_BRIGHT;
    nova_term_writeln(t, "  PID TTY          TIME CMD");
    t->cur_fg = 7;
    nova_term_writeln(t, "    1 ?        00:00:02 init");
    nova_term_writeln(t, "   88 ?        00:00:01 nova-compositor");
    nova_term_writeln(t, "   95 ?        00:00:03 nova-wm");
    nova_term_writeln(t, "  142 ?        00:00:00 nova-desktop");
    nova_term_writeln(t, "  201 pts/0    00:00:00 novaterm");
    nova_term_writeln(t, "  202 pts/0    00:00:00 ps");
}

static void cmd_help(NovaTerm *t) {
    t->cur_fg = ANSI_CYAN + ANSI_BRIGHT;
    nova_term_writeln(t, "NovaTerm -- Built-in Commands");
    t->cur_fg = 7;

    const char *cmds[][2] = {
        {"ls [path]",        "List directory contents"},
        {"cd [path]",        "Change directory"},
        {"pwd",              "Print working directory"},
        {"cat <file>",       "Display file contents"},
        {"mkdir <dir>",      "Create directory"},
        {"touch <file>",     "Create empty file"},
        {"rm <file>",        "Remove file"},
        {"echo [text]",      "Print text"},
        {"clear",            "Clear terminal"},
        {"date",             "Show current date/time"},
        {"uname",            "System information"},
        {"whoami",           "Current user"},
        {"hostname",         "Machine hostname"},
        {"ps",               "List processes"},
        {"history",          "Command history"},
        {"neofetch",         "System info banner"},
        {"help",             "Show this help"},
        {NULL, NULL}
    };

    for (int i = 0; cmds[i][0]; i++) {
        t->cur_fg = ANSI_GREEN + ANSI_BRIGHT;
        char padded[24];
        snprintf(padded, sizeof(padded), "  %-20s", cmds[i][0]);
        nova_term_write(t, padded);
        t->cur_fg = ANSI_WHITE;
        nova_term_writeln(t, cmds[i][1]);
    }
    t->cur_fg = 7;
}

static void cmd_history(NovaTerm *t) {
    for (int i = 0; i < t->history_count; i++) {
        char line[TERM_CMD_MAX + 8];
        snprintf(line, sizeof(line), "%4d  %s", i + 1, t->history[i]);
        nova_term_writeln(t, line);
    }
}

static void cmd_neofetch(NovaTerm *t) {
    const char *info[] = {
        "OS:       NovaOS 1.0.0",
        "Kernel:   nova-1.0.0",
        "Shell:    novaterm",
        "WM:       NovaWM",
        "Theme:    Midnight Aurora Dark",
        "Terminal: NovaTerm 1.0",
        NULL
    };

    nova_term_write(t, "\n");
    for (int i = 0; info[i]; i++) {
        const char *colon = strchr(info[i], ':');
        if (colon) {
            char key[32] = {0};
            int klen = (int)(colon - info[i] + 1);
            if (klen > 31) klen = 31;
            strncpy(key, info[i], klen);
            key[klen] = '\0';
            t->cur_fg = ANSI_BLUE + ANSI_BRIGHT;
            nova_term_write(t, key);
            t->cur_fg = 7;
            nova_term_writeln(t, colon + 1);
        } else {
            nova_term_writeln(t, info[i]);
        }
    }
    nova_term_write(t, "\n");
}

/* ============================================================
 *  Command dispatcher
 * ============================================================ */

static void term_dispatch(NovaTerm *t, const char *cmdline) {
    if (!cmdline || !cmdline[0]) return;

    /* Save to history */
    if (t->history_count < TERM_HISTORY_MAX) {
        snprintf(t->history[t->history_count], TERM_CMD_MAX, "%s", cmdline);
        t->history_count++;
    } else {
        memmove(&t->history[0], &t->history[1],
                sizeof(t->history[0]) * (TERM_HISTORY_MAX - 1));
        snprintf(t->history[TERM_HISTORY_MAX - 1], TERM_CMD_MAX, "%s", cmdline);
    }
    t->history_pos = -1;

    /* Parse: cmd [args...] */
    char buf[TERM_CMD_MAX];
    snprintf(buf, sizeof(buf), "%s", cmdline);

    char *cmd = buf;
    char *args = NULL;

    while (*cmd == ' ') cmd++;

    char *sp = strchr(cmd, ' ');
    if (sp) {
        *sp  = '\0';
        args = sp + 1;
        while (*args == ' ') args++;
        if (!*args) args = NULL;
    }

    /* Dispatch */
    if      (strcmp(cmd, "ls")       == 0) cmd_ls(t, args);
    else if (strcmp(cmd, "cd")       == 0) cmd_cd(t, args);
    else if (strcmp(cmd, "pwd")      == 0) cmd_pwd(t);
    else if (strcmp(cmd, "cat")      == 0) cmd_cat(t, args);
    else if (strcmp(cmd, "mkdir")    == 0) cmd_mkdir(t, args);
    else if (strcmp(cmd, "touch")    == 0) cmd_touch(t, args);
    else if (strcmp(cmd, "rm")       == 0) cmd_rm(t, args);
    else if (strcmp(cmd, "rmdir")    == 0) cmd_rm(t, args);
    else if (strcmp(cmd, "echo")     == 0) cmd_echo(t, args);
    else if (strcmp(cmd, "clear")    == 0) nova_term_clear(t);
    else if (strcmp(cmd, "cls")      == 0) nova_term_clear(t);
    else if (strcmp(cmd, "date")     == 0) cmd_date(t);
    else if (strcmp(cmd, "uname")    == 0) cmd_uname(t);
    else if (strcmp(cmd, "whoami")   == 0) cmd_whoami(t);
    else if (strcmp(cmd, "hostname") == 0) cmd_hostname_cmd(t);
    else if (strcmp(cmd, "ps")       == 0) cmd_ps(t);
    else if (strcmp(cmd, "help")     == 0) cmd_help(t);
    else if (strcmp(cmd, "history")  == 0) cmd_history(t);
    else if (strcmp(cmd, "neofetch") == 0) cmd_neofetch(t);
    else if (strcmp(cmd, "exit")     == 0 || strcmp(cmd, "quit") == 0) {
        nova_term_writeln(t, "Use the window close button to exit.");
    }
    else {
        t->cur_fg = ANSI_RED;
        nova_term_write(t, cmd);
        nova_term_write(t, ": command not found. Type 'help' for commands.\n");
        t->cur_fg = 7;
    }
}

/* ---- Prompt ---- */

static void term_print_prompt(NovaTerm *t) {
    char path[256];
    vfs_path_string(t->fs_cwd, path, sizeof(path));

    /* Simplify home dir to ~ */
    const char *home_prefix = "/home/novauser";
    size_t hlen = strlen(home_prefix);
    if (strncmp(path, home_prefix, hlen) == 0) {
        char shortened[256] = "~";
        strncat(shortened, path + hlen, sizeof(shortened) - 2);
        snprintf(path, sizeof(path), "%s", shortened);
    }

    t->cur_fg = ANSI_GREEN + ANSI_BRIGHT;
    nova_term_write(t, t->username);
    nova_term_write(t, "@");
    nova_term_write(t, t->hostname);
    t->cur_fg = 7;
    nova_term_write(t, ":");
    t->cur_fg = ANSI_BLUE + ANSI_BRIGHT;
    nova_term_write(t, path);
    t->cur_fg = ANSI_WHITE + ANSI_BRIGHT;
    nova_term_write(t, "$ ");
    t->cur_fg = 7;
}

/* ============================================================
 *  Lifecycle
 * ============================================================ */

NovaTerm *nova_term_create(NovaWindow *win) {
    NovaTerm *t = calloc(1, sizeof(NovaTerm));
    if (!t) return NULL;

    t->window     = win;
    t->cols       = 80;
    t->rows       = 24;
    t->cur_fg     = 7;
    t->cur_bg     = 0xFF;
    t->cursor_visible = 1;
    t->last_blink    = SDL_GetTicks();
    t->blink_state   = 1;
    t->history_pos   = -1;
    t->pad_x         = 6;
    t->pad_y         = 4;

    strncpy(t->username, "novauser", 31);
    t->username[31] = '\0';
    strncpy(t->hostname, "novaos", 31);
    t->hostname[31] = '\0';

    term_init_palette(t);

    t->fs_root = vfs_make_root();
    if (!t->fs_root) { free(t); return NULL; }
    t->fs_cwd  = vfs_resolve(t->fs_root, t->fs_root, "/home/novauser");
    if (!t->fs_cwd) t->fs_cwd = t->fs_root;

    /* Welcome banner */
    term_push_line(t);
    t->cur_fg = ANSI_CYAN + ANSI_BRIGHT;
    nova_term_writeln(t, "NovaTerm - NovaOS 1.0.0");
    t->cur_fg = ANSI_WHITE;
    nova_term_writeln(t, "Type 'help' to see available commands.");
    t->cur_fg = 7;
    nova_term_write(t, "\n");
    term_print_prompt(t);

    return t;
}

void nova_term_destroy(NovaTerm *t) {
    if (!t) return;
    for (int i = 0; i < TERM_SCROLLBACK; i++)
        free(t->lines[i].cells);
    vfs_free_tree(t->fs_root);
    free(t);
}

/* ============================================================
 *  Rendering
 * ============================================================ */

void nova_term_render(NovaTerm *t, NovaRenderer *nr, SDL_Rect vp) {
    SDL_Renderer *r = nr->renderer;

    /* Background */
    SDL_Color bg = nova_term_bg();
    nova_fill_rect(r, vp.x, vp.y, vp.w, vp.h, bg);

    /* Measure cell size */
    int cw, ch;
    nova_measure_text(nr, FONT_MONO_MD, "M", &cw, &ch);
    if (cw < 1) cw = 8;
    if (ch < 1) ch = 16;
    t->cell_w = cw;
    t->cell_h = ch;

    t->cols = (vp.w - t->pad_x * 2) / cw;
    t->rows = (vp.h - t->pad_y * 2) / ch;
    if (t->cols < 1) t->cols = 1;
    if (t->rows < 1) t->rows = 1;

    /* Clamp scroll */
    int max_scroll = t->line_count - t->rows;
    if (max_scroll < 0) max_scroll = 0;
    if (t->scroll_top > max_scroll) t->scroll_top = max_scroll;
    if (t->scroll_top < 0)          t->scroll_top = 0;

    /* Render visible lines */
    for (int row = 0; row < t->rows; row++) {
        int line_idx = t->scroll_top + row;
        if (line_idx < 0 || line_idx >= t->line_count) continue;
        TermLine *ln = &t->lines[line_idx];
        if (!ln->cells) continue;

        int py = vp.y + t->pad_y + row * ch;

        for (int col = 0; col < t->cols && col < ln->len; col++) {
            TermCell *cell = &ln->cells[col];
            int px = vp.x + t->pad_x + col * cw;

            if (cell->bg < 16) {
                SDL_Color bgc = t->palette[cell->bg];
                nova_fill_rect(r, px, py, cw, ch, bgc);
            }

            if (cell->codepoint > 31) {
                Uint8 fgi = cell->fg;
                if (fgi >= 16) fgi = 7;
                SDL_Color fgc = t->palette[fgi];

                if (cell->attr & ATTR_REVERSE) {
                    SDL_Color tmp = fgc;
                    fgc = (cell->bg < 16) ? t->palette[cell->bg] : bg;
                    nova_fill_rect(r, px, py, cw, ch, tmp);
                }
                if (cell->attr & ATTR_DIM) {
                    fgc.r = fgc.r * 2 / 3;
                    fgc.g = fgc.g * 2 / 3;
                    fgc.b = fgc.b * 2 / 3;
                }

                char glyph[2] = {(char)cell->codepoint, 0};
                nova_draw_text(nr, FONT_MONO_MD, glyph, px, py, fgc);

                if (cell->attr & ATTR_UNDERLINE) {
                    nova_draw_line(r, px, py + ch - 2, px + cw - 1, py + ch - 2, fgc);
                }
            }
        }
    }

    /* Cursor */
    if (t->blink_state && t->cursor_visible) {
        int cursor_line = t->line_count - 1;
        int cursor_row  = cursor_line - t->scroll_top;
        if (cursor_row >= 0 && cursor_row < t->rows) {
            int cx = vp.x + t->pad_x + t->cur_col * cw;
            int cy = vp.y + t->pad_y + cursor_row * ch;
            SDL_Color cc = nova_term_cursor();
            nova_fill_rect(r, cx, cy, 2, ch, cc);
        }
    }

    /* Scrollbar */
    if (t->line_count > t->rows) {
        int sb_w = 4;
        int sb_x = vp.x + vp.w - sb_w - 2;
        int sb_track_h = vp.h - t->pad_y * 2;
        float ratio    = (float)t->rows / (float)t->line_count;
        int   thumb_h  = (int)(sb_track_h * ratio);
        if (thumb_h < 20) thumb_h = 20;
        float pos_frac = (float)t->scroll_top / (float)(t->line_count - t->rows);
        int   thumb_y  = vp.y + t->pad_y + (int)((sb_track_h - thumb_h) * pos_frac);
        SDL_Color sb_bg    = {30, 40, 70, 60};
        SDL_Color sb_thumb = {80, 120, 200, 120};
        nova_fill_rounded_rect(r, sb_x, vp.y + t->pad_y, sb_w, sb_track_h, 2, sb_bg);
        nova_fill_rounded_rect(r, sb_x, thumb_y, sb_w, thumb_h, 2, sb_thumb);
    }
}

/* ============================================================
 *  Input handling
 * ============================================================ */

void nova_term_update(NovaTerm *t) {
    Uint32 now = SDL_GetTicks();
    if (now - t->last_blink >= TERM_BLINK_MS) {
        t->blink_state = !t->blink_state;
        t->last_blink  = now;
    }
}

void nova_term_handle_text(NovaTerm *t, SDL_TextInputEvent *e) {
    const char *text = e->text;
    int len = (int)strlen(text);
    int remaining = TERM_CMD_MAX - t->input_len - 1;
    if (remaining <= 0) return;
    if (len > remaining) len = remaining;

    memmove(&t->input_buf[t->input_cursor + len],
            &t->input_buf[t->input_cursor],
            t->input_len - t->input_cursor);
    memcpy(&t->input_buf[t->input_cursor], text, len);
    t->input_len   += len;
    t->input_cursor += len;
    t->input_buf[t->input_len] = '\0';

    /* Redraw input line */
    TermLine *ln = term_current_line(t);
    int prompt_col = t->cur_col - (t->input_cursor - len);
    if (prompt_col < 0) prompt_col = 0;

    if (ln->cells) {
        for (int i = prompt_col; i < ln->len; i++)
            ln->cells[i].codepoint = ' ';
        ln->len = prompt_col;
    }
    t->cur_col = prompt_col;
    t->cur_fg  = 7;
    nova_term_write(t, t->input_buf);
    t->cur_col = prompt_col + t->input_cursor;
}

void nova_term_handle_key(NovaTerm *t, SDL_KeyboardEvent *e) {
    if (e->type != SDL_KEYDOWN) return;

    SDL_Keycode key = e->keysym.sym;
    SDL_Keymod  mod = e->keysym.mod;

    switch (key) {
    case SDLK_RETURN:
    case SDLK_KP_ENTER: {
        nova_term_write(t, "\n");
        char cmd[TERM_CMD_MAX];
        snprintf(cmd, sizeof(cmd), "%s", t->input_buf);
        t->input_buf[0] = '\0';
        t->input_len    = 0;
        t->input_cursor = 0;
        t->cur_col      = 0;
        term_dispatch(t, cmd);
        term_print_prompt(t);
        t->scroll_top = t->line_count > t->rows
                        ? t->line_count - t->rows : 0;
        break;
    }

    case SDLK_BACKSPACE: {
        if (t->input_cursor > 0) {
            memmove(&t->input_buf[t->input_cursor - 1],
                    &t->input_buf[t->input_cursor],
                    t->input_len - t->input_cursor + 1);
            t->input_cursor--;
            t->input_len--;

            TermLine *ln = term_current_line(t);
            int prompt_col = t->cur_col - t->input_cursor - 1;
            if (prompt_col < 0) prompt_col = 0;
            if (ln->cells) {
                for (int i = prompt_col; i < ln->len; i++)
                    ln->cells[i].codepoint = ' ';
                ln->len = prompt_col;
            }
            t->cur_col = prompt_col;
            nova_term_write(t, t->input_buf);
            t->cur_col = prompt_col + t->input_cursor;
        }
        break;
    }

    case SDLK_DELETE: {
        if (t->input_cursor < t->input_len) {
            memmove(&t->input_buf[t->input_cursor],
                    &t->input_buf[t->input_cursor + 1],
                    t->input_len - t->input_cursor);
            t->input_len--;

            TermLine *ln = term_current_line(t);
            int prompt_col = t->cur_col - t->input_cursor;
            if (prompt_col < 0) prompt_col = 0;
            if (ln->cells) {
                for (int i = prompt_col; i < ln->len; i++)
                    ln->cells[i].codepoint = ' ';
                ln->len = prompt_col;
            }
            t->cur_col = prompt_col;
            nova_term_write(t, t->input_buf);
            t->cur_col = prompt_col + t->input_cursor;
        }
        break;
    }

    case SDLK_LEFT:
        if (t->input_cursor > 0) { t->input_cursor--; t->cur_col--; }
        break;

    case SDLK_RIGHT:
        if (t->input_cursor < t->input_len) { t->input_cursor++; t->cur_col++; }
        break;

    case SDLK_HOME:
    case SDLK_a:
        if (key == SDLK_HOME || (mod & KMOD_CTRL)) {
            t->cur_col -= t->input_cursor;
            t->input_cursor = 0;
        }
        break;

    case SDLK_END:
    case SDLK_e:
        if (key == SDLK_END || (mod & KMOD_CTRL)) {
            t->cur_col += (t->input_len - t->input_cursor);
            t->input_cursor = t->input_len;
        }
        break;

    case SDLK_UP: {
        if (t->history_count == 0) break;
        if (t->history_pos < t->history_count - 1)
            t->history_pos++;
        const char *hist = t->history[t->history_count - 1 - t->history_pos];
        TermLine *ln = term_current_line(t);
        int prompt_col = t->cur_col - t->input_cursor;
        if (prompt_col < 0) prompt_col = 0;
        if (ln->cells) {
            for (int i = prompt_col; i < ln->len; i++)
                ln->cells[i].codepoint = ' ';
            ln->len = prompt_col;
        }
        t->cur_col = prompt_col;
        strncpy(t->input_buf, hist, TERM_CMD_MAX - 1);
        t->input_buf[TERM_CMD_MAX - 1] = '\0';
        t->input_len    = (int)strlen(t->input_buf);
        t->input_cursor = t->input_len;
        nova_term_write(t, t->input_buf);
        break;
    }

    case SDLK_DOWN: {
        TermLine *ln = term_current_line(t);
        int prompt_col = t->cur_col - t->input_cursor;
        if (prompt_col < 0) prompt_col = 0;
        if (ln->cells) {
            for (int i = prompt_col; i < ln->len; i++)
                ln->cells[i].codepoint = ' ';
            ln->len = prompt_col;
        }
        t->cur_col = prompt_col;

        if (t->history_pos <= 0) {
            t->history_pos = -1;
            t->input_buf[0] = '\0';
            t->input_len    = 0;
            t->input_cursor = 0;
        } else {
            t->history_pos--;
            const char *hist = t->history[t->history_count - 1 - t->history_pos];
            strncpy(t->input_buf, hist, TERM_CMD_MAX - 1);
            t->input_buf[TERM_CMD_MAX - 1] = '\0';
            t->input_len    = (int)strlen(t->input_buf);
            t->input_cursor = t->input_len;
            nova_term_write(t, t->input_buf);
        }
        break;
    }

    case SDLK_TAB: {
        char partial[TERM_CMD_MAX];
        strncpy(partial, t->input_buf, t->input_cursor);
        partial[t->input_cursor] = '\0';

        char *last_space = strrchr(partial, ' ');
        const char *word = last_space ? last_space + 1 : partial;

        const char *matches[32];
        int n_matches = 0;
        size_t wlen = strlen(word);

        for (int i = 0; i < t->fs_cwd->n_children && n_matches < 32; i++) {
            const char *name = t->fs_cwd->children[i]->name;
            if (strncmp(name, word, wlen) == 0)
                matches[n_matches++] = name;
        }

        if (n_matches == 1) {
            const char *completion = matches[0] + wlen;
            SDL_TextInputEvent fake;
            memset(&fake, 0, sizeof(fake));
            strncpy(fake.text, completion, sizeof(fake.text) - 1);
            nova_term_handle_text(t, &fake);
        } else if (n_matches > 1) {
            nova_term_write(t, "\n");
            for (int i = 0; i < n_matches; i++) {
                nova_term_write(t, matches[i]);
                nova_term_write(t, "  ");
            }
            nova_term_write(t, "\n");
            term_print_prompt(t);
            nova_term_write(t, t->input_buf);
        }
        break;
    }

    case SDLK_c:
        if (mod & KMOD_CTRL) {
            nova_term_write(t, "^C\n");
            t->input_buf[0] = '\0';
            t->input_len    = 0;
            t->input_cursor = 0;
            term_print_prompt(t);
        }
        break;

    case SDLK_l:
        if (mod & KMOD_CTRL) {
            nova_term_clear(t);
            term_print_prompt(t);
        }
        break;

    case SDLK_PAGEUP:
        t->scroll_top -= t->rows / 2;
        break;
    case SDLK_PAGEDOWN:
        t->scroll_top += t->rows / 2;
        break;
    default: break;
    }
}

void nova_term_handle_wheel(NovaTerm *t, SDL_MouseWheelEvent *e) {
    t->scroll_top -= e->y * 3;
    int max_scroll = t->line_count - t->rows;
    if (max_scroll < 0) max_scroll = 0;
    if (t->scroll_top < 0)          t->scroll_top = 0;
    if (t->scroll_top > max_scroll) t->scroll_top = max_scroll;
}

/* ============================================================
 *  CLI Mode — Headless terminal (stdin/stdout, no SDL)
 *
 *  This lets other teams test VFS/commands without the GUI.
 *  Usage: ./novaos --cli
 * ============================================================ */

/* CLI-only prompt (stdout) */
static void cli_print_prompt(VfsNode *cwd) {
    char path[256];
    vfs_path_string(cwd, path, sizeof(path));
    const char *home_prefix = "/home/novauser";
    size_t hlen = strlen(home_prefix);
    if (strncmp(path, home_prefix, hlen) == 0) {
        printf("novauser@novaos:~%s$ ", path + hlen);
    } else {
        printf("novauser@novaos:%s$ ", path);
    }
    fflush(stdout);
}

/* CLI-only command dispatcher (pure stdout) */
static void cli_dispatch(VfsNode **cwd, VfsNode *root, const char *cmdline) {
    if (!cmdline || !cmdline[0]) return;

    char buf[TERM_CMD_MAX];
    snprintf(buf, sizeof(buf), "%s", cmdline);

    char *cmd = buf;
    char *args = NULL;
    while (*cmd == ' ') cmd++;
    char *sp = strchr(cmd, ' ');
    if (sp) {
        *sp = '\0';
        args = sp + 1;
        while (*args == ' ') args++;
        if (!*args) args = NULL;
    }

    if (strcmp(cmd, "ls") == 0) {
        VfsNode *dir = *cwd;
        if (args && args[0]) {
            dir = vfs_resolve(*cwd, root, args);
            if (!dir) { fprintf(stderr, "ls: cannot access '%s'\n", args); return; }
        }
        if (dir->type != VFS_DIR) { printf("%s\n", dir->name); return; }
        for (int i = 0; i < dir->n_children; i++) {
            VfsNode *child = dir->children[i];
            if (child->type == VFS_DIR)
                printf("%s/  ", child->name);
            else
                printf("%s  ", child->name);
        }
        printf("\n");
    }
    else if (strcmp(cmd, "cd") == 0) {
        if (!args || !args[0] || strcmp(args, "~") == 0) {
            VfsNode *home = vfs_resolve(root, root, "/home/novauser");
            if (home) *cwd = home;
        } else {
            VfsNode *target = vfs_resolve(*cwd, root, args);
            if (!target) fprintf(stderr, "cd: %s: No such file or directory\n", args);
            else if (target->type != VFS_DIR) fprintf(stderr, "cd: not a directory: %s\n", args);
            else *cwd = target;
        }
    }
    else if (strcmp(cmd, "pwd") == 0) {
        char path[512];
        vfs_path_string(*cwd, path, sizeof(path));
        printf("%s\n", path);
    }
    else if (strcmp(cmd, "cat") == 0) {
        if (!args) { printf("Usage: cat <file>\n"); return; }
        VfsNode *node = vfs_resolve(*cwd, root, args);
        if (!node) { fprintf(stderr, "cat: %s: No such file\n", args); return; }
        if (node->type == VFS_DIR) { fprintf(stderr, "cat: %s: Is a directory\n", args); return; }
        printf("%s\n", node->content ? node->content : "");
    }
    else if (strcmp(cmd, "mkdir") == 0) {
        if (!args) { printf("Usage: mkdir <dir>\n"); return; }
        if (vfs_find_child(*cwd, args)) { fprintf(stderr, "mkdir: '%s' exists\n", args); return; }
        vfs_add_dir(*cwd, args);
    }
    else if (strcmp(cmd, "touch") == 0) {
        if (!args) { printf("Usage: touch <file>\n"); return; }
        if (!vfs_find_child(*cwd, args)) vfs_add_file(*cwd, args, "");
    }
    else if (strcmp(cmd, "rm") == 0 || strcmp(cmd, "rmdir") == 0) {
        if (!args) { printf("Usage: rm <file>\n"); return; }
        VfsNode *target = vfs_find_child(*cwd, args);
        if (!target) { fprintf(stderr, "rm: '%s' not found\n", args); return; }
        VfsNode *parent = *cwd;
        for (int i = 0; i < parent->n_children; i++) {
            if (parent->children[i] == target) {
                vfs_free_tree(target);
                for (int j = i; j < parent->n_children - 1; j++)
                    parent->children[j] = parent->children[j + 1];
                parent->n_children--;
                return;
            }
        }
    }
    else if (strcmp(cmd, "echo") == 0) { printf("%s\n", args ? args : ""); }
    else if (strcmp(cmd, "date") == 0) {
        time_t now = time(NULL);
        char tbuf[64];
        struct tm *lt = localtime(&now);
        if (lt) strftime(tbuf, sizeof(tbuf), "%a %b %d %H:%M:%S %Z %Y", lt);
        else strncpy(tbuf, "(unknown)", sizeof(tbuf));
        printf("%s\n", tbuf);
    }
    else if (strcmp(cmd, "uname") == 0) { printf("NovaOS 1.0.0 x86_64\n"); }
    else if (strcmp(cmd, "whoami") == 0) { printf("novauser\n"); }
    else if (strcmp(cmd, "hostname") == 0) { printf("novaos\n"); }
    else if (strcmp(cmd, "help") == 0) {
        printf("NovaTerm -- Built-in Commands\n");
        printf("  ls, cd, pwd, cat, mkdir, touch, rm, echo,\n");
        printf("  clear, date, uname, whoami, hostname, ps, help, exit\n");
    }
    else if (strcmp(cmd, "clear") == 0 || strcmp(cmd, "cls") == 0) {
        printf("\033[H\033[2J");
        fflush(stdout);
    }
    else if (strcmp(cmd, "exit") == 0 || strcmp(cmd, "quit") == 0) {
        /* handled by caller */
    }
    else {
        fprintf(stderr, "%s: command not found\n", cmd);
    }
}

void nova_cli_run(void) {
    printf("NovaTerm - NovaOS 1.0.0 (CLI mode)\n");
    printf("Type 'help' for commands, 'exit' to quit.\n\n");

    VfsNode *root = vfs_make_root();
    if (!root) { fprintf(stderr, "Failed to create VFS\n"); return; }
    VfsNode *cwd = vfs_resolve(root, root, "/home/novauser");
    if (!cwd) cwd = root;

    char line[TERM_CMD_MAX];
    while (1) {
        cli_print_prompt(cwd);
        if (!fgets(line, sizeof(line), stdin)) break;

        /* Strip trailing newline */
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';

        if (strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0) break;
        cli_dispatch(&cwd, root, line);
    }

    vfs_free_tree(root);
    printf("Goodbye.\n");
}
