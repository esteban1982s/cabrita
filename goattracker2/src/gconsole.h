#ifndef GCONSOLE_H
#define GCONSOLE_H

#define MAX_COLUMNS 100
#define MAX_ROWS 37

// Cabrita: projects of six voices (two SIDs) get a wider and taller grid. The editor keeps
// drawing in its 100 x 37 coordinates ("virtual"); the console moves the right column
// (order list, instrument, tables) 45 columns to the right and 3 rows down, below an order
// list of six rows, and makes room for channels 4-6. A column of SCR_RAW or more is a
// real position on the grid: x - SCR_RAW (and y as it is).
#define SCR_EXTRAX 45
#define SCR_EXTRAY 3
#define MAX_SCRCOLUMNS (MAX_COLUMNS + SCR_EXTRAX)
#define MAX_SCRROWS (MAX_ROWS + SCR_EXTRAY)
#define SCR_RAW 200
#define CHX(c) ((c) < 3 ? (c) * 15 : SCR_RAW + (c) * 15)   // first column of a pattern channel
// A column of the top row to the left of the chips (which start at column 50) that keeps its
// place next to them when the grid of six voices moves them to the right
extern void (*cabrita_tick)(void);   // Cabrita: called while the editor waits for keys
#define TOPX(col) (scrextrax ? SCR_RAW + scrextrax + (col) : (col))
extern int scrextrax, scrextray, scrcolumns, scrrows;
int scr_x(int x, int y);
int scr_y(int x, int y);
float scr_fx(float x, float y);
float scr_fy(float x, float y);
void scr_unmap(int rx, int ry, int *vx, int *vy);
void setscreenlayout(void);
#define HOLDDELAY 24
#define DOUBLECLICKDELAY 15

int initscreen(void);
void closescreen(void);
void clearscreen(void);
void fliptoscreen(void);
void printtext(int x, int y, int color, const char *text);
void printtextc(int y, int color, const char *text);
void printtextcp(int cp, int y, int color, const char *text);
void printblank(int x, int y, int length);
void printblankc(int x, int y, int color, int length);
void drawbox(int x, int y, int color, int sx, int sy);
void printbg(int x, int y, int color, int length);
void getkey(void);

#ifndef GCONSOLE_C
extern int key, rawkey, shiftpressed, ctrlpressed, altpressed, metapressed, shiftonlypressed,cursorflashdelay;
extern int mouseb, prevmouseb;
extern int mouseheld;
extern int mousex, mousey;
extern unsigned bigwindow;
#endif

#endif
