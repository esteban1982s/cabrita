// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
// gskin.m - modern renderer for the GoatTracker text grid (macOS only).
//
// The editor keeps writing characters and color nibbles into scrbuffer exactly as
// before; this module only changes how each cell is painted:
//  - real Retina resolution (sdl12-compat high-DPI + window scaling)
//  - the system monospaced font (SF Mono / Menlo) rendered with Core Text
//  - themes, rounded panels behind the editor sections, and per-field colors
//    in the pattern editor (row number, note, instrument, command)
//
// Cmd+T cycles themes, Cmd+= / Cmd+- change the size. Settings: ~/.goattrk/skin.cfg

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <CoreAudio/CoreAudio.h>
#include <dlfcn.h>
#import <objc/runtime.h>
#include <mach-o/dyld.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "SDL.h"
#include "gskin.h"
#include "gcabrita.h"
#include "gfile.h"

int skin_active = 0;
static void hooksdl3(void);
extern int skin_inhelp;
static float wheel_acc = 0;   // mouse wheel / trackpad, lines to scroll
static void painttoolbar(CGContextRef ctx, int H);
static int tb_dirty = 1;
static int skin_lastpaintmain = -1;
static void filltempos(void);
static NSString *num(double v, int dec);
extern char songfilename[];
void skin_importmidi(void);
static int verifpoll(void);
static void verifcli(int argc, char **argv);
@class GVerifTarget;
static void showimport(NSString *path);
static int imp_generate(NSString *out, NSString **error);
static NSWindow *impwin;
static NSWindow *verifwin;
@class GImpTrack;
static NSMutableArray<GImpTrack *> *imp_tracks;
static int es(void);   // 1 = Spanish (Rioplatense), 0 = English; follows the system language
int skin_mainscreen = 0;
int skin_surfw = 0, skin_surfh = 0, skin_offx = 0, skin_offy = 0;


// ------------------------------------------------------------------ themes

typedef struct { unsigned char r, g, b; } RGB;
#define C(hex) { ((hex) >> 16) & 0xff, ((hex) >> 8) & 0xff, (hex) & 0xff }

typedef struct
{
  const char *name;
  RGB bg, panel, bar, text, title, dim, rownum, rownumbeat, note, instr, cmd, rest,
      editband, playband, mark, cursor, cursor2, accent, muted, playing;
  int classic;      // 1: original GoatTracker coloring (by row state, not by field)
} THEME;

static const THEME themes[] =
{
  { "Noche",
    C(0x0b0e19), C(0x151a2c), C(0x1a1e33), C(0xd9dce6), C(0xffffff), C(0x8b90a8),
    C(0x4c5270), C(0x8b90a8), C(0xffffff), C(0x5dcaa5), C(0xf0997b), C(0x3a4060),
    C(0x3c3489), C(0x0f4e46), C(0x2b3460), C(0x7f77dd), C(0x5dcaa5), C(0xafa9ec),
    C(0x4c5270), C(0x9fe1cb) },
  { "Estudio",
    C(0x121212), C(0x1e1e1e), C(0x262626), C(0xe8e8e8), C(0xffffff), C(0x8a8a8a),
    C(0x555555), C(0x8a8a8a), C(0xf2f2f2), C(0xef9f27), C(0x85b7eb), C(0x3d3d3d),
    C(0x5a3a10), C(0x0c447c), C(0x2d3b4d), C(0xef9f27), C(0x85b7eb), C(0xfac775),
    C(0x555555), C(0xb5d4f4) },
  { "C64 renovado",
    C(0x1d1948), C(0x2e2870), C(0x3c3489), C(0xcecbf6), C(0xffffff), C(0xafa9ec),
    C(0x7f77dd), C(0xafa9ec), C(0xffffff), C(0x85b7eb), C(0x97c459), C(0x534ab7),
    C(0x534ab7), C(0x27500a), C(0x3c3489), C(0x85b7eb), C(0x97c459), C(0xeeedfe),
    C(0x7f77dd), C(0xc0dd97) },
  { "Claro",
    C(0xf4f2ec), C(0xffffff), C(0xe6e3da), C(0x2c2c2c), C(0x000000), C(0x5e5e5e),
    C(0xb3b3b3), C(0x5e5e5e), C(0x1a1a1a), C(0x0f6e56), C(0x993c1d), C(0xd1d1d1),
    C(0xcecbf6), C(0x9fe1cb), C(0xb5d4f4), C(0x534ab7), C(0x1d9e75), C(0x3c3489),
    C(0xb3b3b3), C(0x085041) },
  { "Clásico",
    C(0x000000), C(0x0c0c14), C(0x3030aa), C(0x959595), C(0xffffff), C(0x959595),
    C(0x959595), C(0xcacaca), C(0x959595), C(0x959595), C(0xcacaca), C(0x959595),
    C(0x000000), C(0x000000), C(0x3030aa), C(0x3cca3c), C(0xcacaca), C(0xa1ffa1),
    C(0x656565), C(0xff6d6d), 1 },
};
#define NTHEMES ((int)(sizeof themes / sizeof themes[0]))

static const float zooms[] = { 1.0f, 1.15f, 1.3f, 1.5f, 1.75f };
#define NZOOMS ((int)(sizeof zooms / sizeof zooms[0]))

static int theme = 0;
static int zoom = 1;

static RGB warncolor(void)
{
  // Noche, Estudio, C64 renovado, Claro, Clásico (red is "playing" there: orange)
  static const unsigned w[] = { 0xff6b6b, 0xff6b6b, 0xff8a8a, 0xc62828, 0xffa040 };
  unsigned v = w[(theme >= 0 && theme < (int)(sizeof w / sizeof w[0])) ? theme : 0];
  RGB c = C(v);
  return c;
}

// GoatTracker color indices (gdisplay.h)
#define G_MUTE 3
#define G_COMMAND 7
#define G_NORMAL 8
#define G_EDIT 10
#define G_PLAYING 12
#define G_TITLE 15
#define G_WARN 2       // Cabrita: a problem found by Verify Project
#define G_WARNBG 11    // Cabrita: background of a row with a problem

// Cabrita: warning color per theme (late attacks in the grid, filter rows that wrap)
static RGB warncolor(void);

// ------------------------------------------------------------------ state

static int scale = 2;                 // backing pixels per point
static int cw = 18, chh = 32;         // cell size in pixels
static int cols = 100, rows = 37;
static CGFloat glyphsize = 14;     // font size of the grid (the toolbar uses the same)
static CGFloat glyphbase = 4;      // baseline of the glyphs in a cell, from the bottom
// Air between blocks: the editor still thinks in its 100 x 37 grid, but on the main screen
// the renderer inserts gaps (between the channels, under the status row, above the bottom
// bar); the mouse uses the same mapping backwards.
static int gapx = 0, gapy1 = 0, gapy2 = 0, tb_h = 0;
static int boxgaps(float x);
// Cabrita: six voices widen the grid (gconsole.h): the right column moves EX columns to the
// right and EY rows down; channels 4-6 sit at columns 45-89 with gaps like the first three
extern int scrextrax, scrextray, scrcolumns, scrrows;
extern float scr_fx(float x, float y);
extern float scr_fy(float x, float y);
#define EX scrextrax
#define EY scrextray
#define NCHN (scrextrax ? 6 : 3)
#define SIDEX (47.5f + EX)
static int maingaps(void) { return NCHN - 1; }
static float gapbefore(float x, float y)
{
  if (!skin_mainscreen) return gapx + ((y >= 0.5f) ? boxgaps(x) * gapx : 0);   // other screens: air between side-by-side boxes (not in the status row)
  if (y < 1)
  {
    // status row: the chips after the title, with one empty column between chips
    static const float chipstart[] = { 53, 56, 59, 64, 69, 77, 82, 86, 89 };
    // Cabrita: before the chips, the general mute (M, column 43) and solo (S, column 46)
    // buttons, with the same air between them as the chips have
    if (x < 42.5f + EX) return 0;
    if (x < 45.5f + EX) return (maingaps() - 2) * gapx;
    if (x < 49.5f + EX) return (maingaps() - 1) * gapx;
    int n = 0;
    for (int i = 0; i < 9; i++) if (x >= chipstart[i] + EX - 0.5f) n++;   // the chip background starts half a column before its text
    return (maingaps() + n) * gapx;
  }
  if (y >= 35 + EY) return (x >= 19.5f) ? 2 * gapx : 0;     // bottom bar: middle and right
  {
    // between the channels (three, or six), and all of them before the right column
    int n = 0;
    for (int c = 1; c < NCHN; c++) if (x >= 1 + 15 * c) n++;
    return n * gapx;
  }
}
static float colpx(float x, float y) { return skin_offx + x * cw + gapbefore(x, y); }
// Rows: the left side (channels) and the right side (order list, instrument, tables) get
// air under their panel titles (rows 2; 2, 7 and 14); the left side gets the same amount at
// its foot so both columns end at the same height.
// Panels declared by the current screen (cells; kind: 0 panel, 1 full-width bar, 2 panel with title strip)
typedef struct { float x0, y0, x1, y1; int kind; } PANEL;
#define MAXPANELS 64
static PANEL cur[MAXPANELS], drawn[MAXPANELS];
static unsigned char beatrow[6][40];      // pattern rows on the beat, per channel (bands)
static int ncur = 0, ndrawn = -1;
// other screens: a gap column before every box that starts in the middle of the screen
// (boxes side by side, like the two columns of the help, never touch)
static int boxgaps(float x)
{
  int b[16], nb = 0, n = 0;
  for (int i = 0; i < ncur && nb < 16; i++)
  {
    if (cur[i].kind != 0 && cur[i].kind != 2) continue;
    int c = (int)ceilf(cur[i].x0);
    if (c < 2) continue;
    int dup = 0;
    for (int k = 0; k < nb; k++) if (b[k] == c) dup = 1;
    if (!dup) b[nb++] = c;
  }
  for (int k = 0; k < nb; k++) if (x >= b[k]) n++;
  return n;
}
static int gapt = 0, gapn = 0;   // air under panel titles: main screen, other screens
static int gaps0 = 0, gaps1 = 0;   // air above and below the status row (row 0)
static int sideof(float x) { return x >= SIDEX; }
static float rowpxs(float y, int right)
{
  float o = skin_offy + gaps0 + y * chh + ((y >= 1) ? gapy1 + gaps1 : 0);
  if (y >= 35 + EY) return o + gapy2 + 3 * gapt;
  if (y >= 3) o += gapt;
  if (right) { if (y >= 8 + EY) o += gapt; if (y >= 15 + EY) o += gapt; }
  else if (y >= 34 + EY) o += 2 * gapt;
  return o;
}
// Any screen: the main screen uses its fixed layout; the others (help, export, messages)
// get the same treatment from their own boxes: the status row in its band, and air under
// the title of every box, counted per column (only the boxes above that cover column x).
static float rowpxx(float x, float y)
{
  if (skin_mainscreen) return rowpxs(y, sideof(x));
  // the status row stays where it is; one empty row separates it from the content
  // (anything below the middle of the status row belongs to the content: a box whose title is
  // on row 1 starts at row 0.7 and must keep its top edge and rounded corners)
  float o = skin_offy + y * chh + ((y >= 0.5f) ? chh : 0);
  if (y < 0.5f || skin_inhelp) return o;       // the help has real empty rows under its titles
  for (int i = 0; i < ncur; i++)
  {
    PANEL *p = &cur[i];
    if (p->kind != 2 || x < p->x0 || x > p->x1) continue;
    if (y >= floorf(p->y0 + 0.5f) + 1) o += gapn;
  }
  return o;
}
static float rowpx(float y) { return rowpxx(0, y); }
static float rowmin(int y, float *maxv)
{
  float mn = 1e9, mx = -1e9;
  for (int x = 0; x <= cols; x += 4) { float v = rowpxx(x + 0.5f, y); if (v < mn) mn = v; if (v > mx) mx = v; }
  if (skin_mainscreen) { float a = rowpxs(y, 0), b = rowpxs(y, 1); mn = a < b ? a : b; mx = a > b ? a : b; }
  if (maxv) *maxv = mx;
  return mn;
}
int skin_rowpx(int y) { return (int)rowmin(y, NULL); }
int skin_rowh(int y) { float mx; float mn = rowmin(y, &mx); return (int)(mx - mn) + chh; }
void skin_cellat(int px, int py, int *cx, int *cy)
{
  int y = 0, x = 0;
  if (skin_mainscreen)
  {
    int side = px >= colpx(SIDEX, 3);
    for (int r = rows - 1; r >= 0; r--) if (py >= rowpxs(r, side)) { y = r; break; }
    for (int c = cols - 1; c >= 0; c--) if (px >= colpx(c, y)) { x = c; break; }
  }
  else
  {
    for (int c = cols - 1; c >= 0; c--) if (px >= colpx(c, 5)) { x = c; break; }
    for (int r = rows - 1; r >= 0; r--) if (py >= rowpxx(x + 0.5f, r)) { y = r; break; }
  }
  *cx = x; *cy = y;
}
static unsigned char *atlas = NULL;   // 256 glyph coverage maps, cw*chh each
static Uint32 *layer = NULL;          // background: window color, bars and the screen's panels

static int layerw = 0, layerh = 0;
static const unsigned char *chargendata = NULL;
static SDL_PixelFormat fmt;

// ------------------------------------------------------------------ settings

static NSString *cfgpath(void)
{
  return [NSHomeDirectory() stringByAppendingPathComponent:@".goattrk/skin.cfg"];
}

static void loadcfg(void)
{
  NSString *s = [NSString stringWithContentsOfFile:cfgpath() encoding:NSUTF8StringEncoding error:nil];
  // For testing: CABRITA_TEMA=n shows theme n without touching the saved settings
  const char *tt = getenv("CABRITA_TEMA");
  if (tt && *tt) { int v = atoi(tt); if (v >= 0 && v < NTHEMES) theme = v; return; }
  if (!s) return;
  for (NSString *line in [s componentsSeparatedByString:@"\n"])
  {
    NSArray *kv = [line componentsSeparatedByString:@"="];
    if ([kv count] != 2) continue;
    int v = [kv[1] intValue];
    if ([kv[0] isEqualToString:@"theme"] && v >= 0 && v < NTHEMES) theme = v;
    if ([kv[0] isEqualToString:@"zoom"] && v >= 0 && v < NZOOMS) zoom = v;
  }
}

static void savecfg(void)
{
  NSString *dir = [cfgpath() stringByDeletingLastPathComponent];
  [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
  NSString *s = [NSString stringWithFormat:@"theme=%d\nzoom=%d\n", theme, zoom];
  [s writeToFile:cfgpath() atomically:YES encoding:NSUTF8StringEncoding error:nil];
}

// ------------------------------------------------------------------ setup

int skin_prepare(int *cellw, int *cellh)
{
  @autoreleasepool
  {
    const char *off = getenv("GOATTRK_CLASSIC");
    if (off && *off && *off != '0') { skin_active = 0; return 0; }

    loadcfg();
    {
      extern char *patchname;
      patchname = es() ? "basado en GoatTracker 2.76" : "based on GoatTracker 2.76";
    }
    CGFloat bs = [[NSScreen mainScreen] backingScaleFactor];
    scale = (bs >= 1.5) ? 2 : 1;
    cw = (int)lroundf(9.0f * zooms[zoom] * scale);
    chh = (int)lroundf(18.0f * zooms[zoom] * scale);    // a bit of leading between rows

    // Draw at full pixel resolution and let sdl12-compat show the window at
    // 1/scale of that size on a high-DPI screen: 1 surface pixel = 1 screen pixel.
    setenv("SDL12COMPAT_HIGHDPI", "1", 1);
    if (scale == 2) setenv("SDL12COMPAT_WINDOW_SCALING", "0.5", 1);
    else unsetenv("SDL12COMPAT_WINDOW_SCALING");

    // Margin so the rounded corners of the macOS window do not bite into the text.
    // Surface width must be a multiple of 16 (bme_gfx rounds it down).
    skin_offx = (int)lroundf(cw * 0.9f);
    gapx = cw;
    // A strict reticle: every text cell sits on the same grid of rows and columns; the air
    // between blocks is made of whole empty rows and columns. Only backgrounds (bands,
    // boxes, buttons) are drawn at in-between positions.
    gapy1 = gapy2 = gaps0 = gaps1 = 0;
    gapt = chh;                                             // one empty row under each panel title
    gapn = chh;                                             // the same on the other screens
    tb_h = 2 * chh;                                         // toolbar text on row -2, row -1 empty
    int m = (int)lroundf(chh * 0.35f);
    m = (int)lroundf(chh * 0.5f);
    skin_offy = m + tb_h;                                   // row 0 (the status row)
    cols = scrcolumns; rows = scrrows;                      // Cabrita: wider and taller with six voices
    skin_surfw = ((cols * cw + (maingaps() + 1) * cw + 2 * skin_offx) + 15) & ~15;   // the gap columns + one inner margin column
    skin_surfh = rows * chh + skin_offy + m + 3 * gapt;

    *cellw = cw;
    *cellh = chh;
    skin_active = 1;
    return 1;
  }
}

static CTFontRef makefont(CGFloat size)
{
  CTFontRef f = CTFontCreateWithName(CFSTR("SFMono-Regular"), size, NULL);
  if (f)
  {
    CFStringRef n = CTFontCopyPostScriptName(f);
    BOOL ok = n && CFStringHasPrefix(n, CFSTR("SFMono"));
    if (n) CFRelease(n);
    if (ok) return f;
    CFRelease(f);
  }
  return CTFontCreateWithName(CFSTR("Menlo-Regular"), size, NULL);
}

static CGFloat advanceof(CTFontRef f)
{
  UniChar u = 'M'; CGGlyph g; CGSize adv;
  CTFontGetGlyphsForCharacters(f, &u, &g, 1);
  CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &g, &adv, 1);
  return adv.width;
}

static void buildatlas(void)
{
  free(atlas);
  atlas = calloc(256, cw * chh);

  CTFontRef probe = makefont(100);
  CGFloat adv100 = advanceof(probe);
  CGFloat hgt100 = CTFontGetAscent(probe) + CTFontGetDescent(probe);
  CFRelease(probe);
  CGFloat size = (cw * 0.92) / (adv100 / 100.0);
  CGFloat bysize = (chh * 0.98) / (hgt100 / 100.0);
  if (bysize < size) size = bysize;
  CTFontRef font = makefont(size);
  glyphsize = size;
  CGFloat asc = CTFontGetAscent(font), desc = CTFontGetDescent(font);
  CGFloat adv = advanceof(font);
  CGFloat baseline = floor((chh - (asc + desc)) / 2.0 + desc);
  glyphbase = baseline;

  CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
  for (int c = 0; c < 256; c++)
  {
    unsigned char *dst = atlas + c * cw * chh;
    if (c == 32) continue;
    if (c >= 0x84 && c <= 0x8c)
    {
      // meter segments: 0x84 empty ... 0x8c full (eighths of a cell, left to right). The rest
      // of the cell is the faint track, so a meter is made of characters only: anything
      // printed over it (a question in the bottom bar) replaces it completely.
      int k = c - 0x84;
      int h = (int)lround(chh * 0.30), y0 = (chh - h) / 2, w = (int)lround(cw * k / 8.0);
      for (int y = y0; y < y0 + h; y++)
        for (int x = 0; x < cw; x++) dst[y * cw + x] = (x < w) ? 255 : 56;
    }
    else if (c >= 0x80 && c <= 0x83)
    {
      // transport icons, drawn as vectors: 0x80 play, 0x81 stop, 0x82 from start, 0x83 pattern
      CGContextRef ctx = CGBitmapContextCreate(NULL, cw, chh, 8, cw, gray, (CGBitmapInfo)kCGImageAlphaNone);
      CGContextSetGrayFillColor(ctx, 0, 1);
      CGContextFillRect(ctx, CGRectMake(0, 0, cw, chh));
      CGContextSetGrayFillColor(ctx, 1, 1);
      CGContextSetGrayStrokeColor(ctx, 1, 1);
      CGContextSetAllowsAntialiasing(ctx, true);
      CGFloat s = MIN(cw * 1.0, chh * 0.56), cx = cw / 2.0, cy = chh / 2.0;
      CGFloat x0 = cx - s / 2, y0 = cy - s / 2;
      if (c == 0x81) CGContextFillRect(ctx, CGRectMake(x0 + s * 0.08, y0 + s * 0.08, s * 0.84, s * 0.84));
      else
      {
        CGFloat tx0 = x0 + (c == 0x82 ? s * 0.3 : s * 0.1), tx1 = x0 + s * (c == 0x83 ? 0.78 : 0.95);
        if (c == 0x83) { tx0 = x0 + s * 0.28; }
        CGContextMoveToPoint(ctx, tx0, y0); CGContextAddLineToPoint(ctx, tx1, cy); CGContextAddLineToPoint(ctx, tx0, y0 + s);
        CGContextClosePath(ctx); CGContextFillPath(ctx);
        if (c == 0x82) CGContextFillRect(ctx, CGRectMake(x0 + s * 0.02, y0, s * 0.16, s));
        if (c == 0x83)
        {
          // a loop bracket around the triangle
          CGFloat lw = MAX(1.0, s * 0.11);
          CGContextSetLineWidth(ctx, lw);
          CGContextStrokeRect(ctx, CGRectMake(x0 + lw / 2, y0 - s * 0.12 + lw / 2, s - lw, s * 1.24 - lw));
        }
      }
      unsigned char *src = CGBitmapContextGetData(ctx);
      size_t bpr = CGBitmapContextGetBytesPerRow(ctx);
      for (int y = 0; y < chh; y++) memcpy(dst + y * cw, src + y * bpr, cw);
      CGContextRelease(ctx);
    }
    else if ((c > 32 && c < 127) || c >= 161)          // ASCII and Latin-1 (translated texts)
    {
      CGContextRef ctx = CGBitmapContextCreate(NULL, cw, chh, 8, cw, gray, (CGBitmapInfo)kCGImageAlphaNone);
      CGContextSetGrayFillColor(ctx, 0, 1);
      CGContextFillRect(ctx, CGRectMake(0, 0, cw, chh));
      CGContextSetGrayFillColor(ctx, 1, 1);
      CGContextSetShouldSmoothFonts(ctx, false);
      CGContextSetAllowsAntialiasing(ctx, true);
      UniChar u = (UniChar)c; CGGlyph g;
      if (CTFontGetGlyphsForCharacters(font, &u, &g, 1))
      {
        CGPoint p = CGPointMake(floor((cw - adv) / 2.0), baseline);
        CTFontDrawGlyphs(font, &g, &p, 1, ctx);
      }
      unsigned char *src = CGBitmapContextGetData(ctx);
      size_t bpr = CGBitmapContextGetBytesPerRow(ctx);
      for (int y = 0; y < chh; y++) memcpy(dst + y * cw, src + y * bpr, cw);  // row 0 = top
      CGContextRelease(ctx);
    }
    else if (chargendata)
    {
      // non-ASCII symbols: the original 8x14 bitmap font, scaled
      const unsigned char *g = chargendata + c * 16 + 1;
      for (int y = 0; y < chh; y++)
      {
        int sy = y * 14 / chh;
        for (int x = 0; x < cw; x++)
        {
          int sx = x * 8 / cw;
          dst[y * cw + x] = (g[sy] & (0x80 >> sx)) ? 255 : 0;
        }
      }
    }
  }
  CGColorSpaceRelease(gray);
  CFRelease(font);
}

