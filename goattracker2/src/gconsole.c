// Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
// GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
//
/*
 * GOATTRACKER "console" output routines
 */

#define GCONSOLE_C

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "goattrk2.h"
#include "gskin.h"

extern int gfx_bpp;
static int skin_lastmain = -1;
static int skin_reinit(void);

int gfxinitted = 0;
unsigned *scrbuffer = NULL;
unsigned *prevscrbuffer = NULL;
unsigned char *chardata = NULL;
int key = 0;
int rawkey = 0;
int shiftpressed = 0;
int shiftonlypressed = 0;
int ctrlpressed = 0;
int altpressed = 0;
int metapressed = 0;
int cursorflashdelay = 0;
int mouseb = 0;
int prevmouseb = 0;
unsigned mousex = 0;
unsigned mousey = 0;
unsigned mousepixelx = 0;
unsigned mousepixely = 0;
unsigned oldmousepixelx = 0xffffffff;
unsigned oldmousepixely = 0xffffffff;
int mouseheld = 0;
int region[MAX_SCRROWS];
int fontwidth = 8;
int fontheight = 14;
int mousesizex = 11;
int mousesizey = 20;
unsigned bigwindow = 1;

void loadexternalpalette(void);
void initicon(void);

inline void setcharcolor(unsigned *dptr, short ch, short color)
{
  *dptr = (ch & 0xff) | (color << 16);
}

inline void setcolor(unsigned *dptr, short color)
{
  *dptr = (*dptr & 0xffff) | (color << 16);
}

// ------------------------------------------------------------------ Cabrita: grid of six voices

int scrextrax = 0, scrextray = 0, scrcolumns = MAX_COLUMNS, scrrows = MAX_ROWS;
#define SCR_SIDE 47          // virtual columns from here on belong to the right column
#define SCR_CENTER (SCR_EXTRAX / 2)   // other screens: centered on the wider grid

int scr_x(int x, int y)
{
  if (x >= SCR_RAW) return x - SCR_RAW;
  if (!scrextrax) return x;
  if (!skin_mainscreen) return x + SCR_CENTER;
  if ((y < MAX_ROWS - 2) && (x >= SCR_SIDE)) return x + scrextrax;
  return x;
}

int scr_y(int x, int y)
{
  if (x >= SCR_RAW || !scrextray || !skin_mainscreen) return y;
  if (y >= MAX_ROWS - 2) return y + scrextray;                 // bottom bar
  if ((x >= SCR_SIDE) && (y >= 6)) return y + scrextray;       // below the order list
  return y;
}

float scr_fx(float x, float y)
{
  if (x >= SCR_RAW - 0.5f) return x - SCR_RAW;
  if (!scrextrax) return x;
  if (!skin_mainscreen) return x + SCR_CENTER;
  if ((y < MAX_ROWS - 2) && (x >= SCR_SIDE - 0.5f)) return x + scrextrax;
  return x;
}

float scr_fy(float x, float y)
{
  if (x >= SCR_RAW - 0.5f || !scrextray || !skin_mainscreen) return y;
  if (y >= MAX_ROWS - 2) return y + scrextray;
  if ((x >= SCR_SIDE - 0.5f) && (y >= 5.99f)) return y + scrextray;
  if ((x < SCR_SIDE - 0.5f) && (y >= 33.99f)) return y + scrextray;     // foot of the channels
  return y;
}

// From a cell of the grid to the editor's coordinates (for the mouse)
void scr_unmap(int rx, int ry, int *vx, int *vy)
{
  *vx = rx; *vy = ry;
  if (!scrextrax) return;
  if (!skin_mainscreen)
  {
    *vx = (rx >= SCR_CENTER) ? rx - SCR_CENTER : SCR_RAW - 1;
    if (ry >= MAX_ROWS) *vy = MAX_ROWS - 1;
    return;
  }
  if (ry >= MAX_ROWS - 2 + scrextray) { *vy = ry - scrextray; return; }   // bottom bar: real columns
  if (rx < SCR_SIDE - 1) { if (ry > 33) *vy = 34; return; }                // channels 1-3
  if (rx < SCR_SIDE - 1 + scrextrax) { *vx = SCR_RAW + rx; return; }      // channels 4-6: real
  if ((ry >= 6) && (ry <= 8)) { *vx = SCR_RAW + rx; return; }             // order list, voices 4-6: real
  *vx = rx - scrextrax;
  if (ry >= 9) *vy = ry - scrextray;
}

