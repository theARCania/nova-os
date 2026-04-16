#ifndef NOVA_THEME_H
#define NOVA_THEME_H

#include <SDL2/SDL.h>

/* ============================================================
 *  NovaOS — Theme System
 *  Midnight Aurora Dark Theme
 * ============================================================ */

/* Base palette */
#define NOVA_BG_BASE        { 10,  12,  20, 255 }
#define NOVA_BG_SURFACE     { 16,  20,  32, 255 }
#define NOVA_BG_ELEVATED    { 22,  28,  44, 255 }
#define NOVA_BG_OVERLAY     { 28,  36,  56, 230 }
#define NOVA_BG_GLASS       { 20,  26,  42, 200 }

/* Border colours */
#define NOVA_BORDER_SUBTLE  { 40,  52,  80,  80 }
#define NOVA_BORDER_DEFAULT { 55,  72, 110, 140 }
#define NOVA_BORDER_FOCUS   { 100, 160, 255, 220 }

/* Accent palette */
#define NOVA_ACCENT_BLUE    {  80, 140, 255, 255 }
#define NOVA_ACCENT_PURPLE  { 140,  90, 255, 255 }
#define NOVA_ACCENT_TEAL    {  60, 200, 190, 255 }
#define NOVA_ACCENT_PINK    { 240,  90, 160, 255 }
#define NOVA_ACCENT_AMBER   { 255, 190,  60, 255 }
#define NOVA_ACCENT_GREEN   {  70, 220, 130, 255 }
#define NOVA_ACCENT_RED     { 255,  80,  80, 255 }

/* Gradient stops for window titlebars */
#define NOVA_TITLEBAR_START { 26,  32,  52, 255 }
#define NOVA_TITLEBAR_END   { 18,  22,  38, 255 }

/* Text colours */
#define NOVA_TEXT_PRIMARY   { 220, 228, 248, 255 }
#define NOVA_TEXT_SECONDARY { 140, 158, 200, 255 }
#define NOVA_TEXT_MUTED     {  80, 100, 148, 255 }
#define NOVA_TEXT_DISABLED  {  50,  65, 100, 255 }

/* Terminal colours */
#define NOVA_TERM_BG        {   8,  10,  18, 245 }
#define NOVA_TERM_FG        { 200, 215, 245, 255 }
#define NOVA_TERM_CURSOR    {  80, 180, 255, 255 }

/* Taskbar */
#define NOVA_TASKBAR_BG     {  12,  15,  26, 240 }
#define NOVA_TASKBAR_H      48

/* Window chrome sizes */
#define NOVA_TITLEBAR_H     32
#define NOVA_BORDER_W        2
#define NOVA_RESIZE_ZONE     8
#define NOVA_CORNER_RADIUS   8

/* Button sizes in titlebar */
#define NOVA_BTN_RADIUS      7
#define NOVA_BTN_CLOSE_C    { 255,  85,  85, 255 }
#define NOVA_BTN_MIN_C      { 255, 185,  55, 255 }
#define NOVA_BTN_MAX_C      {  55, 205,  55, 255 }

/* Shadow parameters */
#define NOVA_SHADOW_ALPHA    80
#define NOVA_SHADOW_SPREAD    8

/* Font sizes */
#define NOVA_FONT_SM        11
#define NOVA_FONT_MD        13
#define NOVA_FONT_LG        16
#define NOVA_FONT_XL        20
#define NOVA_FONT_TITLE     14

/* Spacing */
#define NOVA_PAD_XS          4
#define NOVA_PAD_SM          8
#define NOVA_PAD_MD         12
#define NOVA_PAD_LG         16
#define NOVA_PAD_XL         24

/* Timing */
#define NOVA_TARGET_FPS      60

/* Desktop */
#define NOVA_DESKTOP_ICON_SIZE  64
#define NOVA_DESKTOP_ICON_PAD   16

/* Helper macro to assign SDL_Color from initialiser list */
#define NOVA_COLOR(r_, g_, b_, a_) ((SDL_Color){ r_, g_, b_, a_ })

/* Predefined colour accessors */
static inline SDL_Color nova_bg_base(void)       { return (SDL_Color)NOVA_BG_BASE; }
static inline SDL_Color nova_bg_surface(void)    { return (SDL_Color)NOVA_BG_SURFACE; }
static inline SDL_Color nova_bg_elevated(void)   { return (SDL_Color)NOVA_BG_ELEVATED; }
static inline SDL_Color nova_bg_overlay(void)    { return (SDL_Color)NOVA_BG_OVERLAY; }
static inline SDL_Color nova_accent_blue(void)   { return (SDL_Color)NOVA_ACCENT_BLUE; }
static inline SDL_Color nova_accent_purple(void) { return (SDL_Color)NOVA_ACCENT_PURPLE; }
static inline SDL_Color nova_accent_teal(void)   { return (SDL_Color)NOVA_ACCENT_TEAL; }
static inline SDL_Color nova_accent_pink(void)   { return (SDL_Color)NOVA_ACCENT_PINK; }
static inline SDL_Color nova_accent_red(void)    { return (SDL_Color)NOVA_ACCENT_RED; }
static inline SDL_Color nova_accent_amber(void)  { return (SDL_Color)NOVA_ACCENT_AMBER; }
static inline SDL_Color nova_accent_green(void)  { return (SDL_Color)NOVA_ACCENT_GREEN; }
static inline SDL_Color nova_text_primary(void)  { return (SDL_Color)NOVA_TEXT_PRIMARY; }
static inline SDL_Color nova_text_secondary(void){ return (SDL_Color)NOVA_TEXT_SECONDARY; }
static inline SDL_Color nova_text_muted(void)    { return (SDL_Color)NOVA_TEXT_MUTED; }
static inline SDL_Color nova_border_default(void){ return (SDL_Color)NOVA_BORDER_DEFAULT; }
static inline SDL_Color nova_border_focus(void)  { return (SDL_Color)NOVA_BORDER_FOCUS; }
static inline SDL_Color nova_taskbar_bg(void)    { return (SDL_Color)NOVA_TASKBAR_BG; }
static inline SDL_Color nova_titlebar_start(void){ return (SDL_Color)NOVA_TITLEBAR_START; }
static inline SDL_Color nova_term_bg(void)       { return (SDL_Color)NOVA_TERM_BG; }
static inline SDL_Color nova_term_fg(void)       { return (SDL_Color)NOVA_TERM_FG; }
static inline SDL_Color nova_term_cursor(void)   { return (SDL_Color)NOVA_TERM_CURSOR; }

#endif /* NOVA_THEME_H */