static Uint32 maprgb(RGB c) { return SDL_MapRGB(&fmt, c.r, c.g, c.b); }

static int paint_y0 = 0, paint_y1 = 1 << 30;   // rows of the layer to convert (top-left pixels)
static void paintlayer(void)
{
  const THEME *t = &themes[theme];
  int W = layerw, H = layerh;
  CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
  CGContextRef ctx = CGBitmapContextCreate(NULL, W, H, 8, W * 4, rgb,
                                           kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
  #define FILL(c) CGContextSetRGBFillColor(ctx, (c).r / 255.0, (c).g / 255.0, (c).b / 255.0, 1)
  FILL(t->bg);
  CGContextFillRect(ctx, CGRectMake(0, 0, W, H));

  // rectangles in cell units (x0, y0, x1, y1), y from the top
  // (a box scrolled above the top still belongs to the content area, not to the status row)
  #define PROW(y) ((!skin_mainscreen && (y) < 0.5f) ? 1.0f : (y))
  #define CELLRECT(x0, y0, x1, y1) CGRectMake(colpx((x0), PROW(y0)), H - rowpxx(((x0) + (x1)) / 2, (y1)), colpx((x1), PROW(y0)) - colpx((x0), PROW(y0)), \
                                              rowpxx(((x0) + (x1)) / 2, (y1)) - rowpxx(((x0) + (x1)) / 2, (y0)))
  FILL(t->bar);
  {
    float bandend = rowpx(0) + chh * 1.4f;                 // the status row centered in its band
    CGContextFillRect(ctx, CGRectMake(0, H - bandend, W, bandend));   // toolbar and status row, always
  }
  painttoolbar(ctx, H);

  float rad = 0.45f * chh;
  #define MIX(P, Q, K) ((RGB){ (unsigned char)((P).r * (1 - (K)) + (Q).r * (K)), \
                               (unsigned char)((P).g * (1 - (K)) + (Q).g * (K)), \
                               (unsigned char)((P).b * (1 - (K)) + (Q).b * (K)) })
  #define STROKE(c) CGContextSetRGBStrokeColor(ctx, (c).r / 255.0, (c).g / 255.0, (c).b / 255.0, 1)
  CGFloat hair = (scale == 2) ? 1.0 : 1.0;     // one backing pixel: a hairline, as in macOS
  // other screens (help, export) scroll: their boxes never cover the toolbar and status row
  CGContextSaveGState(ctx);
  if (!skin_mainscreen) CGContextClipToRect(ctx, CGRectMake(0, 0, W, H - (rowpx(0) + chh * 1.4f)));
  for (int i = 0; i < ncur; i++)
  {
    PANEL *p = &cur[i];
    if (p->kind == 8 || p->kind == 9)
    {
      // 8: the cursor row across the three channels; 9: the track of a channel meter
      CGRect r = CELLRECT(p->x0, p->y0, p->x1, p->y1);
      CGFloat cr = (p->kind == 9) ? r.size.height / 2 : 0.22 * chh;
      RGB f = (p->kind == 8) ? MIX(t->panel, t->accent, 0.16f) : MIX(t->bar, t->text, 0.10f);
      CGPathRef cp = CGPathCreateWithRoundedRect(r, cr, cr, NULL);
      FILL(f); CGContextAddPath(ctx, cp); CGContextFillPath(ctx);
      CGPathRelease(cp);
      continue;
    }
    if (p->kind == 5 || p->kind == 6)
    {
      // status chip in the top bar: 5 = on (tinted with the accent), 6 = neutral
      CGRect r = CGRectInset(CELLRECT(p->x0, p->y0, p->x1, p->y1), -0.6 * cw, 0);   // room around the letters
      CGFloat cr = r.size.height / 2;
      RGB f = (p->kind == 5) ? MIX(t->bar, t->accent, 0.30f) : MIX(t->bar, t->text, 0.11f);
      CGPathRef cp = CGPathCreateWithRoundedRect(r, cr, cr, NULL);
      FILL(f); CGContextAddPath(ctx, cp); CGContextFillPath(ctx);
      CGPathRelease(cp);
      continue;
    }
    if (p->kind == 1)
    {
      // full-width bar; touching the bottom row it runs to the window edge
      CGRect r = CELLRECT(0, p->y0, cols, p->y1);
      r.origin.x = 0; r.size.width = W;
      if (p->y1 >= rows) { r.size.height += r.origin.y; r.origin.y = 0; }
      FILL(t->bar); CGContextFillRect(ctx, r);
      continue;
    }
    CGRect r = CELLRECT(p->x0, p->y0, p->x1, p->y1);
    if (p->kind == 3 || p->kind == 4 || p->kind == 7)
    {
      // transport button: 3 normal, 7 under the mouse, 4 lit (what is playing)
      float k = (p->kind == 4) ? 0.45f : (p->kind == 7) ? 0.26f : 0.12f, br = 0.5f * chh;
      RGB b = MIX(t->panel, t->accent, k);
      CGPathRef bp = CGPathCreateWithRoundedRect(CGRectInset(r, hair / 2, hair / 2), br, br, NULL);
      FILL(b); CGContextAddPath(ctx, bp); CGContextFillPath(ctx);
      RGB edge = MIX(b, t->text, (p->kind == 4) ? 0.22f : 0.10f);
      STROKE(edge); CGContextSetLineWidth(ctx, hair); CGContextAddPath(ctx, bp); CGContextStrokePath(ctx);
      CGPathRelease(bp);
      continue;
    }
    CGPathRef path = CGPathCreateWithRoundedRect(r, rad, rad, NULL);
    FILL(t->panel); CGContextAddPath(ctx, path); CGContextFillPath(ctx);
    if (p->kind == 2)
    {
      // title strip: the panel's first row, in the bar color, clipped to the rounded panel
      CGContextSaveGState(ctx);
      CGContextAddPath(ctx, path); CGContextClip(ctx);
      RGB strip = { (unsigned char)(t->panel.r * 0.78 + t->accent.r * 0.22),
                    (unsigned char)(t->panel.g * 0.78 + t->accent.g * 0.22),
                    (unsigned char)(t->panel.b * 0.78 + t->accent.b * 0.22) };
      FILL(strip);
      // the title row centered in its strip (as much space below as above), then air
      float titlerow = floorf(p->y0 + 0.5f);          // the text row of the title
      float xc = (p->x0 + p->x1) / 2;
      float top = rowpxx(xc, p->y0), tr = rowpxx(xc, titlerow);
      float air = rowpxx(xc, titlerow + 1) - (tr + chh);          // space between the title and the content
      float pad = tr - top;                                         // space above the title
      if (pad > air - chh * 0.2f) pad = air - chh * 0.2f;           // always leave air before the content
      if (pad < 0) pad = 0;
      float bot = tr + chh + pad;
      CGRect sr = CGRectMake(r.origin.x, H - bot, r.size.width, bot - top);
      CGContextFillRect(ctx, sr);
      // a hairline under the title strip
      RGB sep = MIX(t->panel, t->text, 0.10f);
      FILL(sep);
      CGContextFillRect(ctx, CGRectMake(r.origin.x, H - bot, r.size.width, hair));
      CGContextRestoreGState(ctx);
    }
    // hairline edge, like macOS panels
    {
      RGB edge = MIX(t->panel, t->text, 0.09f);
      CGPathRef ep = CGPathCreateWithRoundedRect(CGRectInset(r, hair / 2, hair / 2), rad, rad, NULL);
      STROKE(edge); CGContextSetLineWidth(ctx, hair); CGContextAddPath(ctx, ep); CGContextStrokePath(ctx);
      CGPathRelease(ep);
    }
    CGPathRelease(path);
  }
  CGContextRestoreGState(ctx);
  #undef CELLRECT
  #undef FILL
  #undef STROKE

  unsigned char *px = CGBitmapContextGetData(ctx);
  size_t bpr = CGBitmapContextGetBytesPerRow(ctx);
  int ya = paint_y0 < 0 ? 0 : paint_y0, yb = paint_y1 > H ? H : paint_y1;
  for (int y = ya; y < yb; y++)
  {
    const unsigned char *q = px + y * bpr;               // row 0 of the bitmap = top
    Uint32 *d = layer + y * W;
    for (int x = 0; x < W; x++, q += 4)
      d[x] = ((Uint32)q[0] >> fmt.Rloss << fmt.Rshift) | ((Uint32)q[1] >> fmt.Gloss << fmt.Gshift) |
             ((Uint32)q[2] >> fmt.Bloss << fmt.Bshift) | fmt.Amask;
  }
  CGContextRelease(ctx);
  CGColorSpaceRelease(rgb);
}

static void buildlayers(void)
{
  free(layer);
  layerw = skin_surfw; layerh = skin_surfh;
  layer = malloc(layerw * layerh * sizeof(Uint32));
  paintlayer();
  memcpy(drawn, cur, sizeof cur); ndrawn = ncur;
}

void skin_panels_clear(void) { ncur = 0; }

void skin_panel(float x0, float y0, float x1, float y1, int kind)
{
  if (ncur >= MAXPANELS) return;
  // Cabrita: from the editor's coordinates to the grid (six voices); bars span the grid
  float rx0 = scr_fx(x0, y0), ry0 = scr_fy(x0, y0), rx1 = scr_fx(x1, y0), ry1 = scr_fy(x0, y1);
  if (kind == 1 && x1 >= 99.5f && x1 < 199.5f) rx1 = cols;
  if (kind == 1 && x0 < 0.5f) rx0 = 0;
  x0 = rx0; y0 = ry0; x1 = rx1; y1 = ry1;
  PANEL p = { x0, y0, x1, y1, kind };
  cur[ncur++] = p;
}

// A box around a block of text: rows y0..y1 (inclusive), columns x0..x1 (inclusive).
void skin_box(int x0, int y0, int x1, int y1, int titled)
{
  // one empty column inside each side edge (the text never touches the border)
  skin_panel(x0 - 1.0f, y0 - 0.3f, x1 + 1.999f, y1 + 1.3f, titled ? 2 : 0);
}

int skin_commit(void)
{
  if (!skin_active || !layer) return 0;
  int same = (ncur == ndrawn && !memcmp(cur, drawn, ncur * sizeof(PANEL)));
  if (!tb_dirty && same) return 0;
  tb_dirty = 0;
  if (same && skin_lastpaintmain == skin_mainscreen)
  {
    // only the toolbar changed (a button lit or under the mouse): repaint just its band,
    // the grid below is untouched
    paint_y0 = 0; paint_y1 = skin_offy;
    paintlayer();
    paint_y0 = 0; paint_y1 = 1 << 30;
    return 2;
  }
  skin_lastpaintmain = skin_mainscreen;
  paintlayer();
  memcpy(drawn, cur, sizeof cur); ndrawn = ncur;
  return 1;
}

int skin_init(void *surface, int c, int r, const unsigned char *chargen)
{
  @autoreleasepool
  {
    SDL_Surface *s = (SDL_Surface *)surface;
    if (!skin_active || !s || s->format->BytesPerPixel != 4) { skin_active = 0; return 0; }
    fmt = *s->format;
    cols = c; rows = r; chargendata = chargen;
    hooksdl3();
    buildatlas();
    buildlayers();
    return 1;
  }
}

// ------------------------------------------------------------------ drawing

static RGB fgcolor(int x, int y, int fg, int ch, int *band)
{
  const THEME *t = &themes[theme];
  *band = 0;
  if (skin_mainscreen)
  {
    // pattern editor: three channels, 15 columns apart, rows 3..33 (title on row 2)
    if (x >= 2 && x < 47 + EX && (x - 2) % 15 < 13)
    {
      int k = (x - 2) % 15;
      if (y == 2) return (fg == G_NORMAL) ? t->dim : (fg == G_COMMAND) ? t->accent : t->title;   // mute/solo: off, on
      if (y >= 3 && y <= 33)
      {
        if (fg == G_WARN) return warncolor();
        if (fg == G_EDIT) *band = 1;
        if (fg == G_PLAYING) *band = 2;
        if (fg == G_MUTE) return t->muted;
        if (t->classic)
        {
          *band = 0;
          return (fg == G_EDIT) ? t->accent : (fg == G_PLAYING) ? t->playing :
                 (fg == G_COMMAND) ? t->cmd : t->text;
        }
        if (k <= 2) return (fg == G_COMMAND) ? t->rownumbeat : t->rownum;
        if (ch == '.') return t->rest;
        if (k >= 4 && k <= 6) return t->note;
        if (k >= 8 && k <= 9) return t->instr;
        if (k >= 10) return t->cmd;
        return t->text;
      }
    }
    if (y == 0)
    {
      if (fg == G_NORMAL) return t->dim;
      if (fg == G_COMMAND) return t->accent;
      return t->title;
    }
  }
  switch (fg)
  {
    case G_TITLE: return t->title;
    case G_NORMAL: return t->text;
    case G_COMMAND: return t->cmd;
    case G_EDIT: return t->accent;
    case G_PLAYING: return t->playing;
    case G_MUTE: return t->muted;
    case G_WARN: return warncolor();
    default: return t->text;
  }
}

void skin_drawcell(void *surface, int x, int y, unsigned v)
{
  SDL_Surface *s = (SDL_Surface *)surface;
  const THEME *t = &themes[theme];
  int ch = v & 0xff;
  int fg = (v >> 16) & 0xf;
  int bg = (v >> 20) & 0xf;
  int band;
  RGB f = fgcolor(x, y, fg, ch, &band);

  int usefill = 0;
  RGB fill = t->bg;
  if (skin_mainscreen && !t->classic && y >= 3 && y <= 33 && x >= 2 && x < 47 + EX && (x - 2) % 15 < 13 && beatrow[(x - 2) / 15][y])
  {
    // a soft band on every beat row (the pattern highlight step), across the channel
    fill = (RGB){ (unsigned char)(t->panel.r * 0.94 + t->text.r * 0.06),
                  (unsigned char)(t->panel.g * 0.94 + t->text.g * 0.06),
                  (unsigned char)(t->panel.b * 0.94 + t->text.b * 0.06) };
    usefill = 1;
  }
  if (band == 1) { fill = t->editband; usefill = 1; }
  if (band == 2) { fill = t->playband; usefill = 1; }
  if (bg == G_WARNBG)
  {
    // Cabrita: a row with a problem (filter table): a soft band of the warning color
    RGB w = warncolor(), p = t->panel;
    fill = (RGB){ (unsigned char)(p.r * 0.7 + w.r * 0.3), (unsigned char)(p.g * 0.7 + w.g * 0.3), (unsigned char)(p.b * 0.7 + w.b * 0.3) };
    usefill = 1;
  }
  else if (bg && !(y == 0 && bg == 1))
  {
    usefill = 1;
    fill = (bg == 2) ? t->cursor : (bg == 7) ? t->cursor2 : t->mark;
    if (bg == 2 || bg == 7) f = t->bg;                      // text on the cursor
  }

  const unsigned char *gl = atlas + ch * cw * chh;
  Uint32 fpix = SDL_MapRGB(&fmt, fill.r, fill.g, fill.b);
  int px0 = (int)colpx(x, y), py0 = (int)rowpxx(x + 0.5f, y);
  if (px0 < 0 || py0 < 0 || px0 + cw > s->w || py0 + chh > s->h) return;   // never wrap around the surface
  for (int yy = 0; yy < chh; yy++)
  {
    Uint32 *dst = (Uint32 *)((Uint8 *)s->pixels + (py0 + yy) * s->pitch) + px0;
    const Uint32 *src = layer + (py0 + yy) * layerw + px0;
    const unsigned char *a = gl + yy * cw;
    for (int xx = 0; xx < cw; xx++)
    {
      Uint32 b = usefill ? fpix : src[xx];
      unsigned al = a[xx];
      if (!al) { dst[xx] = b; continue; }
      Uint8 br, bgc, bb;
      SDL_GetRGB(b, &fmt, &br, &bgc, &bb);
      dst[xx] = SDL_MapRGB(&fmt,
                           (Uint8)((f.r * al + br * (255 - al)) / 255),
                           (Uint8)((f.g * al + bgc * (255 - al)) / 255),
                           (Uint8)((f.b * al + bb * (255 - al)) / 255));
    }
  }
}

// ------------------------------------------------------------------ controls

int skin_cycle_theme(void)
{
  if (!skin_active) return 0;
  theme = (theme + 1) % NTHEMES;
  savecfg();
  buildlayers();
  return 1;
}

int skin_zoom(int delta)
{
  if (!skin_active) return 0;
  int z = zoom + delta;
  if (z < 0 || z >= NZOOMS) return 0;
  zoom = z;
  savecfg();
  return 1;    // caller re-initializes the video mode (skin_prepare + skin_init)
}

const char *skin_themename(void) { return themes[theme].name; }

// ------------------------------------------------------------------ language

// Spanish (Rioplatense) or English, following the user's preferred system language.
static int lang_es = -1;
static int es(void)
{
  if (lang_es < 0)
  {
    NSString *l = [[NSLocale preferredLanguages] firstObject] ?: @"en";
    lang_es = [l hasPrefix:@"es"] ? 1 : 0;
  }
  return lang_es;
}
#define L(spanish, english) (es() ? (spanish) : (english))

static const char *themes_en[] = { "Night", "Studio", "C64 Reloaded", "Light", "Classic" };
static NSString *themetitle(int i)
{
  return [NSString stringWithUTF8String:(es() ? themes[i].name : themes_en[i])];
}

// ------------------------------------------------------------------ menu bar, About and Preferences

static volatile int pending = 0;      // 1 = redraw (theme), 2 = video re-init (size), 4 = key
static int pend_theme = -1, pend_zoom = -1;
static int pend_key = 0;
static int test_key = 0, test_wait = 30;
static char pend_open[1024];          // file to open (Finder, drop, Open Recent): pending bit 16
void (*skin_openhook)(const char *path) = NULL;
int (*skin_saveprojecthook)(int asname) = NULL;
static int pend_save = 0;             // Cabrita: 1 Save, 2 Save As (pending bit 64)

// Cabrita: unsaved changes, before quitting or opening another project
// in the tests there is no window: nobody would answer a dialog
static int nowindows(void)
{
  const char *v = getenv("SDL_VIDEODRIVER");
  return v && !strcmp(v, "dummy");
}

int skin_asksave(const char *name, int quitting)
{
  if (nowindows())
  {
    printf("pregunta: guardar los cambios de %s\n", name ? name : "(nuevo)");
    fflush(stdout);
    return getenv("CABRITA_PROBAR_NOGUARDAR") ? 1 : 2;       // for testing: don't save / cancel
  }
  @autoreleasepool
  {
    NSString *n = name ? [NSString stringWithUTF8String:name] : nil;
    if (name && !n) n = [NSString stringWithCString:name encoding:NSISOLatin1StringEncoding];
    NSAlert *a = [[NSAlert alloc] init];
    [a setMessageText:n ? [NSString stringWithFormat:L(@"¿Guardar los cambios de «%@»?", @"Save the changes to “%@”?"), n]
                        : L(@"¿Guardar el proyecto nuevo?", @"Save the new project?")];
    [a setInformativeText:quitting ? L(@"Si salís sin guardar, los cambios se pierden.", @"If you quit without saving, your changes are lost.")
                                   : L(@"Si abrís otro proyecto sin guardar, los cambios se pierden.", @"If you open another project without saving, your changes are lost.")];
    [a addButtonWithTitle:L(@"Guardar", @"Save")];
    NSButton *dont = [a addButtonWithTitle:L(@"No guardar", @"Don't Save")];
    [dont setKeyEquivalent:@"d"]; [dont setKeyEquivalentModifierMask:NSEventModifierFlagCommand];
    [a addButtonWithTitle:L(@"Cancelar", @"Cancel")];
    NSModalResponse r = [a runModal];
    if (r == NSAlertFirstButtonReturn) return 0;
    if (r == NSAlertSecondButtonReturn) return 1;
    return 2;
  }
}

// file names are UTF-8 (the texts of the editor, Latin-1)
static NSString *filetext(const char *s)
{
  if (!s) return @"";
  return [NSString stringWithUTF8String:s] ?: [NSString stringWithCString:s encoding:NSISOLatin1StringEncoding] ?: @"";
}

// a file name as the grid can show it: Latin-1, accents in one piece (the Finder gives letter + accent)
const char *skin_gridname(const char *name)
{
  static char in[MAX_FILENAME], out[MAX_FILENAME];
  if (!strcmp(name, in)) return out;                         // not converted again on every frame
  @autoreleasepool
  {
    NSData *d = [[filetext(name) precomposedStringWithCanonicalMapping]
                  dataUsingEncoding:NSISOLatin1StringEncoding allowLossyConversion:YES];
    snprintf(out, sizeof out, "%.*s", (int)[d length], [d length] ? (const char *)[d bytes] : "");
    snprintf(in, sizeof in, "%s", name);
  }
  return out;
}

int skin_askrecover(const char *name, long when)
{
  @autoreleasepool
  {
    const char *p = getenv("CABRITA_PROBAR_RECUPERAR");      // for testing: the answer
    if (nowindows() || p)
    {
      printf("copia de recuperacion: «%s»\n", name);
      fflush(stdout);
      return !p ? 1 : !strcmp(p, "recuperar") ? 0 : !strcmp(p, "descartar") ? 2 : 1;
    }
    NSDateFormatter *df = [[NSDateFormatter alloc] init];
    [df setLocale:[NSLocale localeWithLocaleIdentifier:es() ? @"es_AR" : @"en_US"]];
    [df setDateFormat:es() ? @"EEEE d 'de' MMMM, HH:mm" : @"EEEE, MMMM d, HH:mm"];
    NSString *d = [df stringFromDate:[NSDate dateWithTimeIntervalSince1970:when]];
    NSAlert *a = [[NSAlert alloc] init];
    [a setMessageText:*name ? [NSString stringWithFormat:L(@"Hay cambios sin guardar de «%@»", @"There are unsaved changes to “%@”"), filetext(name)]
                            : L(@"Hay un proyecto nuevo sin guardar", @"There is an unsaved new project")];
    [a setInformativeText:[NSString stringWithFormat:L(@"Cabrita se cerró antes de que los guardaras. La copia es del %@. Si la recuperás, el archivo original no cambia hasta que guardes.",
                                                       @"Cabrita closed before you saved them. The copy is from %@. If you recover it, the original file does not change until you save."), d]];
    [a addButtonWithTitle:L(@"Recuperar", @"Recover")];
    [a addButtonWithTitle:L(@"Ahora no", @"Not Now")];
    [a addButtonWithTitle:L(@"Descartar", @"Discard")];
    NSModalResponse r = [a runModal];
    if (r == NSAlertFirstButtonReturn) return 0;
    if (r == NSAlertThirdButtonReturn) return 2;
    return 1;
  }
}

void skin_alert(const char *title, const char *detail)
{
  @autoreleasepool
  {
    NSString *t = [NSString stringWithCString:title encoding:NSISOLatin1StringEncoding];
    NSString *d = filetext(detail);
    if (nowindows())
    {
      printf("aviso: %s: %s\n", [t UTF8String], [d UTF8String]);
      fflush(stdout);
      return;
    }
    NSAlert *a = [[NSAlert alloc] init];
    [a setMessageText:t ?: @""]; [a setInformativeText:d ?: @""];
    [a runModal];
  }
}
static NSMenu *recentmenu = nil;   // CABRITA_ABRIR: key sent after a few frames
static NSWindow *prefswin = nil, *aboutwin = nil, *songwin = nil;
static SONGSETTINGS pend_song;
static NSPopUpButton *popClock = nil, *popChip = nil, *popSpeed = nil, *popVoices = nil;
static int pend_voices = 0;          // Cabrita: 3 or 6 voices asked in Project Settings (pending bit 32)
extern int numchannels;
extern int setnumchannels(int n);
extern int extravoiceshavedata(void);
static NSTextField *fldA4 = nil, *fldHR = nil, *fldBPM = nil, *lblNow = nil;
static NSPopUpButton *popRPB = nil, *popTempo = nil;
static NSButton *chkFree = nil;
static int pend_tempo = 0, tempo_fail = 0;
int (*skin_tempohook)(int a, int b) = NULL;
static NSPopUpButton *popTheme = nil, *popSize = nil;
static NSView *swatches = nil;