static int skin_reinit(void);

// Grid for the loaded project: 3 voices as always, 6 voices wider and taller
void setscreenlayout(void)
{
  int ex = (numchannels > 3) ? SCR_EXTRAX : 0;
  if (!gfxinitted || ex == scrextrax) return;
  scrextrax = ex;
  scrextray = ex ? SCR_EXTRAY : 0;
  scrcolumns = MAX_COLUMNS + scrextrax;
  scrrows = MAX_ROWS + scrextray;
  {
    int c;
    for (c = 0; c < MAX_SCRCOLUMNS * MAX_SCRROWS; c++) setcharcolor(&scrbuffer[c], 0x20, 0x7);
    memset(prevscrbuffer, 0xff, MAX_SCRCOLUMNS * MAX_SCRROWS * sizeof(unsigned));
  }
  if (skin_active) skin_reinit();
  else
  {
    gfx_init(scrcolumns * fontwidth, scrrows * fontheight, 60, 0);
    gfx_redraw = 1;
  }
}

int initscreen(void)
{
  int handle;

  if (GSKIN_AVAILABLE && skin_prepare(&fontwidth, &fontheight))
  {
    gfx_bpp = 32;
    bigwindow = 1;
  }
  else if (bigwindow > 1)
  {
    fontwidth *= bigwindow;
    fontheight *= bigwindow;
    mousesizex *= 2;
    mousesizey *= 2;
  }

  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) < 0)
    return 0;
  win_openwindow("Cabrita", NULL);
  win_setmousemode(MOUSE_ALWAYS_HIDDEN);
  if (!skin_active) initicon();     // macOS skin: the Dock shows the app icon

  {
    int sw = skin_active ? skin_surfw : scrcolumns * fontwidth;
    int sh = skin_active ? skin_surfh : scrrows * fontheight;
    if (!gfx_init(sw, sh, 60, 0))
    {
      win_fullscreen = 0;
      if (!gfx_init(sw, sh, 60, 0))
        return 0;
    }
  }

  scrbuffer = (unsigned*)malloc(MAX_SCRCOLUMNS * MAX_SCRROWS * sizeof(unsigned));
  prevscrbuffer = (unsigned*)malloc(MAX_SCRCOLUMNS * MAX_SCRROWS * sizeof(unsigned));
  if ((!scrbuffer) || (!prevscrbuffer)) return 0;

  memset(region, 0, sizeof region);

  chardata = (unsigned char*)malloc(4096);
  if (!chardata) return 0;
  handle = io_open("chargen.bin");
  if (handle == -1) return 0;
  io_read(handle, &chardata[0], 4096);
  io_close(handle);

  gfx_loadpalette("palette.bin");
  loadexternalpalette();
  gfx_setpalette();

  if (bigwindow - 1) gfx_loadsprites(0, "bcursor.bin");
  else gfx_loadsprites(0, "cursor.bin");

  if (skin_active)
  {
    if (skin_init(gfx_screen, scrcolumns, scrrows, chardata))
      win_setmousemode(MOUSE_ALWAYS_VISIBLE);     // crisp system pointer
  }

  gfxinitted = 1;
  clearscreen();
  atexit(closescreen);
  return 1;
}

void loadexternalpalette(void)
{
  FILE *ext_f;
  if ((ext_f = fopen("custom.pal", "rt")))
  {
    int p = 0;
    char ln[100];
    strcpy(ln, "");
    fgets(ln, sizeof(ln), ext_f);

    if (strncmp("JASC-PAL", ln, 8) == 0)
    {
      int colors;
      fgets(ln, sizeof(ln), ext_f);
      fgets(ln, sizeof(ln), ext_f);
      if (sscanf(ln, "%d", &colors) == 1 && colors == 256)
      {
        while (!feof(ext_f))
        {
          int r, g, b;
          if (!fgets(ln, sizeof(ln), ext_f)) break;
          if (sscanf(ln, "%d %d %d", &r, &g, &b) == 3)
          {
            // JASC palette is 8-bit and goat palette is 6-bit
            gfx_palette[p++] = r / 4;
            gfx_palette[p++] = g / 4;
            gfx_palette[p++] = b / 4;
          }

          if (p >= 768) break;
        }
        gfx_calcpalette(64, 0, 0, 0);
      }
    }

    fclose(ext_f);
  }
}

