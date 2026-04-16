#ifndef NOVA_API_H
#define NOVA_API_H

/* ============================================================
 *  NovaOS — Public Integration API
 *
 *  This header is for other OS teams to integrate with the
 *  GUI/CLI subsystem. No SDL2 types are exposed here.
 *
 *  Usage:
 *    #include "nova_api.h"
 *
 *    NovaContext *ctx = nova_init(NOVA_MODE_GUI);
 *    if (!ctx) return 1;
 *    nova_register_app(ctx, "MyApp", "A", my_callback, NULL);
 *    nova_run(ctx);
 *    nova_shutdown(ctx);
 * ============================================================ */

/* Error codes */
typedef enum {
    NOVA_OK            =  0,
    NOVA_ERR_INIT      = -1,   /* SDL/TTF init failure     */
    NOVA_ERR_WINDOW    = -2,   /* Could not create window  */
    NOVA_ERR_RENDERER  = -3,   /* Could not create renderer*/
    NOVA_ERR_FONT      = -4,   /* No fonts found           */
    NOVA_ERR_ALLOC     = -5,   /* Memory allocation failed */
} NovaError;

/* Run modes */
typedef enum {
    NOVA_MODE_GUI      = 0,    /* Full graphical desktop    */
    NOVA_MODE_CLI      = 1,    /* Headless terminal (stdin/stdout) */
} NovaMode;

/* Opaque context — other teams don't need SDL2 headers */
typedef struct NovaContext NovaContext;

/* App launch callback — called when user opens the app from launcher/icon */
typedef void (*NovaAppCallback)(void *user_data);

/* ---- Lifecycle ---- */

/* Initialise NovaOS. Returns NULL on failure. */
NovaContext *nova_init(NovaMode mode);

/* Run the main loop (returns when user quits). */
int nova_run(NovaContext *ctx);

/* Clean shutdown. */
void nova_shutdown(NovaContext *ctx);

/* ---- App registration (for other teams) ---- */

/*
 * Register a custom application into the desktop launcher and icons.
 *   name      — display name (max 63 chars)
 *   icon      — UTF-8 emoji for icon (max 7 bytes)
 *   callback  — called when the user launches the app  (can be NULL)
 *   user_data — passed to callback
 *
 * Returns NOVA_OK or NOVA_ERR_ALLOC.
 */
int nova_register_app(NovaContext *ctx, const char *name,
                      const char *icon, NovaAppCallback callback,
                      void *user_data);

/* Post a desktop notification. */
void nova_notify(NovaContext *ctx, const char *title, const char *body);

/* Get last error as a human-readable string. */
const char *nova_error_string(NovaError err);

#endif /* NOVA_API_H */