static NSString *zoomtitle(int z) { return [NSString stringWithFormat:@"%d %%", (int)lroundf(zooms[z] * 100)]; }
static NSColor *ncol(RGB c) { return [NSColor colorWithSRGBRed:c.r / 255.0 green:c.g / 255.0 blue:c.b / 255.0 alpha:1]; }
static BOOL lighttheme(void) { const THEME *t = &themes[theme]; return (t->bg.r + t->bg.g + t->bg.b) > 3 * 160; }

static NSFont *rounded(CGFloat size, NSFontWeight w)
{
  NSFont *f = [NSFont systemFontOfSize:size weight:w];
  NSFontDescriptor *d = [[f fontDescriptor] fontDescriptorWithDesign:NSFontDescriptorSystemDesignRounded];
  return d ? [NSFont fontWithDescriptor:d size:size] : f;
}

static NSTextField *label(NSString *text, NSFont *font, NSColor *color, NSTextAlignment al)
{
  NSTextField *l = [NSTextField labelWithString:text];
  [l setFont:font]; [l setTextColor:color]; [l setAlignment:al];
  return l;
}

// A window that wears the current theme: no visible title bar, theme background.
// Cabrita's own windows: Escape closes them (also from a text field: Escape there would
// otherwise start word completion and insert characters)
@interface GSkinWindow : NSWindow <NSTextFieldDelegate>
@end
@implementation GSkinWindow
- (void)cancelOperation:(id)sender { [self orderOut:nil]; }
- (BOOL)control:(NSControl *)control textView:(NSTextView *)tv doCommandBySelector:(SEL)sel
{
  if (sel == @selector(cancelOperation:) || sel == @selector(complete:)) { [self orderOut:nil]; return YES; }
  return NO;
}
- (void)didAddSubviewTree:(NSView *)v
{
  if ([v isKindOfClass:[NSTextField class]] && [(NSTextField *)v isEditable] && ![(NSTextField *)v delegate])
    [(NSTextField *)v setDelegate:self];
  for (NSView *c in [v subviews]) [self didAddSubviewTree:c];
}
- (void)makeKeyAndOrderFront:(id)sender
{
  [self didAddSubviewTree:[self contentView]];   // the text fields of the window answer to Escape
  [super makeKeyAndOrderFront:sender];
}
@end

static NSWindow *themedwindow(CGFloat w, CGFloat h, NSString *title)
{
  NSWindow *win = [[GSkinWindow alloc] initWithContentRect:NSMakeRect(0, 0, w, h)
                    styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskFullSizeContentView
                    backing:NSBackingStoreBuffered defer:NO];
  [win setTitle:title];
  [win setTitlebarAppearsTransparent:YES];
  [win setTitleVisibility:NSWindowTitleHidden];
  [win setMovableByWindowBackground:YES];
  [win setReleasedWhenClosed:NO];
  [win setBackgroundColor:ncol(themes[theme].panel)];
  [win setAppearance:[NSAppearance appearanceNamed:lighttheme() ? NSAppearanceNameAqua : NSAppearanceNameDarkAqua]];
  return win;
}

// The "playing row" band of the editor, with two colored marks: used as a divider.
@interface GSkinBand : NSView
@end
@implementation GSkinBand
- (void)drawRect:(NSRect)r
{
  const THEME *t = &themes[theme];
  NSRect b = [self bounds];
  [ncol(t->editband) setFill];
  [[NSBezierPath bezierPathWithRoundedRect:b xRadius:b.size.height / 2 yRadius:b.size.height / 2] fill];
  CGFloat h = b.size.height * 0.36, y = (b.size.height - h) / 2, pw = b.size.height * 1.6;
  [ncol(t->instr) setFill];
  [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(b.size.height * 0.6, y, pw, h) xRadius:h / 2 yRadius:h / 2] fill];
  [ncol(t->cmd) setFill];
  [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(b.size.width - b.size.height * 0.6 - pw, y, pw, h) xRadius:h / 2 yRadius:h / 2] fill];
}
@end

// Color dots that preview the selected theme in Preferences.
@interface GSkinSwatches : NSView
@end
@implementation GSkinSwatches
- (void)drawRect:(NSRect)r
{
  const THEME *t = &themes[theme];
  RGB c[] = { t->bg, t->note, t->instr, t->cmd, t->editband, t->accent };
  CGFloat d = [self bounds].size.height;
  for (int i = 0; i < 6; i++)
  {
    NSBezierPath *p = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(i * (d + 8), 0, d, d)];
    [ncol(c[i]) setFill]; [p fill];
    [[ncol(t->dim) colorWithAlphaComponent:0.5] setStroke]; [p setLineWidth:1]; [p stroke];
  }
}
@end

static NSAttributedString *creditstext(void)
{
  const THEME *t = &themes[theme];
  NSMutableAttributedString *s = [[NSMutableAttributedString alloc] init];
  NSMutableParagraphStyle *ps = [[NSMutableParagraphStyle alloc] init];
  [ps setAlignment:NSTextAlignmentCenter]; [ps setParagraphSpacing:3];
  NSDictionary *h = @{ NSFontAttributeName: rounded(12, NSFontWeightSemibold), NSForegroundColorAttributeName: ncol(t->instr), NSParagraphStyleAttributeName: ps };
  NSDictionary *b = @{ NSFontAttributeName: [NSFont systemFontOfSize:12], NSForegroundColorAttributeName: ncol(t->text), NSParagraphStyleAttributeName: ps };
  NSDictionary *d = @{ NSFontAttributeName: [NSFont systemFontOfSize:11], NSForegroundColorAttributeName: ncol(t->dim), NSParagraphStyleAttributeName: ps };
  void (^add)(NSString *, NSDictionary *) = ^(NSString *x, NSDictionary *a) {
    [s appendAttributedString:[[NSAttributedString alloc] initWithString:x attributes:a]]; };

  add(L(@"Cabrita\n", @"Cabrita\n"), h);
  add(@"Esteban Sebastiani, 2026\n\n", b);
  add(L(@"Basado en GoatTracker 2.76 «Silver Fork»\n", @"Based on GoatTracker 2.76 “Silver Fork”\n"), h);
  add(L(@"Editor: Lasse Öörni (Cadaver, Covert BitOps)\n", @"Editor: Lasse Öörni (Cadaver, Covert BitOps)\n"), b);
  add(L(@"Silver Fork (mejoras para Mac): Joel Ricci\n", @"Silver Fork (Mac improvements): Joel Ricci\n"), b);
  add(L(@"Deshacer: Jason Page\n", @"Undo: Jason Page\n"), b);
  add(L(@"Parches y desarrollo: Stefan A. Haubenthal, Valerio Cannone, Raine M. Ekman, Tero Lindeman, Henrik Paulini y Groepaz\n",
        @"Patches and development: Stefan A. Haubenthal, Valerio Cannone, Raine M. Ekman, Tero Lindeman, Henrik Paulini and Groepaz\n"), b);
  add(L(@"Soporte HardSID 4U: Téli Sándor · Microtonal: Birgit Jauernig\n", @"HardSID 4U support: Téli Sándor · Microtonal: Birgit Jauernig\n"), b);
  add(L(@"Guía de comandos: Simon Bennett · Ícono original: Antonio Vera\n\n", @"Command reference: Simon Bennett · Original icon: Antonio Vera\n\n"), b);
  add(L(@"Sonido\n", @"Sound\n"), h);
  add(L(@"Motor reSID: Dag Lem · Distorsión y no linealidades: Antti Lankila\n", @"reSID engine: Dag Lem · Distortion and nonlinearities: Antti Lankila\n"), b);
  add(L(@"Motor reSIDfp (FP2): libresidfp 1.3.1, Leandro Nini y colaboradores\n", @"reSIDfp engine (FP2): libresidfp 1.3.1, Leandro Nini and contributors\n"), b);
  add(L(@"Ensamblador 6510 (de Exomizer 2): Magnus Lind\n", @"6510 assembler (from Exomizer 2): Magnus Lind\n"), b);
  add(L(@"SDL 3 y capas de compatibilidad (licencia zlib)\n\n", @"SDL 3 and compatibility layers (zlib license)\n\n"), b);
  add(L(@"Software libre bajo la Licencia Pública General GNU, versión 2 o posterior.\nSe distribuye sin ninguna garantía.",
        @"Free software under the GNU General Public License, version 2 or later.\nDistributed without any warranty."), d);
  return s;
}

@interface GSkinMenuTarget : NSObject <NSMenuDelegate, NSWindowDelegate>
@end
static GSkinMenuTarget *target = nil;

@implementation GSkinMenuTarget
- (void)pickTheme:(id)sender { pend_theme = (int)[sender tag]; pending |= 1; }
- (void)nextTheme:(id)sender { pend_theme = (theme + 1) % NTHEMES; pending |= 1; }
- (void)bigger:(id)sender { if (zoom + 1 < NZOOMS) { pend_zoom = zoom + 1; pending |= 2; } }
- (void)smaller:(id)sender { if (zoom > 0) { pend_zoom = zoom - 1; pending |= 2; } }
- (void)sendKey:(id)sender { pend_key = (int)[sender tag]; pending |= 4; }
- (void)saveProject:(id)sender { pend_save = 1; pending |= 64; }
- (void)saveProjectAs:(id)sender { pend_save = 2; pending |= 64; }
- (void)pickSize:(id)sender { pend_zoom = (int)[sender tag]; pending |= 2; }
- (void)popTheme:(id)sender { pend_theme = (int)[sender indexOfSelectedItem]; pending |= 1; }
- (void)popSize:(id)sender { pend_zoom = (int)[sender indexOfSelectedItem]; pending |= 2; }
- (void)menuNeedsUpdate:(NSMenu *)menu
{
  if (menu == recentmenu)
  {
    [menu removeAllItems];
    for (NSURL *u in [[NSDocumentController sharedDocumentController] recentDocumentURLs])
    {
      NSMenuItem *it = [[NSMenuItem alloc] initWithTitle:[u lastPathComponent] action:@selector(openRecent:) keyEquivalent:@""];
      [it setRepresentedObject:u]; [it setTarget:self];
      NSImage *ic = [[NSWorkspace sharedWorkspace] iconForFile:[u path]]; [ic setSize:NSMakeSize(16, 16)]; [it setImage:ic];
      [menu addItem:it];
    }
    if ([menu numberOfItems]) [menu addItem:[NSMenuItem separatorItem]];
    NSMenuItem *cl = [[NSMenuItem alloc] initWithTitle:L(@"Borrar menú", @"Clear Menu") action:@selector(clearRecent:) keyEquivalent:@""];
    [cl setTarget:self]; [menu addItem:cl];
    return;
  }
  for (NSMenuItem *it in [menu itemArray])
  {
    if ([it action] == @selector(pickTheme:)) [it setState:([it tag] == theme) ? NSControlStateValueOn : NSControlStateValueOff];
    if ([it action] == @selector(pickSize:)) [it setState:([it tag] == zoom) ? NSControlStateValueOn : NSControlStateValueOff];
  }
}
- (void)showLicense:(id)sender
{
  NSString *f = [[NSBundle mainBundle] pathForResource:@"AVISO" ofType:@"txt"];
  if (f) [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:f]];
  else [[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:@"https://www.gnu.org/licenses/old-licenses/gpl-2.0.html"]];
}
- (void)closeAbout:(id)sender { [aboutwin orderOut:nil]; }
- (void)openRecent:(id)sender
{
  NSURL *u = [sender representedObject];
  if (u) { snprintf(pend_open, sizeof pend_open, "%s", [u fileSystemRepresentation]); pending |= 16; }
}
- (void)clearRecent:(id)sender { [[NSDocumentController sharedDocumentController] clearRecentDocuments:nil]; }
- (void)importMidi:(id)sender { skin_importmidi(); }
- (void)voicesPicked:(id)sender
{
  int n = [popVoices indexOfSelectedItem] ? 6 : 3;
  if (n == numchannels) return;
  if ((n == 3) && extravoiceshavedata())
  {
    NSAlert *a = [[NSAlert alloc] init];
    [a setMessageText:L(@"¿Dejar de lado las voces 4, 5 y 6?", @"Put voices 4, 5 and 6 aside?")];
    [a setInformativeText:L(@"Tienen notas. Con 3 voces no suenan ni se guardan. Si volvés a 6 voces antes de guardar o de abrir otro proyecto, vuelven tal como estaban; si guardás con 3 voces, se pierden.",
                            @"They have notes. With 3 voices they are neither played nor saved. Going back to 6 voices before saving or opening another project brings them back as they were; saving with 3 voices loses them.")];
    [a addButtonWithTitle:L(@"Pasar a 3 voces", @"Change to 3 Voices")];
    [a addButtonWithTitle:L(@"Cancelar", @"Cancel")];
    if ([a runModal] != NSAlertFirstButtonReturn) { [popVoices selectItemAtIndex:1]; return; }
  }
  pend_voices = n; pending |= 32;
}
- (void)songChanged:(id)sender
{
  SONGSETTINGS s; cabrita_getsettings(&s);
  s.ntsc = (int)[popClock indexOfSelectedItem];
  s.sidmodel = (int)[popChip indexOfSelectedItem];
  s.multiplier = (int)[popSpeed indexOfSelectedItem];
  float a4 = [[fldA4 stringValue] stringByReplacingOccurrencesOfString:@"," withString:@"."].floatValue;
  if (a4 >= 300 && a4 <= 600) s.a4 = a4;
  unsigned hr = 0;
  if ([[NSScanner scannerWithString:[fldHR stringValue]] scanHexInt:&hr]) s.adparam = hr & 0xffff;
  BOOL free = [chkFree state] == NSControlStateValueOn;
  if (free && ![[fldBPM stringValue] length])
    [fldBPM setStringValue:[NSString stringWithFormat:@"%.2f", cabrita_naturalbpm()]];
  [fldBPM setEnabled:free];
  float bpm = [[fldBPM stringValue] stringByReplacingOccurrencesOfString:@"," withString:@"."].floatValue;
  s.bpm = (free && bpm >= 20 && bpm <= 600) ? bpm : 0;
  s.rowsperbeat = (int)[[popRPB selectedItem] tag];
  pend_song = s; pending |= 8;
  [self performSelector:@selector(updateNow) withObject:nil afterDelay:0.3];
}
- (void)updateNow
{
  if (!lblNow) return;
  filltempos();
  double nat = cabrita_naturalbpm();
  NSString *t;
  if (tempo_fail)
    t = L(@"No hay lugar en la primera fila para el comando de tempo: liberá una columna de comando en la fila 00.",
          @"There is no room on the first row for the tempo command: free a command column on row 00.");
  else if (cabrita_bpmperiod())
    t = [NSString stringWithFormat:L(@"Tempo libre: %@ BPM exactos con el temporizador CIA, que no va sincronizado con la pantalla (el natural sería %@).",
                                     @"Free tempo: exactly %@ BPM with the CIA timer, not synchronized with the screen (the natural one would be %@)."),
         num(song_bpm, 2), num(nat, 2)];
  else if (song_bpm > 0)
    t = [NSString stringWithFormat:L(@"%@ BPM no se puede lograr con este tempo base; suena al natural, %@.",
                                     @"%@ BPM cannot be reached from this base tempo; it plays at the natural %@."), num(song_bpm, 2), num(nat, 2)];
  else
    t = [NSString stringWithFormat:L(@"Tempo natural: cuadros enteros por fila, a %@ cuadros por segundo.",
                                     @"Natural tempo: whole frames per row, at %@ frames per second."), num(cabrita_framerate(), 3)];
  [lblNow setStringValue:t];
}
- (void)tempoPicked:(id)sender
{
  int tag = (int)[[popTempo selectedItem] tag], a, b;
  cabrita_currenttempo(&a, &b);
  if (tag == a * 256 + b) return;
  pend_tempo = tag; pending |= 128;
}
- (void)showSong:(id)sender
{
  const THEME *t = &themes[theme];
  NSPoint origin = NSZeroPoint; BOOL had = (songwin != nil) && [songwin isVisible];
  if (had) origin = [songwin frame].origin;
  [songwin orderOut:nil];
  CGFloat W = 560, H = 556;
  songwin = themedwindow(W, H, L(@"Ajustes del proyecto", @"Project Settings"));
  NSView *v = [songwin contentView];
  SONGSETTINGS s; cabrita_getsettings(&s);

  NSImageView *icon = [NSImageView imageViewWithImage:[NSApp applicationIconImage]];
  [icon setFrame:NSMakeRect(28, H - 40 - 56, 56, 56)]; [v addSubview:icon];
  NSTextField *ttl = label(L(@"Ajustes del proyecto", @"Project Settings"), rounded(24, NSFontWeightBold), ncol(t->title), NSTextAlignmentLeft);
  [ttl setFrame:NSMakeRect(96, H - 76, 360, 32)]; [v addSubview:ttl];
  NSTextField *sub = label(L(@"Se guardan dentro del archivo .sng del proyecto.", @"They are saved inside the project's .sng file."),
                           [NSFont systemFontOfSize:12], ncol(t->dim), NSTextAlignmentLeft);
  [sub setFrame:NSMakeRect(96, H - 98, 360, 18)]; [v addSubview:sub];
  GSkinBand *band = [[GSkinBand alloc] initWithFrame:NSMakeRect(28, H - 132, W - 56, 10)];
  [v addSubview:band];

  NSArray *labels = @[ L(@"Reloj", @"Clock"), L(@"Chip SID", @"SID chip"), L(@"Afinación (la4)", @"Tuning (A4)"),
                       L(@"Velocidad", @"Speed"), L(@"Hard restart (ADSR)", @"Hard restart (ADSR)"),
                       L(@"Tempo", @"Tempo") ];
  for (int i = 0; i < 6; i++)
  {
    NSTextField *l = label(labels[i], rounded(13, NSFontWeightSemibold), ncol(t->text), NSTextAlignmentRight);
    [l setFrame:NSMakeRect(20, H - 176 - i * 46, 160, 20)]; [v addSubview:l];
  }
  popClock = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(192, H - 181, 220, 28) pullsDown:NO];
  [popClock addItemsWithTitles:@[ @"PAL (50 Hz)", @"NTSC (60 Hz)" ]];
  [popClock selectItemAtIndex:s.ntsc];
  popChip = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(192, H - 227, 220, 28) pullsDown:NO];
  [popChip addItemsWithTitles:@[ @"6581", @"8580" ]];
  [popChip selectItemAtIndex:s.sidmodel];
  // Cabrita: voices of the project, beside the chip (both SIDs are the same model)
  popVoices = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(418, H - 227, 130, 28) pullsDown:NO];
  [popVoices addItemsWithTitles:@[ L(@"3 voces · 1 SID", @"3 voices · 1 SID"), L(@"6 voces · 2 SID", @"6 voices · 2 SIDs") ]];
  [popVoices selectItemAtIndex:(numchannels > 3) ? 1 : 0];
  [popVoices setTarget:self]; [popVoices setAction:@selector(voicesPicked:)];
  [v addSubview:popVoices];
  fldA4 = [NSTextField textFieldWithString:[NSString stringWithFormat:@"%.2f", s.a4]];
  [fldA4 setFrame:NSMakeRect(194, H - 271, 90, 24)];
  NSTextField *hz = label(@"Hz", [NSFont systemFontOfSize:13], ncol(t->dim), NSTextAlignmentLeft);
  [hz setFrame:NSMakeRect(290, H - 269, 40, 20)];
  popSpeed = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(192, H - 319, 220, 28) pullsDown:NO];
  [popSpeed addItemWithTitle:L(@"½× (25 Hz)", @"½× (25 Hz)")];
  for (int i = 1; i <= 16; i++) [popSpeed addItemWithTitle:[NSString stringWithFormat:@"%d×", i]];
  [popSpeed selectItemAtIndex:s.multiplier];
  fldHR = [NSTextField textFieldWithString:[NSString stringWithFormat:@"%04X", s.adparam]];
  [fldHR setFrame:NSMakeRect(194, H - 363, 90, 24)];
  // natural tempos (whole frames per row, or two alternating) and, behind a checkbox, the free tempo
  popTempo = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(192, H - 411, 220, 28) pullsDown:NO];
  [popTempo setTarget:self]; [popTempo setAction:@selector(tempoPicked:)];
  [v addSubview:popTempo];
  chkFree = [NSButton checkboxWithTitle:L(@"Tempo libre (temporizador CIA)", @"Free tempo (CIA timer)") target:self action:@selector(songChanged:)];
  [chkFree setState:s.bpm > 0 ? NSControlStateValueOn : NSControlStateValueOff];
  [chkFree setFrame:NSMakeRect(194, H - 452, 250, 22)];
  [v addSubview:chkFree];
  fldBPM = [NSTextField textFieldWithString:s.bpm > 0 ? [NSString stringWithFormat:@"%g", s.bpm] : @""];
  [fldBPM setPlaceholderString:@"—"];
  [fldBPM setEnabled:s.bpm > 0];
  [fldBPM setFrame:NSMakeRect(446, H - 453, 64, 24)];
  NSTextField *bpml = label(@"BPM", [NSFont systemFontOfSize:13], ncol(t->dim), NSTextAlignmentLeft);
  [bpml setFrame:NSMakeRect(514, H - 451, 40, 20)];
  popRPB = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(418, H - 411, 130, 28) pullsDown:NO];
  int rpbs[] = { 1, 2, 3, 4, 6, 8, 12, 16 };
  for (int i = 0; i < 8; i++)
  {
    [popRPB addItemWithTitle:[NSString stringWithFormat:L(@"%d filas/pulso", @"%d rows/beat"), rpbs[i]]];
    [[popRPB lastItem] setTag:rpbs[i]];
    if (rpbs[i] == (s.rowsperbeat ? s.rowsperbeat : 4)) [popRPB selectItemAtIndex:i];
  }
  lblNow = label(@"", [NSFont systemFontOfSize:11], ncol(t->dim), NSTextAlignmentLeft);
  [lblNow setFrame:NSMakeRect(194, H - 498, W - 214, 30)];
  [lblNow setLineBreakMode:NSLineBreakByWordWrapping]; [[lblNow cell] setWraps:YES];
  for (NSControl *c in @[popClock, popChip, fldA4, popSpeed, fldHR, fldBPM, popRPB]) { [c setTarget:self]; [c setAction:@selector(songChanged:)]; }
  for (NSView *x in @[popClock, popChip, fldA4, hz, popSpeed, fldHR, fldBPM, bpml, popRPB, lblNow]) [v addSubview:x];
  [self updateNow];
  NSTextField *foot = label(L(@"La afinación se ajusta sola al reloj. Enter aplica los campos de texto.",
                              @"Tuning follows the clock automatically. Press Enter to apply text fields."),
                            [NSFont systemFontOfSize:11], ncol(t->dim), NSTextAlignmentCenter);
  [foot setFrame:NSMakeRect(0, 18, W, 16)]; [v addSubview:foot];

  if (had) [songwin setFrameOrigin:origin]; else [songwin center];
  if (!getenv("CABRITA_SIN_VENTANA")) [songwin makeKeyAndOrderFront:nil];
}
- (void)showAbout:(id)sender
{
  const THEME *t = &themes[theme];
  NSPoint origin = NSZeroPoint; BOOL had = (aboutwin != nil) && [aboutwin isVisible];
  if (had) origin = [aboutwin frame].origin;
  [aboutwin orderOut:nil];
  CGFloat W = 420, H = 590;
  aboutwin = themedwindow(W, H, L(@"Acerca de Cabrita", @"About Cabrita"));
  NSView *v = [aboutwin contentView];

  NSImageView *icon = [NSImageView imageViewWithImage:[NSApp applicationIconImage]];
  [icon setFrame:NSMakeRect((W - 128) / 2, H - 52 - 128, 128, 128)];
  [v addSubview:icon];

  NSTextField *name = label(@"Cabrita", rounded(34, NSFontWeightBold), ncol(t->title), NSTextAlignmentCenter);
  [name setFrame:NSMakeRect(0, H - 232, W, 44)]; [v addSubview:name];
  NSTextField *tag = label(L(@"Un tracker para el chip SID de la Commodore 64", @"A tracker for the Commodore 64 SID chip"),
                           [NSFont systemFontOfSize:13], ncol(t->dim), NSTextAlignmentCenter);
  [tag setFrame:NSMakeRect(0, H - 258, W, 20)]; [v addSubview:tag];
  NSString *ver = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"] ?: @"0.3";
  NSTextField *vl = label([NSString stringWithFormat:L(@"Versión %@ · Apple Silicon", @"Version %@ · Apple Silicon"), ver],
                          rounded(12, NSFontWeightMedium), ncol(t->accent), NSTextAlignmentCenter);
  [vl setFrame:NSMakeRect(0, H - 282, W, 18)]; [v addSubview:vl];

  GSkinBand *band = [[GSkinBand alloc] initWithFrame:NSMakeRect(40, H - 310, W - 80, 14)];
  [v addSubview:band];

  NSScrollView *sv = [[NSScrollView alloc] initWithFrame:NSMakeRect(28, 70, W - 56, H - 396)];
  [sv setDrawsBackground:NO]; [sv setHasVerticalScroller:YES]; [sv setBorderType:NSNoBorder];
  NSTextView *tv = [[NSTextView alloc] initWithFrame:[[sv contentView] bounds]];
  [tv setEditable:NO]; [tv setSelectable:YES]; [tv setDrawsBackground:NO];
  [tv setTextContainerInset:NSMakeSize(4, 6)];
  [[tv textStorage] setAttributedString:creditstext()];
  [sv setDocumentView:tv];
  [v addSubview:sv];

  NSButton *lic = [NSButton buttonWithTitle:L(@"Ver licencia", @"View license") target:self action:@selector(showLicense:)];
  NSButton *ok = [NSButton buttonWithTitle:L(@"Cerrar", @"Close") target:self action:@selector(closeAbout:)];
  [ok setKeyEquivalent:@"\r"];
  [lic setFrame:NSMakeRect(W / 2 - 150, 22, 140, 32)]; [ok setFrame:NSMakeRect(W / 2 + 10, 22, 140, 32)];
  [v addSubview:lic]; [v addSubview:ok];

  if (had) [aboutwin setFrameOrigin:origin]; else [aboutwin center];
  [aboutwin makeKeyAndOrderFront:nil];
}
- (void)showPrefs:(id)sender
{
  const THEME *t = &themes[theme];
  NSPoint origin = NSZeroPoint; BOOL had = (prefswin != nil) && [prefswin isVisible];
  if (had) origin = [prefswin frame].origin;
  [prefswin orderOut:nil];
  CGFloat W = 460, H = 300;
  prefswin = themedwindow(W, H, L(@"Preferencias", @"Settings"));
  NSView *v = [prefswin contentView];

  NSImageView *icon = [NSImageView imageViewWithImage:[NSApp applicationIconImage]];
  [icon setFrame:NSMakeRect(28, H - 40 - 56, 56, 56)]; [v addSubview:icon];
  NSTextField *ttl = label(L(@"Preferencias", @"Settings"), rounded(24, NSFontWeightBold), ncol(t->title), NSTextAlignmentLeft);
  [ttl setFrame:NSMakeRect(96, H - 76, 300, 32)]; [v addSubview:ttl];
  NSTextField *sub = label(L(@"Los cambios se aplican al instante y quedan guardados.", @"Changes apply right away and are saved."),
                           [NSFont systemFontOfSize:12], ncol(t->dim), NSTextAlignmentLeft);
  [sub setFrame:NSMakeRect(96, H - 98, 340, 18)]; [v addSubview:sub];

  GSkinBand *band = [[GSkinBand alloc] initWithFrame:NSMakeRect(28, H - 132, W - 56, 10)];
  [v addSubview:band];

  NSTextField *l1 = label(L(@"Tema de color", @"Color theme"), rounded(13, NSFontWeightSemibold), ncol(t->text), NSTextAlignmentRight);
  NSTextField *l2 = label(L(@"Tamaño", @"Size"), rounded(13, NSFontWeightSemibold), ncol(t->text), NSTextAlignmentRight);
  [l1 setFrame:NSMakeRect(28, H - 176, 120, 20)]; [l2 setFrame:NSMakeRect(28, H - 246, 120, 20)];
  popTheme = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(160, H - 181, 200, 28) pullsDown:NO];
  popSize = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(160, H - 251, 200, 28) pullsDown:NO];
  for (int i = 0; i < NTHEMES; i++) [popTheme addItemWithTitle:themetitle(i)];
  for (int i = 0; i < NZOOMS; i++) [popSize addItemWithTitle:zoomtitle(i)];
  [popTheme setTarget:self]; [popTheme setAction:@selector(popTheme:)];
  [popSize setTarget:self]; [popSize setAction:@selector(popSize:)];
  [popTheme selectItemAtIndex:theme]; [popSize selectItemAtIndex:zoom];
  swatches = [[GSkinSwatches alloc] initWithFrame:NSMakeRect(164, H - 212, 6 * 18 + 5 * 8, 18)];
  for (NSView *x in @[l1, l2, popTheme, popSize, swatches]) [v addSubview:x];

  if (had) [prefswin setFrameOrigin:origin]; else [prefswin center];
  [prefswin makeKeyAndOrderFront:nil];
}
@end