void initicon(void)
{
  int handle = io_open("goattrk2.bmp");
  if (handle != -1)
  {
    SDL_RWops *rw;
    SDL_Surface *icon;
    char *iconbuffer;
    int size;

    size = io_lseek(handle, 0, SEEK_END);
    io_lseek(handle, 0, SEEK_SET);
    iconbuffer = (char*)malloc(size);
    if (iconbuffer)
    {
      io_read(handle, iconbuffer, size);
      io_close(handle);
      rw = SDL_RWFromMem(iconbuffer, size);
      icon = SDL_LoadBMP_RW(rw, 0);
      SDL_WM_SetIcon(icon, 0);
      free(iconbuffer);
    }
  }
}
void closescreen(void)
{
  if (scrbuffer)
  {
    free(scrbuffer);
    scrbuffer = NULL;
  }
  if (prevscrbuffer)
  {
    free(prevscrbuffer);
    prevscrbuffer = NULL;
  }
  if (chardata)
  {
    free(chardata);
    chardata = NULL;
  }

  gfxinitted = 0;
}

void clearscreen(void)
{
  int c;
  unsigned *dptr = scrbuffer;

  if (!gfxinitted) return;
  skin_mainscreen = 0;
  skin_panels_clear();      // each screen declares its own boxes after clearing

  for (c = 0; c < scrrows * scrcolumns; c++)
  {
    setcharcolor(dptr, 0x20, 0x7);
    dptr++;
  }
}

void printtext(int x, int y, int color, const char *text)
{
  unsigned *dptr, *dend;
  int rx = scr_x(x, y), ry = scr_y(x, y);

  if (!gfxinitted) return;
  if (ry < 0) return;
  if (ry >= scrrows) return;
  if (rx < 0) return;
  dptr = scrbuffer + (rx + ry * scrcolumns);
  dend = scrbuffer + (ry + 1) * scrcolumns;
  while ((*text) && (dptr < dend))
  {
    unsigned char c = (unsigned char)*text;
    // UTF-8 letters of the Latin-1 range (á, ñ, ¿...) become one cell
    if (((c == 0xc2) || (c == 0xc3)) && (((unsigned char)text[1] & 0xc0) == 0x80))
    {
      c = ((c & 0x1f) << 6) | ((unsigned char)text[1] & 0x3f);
      text++;
    }
    setcharcolor(dptr, c, color);
    dptr++;
    text++;
  }
}

// Number of screen cells a text takes (UTF-8 Latin-1 letters count as one)
static int textcells(const char *text)
{
  int n = 0;
  while (*text)
  {
    unsigned char c = (unsigned char)*text;
    if (((c == 0xc2) || (c == 0xc3)) && (((unsigned char)text[1] & 0xc0) == 0x80)) text++;
    n++;
    text++;
  }
  return n;
}

void printtextc(int y, int color, const char *text)
{
  int x = (MAX_COLUMNS - textcells(text)) / 2;

  // messages centered on a screen of their own (errors, warnings) get a box
  if (skin_active && !skin_mainscreen) skin_box(x - 1, y - 1, x + textcells(text), y + 1, 0);
  // Cabrita: on the main screen of six voices, centered on the whole grid
  if (skin_mainscreen && scrextrax) x = SCR_RAW + (scrcolumns - textcells(text)) / 2;
  printtext(x, y, color, text);
}

int bottomprompt = 0;   // Cabrita: a question is shown in the bottom bar (the meters step aside)

void printtextcp(int cp, int y, int color, const char *text)
{
  int x = cp - (textcells(text) / 2);

  if ((y >= 35) && (skin_active))
  {
    // clear the middle of the bottom bar (meters and notes) so the question stands alone
    printblank(20, 35, scrextrax ? 79 : 58);   // six voices: the meters reach column 98
    printblank(20, 36, scrextrax ? 79 : 58);
    bottomprompt = 1;
  }

  printtext(x, y, color, text);
}


