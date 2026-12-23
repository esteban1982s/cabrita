// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
#ifndef GSKIN_H
#define GSKIN_H

// Modern renderer for the GoatTracker text grid (macOS): Retina, system monospace
// font, themed colors, panels. The editor logic still writes the same scrbuffer.

#ifdef __APPLE__
#define GSKIN_AVAILABLE 1
#else
#define GSKIN_AVAILABLE 0
#endif

extern int skin_active;        // 1 when the modern renderer is in use
extern int skin_mainscreen;    // 1 while the main editor screen is displayed

// Before SDL_SetVideoMode: decides pixel scale and cell size, sets sdl12-compat hints.
// Returns 1 if the skin will be used. cellw/cellh receive the cell size in pixels.
int skin_prepare(int *cellw, int *cellh);
// After the video surface exists: builds the glyph atlas and background layers.
int skin_init(void *sdlsurface, int cols, int rows, const unsigned char *chargen);
// Draws one cell (value as stored in scrbuffer) at column x, row y.
void skin_drawcell(void *sdlsurface, int x, int y, unsigned value);
// Theme / zoom handling. Return 1 if a full redraw (or video re-init for zoom) is needed.
int skin_cycle_theme(void);
int skin_zoom(int delta);
const char *skin_themename(void);
// Menu bar (Preferences…, View > Theme / Size) and pending changes from it.
void skin_setup_menu(void);
int skin_poll(void);     // bit 0: redraw, bit 1: video re-init
// Surface size including the margin around the grid, and the grid offset inside it.
extern int skin_surfw, skin_surfh, skin_offx, skin_offy;
// Paints the whole background (margins included); used on full redraws.
void skin_drawbackground(void *sdlsurface);
// Function key requested from the menu bar (0 if none).
int skin_takekey(void);
// Native macOS Open/Save panel in place of the GoatTracker file selector.
int skin_fileselector(char *name, char *path, const char *filter, const char *title, int save,
                      int maxname, int maxpath);

// Panels (boxes) for the current screen, in cell units. kind: 0 panel, 1 full-width bar,
// 2 panel with a title strip on its first row. A screen clears and re-declares its panels.
#if GSKIN_AVAILABLE
void skin_panels_clear(void);
void skin_panel(float x0, float y0, float x1, float y1, int kind);
void skin_box(int x0, int y0, int x1, int y1, int titled);   // around text rows/columns (inclusive)
int skin_commit(void);                                       // 1 if the background changed
#else
#define skin_panels_clear()
#define skin_panel(a, b, c, d, e)
#define skin_box(a, b, c, d, e)
#define skin_commit() 0
#endif

// Opening files from the Finder (double click), drag and drop and Open Recent.
#if GSKIN_AVAILABLE
extern void (*skin_openhook)(const char *path);   // set by the editor: loads a .sng / .ins
void skin_recent(const char *path);               // adds a file to Open Recent
void skin_importcli(int argc, char **argv);       // --importar-midi: no window, exits
extern int (*skin_savehook)(const char *dir, const char *name);   // set by the editor: saves a copy of the song
extern int (*skin_tempohook)(int a, int b);   // set by the editor: starting tempo (frames per row, a/b alternating)
#else
#define skin_recent(p)
#endif

// Screen text translation (Spanish when the system language is Spanish).
// Returns the Latin-1 translation of an English string or printf format, or the string itself.
#if GSKIN_AVAILABLE
const char *TR(const char *english);
int skin_spanish(void);           // 1 when the interface is in Spanish
int skin_isyes(int key);          // y/Y, and s/S in Spanish
#else
#define TR(s) (s)
#define skin_spanish() 0
#define skin_isyes(k) (((k) == 'y') || ((k) == 'Y'))
#endif

#endif