// Relabel the menus that SDL / AppKit create in English.
static void localizeappmenus(NSMenu *main)
{
  for (NSMenuItem *top in [main itemArray])
  {
    NSMenu *m = [top submenu];
    if (!m) continue;
    BOOL isapp = (top == [main itemAtIndex:0]);
    BOOL iswin = ([m isEqual:[NSApp windowsMenu]] || [[top title] isEqualToString:@"Window"]);
    if (iswin) { [top setTitle:L(@"Ventana", @"Window")]; [m setTitle:L(@"Ventana", @"Window")]; }
    for (NSMenuItem *it in [m itemArray])
    {
      SEL a = [it action];
      if (isapp)
      {
        if (a == @selector(orderFrontStandardAboutPanel:))
        { [it setTitle:L(@"Acerca de Cabrita", @"About Cabrita")]; [it setTarget:target]; [it setAction:@selector(showAbout:)]; }
        else if (a == @selector(hide:)) [it setTitle:L(@"Ocultar Cabrita", @"Hide Cabrita")];
        else if (a == @selector(hideOtherApplications:)) [it setTitle:L(@"Ocultar las demás", @"Hide Others")];
        else if (a == @selector(unhideAllApplications:)) [it setTitle:L(@"Mostrar todas", @"Show All")];
        else if ([[it title] rangeOfString:@"Keep Windows"].location != NSNotFound)
          [it setTitle:L(@"Salir y conservar ventanas", @"Quit and Keep Windows")];
        else if (a == @selector(terminate:)) [it setTitle:L(@"Salir de Cabrita", @"Quit Cabrita")];
        else if ([[it title] hasPrefix:@"Services"]) [it setTitle:L(@"Servicios", @"Services")];
      }
      else if (iswin)
      {
        if (a == @selector(performMiniaturize:)) [it setTitle:L(@"Minimizar", @"Minimize")];
        else if (a == @selector(performZoom:)) [it setTitle:L(@"Zoom", @"Zoom")];
        else if (a == @selector(arrangeInFront:)) [it setTitle:L(@"Traer todo al frente", @"Bring All to Front")];
        else if (a == @selector(toggleFullScreen:)) [it setTitle:L(@"Pantalla completa", @"Full Screen")];
      }
    }
  }
}

void skin_setup_menu(void)
{
  @autoreleasepool
  {
    static int done = 0;
    if (done || !skin_active) return;
    NSMenu *main = [NSApp mainMenu];
    if (!main) { main = [[NSMenu alloc] init]; [NSApp setMainMenu:main]; }
    done = 1;
    target = [[GSkinMenuTarget alloc] init];

    // Spanish keyboard: ñ continues the lower row of notes (D# of the next octave, like ;
    // on an English keyboard) and º, the key left of 1, changes channel / table (like `).
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *e) {
      NSWindow *w = [e window];
      if (w && (w == prefswin || w == aboutwin || w == songwin || w == impwin || w == verifwin)) return e;
      if ([e modifierFlags] & (NSEventModifierFlagCommand | NSEventModifierFlagControl | NSEventModifierFlagOption)) return e;
      if (cabrita_editingnames()) return e;
      NSString *ch = [e charactersIgnoringModifiers];
      int k = 0;
      if ([ch isEqualToString:@"ñ"] || [ch isEqualToString:@"Ñ"]) k = SDLK_SEMICOLON;
      else if ([ch isEqualToString:@"º"] || [ch isEqualToString:@"ª"]) k = SDLK_BACKQUOTE;
      if (!k) return e;
      pend_key = k; pending |= 4;
      return nil;
    }];

    // For testing: CABRITA_ABRIR=ayuda|exportar opens that screen at start
    const char *abrir = getenv("CABRITA_ABRIR");
    if (abrir && !strcmp(abrir, "ayuda")) test_key = SDLK_F12;
    if (abrir && !strcmp(abrir, "exportar")) test_key = SDLK_F9;
    if (abrir && !strcmp(abrir, "tocar")) test_key = SDLK_F1;
    if (abrir && !strcmp(abrir, "salir")) test_key = SDLK_ESCAPE;

    // App menu: Preferences (Cmd+,)
    if ([main numberOfItems] > 0)
    {
      NSMenu *app = [[main itemAtIndex:0] submenu];
      if (app)
      {
        NSMenuItem *p = [[NSMenuItem alloc] initWithTitle:L(@"Preferencias…", @"Settings…") action:@selector(showPrefs:) keyEquivalent:@","];
        [p setTarget:target];
        NSInteger at = ([app numberOfItems] > 0) ? 1 : 0;
        [app insertItem:[NSMenuItem separatorItem] atIndex:at];
        [app insertItem:p atIndex:at + 1];
      }
    }
    localizeappmenus(main);

    // View: editors, theme and size
    NSMenu *vista = [[NSMenu alloc] initWithTitle:L(@"Vista", @"View")];
    NSMenu *mt = [[NSMenu alloc] initWithTitle:L(@"Tema", @"Theme")];
    NSMenu *mz = [[NSMenu alloc] initWithTitle:L(@"Tamaño", @"Size")];
    [mt setDelegate:target]; [mz setDelegate:target];
    for (int i = 0; i < NTHEMES; i++)
    {
      NSMenuItem *it = [[NSMenuItem alloc] initWithTitle:themetitle(i) action:@selector(pickTheme:) keyEquivalent:@""];
      [it setTag:i]; [it setTarget:target]; [mt addItem:it];
    }
    for (int i = 0; i < NZOOMS; i++)
    {
      NSMenuItem *it = [[NSMenuItem alloc] initWithTitle:zoomtitle(i) action:@selector(pickSize:) keyEquivalent:@""];
      [it setTag:i]; [it setTarget:target]; [mz addItem:it];
    }
    NSMenuItem *t1 = [[NSMenuItem alloc] initWithTitle:L(@"Tema", @"Theme") action:nil keyEquivalent:@""];
    NSMenuItem *t2 = [[NSMenuItem alloc] initWithTitle:L(@"Tamaño", @"Size") action:nil keyEquivalent:@""];
    [t1 setSubmenu:mt]; [t2 setSubmenu:mz];
    struct { NSString *t; NSString *k; int key; } ve[] = {
      { L(@"Patrones", @"Patterns"), @"1", SDLK_F5 }, { L(@"Orden de patrones", @"Order list"), @"2", SDLK_F6 },
      { L(@"Instrumento / Tablas", @"Instrument / Tables"), @"3", SDLK_F7 }, { L(@"Datos del proyecto", @"Project info"), @"4", SDLK_F8 } };
    for (int i = 0; i < 4; i++)
    {
      NSMenuItem *it = [[NSMenuItem alloc] initWithTitle:ve[i].t action:@selector(sendKey:) keyEquivalent:ve[i].k];
      [it setTag:ve[i].key]; [it setTarget:target]; [vista addItem:it];
    }
    [vista addItem:[NSMenuItem separatorItem]];
    [vista addItem:t1];
    NSMenuItem *nt = [[NSMenuItem alloc] initWithTitle:L(@"Siguiente tema", @"Next Theme") action:@selector(nextTheme:) keyEquivalent:@"t"];
    [nt setTarget:target]; [vista addItem:nt];
    [vista addItem:[NSMenuItem separatorItem]];
    [vista addItem:t2];
    NSMenuItem *zb = [[NSMenuItem alloc] initWithTitle:L(@"Agrandar", @"Bigger") action:@selector(bigger:) keyEquivalent:@"+"];
    NSMenuItem *zs = [[NSMenuItem alloc] initWithTitle:L(@"Achicar", @"Smaller") action:@selector(smaller:) keyEquivalent:@"-"];
    [zb setTarget:target]; [zs setTarget:target]; [vista addItem:zb]; [vista addItem:zs];

    // File / Playback: each item sends the original function key
    NSMenu *arch = [[NSMenu alloc] initWithTitle:L(@"Archivo", @"File")];
    NSMenu *repr = [[NSMenu alloc] initWithTitle:L(@"Reproducción", @"Playback")];
    struct { NSMenu *m; NSString *t; NSString *k; int key; } items[] = {
      { arch, L(@"Abrir…", @"Open…"), @"o", SDLK_F10 },
      { arch, L(@"Exportar SID / PRG…", @"Export SID / PRG…"), @"e", SDLK_F9 },
      { repr, L(@"Reproducir desde el principio", @"Play from Start"), @"r", SDLK_F1 },
      { repr, L(@"Reproducir desde la posición", @"Play from Position"), @"y", SDLK_F2 },
      { repr, L(@"Reproducir el patrón", @"Play Pattern"), @"p", SDLK_F3 },
      { repr, L(@"Parar", @"Stop"), @".", SDLK_F4 },
    };
    for (unsigned i = 0; i < sizeof items / sizeof items[0]; i++)
    {
      NSMenuItem *it = [[NSMenuItem alloc] initWithTitle:items[i].t action:@selector(sendKey:) keyEquivalent:items[i].k];
      [it setTag:items[i].key]; [it setTarget:target]; [items[i].m addItem:it];
    }
    recentmenu = [[NSMenu alloc] initWithTitle:L(@"Abrir reciente", @"Open Recent")];
    [recentmenu setDelegate:target];
    NSMenuItem *rec = [[NSMenuItem alloc] initWithTitle:L(@"Abrir reciente", @"Open Recent") action:nil keyEquivalent:@""];
    [rec setSubmenu:recentmenu];
    [arch insertItem:rec atIndex:1];
    NSMenuItem *imi = [[NSMenuItem alloc] initWithTitle:L(@"Importar MIDI…", @"Import MIDI…") action:@selector(importMidi:) keyEquivalent:@"m"];
    [imi setKeyEquivalentModifierMask:NSEventModifierFlagCommand | NSEventModifierFlagShift];
    [imi setTarget:target]; [arch insertItem:imi atIndex:2];
    {
      // Cabrita: Save writes over the project's file; Save As asks for a name (F11 as always)
      NSMenuItem *gs = [[NSMenuItem alloc] initWithTitle:L(@"Guardar", @"Save") action:@selector(saveProject:) keyEquivalent:@"s"];
      NSMenuItem *gc = [[NSMenuItem alloc] initWithTitle:L(@"Guardar como…", @"Save As…") action:@selector(saveProjectAs:) keyEquivalent:@"s"];
      [gc setKeyEquivalentModifierMask:NSEventModifierFlagCommand | NSEventModifierFlagShift];
      [gs setTarget:target]; [gc setTarget:target];
      [arch insertItem:gs atIndex:2]; [arch insertItem:gc atIndex:3];   // after Open Recent
    }
    {
      static GVerifTarget *vt; extern GVerifTarget *veriftarget_get(void); vt = veriftarget_get();
      NSMenuItem *vi = [[NSMenuItem alloc] initWithTitle:L(@"Verificar proyecto…", @"Check Project…") action:@selector(verify:) keyEquivalent:@"e"];
      [vi setKeyEquivalentModifierMask:NSEventModifierFlagCommand | NSEventModifierFlagOption]; [vi setTarget:vt];
      NSMenuItem *wi = [[NSMenuItem alloc] initWithTitle:L(@"Exportar WAV…", @"Export WAV…") action:@selector(wav:) keyEquivalent:@"e"];
      [wi setKeyEquivalentModifierMask:NSEventModifierFlagCommand | NSEventModifierFlagShift]; [wi setTarget:vt];
      NSInteger ix = [arch indexOfItemWithTitle:L(@"Exportar SID / PRG…", @"Export SID / PRG…")];
      [arch insertItem:wi atIndex:ix + 1]; [arch insertItem:vi atIndex:ix + 1];
    }
    [arch addItem:[NSMenuItem separatorItem]];
    NSMenuItem *ajt = [[NSMenuItem alloc] initWithTitle:L(@"Ajustes del proyecto…", @"Project Settings…") action:@selector(showSong:) keyEquivalent:@"i"];
    [ajt setTarget:target]; [arch addItem:ajt];
    NSMenu *ayuda = [[NSMenu alloc] initWithTitle:L(@"Ayuda", @"Help")];
    NSMenuItem *hi = [[NSMenuItem alloc] initWithTitle:L(@"Ayuda de Cabrita", @"Cabrita Help") action:@selector(sendKey:) keyEquivalent:@"?"];
    [hi setTag:SDLK_F12]; [hi setTarget:target]; [ayuda addItem:hi];

    NSInteger at = ([main numberOfItems] > 0) ? 1 : 0;      // after the app menu
    for (NSMenu *m in @[arch, vista, repr])
    {
      NSMenuItem *top = [[NSMenuItem alloc] initWithTitle:[m title] action:nil keyEquivalent:@""];
      [top setSubmenu:m];
      [main insertItem:top atIndex:at++];
    }
    NSMenuItem *htop = [[NSMenuItem alloc] initWithTitle:L(@"Ayuda", @"Help") action:nil keyEquivalent:@""];
    [htop setSubmenu:ayuda]; [main addItem:htop];
    [NSApp setHelpMenu:ayuda];
  }
}

// Cabrita: sample rate the default output device is running at (0 if it cannot be read).
// The editor generates its audio at this rate, so the system does not resample it again.
int skin_devicerate(void)
{
  AudioObjectPropertyAddress a = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0 };
  AudioDeviceID dev = 0;
  UInt32 sz = sizeof dev;
  Float64 rate = 0;
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &sz, &dev) != noErr || !dev) return 0;
  a.mSelector = kAudioDevicePropertyNominalSampleRate;
  sz = sizeof rate;
  if (AudioObjectGetPropertyData(dev, &a, 0, NULL, &sz, &rate) != noErr) return 0;
  return (int)(rate + 0.5);
}

int skin_poll(void)
{
  int r = 0;
  if (test_key && --test_wait <= 0) { pend_key = test_key; pending |= 4; test_key = 0; }
  // the wheel scrolls the help, one line per step (as the arrow keys)
  if (!skin_inhelp) wheel_acc = 0;
  else if (!(pending & 4) && (wheel_acc >= 1 || wheel_acc <= -1))
  {
    pend_key = (wheel_acc > 0) ? SDLK_UP : SDLK_DOWN;
    wheel_acc += (wheel_acc > 0) ? -1 : 1;
    pending |= 4;
  }
  // Cabrita: the verification ends on another thread: look for it on every poll, not only when
  // some other window event is pending (it stayed "measuring" until the mouse did something)
  if (verifpoll()) return 1;
  if (!skin_active || !pending) return 0;
  if ((pending & 1) && pend_theme >= 0 && pend_theme < NTHEMES && pend_theme != theme)
  {
    theme = pend_theme; savecfg(); buildlayers(); r |= 1;
    // open windows take the new theme
    if (aboutwin && [aboutwin isVisible]) [target showAbout:nil];
    if (prefswin && [prefswin isVisible]) [target showPrefs:nil];
    if (songwin && [songwin isVisible]) [target showSong:nil];
  }
  if ((pending & 2) && pend_zoom >= 0 && pend_zoom < NZOOMS && pend_zoom != zoom)
  {
    zoom = pend_zoom; savecfg(); r |= 2;
  }
  if (pending & 64)
  {
    pending &= ~64;
    if (skin_saveprojecthook) skin_saveprojecthook(pend_save == 2);
    pend_save = 0;
    r |= 1;
  }
  if (pending & 32)
  {
    // Cabrita: the project changes between one SID and two (the screen follows when it redraws)
    pending &= ~32;
    if (!setnumchannels(pend_voices))
    {
      NSBeep();
      NSAlert *a = [[NSAlert alloc] init];
      [a setMessageText:L(@"No hay patrones libres", @"There are no free patterns")];
      [a setInformativeText:L(@"Para las voces 4, 5 y 6 hacen falta tres patrones vacíos que no use ninguna voz.",
                              @"Voices 4, 5 and 6 need three empty patterns that no voice uses.")];
      [a runModal];
    }
    if (popVoices) [popVoices selectItemAtIndex:(numchannels > 3) ? 1 : 0];
    r |= 1;
  }
  if (pending & 8)
  {
    cabrita_setsettings(&pend_song);   // tuning, clock, chip... and sound re-init
    pending &= ~8; r |= 1;
  }
  if (pending & 128)
  {
    // a natural tempo was chosen in Song Settings: change the song's starting tempo
    pending &= ~128;
    tempo_fail = 0;
    if (skin_tempohook && !skin_tempohook(pend_tempo >> 8, pend_tempo & 255)) { tempo_fail = 1; NSBeep(); }
    if (target) [target updateNow];
    r |= 1;
  }
  if ((pending & 16) && pend_open[0])
  {
    char path[sizeof pend_open];
    strcpy(path, pend_open); pend_open[0] = 0; pending &= ~16;
    if (skin_openhook) skin_openhook(path);
  }
  if (pending & 4) r |= 4;
  pending &= 4; pend_theme = pend_zoom = -1;
  if (popTheme) [popTheme selectItemAtIndex:theme];
  if (popSize) [popSize selectItemAtIndex:zoom];
  return r;
}