// Cabrita: a run of cells of the editor, one by one (a run may cross into the right column)
static unsigned *cellptr(int x, int y)
{
  int rx = scr_x(x, y), ry = scr_y(x, y);
  if ((rx < 0) || (rx >= scrcolumns) || (ry < 0) || (ry >= scrrows)) return NULL;
  return scrbuffer + (rx + ry * scrcolumns);
}

void printblank(int x, int y, int length)
{
  unsigned *dptr;

  if (!gfxinitted) return;
  if (y < 0) return;
  if (y >= MAX_ROWS && x < SCR_RAW) return;
  if ((y == 36) && (x <= 21) && (length >= 50)) bottomprompt = 0;   // the question was answered
  while (length-- > 0)
  {
    if ((dptr = cellptr(x, y))) setcharcolor(dptr, 0x20, 0x7);
    x++;
  }
}

void printblankc(int x, int y, int color, int length)
{
  unsigned *dptr;

  if (!gfxinitted) return;
  if (y < 0) return;
  if (y >= MAX_ROWS && x < SCR_RAW) return;
  while (length-- > 0)
  {
    if ((dptr = cellptr(x, y))) setcharcolor(dptr, 0x20, color);
    x++;
  }
}

void drawbox(int x, int y, int color, int sx, int sy)
{
  unsigned *dptr;
  unsigned *dptr2;
  int counter;

  if (!gfxinitted) return;
  if (y < 0) return;
  if (y >= MAX_ROWS) return;
  if (y+sy > MAX_ROWS) return;
  if ((!sx) || (!sy)) return;
  // Cabrita: boxes are drawn where the start of the box goes
  {
    int rx = scr_x(x, y), ry = scr_y(x, y);
    if ((rx + sx > scrcolumns) || (ry + sy > scrrows)) return;
    x = rx; y = ry;
  }
  #undef MAX_COLUMNS
  #define MAX_COLUMNS scrcolumns

  dptr = scrbuffer + (x + y * MAX_COLUMNS);
  dptr2 = scrbuffer + ((x+sx-1) + y * MAX_COLUMNS);
  counter = sy;

  while (counter--)
  {
    setcharcolor(dptr, '|', color);
    setcharcolor(dptr2, '|', color);
    dptr += MAX_COLUMNS;
    dptr2 += MAX_COLUMNS;
  }

  dptr = scrbuffer + (x + y * MAX_COLUMNS);
  dptr2 = scrbuffer + (x + (y+sy-1) * MAX_COLUMNS);
  counter = sx;

  while (counter--)
  {
    setcharcolor(dptr, '-', color);
    setcharcolor(dptr2, '-', color);
    dptr++;
    dptr2++;
  }

  dptr = scrbuffer + (x + y * MAX_COLUMNS);
  setcharcolor(dptr, '+', color);

  dptr = scrbuffer + ((x+sx-1) + y * MAX_COLUMNS);
  setcharcolor(dptr, '+', color);

  dptr = scrbuffer + (x + (y+sy-1) * MAX_COLUMNS);
  setcharcolor(dptr, '+', color);

  dptr = scrbuffer + ((x+sx-1) + (y+sy-1) * MAX_COLUMNS);
  setcharcolor(dptr, '+', color);
}

  #undef MAX_COLUMNS
  #define MAX_COLUMNS 100

void printbg(int x, int y, int color, int length)
{
  unsigned *dptr;

  if (!gfxinitted) return;
  if (y < 0) return;
  if (y >= MAX_ROWS && x < SCR_RAW) return;
  while (length-- > 0)
  {
    if ((dptr = cellptr(x, y))) setcolor(dptr, 15 | (color << 4));
    x++;
  }
}