void skin_drawbackground(void *surface)
{
  SDL_Surface *s = (SDL_Surface *)surface;
  if (!layer || s->w != layerw || s->h != layerh) return;
  for (int y = 0; y < layerh; y++)
    memcpy((Uint8 *)s->pixels + y * s->pitch, layer + y * layerw, layerw * sizeof(Uint32));
}

int skin_takekey(void)
{
  int k = (pending & 4) ? pend_key : 0;
  pending &= ~4; pend_key = 0;
  return k;
}

// ------------------------------------------------------------------ native Open / Save panels

int skin_fileselector(char *name, char *path, const char *filter, const char *title, int save,
                      int maxname, int maxpath)
{
  @autoreleasepool
  {
    NSString *dir = (path && *path) ? [NSString stringWithUTF8String:path]
                                    : [[NSFileManager defaultManager] currentDirectoryPath];
    NSString *ext = nil;
    const char *dot = filter ? strrchr(filter, '.') : NULL;
    if (dot && dot[1] && dot[1] != '*') ext = [NSString stringWithUTF8String:dot + 1];
    UTType *type = ext ? [UTType typeWithFilenameExtension:ext] : nil;

    NSSavePanel *panel;
    if (save)
    {
      NSSavePanel *sp = [NSSavePanel savePanel];
      if (name && *name) [sp setNameFieldStringValue:[NSString stringWithUTF8String:name]];
      panel = sp;
    }
    else
    {
      NSOpenPanel *op = [NSOpenPanel openPanel];
      [op setCanChooseFiles:YES]; [op setCanChooseDirectories:NO]; [op setAllowsMultipleSelection:NO];
      panel = op;
    }
    if (type) [panel setAllowedContentTypes:@[type]];
    [panel setDirectoryURL:[NSURL fileURLWithPath:dir isDirectory:YES]];
    NSString *t = [[NSString stringWithUTF8String:title] uppercaseString], *msg = nil;
    if ([t isEqualToString:@"LOAD SONG"]) msg = L(@"Abrir proyecto", @"Open project");
    else if ([t isEqualToString:@"MERGE SONG"]) msg = L(@"Combinar con otro proyecto", @"Merge project");
    else if ([t isEqualToString:@"SAVE SONG"]) msg = L(@"Guardar proyecto", @"Save project");
    else if ([t isEqualToString:@"LOAD INSTRUMENT"]) msg = L(@"Abrir instrumento", @"Open instrument");
    else if ([t isEqualToString:@"SAVE INSTRUMENT"]) msg = L(@"Guardar instrumento", @"Save instrument");
    else if ([t hasPrefix:@"SAVE MUSIC"]) msg = L(@"Exportar música y reproductor", @"Export music and player");
    [panel setMessage:msg ?: [[NSString stringWithUTF8String:title] capitalizedString]];
    [panel setCanCreateDirectories:YES];

    NSWindow *gt = [NSApp keyWindow];
    NSModalResponse r = [panel runModal];
    [gt makeKeyAndOrderFront:nil];
    if (r != NSModalResponseOK || ![panel URL]) return 0;

    NSString *file = [[panel URL] path];
    NSString *folder = [file stringByDeletingLastPathComponent];
    NSString *base = [file lastPathComponent];
    const char *fb = [base fileSystemRepresentation], *ff = [folder fileSystemRepresentation];
    if ((int)strlen(fb) >= maxname || (int)strlen(ff) >= maxpath)
    {
      NSAlert *a = [[NSAlert alloc] init];
      [a setMessageText:L(@"Nombre demasiado largo", @"Name too long")];
      [a setInformativeText:[NSString stringWithFormat:L(@"Cabrita admite nombres de hasta %d caracteres.", @"Cabrita supports names up to %d characters."), maxname - 1]];
      [a runModal];
      return 0;
    }
    if (chdir(ff) != 0) return 0;
    strcpy(path, ff);
    strcpy(name, fb);
    if (!ext || [ext isEqualToString:@"sng"]) skin_recent([file fileSystemRepresentation]);
    return 1;
  }
}

// ------------------------------------------------------------------ screen texts (Spanish)

static NSDictionary *tr_es = nil;
static NSMutableDictionary *tr_cache = nil;

const char *TR(const char *english)
{
  if (!english || !skin_active || !es()) return english;   // gt2reloc (command line) stays in English
  @autoreleasepool
  {
    if (!tr_es)
    {
      tr_es = @{
        @"F12=HELP": @"AYUDA F12",
        @" PLAY | PLAYPOS | PLAYPATT | STOP | LOAD | SAVE | PACK/RL | HELP | CLEAR | QUIT |":
          @" TOCÁ | TOCÁ ACÁ| TOCÁ PATR| PARÁ | ABRÍ |GUARDÁ| EXPORTÁ | AYUDA| LIMPIÁ| SALÍ |",
        @"CHN %d PATT.%02X": @"CAN %d PATR.%02X",
        @"CH %d PATT %02X": @"C%d PATRÓN %02X",
        @"Untitled project": @"Proyecto sin nombre",
        @"Could not save the project": @"No se pudo guardar el proyecto",
        @"Could not save the instrument": @"No se pudo guardar el instrumento",
        @"Could not open the project": @"No se pudo abrir el proyecto",
        @"Could not open the recovery copy": @"No se pudo abrir la copia de recuperación",
        @"Packer/Relocator": @"Exportador",
        @"Packer/Relocator - %s": @"Exportador - %s",
        @" PATT. END": @" FIN PATR.",
        @"CHN ORDERLIST (SUBTUNE %02X, POS %02X)": @"ORDEN DE PATRONES (SUBTEMA %02X, POS %02X)",
        @"INSTRUMENT NUM. %02X  %-16s": @"INSTRUMENTO N.º %02X  %-16s",
        @"Attack/Decay    %02X": @"Ataque/Caída    %02X",
        @"Sustain/Release %02X": @"Sostén/Relajac. %02X",
        @"Wavetable Pos   %02X": @"Tabla de onda   %02X",
        @"Pulsetable Pos  %02X": @"Tabla de pulso  %02X",
        @"Filtertable Pos %02X": @"Tabla de filtro %02X",
        @"Vibrato Param   %02X": @"Vibrato (vel.)  %02X",
        @"Vibrato Delay   %02X": @"Vibrato retardo %02X",
        @"HR/Gate Timer   %02X": @"HR/compuerta    %02X",
        @"1stFrame Wave   %02X": @"Onda 1er cuadro %02X",
        @"WAVE TBL  PULSETBL  FILT.TBL  SPEEDTBL": @"ONDA      PULSO     FILTRO    VELOC.",
        @"NAME   ": @"TÍTULO ",
        @"AUTHOR ": @"AUTOR  ",
        @"COPYR. ": @"©      ",
        @"OCTAVE %d": @"OCTAVA %d",
        @"EDITMODE": @"EDICIÓN ",
        @"JAM MODE": @"ZAPADA  ",
        @"PLAYING": @"SONANDO",
        @"START": @"INICIO",
        @"POSITION": @"POSICIÓN",
        @"PATTERN": @"PATRÓN",
        @"STOP": @"PARAR",
        @"STOPPED": @"PARADO ",
        @" CHN1   CHN2   CHN3 ": @" CAN1   CAN2   CAN3 ",
        @"Really Quit (y/n)?": @"¿Salir de Cabrita? (s/n)",
        @"Optimize everything (y/n)?": @"¿Optimizar todo? (s/n)",
        @"Clear orderlists (y/n)?": @"¿Borrar el orden de patrones? (s/n)",
        @"Clear patterns (y/n)?": @"¿Borrar los patrones? (s/n)",
        @"Clear instruments (y/n)?": @"¿Borrar los instrumentos? (s/n)",
        @"Clear tables (y/n)?": @"¿Borrar las tablas? (s/n)",
        @"Clear songname (y/n)?": @"¿Borrar los datos del proyecto? (s/n)",
        @"Pattern length:": @"Largo patrón: ",
        @"Sound init failed. Press any key to run without sound (notice that song timer won't start)":
          @"No se pudo iniciar el sonido. Tocá una tecla para seguir sin sonido (el reloj del proyecto no va a andar)",
        @"%s Packer/Relocator": @"%s - Exportador",
        @"%s Packer/Relocator - %s": @"%s - Exportador - %s",
        @"SELECT PLAYROUTINE OPTIONS: (CURSORS=MOVE/CHANGE, ENTER=ACCEPT, ESC=CANCEL)": @"OPCIONES DEL REPRODUCTOR: (FLECHAS=MOVER/CAMBIAR, ENTER=ACEPTAR, ESC=CANCELAR)",
        @"Buffered SID-writes": @"Escrituras en búfer",
        @"Sound effect support": @"Efectos de sonido",
        @"Volume change support": @"Cambios de volumen",
        @"Store author-info": @"Guardar el autor",
        @"Use zeropage ghostregs": @"Ghostregs en página 0",
        @"Disable optimization": @"Sin optimización",
        @"Full SID buffering": @"Búfer SID completo",
        @"Yes": @"Sí ",
        @"No ": @"No ",
        @"SELECT START ADDRESS: (CURSORS=MOVE, ENTER=ACCEPT, ESC=CANCEL)": @"DIRECCIÓN DE INICIO: (FLECHAS=MOVER, ENTER=ACEPTAR, ESC=CANCELAR)",
        @"SELECT ZEROPAGE ADDRESS: (CURSORS=MOVE, ENTER=ACCEPT, ESC=CANCEL)": @"DIRECCIÓN EN PÁGINA CERO: (FLECHAS=MOVER, ENTER=ACEPTAR, ESC=CANCELAR)",
        @"$%02X-$%02X (Used by BASIC interpreter)    ": @"$%02X-$%02X (la usa el intérprete BASIC)   ",
        @"$%02X-$%02X (Used by KERNAL routines)      ": @"$%02X-$%02X (la usa el KERNAL)             ",
        @"$%02X-$%02X (Unused)                       ": @"$%02X-$%02X (libre)                        ",
        @"$%02X-$%02X ($FF used by BASIC interpreter)": @"$%02X-$%02X ($FF la usa el BASIC)",
        @"$%02X-$%02X (ghostregs start at %02X)": @"$%02X-$%02X (ghostregs desde %02X)",
        @"PACKING RESULTS:": @"RESULTADO DEL EMPAQUETADO:",
        @"Playroutine:     %d bytes": @"Reproductor:     %d bytes",
        @"Songtable:       %d bytes": @"Subtemas:        %d bytes",
        @"Song-orderlists: %d bytes": @"Orden patrones:  %d bytes",
        @"Patterntable:    %d bytes": @"Tabla patrones:  %d bytes",
        @"Patterns:        %d bytes": @"Patrones:        %d bytes",
        @"Instruments:     %d bytes": @"Instrumentos:    %d bytes",
        @"Tables:          %d bytes": @"Tablas:          %d bytes",
        @"Total size:      %d bytes": @"Tamaño total:    %d bytes",
        @"SELECT FORMAT TO SAVE IN: (CURSORS=MOVE, ENTER=ACCEPT, ESC=CANCEL)": @"FORMATO DE SALIDA: (FLECHAS=MOVER, ENTER=ACEPTAR, ESC=CANCELAR)",
        @"SID - SIDPlay music file format          ": @"SID - música para SIDPlay                ",
        @"PRG - C64 native format                  ": @"PRG - formato nativo de la C64           ",
        @"BIN - Raw binary format (no startaddress)": @"BIN - binario crudo (sin dirección)",
        @"NO SONGS, NO DATA TO SAVE!": @"¡NO HAY SUBTEMAS NI DATOS PARA GUARDAR!",
        @"OUT OF MEMORY IN PACKER/RELOCATOR!": @"¡SIN MEMORIA EN EL EXPORTADOR!",
        @"COULD NOT OPEN PLAYROUTINE!": @"¡NO SE PUDO ABRIR EL REPRODUCTOR!",
        @"ILLEGAL SONG RESTART POSITION! (SUBTUNE %02X, CHANNEL %d)": @"¡POSICIÓN DE REINICIO INVÁLIDA! (SUBTEMA %02X, CANAL %d)",
        @"ILLEGAL WAVETABLE COMMAND (ROW %02X, COMMAND %X)": @"COMANDO INVÁLIDO EN LA TABLA DE ONDA (FILA %02X, COMANDO %X)",
        @"TABLE POINTER POINTS TO A JUMP! ": @"¡EL PUNTERO DE TABLA APUNTA A UN SALTO! ",
        @"TABLE EXECUTION OVERFLOWS! ": @"¡LA TABLA SE DESBORDA!     ",
        @"(PATTERN %02X, ROW %02d)": @"(PATRÓN %02X, FILA %02d)",
        @"WAVETABLE CMD (ROW %02X, ": @"COMANDO DE TABLA DE ONDA (FILA %02X, ",
        @"(INSTRUMENT %02X, ": @"(INSTRUMENTO %02X, ",
        @"WAVE": @"ONDA",
        @"PULSE": @"PULSO",
        @"FILTER": @"FILTRO",
        @"PATTERN %02X IS TOO COMPLEX (OVER 256 BYTES PACKED)!": @"¡EL PATRÓN %02X ES DEMASIADO COMPLEJO (MÁS DE 256 BYTES)!",
      };
      tr_cache = [NSMutableDictionary dictionary];
    }
    NSString *k = [NSString stringWithUTF8String:english];
    NSString *v = k ? tr_es[k] : nil;
    if (!v) return english;
    NSData *d = tr_cache[k];
    if (!d)
    {
      d = [v dataUsingEncoding:NSISOLatin1StringEncoding allowLossyConversion:YES];
      NSMutableData *z = [d mutableCopy]; [z appendBytes:"\0" length:1];
      d = z; tr_cache[k] = d;
    }
    return (const char *)[d bytes];
  }
}

int skin_isyes(int key)
{
  return (key == 'y') || (key == 'Y') || (es() && ((key == 's') || (key == 'S')));
}

int skin_spanish(void) { return skin_active && es(); }

// ------------------------------------------------------------------ files from the Finder and drag and drop

// sdl12-compat drops the SDL 3 "drop file" events (double click on a document in the
// Finder, or a file dragged onto the window). They are read directly from SDL 3.
#define SDL3_EVENT_DROP_FILE 0x1000
typedef bool (*sdl3_watch_fn)(void *userdata, void *event);
static int sdl3_hooked = 0;

static void takedrop(const void *ev)
{
  const char *data = *(const char * const *)((const unsigned char *)ev + 40);   // SDL_DropEvent.data
  if (data && *data) { snprintf(pend_open, sizeof pend_open, "%s", data); pending |= 16; }
}

// mouse wheel / trackpad (SDL 3 SDL_MouseWheelEvent: float y at byte 28; macOS already applies
// the "natural scrolling" setting to it)
#define SDL3_EVENT_MOUSE_WHEEL 0x403

static bool sdl3_watch(void *userdata, void *ev)
{
  unsigned int type = *(const unsigned int *)ev;
  if (type == SDL3_EVENT_DROP_FILE) takedrop(ev);
  if (type == SDL3_EVENT_MOUSE_WHEEL)
  {
    float y = *(const float *)((const unsigned char *)ev + 28);
    if (y == y && y > -100 && y < 100) wheel_acc += y;
  }
  return true;
}

static void hooksdl3(void)
{
  if (sdl3_hooked) return;
  sdl3_hooked = 1;
  void *h = NULL;
  for (uint32_t i = 0; i < _dyld_image_count(); i++)
  {
    const char *n = _dyld_get_image_name(i);
    if (n && strstr(n, "libSDL3")) { h = dlopen(n, RTLD_NOLOAD | RTLD_LAZY); break; }
  }
  if (!h) return;
  bool (*addwatch)(sdl3_watch_fn, void *) = dlsym(h, "SDL_AddEventWatch");
  int (*peep)(void *, int, int, unsigned int, unsigned int) = dlsym(h, "SDL_PeepEvents");
  // files that arrived while launching (double click on a .sng with Cabrita closed)
  if (peep)
  {
    unsigned char ev[128];
    while (peep(ev, 1, 2 /* SDL_GETEVENT */, SDL3_EVENT_DROP_FILE, SDL3_EVENT_DROP_FILE) == 1) takedrop(ev);
  }
  if (addwatch) addwatch(sdl3_watch, NULL);
}

void skin_recent(const char *path)
{
  if (!skin_active || !path || !*path) return;
  @autoreleasepool
  {
    NSString *p = [NSString stringWithUTF8String:path];
    if (![p isAbsolutePath])
      p = [[[NSFileManager defaultManager] currentDirectoryPath] stringByAppendingPathComponent:p];
    [[NSDocumentController sharedDocumentController] noteNewRecentDocumentURL:[NSURL fileURLWithPath:p]];
  }
}

// The app is started by SDLMain (sdl12-compat), whose application:openFile: ignores
// documents on current macOS. Replace it before the app runs (+load), so a .sng opened
// from the Finder (or dropped on the Dock icon) reaches the editor.
static BOOL gs_openFile(id self, SEL _cmd, NSApplication *app, NSString *file)
{
  if (file) { snprintf(pend_open, sizeof pend_open, "%s", [file fileSystemRepresentation]); pending |= 16; }
  return YES;
}

static void gs_openFiles(id self, SEL _cmd, NSApplication *app, NSArray *files)
{
  if ([files count]) gs_openFile(self, _cmd, app, files[0]);
  [app replyToOpenOrPrint:NSApplicationDelegateReplySuccess];
}

@interface GSkinLoader : NSObject
@end
@implementation GSkinLoader
+ (void)load
{
  Class c = NSClassFromString(@"SDLMain");
  if (!c) return;
  class_replaceMethod(c, @selector(application:openFile:), (IMP)gs_openFile, "c@:@@");
  class_replaceMethod(c, @selector(application:openFiles:), (IMP)gs_openFiles, "v@:@@");
}
@end

// ------------------------------------------------------------------ MIDI import
//
// Archivo > Importar MIDI…: pick a .mid, assign each track to an SID voice and a timbre,
// and Cabrita writes a .sng (16th-note rows, velocity as volume, mod wheel as vibrato,
// the MIDI tempo, silence at the end) and opens it.

typedef struct { int start, dur, note, vel; } MNOTE;     // ticks
enum { T_PULSE, T_SAW, T_TRI, T_NOISE, T_PT, T_SAWOCT, T_KICK, NTIMBRES };

@interface GImpTrack : NSObject
{
@public
  NSString *name;
  int channel, nnotes, cap, hascc, lo, hi;
  MNOTE *notes;
}
@end
@implementation GImpTrack
- (void)addNote:(int)start dur:(int)dur note:(int)note vel:(int)vel
{
  if (nnotes == cap) { cap = cap ? cap * 2 : 256; notes = realloc(notes, cap * sizeof(MNOTE)); }
  MNOTE n = { start, dur, note, vel }; notes[nnotes++] = n;
  if (nnotes == 1 || note < lo) lo = note;
  if (nnotes == 1 || note > hi) hi = note;
}
- (void)dealloc { free(notes); }
@end

static NSMutableArray<GImpTrack *> *imp_tracks = nil;
static int imp_ppq = 480, imp_num = 4, imp_den = 4;
static double imp_bpm = 120.0;
static NSString *imp_path = nil;
static NSWindow *impwin;
static NSMutableArray<NSPopUpButton *> *imp_voice = nil, *imp_timbre = nil;
static NSPopUpButton *imp_clock = nil;
#define IMP_MAX 512
static int imp_vsel[IMP_MAX], imp_tsel[IMP_MAX], imp_ntsc = 1, imp_vibon = 1, imp_free = 0;
static NSButton *imp_freebox = nil;
static NSButton *imp_vib = nil;

static int vlq(const uint8_t *b, int len, int *i)
{
  int v = 0;
  while (*i < len) { int c = b[(*i)++]; v = (v << 7) | (c & 0x7f); if (!(c & 0x80)) break; }
  return v;
}

static BOOL parsemidi(NSData *data)
{
  const uint8_t *d = [data bytes]; int len = (int)[data length];
  if (len < 14 || memcmp(d, "MThd", 4)) return NO;
  int format = (d[8] << 8) | d[9], ntr = (d[10] << 8) | d[11];
  imp_ppq = (d[12] << 8) | d[13];
  if (imp_ppq <= 0 || (imp_ppq & 0x8000)) return NO;      // SMPTE timing not supported
  imp_bpm = 120.0; imp_num = 4; imp_den = 4;
  BOOL tempo = NO;
  imp_tracks = [NSMutableArray array];
  int pos = 8 + ((d[4] << 24) | (d[5] << 16) | (d[6] << 8) | d[7]);
  for (int t = 0; t < ntr && pos + 8 <= len; t++)
  {
    int tl = (d[pos + 4] << 24) | (d[pos + 5] << 16) | (d[pos + 6] << 8) | d[pos + 7];
    const uint8_t *b = d + pos + 8; int bl = MIN(tl, len - pos - 8);
    pos += 8 + tl;
    // one track per MIDI channel found in this chunk (format 0 has them all in one chunk)
    GImpTrack *bych[16] = { nil };
    NSString *tname = nil;
    int open_start[16][128], open_vel[16][128];
    for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) open_start[c][n] = -1;
    int i = 0, tick = 0, st = 0;
    while (i < bl)
    {
      tick += vlq(b, bl, &i);
      if (i >= bl) break;
      int c = b[i];
      if (c == 0xff)
      {
        int ty = b[i + 1]; i += 2; int l = vlq(b, bl, &i);
        if (ty == 3 && !tname && l > 0) tname = [[NSString alloc] initWithBytes:b + i length:MIN(l, bl - i) encoding:NSISOLatin1StringEncoding];
        if (ty == 0x51 && l == 3 && !tempo) { imp_bpm = 60000000.0 / ((b[i] << 16) | (b[i + 1] << 8) | b[i + 2]); tempo = YES; }
        if (ty == 0x58 && l >= 2) { imp_num = b[i]; imp_den = 1 << b[i + 1]; }
        i += l; continue;
      }
      if (c == 0xf0 || c == 0xf7) { i++; int l = vlq(b, bl, &i); i += l; continue; }
      if (c & 0x80) { st = c; i++; }
      int hi = st & 0xf0, ch = st & 15, a1 = (i < bl) ? b[i] : 0, a2 = 0;
      int n = (hi == 0xc0 || hi == 0xd0) ? 1 : 2;
      if (n == 2) a2 = (i + 1 < bl) ? b[i + 1] : 0;
      i += n;
      if (!bych[ch] && (hi == 0x90 || hi == 0xb0))
      {
        bych[ch] = [[GImpTrack alloc] init]; bych[ch]->channel = ch;
      }
      GImpTrack *tr = bych[ch];
      if (hi == 0x90 && a2 > 0) { open_start[ch][a1 & 127] = tick; open_vel[ch][a1 & 127] = a2; }
      else if ((hi == 0x80 || hi == 0x90) && open_start[ch][a1 & 127] >= 0)
      {
        int s = open_start[ch][a1 & 127];
        [tr addNote:s dur:MAX(1, tick - s) note:a1 & 127 vel:open_vel[ch][a1 & 127]];
        open_start[ch][a1 & 127] = -1;
      }
      else if (hi == 0xb0 && a1 == 1 && a2 > 0) tr->hascc = 1;
    }
    int count = 0; for (int ch = 0; ch < 16; ch++) if (bych[ch] && bych[ch]->nnotes) count++;
    for (int ch = 0; ch < 16; ch++)
    {
      GImpTrack *tr = bych[ch];
      if (!tr || !tr->nnotes) continue;
      NSString *base = tname.length ? tname : [NSString stringWithFormat:L(@"Pista %d", @"Track %d"), t + 1];
      tr->name = (count > 1 || format == 0) ? [NSString stringWithFormat:@"%@ (%@ %d)", base, L(@"canal", @"ch."), ch + 1] : base;
      [imp_tracks addObject:tr];
    }
  }
  // Logic and other DAWs often export one track per region: join tracks with the same name
  NSMutableArray<GImpTrack *> *merged = [NSMutableArray array];
  NSMutableDictionary *byname = [NSMutableDictionary dictionary];
  for (GImpTrack *tr in imp_tracks)
  {
    NSString *key = [NSString stringWithFormat:@"%@|%d", tr->name, tr->channel];
    GImpTrack *m = byname[key];
    if (!m) { byname[key] = tr; [merged addObject:tr]; continue; }
    for (int k = 0; k < tr->nnotes; k++) [m addNote:tr->notes[k].start dur:tr->notes[k].dur note:tr->notes[k].note vel:tr->notes[k].vel];
    m->hascc |= tr->hascc;
  }
  imp_tracks = merged;
  // default choices: drums (channel 10) -> noise on voice 3; the first three others by register
  int assigned = 0;
  for (int i = 0; i < (int)[imp_tracks count] && i < IMP_MAX; i++)
  {
    GImpTrack *tr = imp_tracks[i];
    NSString *u = [tr->name uppercaseString];
    int avg = (tr->lo + tr->hi) / 2, t = (avg < 48) ? T_TRI : T_PULSE;
    #define HAS(w) ([u rangeOfString:@w].location != NSNotFound)
    if (HAS("SAW") || HAS("SIERRA")) t = T_SAW;
    if (HAS("PULSE") || HAS("PULSO") || HAS("SQUARE")) t = T_PULSE;
    if (HAS("TRI")) t = T_TRI;
    if (HAS("PT") && !HAS("PULSE")) t = T_PT;
    if (HAS("BASS") || HAS("BAJO")) t = HAS("SAW") ? T_SAW : T_TRI;
    BOOL melodic = HAS("SAW") || HAS("SIERRA") || HAS("PULSE") || HAS("PULSO") || HAS("SQUARE") || HAS("TRI") || HAS("BASS") || HAS("BAJO");
    if (HAS("NOISE") || HAS("RUIDO") || HAS("DRUM") || HAS("PERC") || HAS("HAT") || HAS("SNARE") || (tr->channel == 9 && !melodic)) t = T_NOISE;
    if (HAS("KICK") || HAS("BOMBO")) t = T_KICK;
    #undef HAS
    imp_vsel[i] = 0; imp_tsel[i] = t;
  }
  // voices: the first drum track on voice 3; melodic tracks on the free voices, in order
  int nimp = (int)MIN([imp_tracks count], IMP_MAX), drum = -1;
  for (int i = 0; i < nimp && drum < 0; i++) if (imp_tsel[i] == T_NOISE || imp_tsel[i] == T_KICK) drum = i;
  if (drum >= 0) imp_vsel[drum] = 3;
  for (int i = 0; i < nimp && assigned < (drum >= 0 ? 2 : 3); i++)
    if (imp_tsel[i] != T_NOISE && imp_tsel[i] != T_KICK) imp_vsel[i] = ++assigned;
  return [imp_tracks count] > 0;
}

static NSString *notename(int n)
{
  static const char *nm[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
  return [NSString stringWithFormat:@"%s%d", nm[n % 12], n / 12 - 1];
}


// ---- .sng writer

typedef struct { unsigned char note, ins, cmd, data; } CELL;
#define REST_ 0xbd
#define KEYOFF_ 0xbe

static int imp_generate(NSString *out, NSString **error)
{
  int ntr = (int)[imp_tracks count];
  int ntsc = imp_ntsc;
  BOOL vib = imp_vibon;
  if (ntr > IMP_MAX) ntr = IMP_MAX;
  int *voice = imp_vsel, *timbre = imp_tsel;                     // voice 0 = none, 1..3

  // rows of 16th notes
  int lastrow = 0;
  for (int i = 0; i < ntr; i++) if (voice[i])
    for (int k = 0; k < imp_tracks[i]->nnotes; k++)
    {
      MNOTE *n = &imp_tracks[i]->notes[k];
      int e = (int)ceil((n->start + n->dur) * 4.0 / imp_ppq);
      if (e > lastrow) lastrow = e;
    }
  if (!lastrow) { *error = L(@"No hay notas en las pistas elegidas.", @"The chosen tracks have no notes."); return 0; }
  int bar = MAX(4, imp_num * 16 / MAX(1, imp_den));
  int rows = ((lastrow + bar - 1) / bar) * bar;
  CELL *cells = calloc(3 * rows, sizeof(CELL));
  for (int c = 0; c < 3 * rows; c++) cells[c].note = REST_;
  int *owner = calloc(3 * rows, sizeof(int));       // track+1 that owns the note row (priority)

  // tables
  unsigned char wl[255], wr[255], pl[16], pr[16], sl[255], sr[255];
  int nw = 0, np = 0, ns = 0;
  // speed: funktempo pair and vibrato
  double fps = ntsc ? 1022727.0 / 17095 : 985248.0 / 19656, f = fps * 60.0 / (imp_bpm * 4.0);
  // the nearest natural tempo: whole frames per row, or two alternating (half steps)
  double f2 = round(f * 2.0) / 2.0;
  int ta = (int)ceil(f2), tb = (int)floor(f2);
  ta = MAX(3, MIN(127, ta)); tb = MAX(3, MIN(127, tb));
  sl[ns] = ta; sr[ns] = tb; ns++; int sp_funk = ns;
  sl[ns] = 0x83; sr[ns] = 3; ns++; int sp_vib = ns;
  pl[np] = 0x88; pr[np] = 0; np++; pl[np] = 0xff; pr[np] = 0; np++; int p50 = 1;
  pl[np] = 0x84; pr[np] = 0; np++; pl[np] = 0xff; pr[np] = 0; np++; int p25 = 3;

  int wave_of[NTIMBRES][2] = { { 0 } };
  static const unsigned char wf[NTIMBRES] = { 0x41, 0x21, 0x11, 0x81, 0x51, 0x21, 0x41 };
  #define W(a, b) do { wl[nw] = (a); wr[nw] = (b); nw++; } while (0)
  for (int t = 0; t < NTIMBRES; t++)
    for (int sh = 0; sh < 2; sh++)
    {
      wave_of[t][sh] = nw + 1;
      unsigned char w = wf[t], rel = (t == T_NOISE) ? 0x0c : 0;
      if (t == T_KICK)
      { W(0x41, 0x18); W(0x41, 0x11); W(0x41, 0x0c); W(0x21, 0x07); W(0x21, 0x03); W(0x21, 0x00); W(0x00, 0x00); W(0x20, 0x00); W(0xff, 0); }
      else if (t == T_SAWOCT)
      { int r0 = nw + 1; W(0x21, 0); W(0x00, 0x0c); W(0x00, 0); W(0xff, r0 + 1); }
      else if (sh)
      { W(w, rel); W(0, rel); W(0, rel); W(0, rel); W(w & 0xfe, rel); W(0xff, 0); }
      else
      { W(w, rel); W(0xff, 0); }
    }
  #undef W

  // instruments: (timbre, short, vibrato)
  int insnum[NTIMBRES][2][2] = { { { 0 } } }, nins = 0;
  unsigned char ins[63][25];
  static const char *tname_[NTIMBRES] = { "PULSO", "SIERRA", "TRIANGULO", "RUIDO", "PULSO+TRI", "SIERRA+8VA", "BOMBO" };
  #define INS(t, sh, v) ({ int _t = (t), _s = (sh), _v = (v); \
    if (!insnum[_t][_s][_v] && nins < 63) { \
      unsigned char *q = ins[nins]; memset(q, 0, 25); \
      q[0] = 0x00; q[1] = (_t == T_KICK) ? 0xf6 : 0xf1; q[2] = wave_of[_t][_s]; \
      q[3] = (_t == T_PT) ? p25 : (_t == T_PULSE || _t == T_KICK) ? p50 : 0; \
      q[5] = _v ? sp_vib : 0; q[6] = _v ? 4 : 0; q[7] = 2; q[8] = 0x09; \
      snprintf((char *)q + 9, 16, "%s%s%s", tname_[_t], _s ? " C" : "", _v ? " V" : ""); \
      insnum[_t][_s][_v] = ++nins; } \
    insnum[_t][_s][_v]; })

  // notes: later starts cut earlier ones; on the same row the first track wins; chords keep the top note
  for (int v = 1; v <= 3; v++)
  {
    CELL *cv = cells + (v - 1) * rows; int *ow = owner + (v - 1) * rows;
    int *endrow = calloc(rows, sizeof(int));
    for (int i = 0; i < ntr; i++)
    {
      if (voice[i] != v) continue;
      GImpTrack *tr = imp_tracks[i];
      for (int k = 0; k < tr->nnotes; k++)
      {
        MNOTE *n = &tr->notes[k];
        int r = (int)lround(n->start * 4.0 / imp_ppq);
        if (r < 0 || r >= rows) continue;
        if (ow[r] && ow[r] != i + 1) continue;                       // an earlier track owns this row
        if (ow[r] == i + 1 && cv[r].note != REST_ && cv[r].note != KEYOFF_)
        {
          int prev = cv[r].note - 0x60 + 12;
          if (timbre[i] == T_KICK || timbre[i] == T_TRI ? n->note >= prev : n->note <= prev) continue;
        }
        double durrows = n->dur * 4.0 / imp_ppq;
        int t = timbre[i], sh = durrows < 1.0 && t != T_SAWOCT && t != T_KICK;
        int midi = n->note;
        int idx = midi - 12;
        if (t == T_NOISE) idx = MIN(idx, 95) - 12;
        idx = MAX(0, MIN(idx, 0xbc - 0x60));
        cv[r].note = 0x60 + idx;
        cv[r].ins = INS(t, sh, vib && tr->hascc && t != T_NOISE && t != T_KICK);
        int sus = (t == T_PT || t == T_SAWOCT || t == T_KICK) ? 15 : MAX(1, MIN(15, (int)lround(n->vel * 15.0 / 127.0)));
        cv[r].cmd = 6; cv[r].data = (sus << 4) | ((t == T_KICK) ? 6 : 1);
        ow[r] = i + 1;
        endrow[r] = r + MAX(1, (int)ceil(durrows - 1e-6));
      }
    }
    // key-offs where a note ends before the next one
    int last = -1;
    for (int r = 0; r <= rows; r++)
    {
      if (r < rows && (cv[r].note == REST_ || cv[r].note == KEYOFF_)) continue;
      if (last >= 0)
      {
        int e = endrow[last];
        if (e < r && e < rows && cv[e].note == REST_) cv[e].note = KEYOFF_;
      }
      last = r;
    }
    free(endrow);
  }
  free(owner);

  // tempo command at row 0 (a free command column; else the first voice's)
  { int put = 0;
    for (int v = 0; v < 3 && !put; v++) if (!cells[v * rows].cmd) { cells[v * rows].cmd = 0x0e; cells[v * rows].data = sp_funk; put = 1; }
    if (!put) { cells[0].cmd = 0x0e; cells[0].data = sp_funk; } }

  // patterns (dedup), pattern length chosen so that it fits GoatTracker's limits
  NSMutableData *pdata = nil; NSMutableArray *patterns = nil; NSMutableArray *order[3];
  int plen = 0;
  for (int L = bar; L <= 128 && !plen; L *= 2)
  {
    if (rows / L > 250) continue;
    NSMutableDictionary *seen = [NSMutableDictionary dictionary];
    patterns = [NSMutableArray array];
    for (int v = 0; v < 3; v++) order[v] = [NSMutableArray array];
    for (int v = 0; v < 3; v++)
      for (int r0 = 0; r0 < rows; r0 += L)
      {
        int len = MIN(L, rows - r0);
        NSData *pd = [NSData dataWithBytes:cells + v * rows + r0 length:len * sizeof(CELL)];
        NSNumber *idx = seen[pd];
        if (!idx) { idx = @([patterns count]); seen[pd] = idx; [patterns addObject:pd]; }
        [order[v] addObject:idx];
      }
    if ([patterns count] + 1 <= 208) plen = L;
  }
  free(cells);
  if (!plen) { *error = L(@"El proyecto es demasiado largo o variado para los límites de GoatTracker (208 patrones).",
                          @"The song is too long or varied for GoatTracker's limits (208 patterns)."); return 0; }
  // silence at the end: the song stops instead of starting over
  CELL sil[16]; for (int r = 0; r < 16; r++) { sil[r].note = REST_; sil[r].ins = sil[r].cmd = sil[r].data = 0; }
  sil[0].note = KEYOFF_;
  int silidx = (int)[patterns count]; [patterns addObject:[NSData dataWithBytes:sil length:sizeof sil]];

  // write GTS5
  NSMutableData *o = [NSMutableData data];
  #define B(x) do { unsigned char _b = (unsigned char)(x); [o appendBytes:&_b length:1]; } while (0)
  [o appendBytes:"GTS5" length:4];
  char nm[32] = { 0 };
  NSString *title = [[[imp_path lastPathComponent] stringByDeletingPathExtension] uppercaseString];
  [title getCString:nm maxLength:32 encoding:NSISOLatin1StringEncoding];
  [o appendBytes:nm length:32];
  char zero[32] = { 0 }; [o appendBytes:zero length:32]; [o appendBytes:zero length:32];
  B(1);
  for (int v = 0; v < 3; v++)
  {
    B([order[v] count] + 2);
    for (NSNumber *n in order[v]) B([n intValue]);
    B(silidx); B(0xff); B([order[v] count]);            // restart at the silence
  }
  B(nins); for (int i = 0; i < nins; i++) [o appendBytes:ins[i] length:25];
  B(nw); [o appendBytes:wl length:nw]; [o appendBytes:wr length:nw];
  B(np); [o appendBytes:pl length:np]; [o appendBytes:pr length:np];
  B(0);
  B(ns); [o appendBytes:sl length:ns]; [o appendBytes:sr length:ns];
  B([patterns count]);
  for (NSData *pd in patterns)
  {
    B([pd length] / sizeof(CELL) + 1);
    [o appendData:pd];
    B(0xff); B(0); B(0); B(0);
  }
  // Cabrita settings block
  unsigned long mhz = 440000;
  [o appendBytes:"CBRT" length:4];
  B(2); B(ntsc); B(0); B(1); B(0x00); B(0x0f);
  B(mhz & 0xff); B((mhz >> 8) & 0xff); B((mhz >> 16) & 0xff); B((mhz >> 24) & 0xff);
  B(1); B(1); B(1);
  { unsigned cb = imp_free ? (unsigned)lround(imp_bpm * 100.0) : 0;   // version 2: free tempo only if asked
    if (cb > 65535) cb = 0;
    B(cb & 0xff); B(cb >> 8); B(4); }
  #undef B
  if (![o writeToFile:out atomically:YES]) { *error = L(@"No se pudo guardar el proyecto.", @"Could not save the project."); return 0; }
  return 1;
}

@interface GImpTarget : NSObject
@end
static GImpTarget *imptarget = nil;
@implementation GImpTarget
- (void)cancel:(id)sender { [impwin orderOut:nil]; }
- (void)doImport:(id)sender
{
  BOOL any = NO;
  for (int i = 0; i < (int)[imp_voice count]; i++)
  {
    imp_vsel[i] = (int)[imp_voice[i] indexOfSelectedItem]; imp_tsel[i] = (int)[imp_timbre[i] indexOfSelectedItem];
    if (imp_vsel[i]) any = YES;
  }
  imp_ntsc = [imp_clock indexOfSelectedItem] == 0;
  imp_vibon = [imp_vib state] == NSControlStateValueOn;
  imp_free = [imp_freebox state] == NSControlStateValueOn;
  if (!any) { NSBeep(); return; }
  NSSavePanel *sp = [NSSavePanel savePanel];
  [sp setDirectoryURL:[NSURL fileURLWithPath:[imp_path stringByDeletingLastPathComponent]]];
  [sp setNameFieldStringValue:[[[imp_path lastPathComponent] stringByDeletingPathExtension] stringByAppendingPathExtension:@"sng"]];
  UTType *ty = [UTType typeWithFilenameExtension:@"sng"]; if (ty) [sp setAllowedContentTypes:@[ty]];
  [sp setMessage:L(@"Guardar el proyecto importado", @"Save the imported project")];
  if ([sp runModal] != NSModalResponseOK) return;
  NSString *err = nil;
  if (!imp_generate([[sp URL] path], &err))
  {
    NSAlert *a = [[NSAlert alloc] init]; [a setMessageText:L(@"No se pudo importar", @"Import failed")];
    [a setInformativeText:err ?: @""]; [a runModal]; return;
  }
  [impwin orderOut:nil];
  snprintf(pend_open, sizeof pend_open, "%s", [[sp URL] fileSystemRepresentation]); pending |= 16;
}
@end

static void showimport(NSString *path)
{
  const THEME *t = &themes[theme];
  NSData *data = [NSData dataWithContentsOfFile:path];
  if (!data || !parsemidi(data))
  {
    NSAlert *a = [[NSAlert alloc] init]; [a setMessageText:L(@"No se pudo leer el MIDI", @"Could not read the MIDI file")];
    [a setInformativeText:L(@"El archivo no es un MIDI estándar con notas.", @"The file is not a standard MIDI file with notes.")];
    [a runModal]; return;
  }
  imp_path = path;
  if (!imptarget) imptarget = [[GImpTarget alloc] init];
  int n = (int)MIN([imp_tracks count], IMP_MAX), shown = MIN(n, 12);
  CGFloat W = 780, rowh = 34, H = 336 + shown * rowh;
  [impwin orderOut:nil];
  impwin = themedwindow(W, H, L(@"Importar MIDI", @"Import MIDI"));
  NSView *v = [impwin contentView];
  NSImageView *icon = [NSImageView imageViewWithImage:[NSApp applicationIconImage]];
  [icon setFrame:NSMakeRect(28, H - 40 - 56, 56, 56)]; [v addSubview:icon];
  NSTextField *ttl = label(L(@"Importar MIDI", @"Import MIDI"), rounded(24, NSFontWeightBold), ncol(t->title), NSTextAlignmentLeft);
  [ttl setFrame:NSMakeRect(96, H - 76, 600, 32)]; [v addSubview:ttl];
  NSTextField *sub = label([NSString stringWithFormat:L(@"%@ · %d pistas · %.1f BPM · %d/%d", @"%@ · %d tracks · %.1f BPM · %d/%d"),
                            [path lastPathComponent], (int)[imp_tracks count], imp_bpm, imp_num, imp_den],
                           [NSFont systemFontOfSize:12], ncol(t->dim), NSTextAlignmentLeft);
  [sub setFrame:NSMakeRect(96, H - 98, 620, 18)]; [v addSubview:sub];
  GSkinBand *band = [[GSkinBand alloc] initWithFrame:NSMakeRect(28, H - 130, W - 56, 10)];
  [v addSubview:band];

  NSArray *hdr = @[ L(@"Pista", @"Track"), L(@"Notas", @"Notes"), L(@"Voz del SID", @"SID voice"), L(@"Timbre", @"Timbre") ];
  CGFloat hx[] = { 28, 290, 470, 590 };
  for (int i = 0; i < 4; i++)
  {
    NSTextField *h = label(hdr[i], rounded(12, NSFontWeightSemibold), ncol(t->accent), NSTextAlignmentLeft);
    [h setFrame:NSMakeRect(hx[i], H - 160, 160, 18)]; [v addSubview:h];
  }
  imp_voice = [NSMutableArray array]; imp_timbre = [NSMutableArray array];
  NSScrollView *sv = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 166, W, shown * rowh)];
  [sv setDrawsBackground:NO]; [sv setHasVerticalScroller:n > shown]; [sv setBorderType:NSNoBorder];
  NSView *list = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, W - 20, n * rowh)];
  [sv setDocumentView:list]; [v addSubview:sv];
  [list scrollPoint:NSMakePoint(0, n * rowh)];
  NSView *v_ = v;
  for (int i = 0; i < n; i++)
  {
    GImpTrack *tr = imp_tracks[i];
    NSView *v = list;
    CGFloat y = (n - 1 - i) * rowh + 4;
    NSTextField *nm = label(tr->name, [NSFont systemFontOfSize:13], ncol(t->text), NSTextAlignmentLeft);
    [nm setLineBreakMode:NSLineBreakByTruncatingTail];
    [nm setFrame:NSMakeRect(28, y + 4, 254, 18)]; [v addSubview:nm];
    NSString *info = [NSString stringWithFormat:@"%d · %@–%@%@", tr->nnotes, notename(tr->lo), notename(tr->hi), tr->hascc ? L(@" · rueda", @" · wheel") : @""];
    info = [info stringByAppendingFormat:@" · c.%d", tr->channel + 1];
    NSTextField *in = label(info, [NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightRegular], ncol(t->dim), NSTextAlignmentLeft);
    [in setFrame:NSMakeRect(290, y + 4, 170, 18)]; [v addSubview:in];
    NSPopUpButton *pv = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(466, y, 112, 26) pullsDown:NO];
    [pv addItemsWithTitles:@[ L(@"No importar", @"Skip"), L(@"Voz 1", @"Voice 1"), L(@"Voz 2", @"Voice 2"), L(@"Voz 3", @"Voice 3") ]];
    NSPopUpButton *pt = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(586, y, 150, 26) pullsDown:NO];
    [pt addItemsWithTitles:@[ L(@"Pulso", @"Pulse"), L(@"Diente de sierra", @"Sawtooth"), L(@"Triángulo", @"Triangle"),
                              L(@"Ruido (percusión)", @"Noise (drums)"), L(@"Pulso + triángulo", @"Pulse + triangle"),
                              L(@"Sierra + octava", @"Saw + octave"), L(@"Bombo", @"Kick drum") ]];
    [pv selectItemAtIndex:imp_vsel[i]]; [pt selectItemAtIndex:imp_tsel[i]];
    [imp_voice addObject:pv]; [imp_timbre addObject:pt];
    [v addSubview:pv]; [v addSubview:pt];
  }
  v = v_;
  NSTextField *lc = label(L(@"Reloj", @"Clock"), rounded(13, NSFontWeightSemibold), ncol(t->text), NSTextAlignmentLeft);
  [lc setFrame:NSMakeRect(28, 131, 60, 20)]; [v addSubview:lc];
  imp_clock = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(86, 126, 150, 28) pullsDown:NO];
  [imp_clock addItemsWithTitles:@[ @"NTSC (60 Hz)", @"PAL (50 Hz)" ]]; [v addSubview:imp_clock];
  imp_vib = [NSButton checkboxWithTitle:L(@"Vibrato donde se usa la rueda de modulación", @"Vibrato where the mod wheel is used") target:nil action:nil];
  [imp_vib setState:NSControlStateValueOn]; [imp_vib setFrame:NSMakeRect(256, 129, 400, 22)]; [v addSubview:imp_vib];
  {
    double fps = 1022727.0 / 17046, f = fps * 60.0 / (imp_bpm * 4.0), f2 = round(f * 2.0) / 2.0;
    imp_freebox = [NSButton checkboxWithTitle:[NSString stringWithFormat:L(@"Tempo libre: %@ BPM exactos (temporizador CIA; si no, el natural más cercano, %@)",
                                                                           @"Free tempo: exactly %@ BPM (CIA timer; otherwise the nearest natural one, %@)"),
                                               num(imp_bpm, 2), num(fps * 60.0 / (f2 * 4.0), 2)] target:nil action:nil];
    [imp_freebox setState:NSControlStateValueOff];
    [imp_freebox setFrame:NSMakeRect(28, 98, W - 56, 22)]; [v addSubview:imp_freebox];
  }
  NSTextField *nota = label(L(@"Cada voz del SID toca una nota a la vez: si dos pistas comparten voz, manda la de más arriba.",
                              @"Each SID voice plays one note at a time: if two tracks share a voice, the upper one wins."),
                            [NSFont systemFontOfSize:11], ncol(t->dim), NSTextAlignmentLeft);
  [nota setFrame:NSMakeRect(28, 24, W - 340, 32)]; [nota setLineBreakMode:NSLineBreakByWordWrapping]; [[nota cell] setWraps:YES]; [v addSubview:nota];
  NSButton *cancel = [NSButton buttonWithTitle:L(@"Cancelar", @"Cancel") target:imptarget action:@selector(cancel:)];
  NSButton *ok = [NSButton buttonWithTitle:L(@"Importar…", @"Import…") target:imptarget action:@selector(doImport:)];
  [ok setKeyEquivalent:@"\r"];
  [cancel setFrame:NSMakeRect(W - 300, 22, 130, 32)]; [ok setFrame:NSMakeRect(W - 160, 22, 130, 32)];
  [v addSubview:cancel]; [v addSubview:ok];
  [impwin center];
  if (getenv("CABRITA_IMPORTAR_CAPTURA")) return;        // offscreen test: never shown
  [impwin makeKeyAndOrderFront:nil];
}