void fliptoscreen(void)
{
  unsigned *sptr = scrbuffer;
  unsigned *cmpptr = prevscrbuffer;
  int x,y;
  int regionschanged = 0;

  if (!gfxinitted) return;

  if (skin_active)
  {
    // Modern renderer: no software mouse sprite, cells painted by gskin.m
    int changed = skin_commit(), full = 0;
    if (changed == 2 && !gfx_redraw && skin_lastmain == skin_mainscreen)
    {
      // only the toolbar: copy its band, nothing else moves (no flicker)
      if (gfx_lock())
      {
        skin_drawtoolbar(gfx_screen);
        gfx_unlock();
        SDL_UpdateRect(gfx_screen, 0, 0, skin_surfw, skin_rowpx(0));
      }
    }
    else if (changed || gfx_redraw || skin_lastmain != skin_mainscreen)
    {
      // new background: repaint it and all the cells, then show everything at once
      gfx_redraw = 0;
      skin_lastmain = skin_mainscreen;
      memset(prevscrbuffer, 0xff, MAX_SCRCOLUMNS*MAX_SCRROWS*sizeof(unsigned));
      if (gfx_lock())
      {
        skin_drawbackground(gfx_screen);
        gfx_unlock();
        full = 1;
      }
    }
    skin_prepareframe(scrbuffer, prevscrbuffer, scrcolumns);
    if (!gfx_lock()) return;
    for (y = 0; y < scrrows; y++)
    {
      for (x = 0; x < scrcolumns; x++)
      {
        if (*sptr != *cmpptr)
        {
          *cmpptr = *sptr;
          skin_drawcell(gfx_screen, x, y, *sptr);
          region[y] = 1;
        }
        sptr++;
        cmpptr++;
      }
    }
    gfx_unlock();
    if (full)
    {
      SDL_UpdateRect(gfx_screen, 0, 0, 0, 0);
      memset(region, 0, sizeof region);
    }
    for (y = 0; y < scrrows; y++)
    {
      if (region[y])
      {
        SDL_UpdateRect(gfx_screen, 0, skin_rowpx(y), skin_surfw, skin_rowh(y));
        region[y] = 0;
      }
    }
    {
      // For testing: CABRITA_CAPTURA=file.bmp saves what is on screen after each update
      static const char *cap = NULL;
      static int capread = 0;
      if (!capread) { cap = getenv("CABRITA_CAPTURA"); capread = 1; }   // not on every frame
      if (cap && *cap)
      {
        char tmp[MAX_PATHNAME + 8];
        snprintf(tmp, sizeof tmp, "%s.tmp", cap);
        if (!SDL_SaveBMP(gfx_screen, tmp)) rename(tmp, cap);    // never a half-written file
      }
    }
    return;
  }

  // Mark previous mousecursor area changed if mouse moved
  if ((mousepixelx != oldmousepixelx) || (mousepixely != oldmousepixely))
  {
    if ((oldmousepixelx >= 0) && (oldmousepixely >= 0))
    {
      int sy = oldmousepixely / fontheight;
      int ey = (oldmousepixely + mousesizey - 1) / fontheight;
      int sx = oldmousepixelx / fontwidth;
      int ex = (oldmousepixelx + mousesizex - 1) / fontwidth;

      if (ey >= scrrows) ey = scrrows - 1;
      if (ex >= scrcolumns) ex = scrcolumns - 1;

      for (y = sy; y <= ey; y++)
      {
        for (x = sx; x <= ex; x++)
          prevscrbuffer[y*scrcolumns+x] = 0xffffffff;
      }
    }
  }

  // If redraw requested, mark whole screen changed
  if (gfx_redraw)
  {
    gfx_redraw = 0;
    memset(prevscrbuffer, 0xff, MAX_SCRCOLUMNS*MAX_SCRROWS*sizeof(unsigned));
  }

  if (!gfx_lock()) return;

  // Now redraw text on changed areas
  for (y = 0; y < scrrows; y++)
  {
    for (x = 0; x < scrcolumns; x++)
    {
      // Check if char changed
      if (*sptr != *cmpptr)
      {
        *cmpptr = *sptr;
        region[y] = 1;
        regionschanged = 1;

        {
          unsigned char *chptr = &chardata[(*sptr & 0xffff)*16];
          unsigned char *dptr = (unsigned char*)gfx_screen->pixels + y*fontheight * gfx_screen->pitch + x*fontwidth;
          unsigned char bgcolor = (*sptr) >> 20;
          unsigned char fgcolor = ((*sptr) >> 16) & 0xf;
          int c;
          unsigned char e = *chptr++;

          for (c = 0; c < 14; c++)
          {
            e = *chptr++;
            
            switch (bigwindow)
            {
              case 1:
                if (e & 128) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                if (e & 64) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                if (e & 32) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                if (e & 16) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                if (e & 8) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                if (e & 4) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                if (e & 2) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                if (e & 1) *dptr++ = fgcolor;
                else *dptr++ = bgcolor;
                dptr += gfx_screen->pitch - fontwidth;
              break;
              case 2:
                if (e & 128) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 64) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 32) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 16) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 8) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 4) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 2) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 1) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                dptr += gfx_screen->pitch - fontwidth;
                if (e & 128) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 64) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 32) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 16) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 8) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 4) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 2) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 1) {*dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor;}
                dptr += gfx_screen->pitch - fontwidth;
              break;
              case 3:
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                dptr += gfx_screen->pitch - fontwidth;
                if (e & 128) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 64) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 32) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 16) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 8) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 4) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 2) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 1) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                dptr += gfx_screen->pitch - fontwidth;
                if (e & 128) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 64) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 32) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 16) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 8) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 4) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 2) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 1) {*dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                dptr += gfx_screen->pitch - fontwidth;
              break;
              case 4:
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;
                dptr += gfx_screen->pitch - fontwidth;
                if (e & 128) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 64) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 32) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 16) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 8) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 4) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 2) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 1) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                dptr += gfx_screen->pitch - fontwidth;
                if (e & 128) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 64) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 32) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 16) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 8) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 4) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 2) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 1) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                dptr += gfx_screen->pitch - fontwidth;
                if (e & 128) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 64) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 32) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 16) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 8) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 4) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 2) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                if (e & 1) {*dptr++ = bgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor; *dptr++ = fgcolor;}
                else {*dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor; *dptr++ = bgcolor;}
                dptr += gfx_screen->pitch - fontwidth;
              break;
            }
          }
        }
      }
      sptr++;
      cmpptr++;
    }
  }


  // Redraw mouse if text was redrawn
  if (regionschanged)
  {
    int sy = mousepixely / fontheight;
    int ey = (mousepixely + mousesizey - 1) / fontheight;
    if (ey >= scrrows) ey = scrrows - 1;

    gfx_drawsprite(mousepixelx, mousepixely, 0x1);
    for (y = sy; y <= ey; y++)
      region[y] = 1;
  }

  // Store current mouse position as old
  oldmousepixelx = mousepixelx;
  oldmousepixely = mousepixely;

  // Redraw changed screen regions
  gfx_unlock();
  for (y = 0; y < scrrows; y++)
  {
    if (region[y])
    {
      SDL_UpdateRect(gfx_screen, 0, y*fontheight, scrcolumns*fontwidth, fontheight);
      region[y] = 0;
    }
  }
}