void skin_importmidi(void)
{
  @autoreleasepool
  {
    NSOpenPanel *op = [NSOpenPanel openPanel];
    UTType *mid = [UTType typeWithFilenameExtension:@"mid"];
    if (mid) [op setAllowedContentTypes:@[mid]];
    [op setMessage:L(@"Elegí un archivo MIDI para importar", @"Choose a MIDI file to import")];
    if ([op runModal] != NSModalResponseOK || ![op URL]) return;
    showimport([[op URL] path]);
  }
}

// cabrita --importar-midi in.mid out.sng [voice:timbre per track, e.g. 1:0 0 3:3] [pal]
// Runs with no window and exits; used to test the import without showing the app.
void skin_importcli(int argc, char **argv)
{
  if (argc >= 3 && !strcmp(argv[1], "--verificar")) verifcli(argc, argv);
  // cabrita --captura-ajustes tema.sng salida.png: draws Song Settings offscreen (tests)
  if (argc >= 4 && !strcmp(argv[1], "--captura-ajustes"))
  {
    @autoreleasepool
    {
      setenv("CABRITA_SIN_VENTANA", "1", 1);
      char cwd[1024]; if (!getcwd(cwd, sizeof cwd)) cwd[0] = 0;
      NSString *in = [NSString stringWithUTF8String:argv[2]];
      chdir([[in stringByDeletingLastPathComponent] fileSystemRepresentation]);
      snprintf(songfilename, MAX_FILENAME, "%s", [[in lastPathComponent] UTF8String]);
      extern int loadsong(void);
      loadsong();
      chdir(cwd);
      [NSApplication sharedApplication];
      [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
      loadcfg();
      GSkinMenuTarget *tg = [[GSkinMenuTarget alloc] init];
      [tg showSong:nil];
      NSView *cv = [[songwin contentView] superview] ?: [songwin contentView];
      NSBitmapImageRep *rep = [cv bitmapImageRepForCachingDisplayInRect:[cv bounds]];
      [cv cacheDisplayInRect:[cv bounds] toBitmapImageRep:rep];
      [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithUTF8String:argv[3]] atomically:YES];
    }
    exit(0);
  }
  if (argc < 4 || strcmp(argv[1], "--importar-midi")) return;
  @autoreleasepool
  {
    NSData *d = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:argv[2]]];
    if (!d || !parsemidi(d)) { fprintf(stderr, "importar: no se pudo leer el MIDI\n"); exit(1); }
    imp_path = [NSString stringWithUTF8String:argv[2]];
    int ntr = (int)[imp_tracks count], k = 0;
    for (int a = 4; a < argc; a++)
    {
      if (!strcmp(argv[a], "pal")) { imp_ntsc = 0; continue; }
      if (!strcmp(argv[a], "libre")) { imp_free = 1; continue; }
      int vv = 0, tt = 0;
      if (k < ntr && sscanf(argv[a], "%d:%d", &vv, &tt) >= 1) { imp_vsel[k] = vv; imp_tsel[k] = tt; k++; }
    }
    for (int i = 0; i < ntr; i++)
    {
      GImpTrack *tr = imp_tracks[i];
      printf("%2d  v%d t%d  %4d notas  %s-%s%s  %s\n", i, imp_vsel[i], imp_tsel[i], tr->nnotes,
             [notename(tr->lo) UTF8String], [notename(tr->hi) UTF8String], tr->hascc ? " rueda" : "", [tr->name UTF8String]);
    }
    printf("%.2f BPM %d/%d ppq %d\n", imp_bpm, imp_num, imp_den, imp_ppq);
    const char *cap = getenv("CABRITA_IMPORTAR_CAPTURA");
    if (cap)
    {
      // draw the import window offscreen into a PNG: no Dock icon, no window on screen
      [NSApplication sharedApplication];
      [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
      loadcfg();
      showimport(imp_path);
      NSView *cv = [[impwin contentView] superview] ?: [impwin contentView];
      NSBitmapImageRep *rep = [cv bitmapImageRepForCachingDisplayInRect:[cv bounds]];
      [cv cacheDisplayInRect:[cv bounds] toBitmapImageRep:rep];
      [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithUTF8String:cap] atomically:YES];
    }
    NSString *err = nil;
    if (!imp_generate([NSString stringWithUTF8String:argv[3]], &err)) { fprintf(stderr, "importar: %s\n", [err UTF8String]); exit(1); }
  }
  exit(0);
}

// ------------------------------------------------------------------ verify and export WAV
//
// Archivo > Verificar tema…: saves a copy of the song, exports it with gt2reloc and runs
// the real 6502 player (cabrita-sid) to measure CPU time, delayed attacks (ADSR bug) and
// length; notes out of range are checked on the song data. Archivo > Exportar WAV…
// renders that same .sid with reSID: the WAV sounds exactly like the .sid.

int (*skin_savehook)(const char *dir, const char *name) = NULL;
extern char songfilename[];

static NSWindow *verifwin;
static NSDictionary *verif_res = nil;        // key=value from cabrita-sid
static NSString *verif_err = nil, *verif_wav = nil, *verif_song = nil;
static int verif_badnotes = 0, verif_mode = 0;   // mode 0 verify, 1 WAV
static char verif_where[128];
static int verif_badfilter = 0;                  // Cabrita: filter table rows that wrap the cutoff
static char verif_filtwhere[160];
static volatile int verif_done = 0;
static NSProgressIndicator *verif_spin = nil;

@interface GVerifTarget : NSObject
@end
static GVerifTarget *veriftarget = nil;

static NSString *tooldir(void)
{
  return [[[NSBundle mainBundle] executablePath] stringByDeletingLastPathComponent];
}

static int runtool(NSString *tool, NSArray *args, NSString *cwd, NSString **out)
{
  NSString *path = [tooldir() stringByAppendingPathComponent:tool];
  if (![[NSFileManager defaultManager] isExecutableFileAtPath:path]) { if (out) *out = @""; return -1; }
  NSTask *t = [[NSTask alloc] init];
  [t setExecutableURL:[NSURL fileURLWithPath:path]];
  [t setArguments:args];
  [t setCurrentDirectoryURL:[NSURL fileURLWithPath:cwd]];
  NSPipe *p = [NSPipe pipe];
  [t setStandardOutput:p]; [t setStandardError:[NSFileHandle fileHandleWithNullDevice]];
  if (![t launchAndReturnError:nil]) return -1;
  NSData *d = [[p fileHandleForReading] readDataToEndOfFile];
  [t waitUntilExit];
  if (out) *out = [[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding] ?: @"";
  return [t terminationStatus];
}

// runs on any thread: tema.sng in dir -> tema.sid -> measurements (and the WAV)
static NSDictionary *verifpipeline(NSString *dir, NSString *wav, NSString **err)
{
  NSString *out = nil;
  [[NSFileManager defaultManager] removeItemAtPath:[dir stringByAppendingPathComponent:@"tema.sid"] error:nil];
  runtool(@"gt2reloc", @[ @"tema.sng", @"tema.sid" ], dir, &out);
  if (![[NSFileManager defaultManager] fileExistsAtPath:[dir stringByAppendingPathComponent:@"tema.sid"]])
  {
    *err = L(@"No se pudo exportar el proyecto a .sid (revisalo en Exportar SID / PRG…).",
             @"Could not export the song to .sid (check it in Export SID / PRG…).");
    return nil;
  }
  if (runtool(@"cabrita-sid", @[ @"--verificar", @"tema.sid" ], dir, &out) != 0)
  {
    *err = L(@"No se pudo correr el reproductor del .sid.", @"Could not run the .sid player.");
    return nil;
  }
  NSMutableDictionary *r = [NSMutableDictionary dictionary];
  for (NSString *line in [out componentsSeparatedByString:@"\n"])
  {
    NSRange eq = [line rangeOfString:@"="];
    if (eq.location != NSNotFound) r[[line substringToIndex:eq.location]] = [line substringFromIndex:eq.location + 1];
  }
  // Cabrita: the late attacks come as voice + frame of the .sid; the editor's own player
  // (gt2reloc --filas) says which row each voice had read by then: the note is the last row
  // read at least 2 frames before the attack (hard restart and the .sid's start)
  NSArray *evs = [r[@"eventos"] length] ? [r[@"eventos"] componentsSeparatedByString:@","] : @[];
  if ([evs count])
  {
    long maxf = 0;
    for (NSString *e in evs) { long f = [[e substringFromIndex:[e rangeOfString:@"d"].location + 1] longLongValue]; if (f > maxf) maxf = f; }
    NSString *rows = nil;
    runtool(@"gt2reloc", @[ @"--filas", @"tema.sng", [NSString stringWithFormat:@"%ld", maxf + 8] ], dir, &rows);
    NSMutableArray *pos[6];
    for (int c = 0; c < 6; c++) pos[c] = [NSMutableArray array];
    for (NSString *line in [rows componentsSeparatedByString:@"\n"])
    {
      NSArray *w = [line componentsSeparatedByString:@" "];
      if ([w count] != 4) continue;
      int v = [w[1] intValue];
      if (v >= 1 && v <= 6) [pos[v - 1] addObject:@[ @([w[0] longLongValue]), @([w[2] intValue]), @([w[3] intValue]) ]];
    }
    NSMutableArray *found = [NSMutableArray array];
    for (NSString *e in evs)
    {
      NSRange k = [e rangeOfString:@"d"];
      if (k.location == NSNotFound) continue;
      int v = [[e substringToIndex:k.location] intValue];
      long f = [[e substringFromIndex:k.location + 1] longLongValue];
      if (v < 1 || v > 6) continue;
      NSArray *best = nil;
      for (NSArray *p in pos[v - 1]) { if ([p[0] longLongValue] <= f - 2) best = p; else break; }
      if (best) [found addObject:[NSString stringWithFormat:@"%d:%02X:%02X", v, [best[1] intValue], [best[2] intValue]]];
    }
    r[@"ubicaciones"] = [found componentsJoinedByString:@","];
  }
  if (wav)
  {
    if (runtool(@"cabrita-sid", @[ @"--wav", @"tema.sid", wav ], dir, &out) != 0 ||
        ![[NSFileManager defaultManager] fileExistsAtPath:wav])
    {
      *err = L(@"No se pudo escribir el WAV.", @"Could not write the WAV file.");
      return nil;
    }
  }
  return r;
}

static NSString *mmss(double s)
{
  int t = (int)lround(s);
  return [NSString stringWithFormat:@"%d:%02d", t / 60, t % 60];
}

static NSString *num(double v, int dec)
{
  NSNumberFormatter *f = [[NSNumberFormatter alloc] init];
  [f setNumberStyle:NSNumberFormatterDecimalStyle];
  [f setMinimumFractionDigits:dec]; [f setMaximumFractionDigits:dec];
  return [f stringFromNumber:@(v)];
}

// one result row: 0 ok, 1 warning, 2 information
static void verifrow(NSView *v, CGFloat y, CGFloat W, int kind, NSString *title, NSString *detail)
{
  const THEME *t = &themes[theme];
  NSString *sym = kind == 0 ? @"checkmark.circle.fill" : kind == 1 ? @"exclamationmark.triangle.fill" : @"info.circle.fill";
  NSImage *im = [NSImage imageWithSystemSymbolName:sym accessibilityDescription:nil];
  NSImageView *iv = [NSImageView imageViewWithImage:im ?: [NSImage new]];
  [iv setSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:18 weight:NSFontWeightSemibold]];
  [iv setContentTintColor:kind == 0 ? [NSColor systemGreenColor] : kind == 1 ? [NSColor systemOrangeColor] : ncol(t->dim)];
  [iv setFrame:NSMakeRect(28, y + 22, 24, 24)]; [v addSubview:iv];
  NSTextField *ti = label(title, rounded(14, NSFontWeightSemibold), ncol(t->text), NSTextAlignmentLeft);
  [ti setFrame:NSMakeRect(64, y + 26, W - 92, 20)]; [v addSubview:ti];
  NSTextField *de = label(detail, [NSFont systemFontOfSize:12], ncol(t->dim), NSTextAlignmentLeft);
  [de setLineBreakMode:NSLineBreakByWordWrapping]; [[de cell] setWraps:YES];
  [de setFrame:NSMakeRect(64, y - 8, W - 92, 34)]; [v addSubview:de];
}

static void buildverifwin(int busy)
{
  const THEME *t = &themes[theme];
  if (!veriftarget) veriftarget = [[GVerifTarget alloc] init];
  CGFloat W = 640, H = busy ? 230 : (verif_err ? 260 : (verif_mode ? 300 : 664));
  NSRect old = verifwin ? [verifwin frame] : NSZeroRect;
  [verifwin orderOut:nil];
  NSString *wt = verif_mode ? L(@"Exportar WAV", @"Export WAV") : L(@"Verificar proyecto", @"Check Project");
  verifwin = themedwindow(W, H, wt);
  NSView *v = [verifwin contentView];
  NSImageView *icon = [NSImageView imageViewWithImage:[NSApp applicationIconImage] ?: [NSImage new]];
  [icon setFrame:NSMakeRect(28, H - 40 - 56, 56, 56)]; [v addSubview:icon];
  NSTextField *ttl = label(wt, rounded(24, NSFontWeightBold), ncol(t->title), NSTextAlignmentLeft);
  [ttl setFrame:NSMakeRect(96, H - 76, W - 120, 32)]; [v addSubview:ttl];
  NSString *subt = verif_song ?: @"";
  if (verif_res && !busy)
    subt = [NSString stringWithFormat:@"%@ · %@ %@ · %@", subt, [verif_res[@"ntsc"] intValue] ? @"NTSC" : @"PAL",
            verif_res[@"chip"] ?: @"", mmss([verif_res[[verif_res[@"final_silencioso"] intValue] ? @"bucle" : @"longitud"] doubleValue])];
  NSTextField *sub = label(subt, [NSFont systemFontOfSize:12], ncol(t->dim), NSTextAlignmentLeft);
  [sub setFrame:NSMakeRect(96, H - 98, W - 120, 18)]; [v addSubview:sub];
  GSkinBand *band = [[GSkinBand alloc] initWithFrame:NSMakeRect(28, H - 130, W - 56, 10)];
  [v addSubview:band];
  NSButton *close = [NSButton buttonWithTitle:busy ? L(@"Ocultar", @"Hide") : L(@"Cerrar", @"Close") target:veriftarget action:@selector(close:)];
  [close setFrame:NSMakeRect(W - 160, 22, 130, 32)]; [v addSubview:close];
  verif_spin = nil;
  if (busy)
  {
    verif_spin = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(28, H - 182, 32, 32)];
    [verif_spin setStyle:NSProgressIndicatorStyleSpinning]; [verif_spin startAnimation:nil]; [v addSubview:verif_spin];
    NSTextField *m = label(verif_mode ? L(@"Exportando el proyecto al .sid y grabándolo con el reproductor real…", @"Exporting to .sid and recording it with the real player…")
                                      : L(@"Exportando el proyecto al .sid y midiéndolo con el reproductor real…", @"Exporting to .sid and measuring it with the real player…"),
                           [NSFont systemFontOfSize:13], ncol(t->text), NSTextAlignmentLeft);
    [m setFrame:NSMakeRect(72, H - 175, W - 100, 20)]; [v addSubview:m];
  }
  else if (verif_err)
  {
    verifrow(v, H - 210, W, 1, L(@"No se pudo completar", @"Could not finish"), verif_err);
  }
  else if (verif_mode)
  {
    verifrow(v, H - 210, W, 0, [NSString stringWithFormat:L(@"Listo: %@", @"Done: %@"), [verif_wav lastPathComponent]],
             [NSString stringWithFormat:L(@"%@ grabados del .sid con el reproductor 6502 real y reSID, a 44,1 kHz.",
                                          @"%@ recorded from the .sid with the real 6502 player and reSID, at 44.1 kHz."),
              mmss([verif_res[[verif_res[@"final_silencioso"] intValue] ? @"bucle" : @"longitud"] doubleValue])]);
    NSButton *show = [NSButton buttonWithTitle:L(@"Mostrar en el Finder", @"Show in Finder") target:veriftarget action:@selector(reveal:)];
    [show setFrame:NSMakeRect(W - 340, 22, 170, 32)]; [show setKeyEquivalent:@"\r"]; [v addSubview:show];
  }
  else
  {
    NSDictionary *r = verif_res;
    CGFloat y = H - 210, dy = 74;
    // notes
    if (!verif_badnotes) verifrow(v, y, W, 0, L(@"Notas", @"Notes"), L(@"Todas las notas caen dentro de la tabla de frecuencias del SID.", @"Every note is inside the SID frequency table."));
    else verifrow(v, y, W, 1, L(@"Notas fuera de rango", @"Notes out of range"),
                  [NSString stringWithFormat:L(@"%d notas quedan fuera de la tabla al sumar transposición y tabla de ondas, y suenan con una altura cualquiera. La primera: %@.",
                                               @"%d notes fall outside the table after transpose and wavetable, and play at a random pitch. The first: %@."), verif_badnotes,
                   [NSString stringWithUTF8String:verif_where] ?: @""]);
    y -= dy;
    // attacks
    long att = 0, late = 0, maxd = 0;
    NSMutableArray *first = [NSMutableArray array];
    for (int ch = 1; ch <= 6 && r[[NSString stringWithFormat:@"voz%d_ataques", ch]]; ch++)
    {
      att += [r[[NSString stringWithFormat:@"voz%d_ataques", ch]] longLongValue];
      late += [r[[NSString stringWithFormat:@"voz%d_demorados", ch]] longLongValue];
      long dm = [r[[NSString stringWithFormat:@"voz%d_demora_max", ch]] longLongValue];
      if (dm > maxd) maxd = dm;
      NSString *p = r[[NSString stringWithFormat:@"voz%d_primeros", ch]];
      if ([p length]) [first addObject:[NSString stringWithFormat:L(@"voz %d en %@", @"voice %d at %@"), ch, mmss([[[p componentsSeparatedByString:@","] firstObject] doubleValue])]];
    }
    double clk = [r[@"ntsc"] intValue] ? 1022727.0 : 985248.0;
    if (!late) verifrow(v, y, W, 0, L(@"Ataques", @"Attacks"),
                        [NSString stringWithFormat:L(@"Los %@ ataques arrancan a tiempo: no hay bug de ADSR.", @"All %@ attacks start on time: no ADSR bug."), num(att, 0)]);
    else
    {
      // Cabrita: where the first one is, and the rows are marked in the grid
      NSArray *u = [r[@"ubicaciones"] length] ? [r[@"ubicaciones"] componentsSeparatedByString:@","] : @[];
      NSArray *q = [u count] ? [u[0] componentsSeparatedByString:@":"] : nil;
      if ([q count] == 3)
        verifrow(v, y, W, 1, L(@"Ataques demorados (bug de ADSR)", @"Delayed attacks (ADSR bug)"),
                 [NSString stringWithFormat:L(@"%@ de %@ ataques arrancan hasta %@ ms tarde; quedan en rojo en la grilla (el primero: voz %@, patrón %@, fila %@). Probá otro hard restart o un ataque igual al release.",
                                              @"%@ of %@ attacks start up to %@ ms late; they are red in the grid (the first: voice %@, pattern %@, row %@). Try another hard restart or an attack equal to the release."),
                  num(late, 0), num(att, 0), num(maxd * 1000.0 / clk, 0), q[0], q[1], q[2]]);
      else
        verifrow(v, y, W, 1, L(@"Ataques demorados (bug de ADSR)", @"Delayed attacks (ADSR bug)"),
                 [NSString stringWithFormat:L(@"%@ de %@ ataques arrancan hasta %@ ms tarde (%@). Probá otro hard restart en Ajustes del proyecto.",
                                              @"%@ of %@ attacks start up to %@ ms late (%@). Try another hard restart in Project Settings."),
                  num(late, 0), num(att, 0), num(maxd * 1000.0 / clk, 0), [first componentsJoinedByString:@", "]]);
    }
    y -= dy;
    // Cabrita: filter table rows that take the cutoff past 0 or 255
    if (!verif_badfilter) verifrow(v, y, W, 0, L(@"Filtro", @"Filter"),
                                   L(@"Ninguna fila de la tabla de filtro lleva el corte más allá de 0 o de FF.", @"No filter table row takes the cutoff past 0 or FF."));
    else
    {
      NSString *fw = [NSString stringWithUTF8String:verif_filtwhere] ?: @"";
      NSString *txt = (verif_badfilter == 1)
        ? [NSString stringWithFormat:L(@"1 fila de la tabla de filtro lleva el corte más allá de 0 o de FF, y el sonido se abre o se cierra de golpe: %@. Queda en rojo en la tabla.",
                                       @"1 filter table row takes the cutoff past 0 or FF, and the sound opens or closes at once: %@. It is red in the table."), fw]
        : [NSString stringWithFormat:L(@"%d filas de la tabla de filtro llevan el corte más allá de 0 o de FF, y el sonido se abre o se cierra de golpe (la primera: %@). Quedan en rojo en la tabla.",
                                       @"%d filter table rows take the cutoff past 0 or FF, and the sound opens or closes at once (the first: %@). They are red in the table."), verif_badfilter, fw];
      verifrow(v, y, W, 1, L(@"El filtro da la vuelta", @"The filter wraps around"), txt);
    }
    y -= dy;
    // CPU
    double pct = [r[@"porcentaje_max"] doubleValue];
    verifrow(v, y, W, pct > 40 ? 1 : 0, L(@"Tiempo de CPU", @"CPU time"),
             [NSString stringWithFormat:L(@"Máximo %@ líneas de raster (%@%% del cuadro); promedio %@ ciclos.%@",
                                          @"Peak %@ raster lines (%@%% of a frame); average %@ cycles.%@"),
              num([r[@"lineas_max"] doubleValue], 1), num(pct, 1), num([r[@"ciclos_media"] doubleValue], 0),
              pct > 40 ? L(@" Puede no entrar junto a un juego o una demo.", @" It may not fit alongside a game or demo.") : @""]);
    y -= dy;
    // length
    if ([r[@"final_silencioso"] intValue])
      verifrow(v, y, W, 0, L(@"Duración", @"Length"),
               [NSString stringWithFormat:L(@"%@ y termina en silencio.", @"%@, and it ends in silence."), mmss([r[@"bucle"] doubleValue])]);
    else
      verifrow(v, y, W, 2, L(@"Duración", @"Length"),
               [r[@"bucle"] doubleValue] >= 0
               ? [NSString stringWithFormat:L(@"%@ y vuelve a empezar desde %@: no tiene final.", @"%@, then it loops from %@: it never ends."),
                  mmss([r[@"longitud"] doubleValue]), mmss([r[@"bucle"] doubleValue])]
               : [NSString stringWithFormat:L(@"Más de %@ sin repetirse.", @"Over %@ without repeating."), mmss([r[@"longitud"] doubleValue])]);
    y -= dy;
    verifrow(v, y, W, 2, L(@"Tamaño", @"Size"),
             [NSString stringWithFormat:L(@"%@ bytes en $%@, con el reproductor.", @"%@ bytes at $%@, player included."),
              num([r[@"bytes"] doubleValue], 0), [r[@"direccion"] ?: @"" stringByReplacingOccurrencesOfString:@"-" withString:@"–$"]]);
    NSButton *wav = [NSButton buttonWithTitle:L(@"Exportar WAV…", @"Export WAV…") target:veriftarget action:@selector(exportWav:)];
    NSButton *sid = [NSButton buttonWithTitle:L(@"Exportar SID…", @"Export SID…") target:veriftarget action:@selector(exportSid:)];
    [wav setFrame:NSMakeRect(W - 450, 22, 140, 32)]; [sid setFrame:NSMakeRect(W - 300, 22, 130, 32)];
    [sid setKeyEquivalent:@"\r"];
    [v addSubview:wav]; [v addSubview:sid];
  }
  if (old.size.width) [verifwin setFrameTopLeftPoint:NSMakePoint(old.origin.x, old.origin.y + old.size.height)];
  else [verifwin center];
  if (!getenv("CABRITA_VERIF_CAPTURA")) [verifwin makeKeyAndOrderFront:nil];
}