void (*cabrita_tick)(void) = NULL;

void getkey(void)
{
  int c;
  if (cabrita_tick) cabrita_tick();
  win_asciikey = 0;
  cursorflashdelay += win_getspeed(50);

  prevmouseb = mouseb;

  mou_getpos(&mousepixelx, &mousepixely);
  mouseb = mou_getbuttons();
  if (skin_active)
  {
    // the toolbar takes the mouse when it is over it; the grid has margins and gaps
    if (skin_toolmouse(mousepixelx, mousepixely, mouseb & MOUSEB_LEFT)) mouseb = 0;
    skin_cellat(mousepixelx, mousepixely, &mousex, &mousey);
  }
  else
  {
    mousex = mousepixelx / fontwidth;
    mousey = mousepixely / fontheight;
  }
  {
    // Cabrita: from the grid back to the editor's coordinates (six voices)
    int vx, vy;
    scr_unmap((int)mousex, (int)mousey, &vx, &vy);
    mousex = vx; mousey = vy;
  }

  if (mouseb) mouseheld++;
  else mouseheld = 0;

  key = win_asciikey;
  rawkey = 0;
  for (c = 0; c < MAX_KEYS; c++)
  {
    if (win_keytable[c])
    {
      if ((c != KEY_LEFTSHIFT) && (c != KEY_RIGHTSHIFT) &&
          (c != KEY_CTRL) && (c != KEY_RIGHTCTRL))
      {
        rawkey = c;
        win_keytable[c] = 0;
        break;
      }
    }
  }

  shiftpressed = 0;
  ctrlpressed = 0;
  altpressed = 0;
  metapressed = 0;
  shiftonlypressed = 0;

  if ((win_keystate[KEY_LEFTSHIFT])||(win_keystate[KEY_RIGHTSHIFT])||
      (win_keystate[KEY_CTRL])||(win_keystate[KEY_RIGHTCTRL]))
    shiftpressed = 1;

  if ((win_keystate[KEY_LEFTSHIFT]) || (win_keystate[KEY_RIGHTSHIFT]))
	  shiftonlypressed = 1;

  if ((win_keystate[KEY_CTRL]) || (win_keystate[KEY_RIGHTCTRL]))
	  ctrlpressed = 1;

  if (win_keystate[KEY_ALT] || win_keystate[KEY_RIGHTALT])
      altpressed = 1;

  if (win_keystate[SDLK_LMETA] || win_keystate[SDLK_RMETA] ||
      win_keystate[SDLK_LSUPER] || win_keystate[SDLK_RSUPER])      // Cmd on macOS
    metapressed = 1;

  // macOS skin: changes made from the menu bar / Preferences window
  if (skin_active)
  {
    int r;
    skin_setup_menu();
    r = skin_poll();
    if (r & 1) gfx_redraw = 1;
    if (r & 2) skin_reinit();
    if (r & 4)
    {
      int k = skin_takekey();
      if (k) { rawkey = k; key = 0; }
    }
  }

  // macOS skin controls: Cmd+T theme, Cmd+= / Cmd+- size
  if (skin_active && metapressed && rawkey)
  {
    if (rawkey == SDLK_t)
    {
      if (skin_cycle_theme()) gfx_redraw = 1;
      rawkey = 0; key = 0;
    }
    else if ((rawkey == SDLK_EQUALS) || (rawkey == SDLK_PLUS) || (rawkey == SDLK_KP_PLUS) ||
             (rawkey == SDLK_MINUS) || (rawkey == SDLK_KP_MINUS))
    {
      int d = ((rawkey == SDLK_MINUS) || (rawkey == SDLK_KP_MINUS)) ? -1 : 1;
      if (skin_zoom(d)) skin_reinit();
      rawkey = 0; key = 0;
    }
  }

  if (rawkey == SDLK_KP_ENTER)
  {
    key = KEY_ENTER;
    rawkey = SDLK_RETURN;
  }

  if (rawkey == SDLK_KP0) key = '0';
  if (rawkey == SDLK_KP1) key = '1';
  if (rawkey == SDLK_KP2) key = '2';
  if (rawkey == SDLK_KP3) key = '3';
  if (rawkey == SDLK_KP4) key = '4';
  if (rawkey == SDLK_KP5) key = '5';
  if (rawkey == SDLK_KP6) key = '6';
  if (rawkey == SDLK_KP7) key = '7';
  if (rawkey == SDLK_KP8) key = '8';
  if (rawkey == SDLK_KP9) key = '9';

  if (rawkey == SDLK_INSERT) 
    // some keyboard/systems provide a key code that gets interpreted as additional keystroke
    // in some cases (table editor). Observed with a Dell USB keyboard on macOS 11. 
    key = 0;

  if ((rawkey == SDLK_BACKSPACE && altpressed) ||
      (rawkey == SDLK_DELETE && shiftpressed))
    // macbook keyboard insert using alt/option+backspace or fn+shift+backspace
    rawkey = SDLK_INSERT;

  if (rawkey == SDLK_DELETE && key == SDLK_LEFTPAREN)
    // macbook keyboard delete using fn+backspace
  {
    rawkey = SDLK_DELETE;
    key = KEY_DEL;
  }
}

// Re-create the video surface after a size change (macOS skin)
static int skin_reinit(void)
{
  if (!skin_prepare(&fontwidth, &fontheight)) return 0;
  if (!gfx_init(skin_surfw, skin_surfh, 60, 0)) return 0;
  if (!skin_init(gfx_screen, scrcolumns, scrrows, chardata)) return 0;
  win_setmousemode(MOUSE_ALWAYS_VISIBLE);
  gfx_redraw = 1;
  return 1;
}