static NSString *tempdir(void)
{
  NSString *d = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"cabrita-%d", getpid()]];
  [[NSFileManager defaultManager] createDirectoryAtPath:d withIntermediateDirectories:YES attributes:nil error:nil];
  return d;
}

static NSString *songtitle(void)
{
  NSString *s = filetext(songfilename);
  return [s length] ? s : L(@"Proyecto sin nombre", @"Untitled project");
}

static void startverify(NSString *wav)
{
  if (!skin_savehook) { NSBeep(); return; }
  NSString *dir = tempdir();
  if (!skin_savehook([dir fileSystemRepresentation], "tema.sng")) { NSBeep(); return; }
  verif_badnotes = cabrita_checknotes(verif_where, sizeof verif_where, es());
  verif_badfilter = cabrita_checkfilter(verif_filtwhere, sizeof verif_filtwhere, es());
  verif_mode = wav != nil; verif_wav = wav; verif_err = nil; verif_res = nil; verif_song = songtitle();
  buildverifwin(1);
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    NSString *err = nil;
    NSDictionary *r = verifpipeline(dir, wav, &err);
    dispatch_async(dispatch_get_main_queue(), ^{ verif_res = r; verif_err = err; });
    verif_res = r; verif_err = err;
    __atomic_store_n(&verif_done, 1, __ATOMIC_SEQ_CST);
  });
}

static void askwav(void)
{
  NSSavePanel *sp = [NSSavePanel savePanel];
  NSString *name = [[songtitle() stringByDeletingPathExtension] stringByAppendingPathExtension:@"wav"];
  [sp setNameFieldStringValue:name];
  [sp setDirectoryURL:[NSURL fileURLWithPath:[[NSFileManager defaultManager] currentDirectoryPath]]];
  UTType *ty = [UTType typeWithFilenameExtension:@"wav"]; if (ty) [sp setAllowedContentTypes:@[ty]];
  [sp setMessage:L(@"Exportar el proyecto a WAV, tal como suena el .sid", @"Export the project to WAV, exactly as the .sid sounds")];
  if ([sp runModal] != NSModalResponseOK || ![sp URL]) return;
  startverify([[sp URL] path]);
}

@implementation GVerifTarget
- (void)close:(id)sender { [verifwin orderOut:nil]; }
- (void)exportWav:(id)sender { askwav(); }
- (void)exportSid:(id)sender { [verifwin orderOut:nil]; pend_key = SDLK_F9; pending |= 4; }
- (void)reveal:(id)sender { if (verif_wav) [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:verif_wav] ]]; }
- (void)verify:(id)sender { startverify(nil); }
- (void)wav:(id)sender { askwav(); }
@end

static int verifpoll(void)
{
  if (!__atomic_load_n(&verif_done, __ATOMIC_SEQ_CST)) return 0;
  verif_done = 0;
  // Cabrita: mark the rows of the late attacks in the grid (main thread)
  cabrita_clearmarks();
  for (NSString *u in ([verif_res[@"ubicaciones"] length] ? [verif_res[@"ubicaciones"] componentsSeparatedByString:@","] : @[]))
  {
    NSArray *q = [u componentsSeparatedByString:@":"];
    if ([q count] == 3) cabrita_setmark((int)strtol([q[1] UTF8String], NULL, 16), (int)strtol([q[2] UTF8String], NULL, 16));
  }
  BOOL visible = [verifwin isVisible];
  buildverifwin(0);
  if (!visible) [verifwin orderFront:nil];
  return 1;   // redraw the grid: the marks changed
}

// cabrita --verificar tema.sng [tema.wav]: the same check with no window (tests, scripts);
// CABRITA_VERIF_CAPTURA=file.png also draws the result window offscreen.
static void verifcli(int argc, char **argv)
{
  @autoreleasepool
  {
    NSString *in = [NSString stringWithUTF8String:argv[2]];
    NSString *dir = tempdir();
    NSString *tmp = [dir stringByAppendingPathComponent:@"tema.sng"];
    [[NSFileManager defaultManager] removeItemAtPath:tmp error:nil];
    [[NSFileManager defaultManager] copyItemAtPath:in toPath:tmp error:nil];
    char cwd[1024]; if (!getcwd(cwd, sizeof cwd)) cwd[0] = 0;
    chdir([dir fileSystemRepresentation]);
    snprintf(songfilename, MAX_FILENAME, "tema.sng");
    extern int loadsong(void);
    loadsong();
    chdir(cwd);
    verif_badnotes = cabrita_checknotes(verif_where, sizeof verif_where, 1);
    verif_badfilter = cabrita_checkfilter(verif_filtwhere, sizeof verif_filtwhere, 1);
    NSString *wav = argc >= 4 ? [NSString stringWithUTF8String:argv[3]] : nil;
    if (wav && ![wav isAbsolutePath]) wav = [[NSString stringWithUTF8String:cwd] stringByAppendingPathComponent:wav];
    NSString *err = nil;
    NSDictionary *r = verifpipeline(dir, wav, &err);
    printf("notas_fuera=%d %s\n", verif_badnotes, verif_where);
    printf("filtro_vuelta=%d %s\n", verif_badfilter, verif_filtwhere);
    if (err) { printf("error=%s\n", [err UTF8String]); exit(1); }
    for (NSString *k in [[r allKeys] sortedArrayUsingSelector:@selector(compare:)]) printf("%s=%s\n", [k UTF8String], [r[k] UTF8String]);
    const char *cap = getenv("CABRITA_VERIF_CAPTURA");
    if (cap)
    {
      [NSApplication sharedApplication];
      [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
      loadcfg();
      verif_res = r; verif_mode = wav != nil; verif_wav = wav; verif_song = [in lastPathComponent];
      buildverifwin(0);
      NSView *cv = [[verifwin contentView] superview] ?: [verifwin contentView];
      NSBitmapImageRep *rep = [cv bitmapImageRepForCachingDisplayInRect:[cv bounds]];
      [cv cacheDisplayInRect:[cv bounds] toBitmapImageRep:rep];
      [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithUTF8String:cap] atomically:YES];
    }
  }
  exit(0);
}

GVerifTarget *veriftarget_get(void)
{
  if (!veriftarget) veriftarget = [[GVerifTarget alloc] init];
  return veriftarget;
}

// Song Settings: the natural tempos for the current clock, speed and rows per beat.
// Each one is a whole number of frames per row, or two alternating (funktempo).
static void filltempos(void)
{
  if (!popTempo) return;
  int ca, cb, rpb = song_rowsperbeat ? song_rowsperbeat : 4;
  cabrita_currenttempo(&ca, &cb);
  double fr = cabrita_framerate();
  [popTempo removeAllItems];
  BOOL found = NO;
  for (int t = 3; t <= 64; t++)
    for (int h = 0; h < 2; h++)
    {
      int a = h ? t + 1 : t, b = t;
      double bpm = fr * 60.0 / ((a + b) / 2.0 * rpb);
      if (bpm < 30 || bpm > 300) continue;
      NSString *ti = h ? [NSString stringWithFormat:L(@"%@ BPM · %d/%d cuadros", @"%@ BPM · %d/%d frames"), num(bpm, 2), a, b]
                       : [NSString stringWithFormat:L(@"%@ BPM · %d cuadros", @"%@ BPM · %d frames"), num(bpm, 2), a];
      [popTempo addItemWithTitle:ti];
      [[popTempo lastItem] setTag:a * 256 + b];
      if ((a == ca && b == cb) || (a == cb && b == ca)) { [popTempo selectItem:[popTempo lastItem]]; [[popTempo lastItem] setTag:ca * 256 + cb]; found = YES; }
    }
  if (!found)
  {
    double bpm = fr * 60.0 / ((ca + cb) / 2.0 * rpb);
    NSString *ti = (ca == cb) ? [NSString stringWithFormat:L(@"%@ BPM · %d cuadros", @"%@ BPM · %d frames"), num(bpm, 2), ca]
                              : [NSString stringWithFormat:L(@"%@ BPM · %d/%d cuadros", @"%@ BPM · %d/%d frames"), num(bpm, 2), ca, cb];
    [popTempo insertItemWithTitle:ti atIndex:0];
    [[popTempo itemAtIndex:0] setTag:ca * 256 + cb];
    [popTempo selectItemAtIndex:0];
  }
}

// Before each redraw: find the beat rows of the pattern editor (the row number is printed
// in the "beat" color) and force a redraw of the rows whose band appears or disappears.
void skin_prepareframe(const unsigned *scr, unsigned *prev, int columns)
{
  for (int c = 0; c < NCHN; c++)
    for (int y = 3; y <= 33; y++)
    {
      int beat = 0;
      if (skin_mainscreen)
      {
        unsigned v = scr[y * columns + 3 + 15 * c], ch = v & 0xff;   // first digit of the row number
        // only real rows: the row number is shown (blank above and below the pattern)
        beat = (((v >> 16) & 0xf) == G_COMMAND) && ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F'));
      }
      if (beat != beatrow[c][y])
      {
        beatrow[c][y] = beat;
        for (int x = 2 + 15 * c; x < 15 + 15 * c; x++) prev[y * columns + x] = 0xffffffff;
      }
    }
}

// ------------------------------------------------------------------ toolbar
//
// A native-looking toolbar above the grid: transport, a tempo display, the edit areas as a
// segmented control, and theme / settings / help. Drawn into the background layer with
// the grid's font and size; clicks arrive from getkey (skin_toolmouse).

typedef struct { CGRect r; int action; int group; } TOOLITEM;   // r: top-left pixel coordinates
static TOOLITEM tbitems[24];
static int ntb = 0;
static int tb_mode = -1, tb_playing = 0, tb_lastplay = -1, tb_hover = -1, tb_rawdown = 0;
static char tb_lcd[96] = "";
int (*skin_toolhook)(int action) = NULL;
int skin_inhelp = 0;
void skin_sethelp(int on) { if (on != skin_inhelp) { skin_inhelp = on; tb_dirty = 1; } }

static NSArray *tb_modes(void)
{
  return @[ L(@"Patrones", @"Patterns"), L(@"Orden", @"Order"), L(@"Instrumento", @"Instrument"),
            L(@"Tablas", @"Tables"), L(@"Datos", @"Info") ];
}

static void tblayout(void)
{
  // on the reticle: items start and end on columns; the text row is row -2
  ntb = 0;
  int row = skin_offy - 2 * chh;                        // top of row -2
  int bh = (int)lround(chh * 1.5), y0 = row + (chh - bh) / 2;
  int col = 0;
  #define CX(c) (skin_offx + (c) * cw)
  for (int i = 0; i < 4; i++) { tbitems[ntb++] = (TOOLITEM){ CGRectMake(CX(col), y0, 4 * cw, bh), 1 + i, 0 }; col += 4; }
  int right = cols + maingaps() + 1;                    // the grid, its gap columns and the inner margin
  // the tempo display, centered in the toolbar (the edit areas are reached by clicking a box or with Tab)
  int lw = (int)strlen(tb_lcd) + 4;                     // two empty columns on each side of the text
  if (lw < 17) lw = 17;
  int dc = (right - lw) / 2;
  tbitems[ntb++] = (TOOLITEM){ CGRectMake(CX(dc), y0, lw * cw, bh), 0, 1 };
  for (int i = 0; i < 3; i++)
    tbitems[ntb++] = (TOOLITEM){ CGRectMake(CX(right - (3 - i) * 4), y0, 4 * cw, bh), 20 + i, 3 };
  #undef CX
}

// text on the reticle: one character per cell, glyphs placed exactly as in the grid
static void tbtextcells(CGContextRef ctx, NSString *str, int px, int rowtop, int H, RGB col)
{
  CTFontRef f = makefont(glyphsize);
  CGFloat adv;
  { UniChar u = 'M'; CGGlyph g; CGSize a; CTFontGetGlyphsForCharacters(f, &u, &g, 1);
    CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &g, &a, 1); adv = a.width; }
  CGContextSetRGBFillColor(ctx, col.r / 255.0, col.g / 255.0, col.b / 255.0, 1);
  CGFloat by = H - (rowtop + chh) + glyphbase;
  for (NSUInteger i = 0; i < [str length]; i++)
  {
    UniChar u = [str characterAtIndex:i]; CGGlyph g;
    if (u == ' ' || !CTFontGetGlyphsForCharacters(f, &u, &g, 1)) continue;
    CGPoint pt = CGPointMake(px + i * cw + floor((cw - adv) / 2.0), by);
    CTFontDrawGlyphs(f, &g, &pt, 1, ctx);
  }
  CFRelease(f);
}

static void tbsymbol(CGContextRef ctx, NSString *name, CGRect r, RGB col)
{
  // macOS 11 has no hierarchical colors and an older name for one symbol
  // (for testing: CABRITA_PROBAR_MACOS11 draws as on macOS 11)
  static int old11 = -1;
  if (old11 < 0) old11 = getenv("CABRITA_PROBAR_MACOS11") != NULL;
  NSImage *im = old11 ? nil : [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
  if (!im) im = [NSImage imageWithSystemSymbolName:[name stringByReplacingOccurrencesOfString:@"half.filled" withString:@"half.fill"]
                              accessibilityDescription:nil];
  if (!im) return;
  NSColor *color = [NSColor colorWithSRGBRed:col.r / 255.0 green:col.g / 255.0 blue:col.b / 255.0 alpha:1];
  NSImageSymbolConfiguration *cfg = [NSImageSymbolConfiguration configurationWithPointSize:chh * 0.52 weight:NSFontWeightSemibold];
  int tinted = 0;
  if (@available(macOS 12.0, *))
  {
    if (!old11)
    {
      cfg = [cfg configurationByApplyingConfiguration:[NSImageSymbolConfiguration configurationWithHierarchicalColor:color]];
      tinted = 1;
    }
  }
  im = [im imageWithSymbolConfiguration:cfg];
  if (!tinted)
  {
    NSImage *shape = im;
    im = [NSImage imageWithSize:[shape size] flipped:NO drawingHandler:^BOOL(NSRect r) {
      [shape drawInRect:r];
      [color set];
      NSRectFillUsingOperation(r, NSCompositingOperationSourceIn);
      return YES;
    }];
  }
  NSSize sz = [im size];
  NSRect dr = NSMakeRect(r.origin.x + (r.size.width - sz.width) / 2, r.origin.y + (r.size.height - sz.height) / 2, sz.width, sz.height);
  NSGraphicsContext *old = [NSGraphicsContext currentContext];
  [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:NO]];
  [im drawInRect:dr];
  [NSGraphicsContext setCurrentContext:old];
}

static void painttoolbar(CGContextRef ctx, int H)
{
  const THEME *t = &themes[theme];
  #define TMIX(P, Q, K) ((RGB){ (unsigned char)((P).r * (1 - (K)) + (Q).r * (K)), \
                               (unsigned char)((P).g * (1 - (K)) + (Q).g * (K)), \
                               (unsigned char)((P).b * (1 - (K)) + (Q).b * (K)) })
  #define TFILL(c) CGContextSetRGBFillColor(ctx, (c).r / 255.0, (c).g / 255.0, (c).b / 255.0, 1)
  #define TSTROKE(c) CGContextSetRGBStrokeColor(ctx, (c).r / 255.0, (c).g / 255.0, (c).b / 255.0, 1)
  tblayout();
  CGFloat hair = 1.0;
  // groups: rounded containers with hairline edges (0 transport, 1 display, 2 areas, 3 tools)
  for (int gidx = 0; gidx < 4; gidx++)
  {
    CGRect u = CGRectNull;
    for (int i = 0; i < ntb; i++) if (tbitems[i].group == gidx) u = CGRectUnion(u, tbitems[i].r);
    if (CGRectIsNull(u)) continue;
    CGRect cr = CGRectMake(u.origin.x, H - u.origin.y - u.size.height, u.size.width, u.size.height);
    CGFloat rad = u.size.height * 0.30;
    RGB fill = (gidx == 1) ? TMIX(t->bg, t->accent, 0.07f) : TMIX(t->bar, t->text, 0.07f);
    CGPathRef p = CGPathCreateWithRoundedRect(CGRectInset(cr, hair / 2, hair / 2), rad, rad, NULL);
    TFILL(fill); CGContextAddPath(ctx, p); CGContextFillPath(ctx);
    // segments: selected / lit / under the mouse, clipped to the container
    CGContextSaveGState(ctx);
    CGContextAddPath(ctx, p); CGContextClip(ctx);
    int prevsel = 0;
    for (int i = 0; i < ntb; i++)
    {
      TOOLITEM *it = &tbitems[i];
      if (it->group != gidx || gidx == 1) continue;
      CGRect r = CGRectMake(it->r.origin.x, H - it->r.origin.y - it->r.size.height, it->r.size.width, it->r.size.height);
      int sel = (gidx == 3 && it->action == 22 && skin_inhelp) ||
                (gidx == 2 && it->action - 10 == tb_mode) ||
                (gidx == 0 && tb_playing && it->action - 1 == tb_lastplay && it->action != 4);
      if (sel) { TFILL(TMIX(t->bar, t->accent, 0.62f)); CGContextFillRect(ctx, r); }
      else if (i == tb_hover) { TFILL(TMIX(t->bar, t->text, 0.16f)); CGContextFillRect(ctx, r); }
      // separator before this segment
      if (CGRectGetMinX(r) > CGRectGetMinX(cr) + 1 && !sel && !prevsel)
      {
        TFILL(TMIX(t->bar, t->text, 0.16f));
        CGContextFillRect(ctx, CGRectMake(CGRectGetMinX(r), r.origin.y + r.size.height * 0.22, hair, r.size.height * 0.56));
      }
      prevsel = sel;
      RGB fg = sel ? t->bg : t->title;
      if (gidx == 2) tbtextcells(ctx, tb_modes()[it->action - 10], (int)it->r.origin.x + cw, skin_offy - 2 * chh, H, fg);
      else
      {
        static NSString *sym[] = { @"backward.end.fill", @"play.fill", @"repeat", @"stop.fill" };
        static NSString *tools[] = { @"circle.lefthalf.filled", @"slider.horizontal.3", @"questionmark.circle" };
        tbsymbol(ctx, (gidx == 0) ? sym[it->action - 1] : tools[it->action - 20], r, fg);
      }
    }
    CGContextRestoreGState(ctx);
    TSTROKE(TMIX(fill, t->text, 0.16f)); CGContextSetLineWidth(ctx, hair);
    CGContextAddPath(ctx, p); CGContextStrokePath(ctx);
    if (gidx == 1)
    {
      NSString *l = [NSString stringWithCString:tb_lcd encoding:NSISOLatin1StringEncoding] ?: @"";
      int n = (int)[l length], wcols = (int)lround(u.size.width / cw);
      tbtextcells(ctx, l, (int)u.origin.x + ((wcols - n) / 2) * cw, skin_offy - 2 * chh, H, t->accent);
    }
    CGPathRelease(p);
  }
  // hairline between the toolbar and the status row
  TFILL(TMIX(t->bar, t->text, 0.10f));
  CGContextFillRect(ctx, CGRectMake(0, H - (skin_offy - chh / 2), layerw, hair));
  #undef TMIX
  #undef TFILL
  #undef TSTROKE
}

void skin_toolstate(int editmode, int playing, int lastplay, const char *lcd)
{
  if (editmode != tb_mode || playing != tb_playing || lastplay != tb_lastplay || strcmp(lcd, tb_lcd))
  {
    tb_mode = editmode; tb_playing = playing; tb_lastplay = lastplay;
    snprintf(tb_lcd, sizeof tb_lcd, "%s", lcd);
    tb_dirty = 1;
  }
}

// mouse in surface pixels; returns 1 if it is over the toolbar (the grid ignores it)
int skin_toolmouse(int px, int py, int down)
{
  if (!skin_active) return 0;
  int over = -1;
  if (py < skin_offy)
  {
    if (!ntb) tblayout();
    for (int i = 0; i < ntb; i++)
      if (tbitems[i].action && CGRectContainsPoint(tbitems[i].r, CGPointMake(px, py))) over = i;
  }
  if (over != tb_hover) { tb_hover = over; tb_dirty = 1; }
  if (down && !tb_rawdown && over >= 0)
  {
    int a = tbitems[over].action;
    if (a == 20) { pend_theme = (theme + 1) % NTHEMES; pending |= 1; }
    else if (a == 21) { if (target) [target showSong:nil]; }
    else if (a == 22) { pend_key = skin_inhelp ? SDLK_ESCAPE : SDLK_F12; pending |= 4; }   // the help button opens and closes the help
    else if (skin_toolhook) skin_toolhook(a);
    tb_dirty = 1;
  }
  tb_rawdown = down;
  return py < skin_offy;
}

// copies the toolbar band of the background to the screen (after a toolbar-only change)
void skin_drawtoolbar(void *surface)
{
  SDL_Surface *s = (SDL_Surface *)surface;
  if (!layer || s->w != layerw || s->h != layerh) return;
  for (int y = 0; y < skin_offy && y < layerh; y++)
    memcpy((Uint8 *)s->pixels + y * s->pitch, layer + y * layerw, layerw * sizeof(Uint32));
}

int skin_extrarows(void) { return skin_active ? 1 : 0; }   // the empty row under the status row   // rows of air on the other screens (help scroll)
