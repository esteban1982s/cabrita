// Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
// GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
//
//
// GOATTRACKER v2 song data model, loading/saving/conversion
//

#define GSONG_C

#include "goattrk2.h"
#include "gcabrita.h"
#include <fcntl.h>
#include <limits.h>
#include <time.h>
#ifdef __APPLE__
#include <copyfile.h>
#include <sys/attr.h>
#endif

INSTR instr[MAX_INSTR];
unsigned char ltable[MAX_TABLES][MAX_TABLELEN];
unsigned char rtable[MAX_TABLES][MAX_TABLELEN];
unsigned char songorder[MAX_SONGS][MAX_CHN][MAX_SONGLEN+2];
unsigned char pattern[MAX_PATT][MAX_PATTROWS*4+4];
char songname[MAX_STR];
char authorname[MAX_STR];
char copyrightname[MAX_STR];
int pattlen[MAX_PATT];
int songlen[MAX_SONGS][MAX_CHN];
int numchannels = 3;
char loadedsongdir[MAX_PATHNAME];    // Cabrita: folder of the project's file (Save writes there)

// Cabrita: a fingerprint of everything the .sng keeps, to know whether there are unsaved changes
static unsigned long long savedhash = 0;
static unsigned long long hashbytes(unsigned long long h, const void *p, size_t n)
{
  const unsigned char *b = (const unsigned char *)p;
  while (n--) h = (h ^ *b++) * 1099511628211ULL;
  return h;
}
unsigned long long songhash(void)
{
  SONGSETTINGS st;
  unsigned long long h = 1469598103934665603ULL;
  cabrita_getsettings(&st);
  h = hashbytes(h, &st, sizeof st);
  h = hashbytes(h, &numchannels, sizeof numchannels);
  h = hashbytes(h, songname, sizeof songname);
  h = hashbytes(h, authorname, sizeof authorname);
  h = hashbytes(h, copyrightname, sizeof copyrightname);
  h = hashbytes(h, instr, sizeof instr);
  h = hashbytes(h, ltable, sizeof ltable);
  h = hashbytes(h, rtable, sizeof rtable);
  h = hashbytes(h, songorder, sizeof songorder);
  h = hashbytes(h, songlen, sizeof songlen);
  h = hashbytes(h, pattern, sizeof pattern);
  return h;
}
void marksongsaved(void) { savedhash = songhash(); }
int songmodified(void) { return songhash() != savedhash; }
void getsavedstate(unsigned long long *h) { *h = savedhash; }
void setsavedstate(unsigned long long h) { savedhash = h; }
static void rememberdir(void)
{
  if (!getcwd(loadedsongdir, sizeof loadedsongdir)) loadedsongdir[0] = 0;
}

// Cabrita (del GoatTracker Stereo): un proyecto de 6 voces guarda 6 listas de orden por canción; uno de 3, tres.
// Prueba leer 6 listas válidas (cada una termina en $FF y un punto de repetición dentro de la lista).
int determinechannels(FILE* handle)
{
  int returnpos = ftell(handle);
  int c, d;
  int songs = fread8(handle);
  unsigned char songbuffer[257];

  for (d = 0; d < songs; d++)
  {
    for (c = 0; c < MAX_CHN; c++)
    {
      int loadsize = fread8(handle);
      loadsize++;
      memset(songbuffer, 0, 257);
      if ((loadsize < 2) || (fread(songbuffer, loadsize, 1, handle) != 1) ||
          (songbuffer[loadsize - 2] != 0xff) || (songbuffer[loadsize - 1] >= loadsize))
      {
        fseek(handle, returnpos, SEEK_SET);
        return 3;
      }
    }
  }
  fseek(handle, returnpos, SEEK_SET);
  return MAX_CHN;
}

int songhasdata(int s)
{
  int c;
  for (c = 0; c < numchannels; c++)
    if (!songlen[s][c]) return 0;
  return 1;
}
// Cabrita: do voices 4-6 have anything written (notes, instruments or commands)?
int extravoiceshavedata(void)
{
  int s, c, e, r;
  if (numchannels <= 3) return 0;
  for (s = 0; s < MAX_SONGS; s++)
  {
    if (!songhasdata(s)) continue;
    for (c = 3; c < numchannels; c++)
      for (e = 0; e < songlen[s][c]; e++)
      {
        int p = songorder[s][c][e];
        if (p >= REPEAT) continue;
        for (r = 0; r < MAX_PATTROWS && pattern[p][r*4] != ENDPATT; r++)
          if ((pattern[p][r*4] != REST) || pattern[p][r*4+1] || pattern[p][r*4+2] || pattern[p][r*4+3]) return 1;
      }
  }
  return 0;
}

// Cabrita: change the project between 3 voices (one SID) and 6 voices (two SIDs).
// To 6: every song gets voices 4-6, each with an empty pattern of its own that no voice
// uses. To 3: voices 4-6 are left out (not played, not saved). Returns 0 if there are not
// enough free patterns.
// Voices 4-6 put aside when the project goes to 3 voices: going back to 6 before loading
// another project brings them back as they were
static unsigned char stashorder[MAX_SONGS][3][MAX_SONGLEN+2];
static int stashlen[MAX_SONGS][3];
static int stashed = 0;
void forgetextravoices(void) { stashed = 0; }

int setnumchannels(int n)
{
  int s, c, p, k = 0, fresh[3];
  if ((n != 3) && (n != 6)) return 0;
  if (n == numchannels) return 1;
  stopsong();
  if ((n == 6) && stashed)
  {
    for (s = 0; s < MAX_SONGS; s++)
      for (c = 3; c < 6; c++)
      {
        memcpy(songorder[s][c], stashorder[s][c - 3], MAX_SONGLEN+2);
        songlen[s][c] = stashlen[s][c - 3];
      }
    stashed = 0;
    numchannels = 6;
    countpatternlengths();
    return 1;
  }
  if (n == 6)
  {
    int has[MAX_SONGS];
    for (s = 0; s < MAX_SONGS; s++) has[s] = songhasdata(s);
    findusedpatterns();
    for (p = 0; (p < MAX_PATT) && (k < 3); p++)
    {
      int r, empty = 1;
      if (pattused[p]) continue;
      for (r = 0; r < MAX_PATTROWS && pattern[p][r*4] != ENDPATT; r++)
        if ((pattern[p][r*4] != REST) || pattern[p][r*4+1] || pattern[p][r*4+2] || pattern[p][r*4+3]) empty = 0;
      if (!empty) continue;
      if (!pattlen[p]) clearpattern(p);
      fresh[k++] = p;
    }
    if (k < 3) return 0;
    for (s = 0; s < MAX_SONGS; s++)
    {
      if (!has[s]) continue;
      for (c = 3; c < 6; c++)
      {
        songorder[s][c][0] = fresh[c - 3];
        songorder[s][c][1] = LOOPSONG;
        songorder[s][c][2] = 0;
        songlen[s][c] = 1;
      }
    }
    for (c = 3; c < 6; c++)
    {
      editorUndoInfo.editorInfo[c].epnum = fresh[c - 3];
      editorUndoInfo.editorInfo[c].espos = 0;
      editorUndoInfo.editorInfo[c].esend = 0;
    }
    numchannels = 6;
  }
  else
  {
    for (s = 0; s < MAX_SONGS; s++)
      for (c = 3; c < 6; c++)
      {
        memcpy(stashorder[s][c - 3], songorder[s][c], MAX_SONGLEN+2);
        stashlen[s][c - 3] = songlen[s][c];
      }
    stashed = 1;
    numchannels = 3;
    for (c = 3; c < 6; c++) chn[c].solo = chn[c].solowas = 0;   // solos left on voices that are not there any more
    if (editorInfo.epchn >= 3) editorInfo.epchn = 0;
    if (editorInfo.eschn >= 3) editorInfo.eschn = 0;
    if (editorInfo.epmarkchn >= 3) editorInfo.epmarkchn = -1;
    if (editorInfo.esmarkchn >= 3) editorInfo.esmarkchn = -1;
  }
  countpatternlengths();
  return 1;
}

int highestusedpattern;
int highestusedinstr;

// Cabrita: writing a file without ever leaving it half written. GoatTracker emptied the file
// and wrote over it: a power cut (or a full disk) at that moment lost the project. Now the new
// contents go to a hidden file next to it, are forced to the disk, and only then take its name.
typedef struct { char real[PATH_MAX]; char tmp[PATH_MAX]; struct stat st; int existed; } SAFEFILE;

static FILE *safeopen(SAFEFILE *s, const char *name)
{
  char *slash;
  FILE *f;
  s->tmp[0] = 0;
  s->existed = (stat(name, &s->st) == 0);
  if (s->existed)
  {
    if (access(name, W_OK) != 0) return NULL;            // read only: as before, it is not replaced
    if (!realpath(name, s->real)) return NULL;           // (through a link, the file it points to)
    if ((!S_ISREG(s->st.st_mode)) || (s->st.st_nlink > 1)) return fopen(name, "wb");
  }
  else if (snprintf(s->real, sizeof s->real, "%s", name) >= (int)sizeof s->real) return NULL;
  slash = strrchr(s->real, '/');
  if (snprintf(s->tmp, sizeof s->tmp, "%.*s.cabrita-%d.tmp", slash ? (int)(slash - s->real) + 1 : 0,
               s->real, (int)getpid()) >= (int)sizeof s->tmp) s->tmp[0] = 0;
  f = s->tmp[0] ? fopen(s->tmp, "wb") : NULL;
  if (!f)
  {
    // no new files can be made in that folder: write in place, as before
    s->tmp[0] = 0;
    f = fopen(name, "wb");
  }
  return f;
}

// a cut in the middle of a save leaves the hidden file behind: the next save there removes it
static void sweep(const char *real)
{
  char d[PATH_MAX], p[PATH_MAX];
  const char *slash = strrchr(real, '/');
  DIR *h;
  struct dirent *de;
  struct stat st;
  int pid, n;
  snprintf(d, sizeof d, "%.*s", slash ? (int)(slash - real) + 1 : 2, slash ? real : "./");
  h = opendir(d);
  if (!h) return;
  while ((de = readdir(h)))
  {
    n = 0;
    if ((sscanf(de->d_name, ".cabrita-%d.tmp%n", &pid, &n) != 1) || (!n) || de->d_name[n]) continue;
    if (snprintf(p, sizeof p, "%s%s", d, de->d_name) >= (int)sizeof p) continue;
    if ((stat(p, &st) == 0) && S_ISREG(st.st_mode) && (time(NULL) - st.st_mtime > 60)) unlink(p);
  }
  closedir(h);
}

static int safeclose(SAFEFILE *s, FILE *f)
{
  int ok = (!ferror(f)) && (fflush(f) == 0);
  if (ok)
  {
#ifdef F_FULLFSYNC
    if (fcntl(fileno(f), F_FULLFSYNC) == -1)             // (network disks do not have it)
#endif
      if (fsync(fileno(f)) != 0) ok = 0;
  }
  if (fclose(f) != 0) ok = 0;
  if (!s->tmp[0]) return ok;
  if (ok && getenv("CABRITA_PROBAR_CORTE")) _exit(9);    // for testing: a cut before the change of name
#ifdef __APPLE__
  if (ok && s->existed)
  {
    // the new file keeps the permissions, Finder tags and creation date of the old one
    struct attrlist al;
    memset(&al, 0, sizeof al);
    al.bitmapcount = ATTR_BIT_MAP_COUNT;
    al.commonattr = ATTR_CMN_CRTIME;
    copyfile(s->real, s->tmp, NULL, COPYFILE_SECURITY | COPYFILE_XATTR);
    setattrlist(s->tmp, &al, &s->st.st_birthtimespec, sizeof s->st.st_birthtimespec, 0);
  }
#endif
  if (ok && (rename(s->tmp, s->real) != 0)) ok = 0;
  if (!ok) unlink(s->tmp);
  else sweep(s->real);
  return ok;
}

int cabrita_writesong(const char *path);

int savesong(void)
{
  int c;

  if (strlen(songfilename) < MAX_FILENAME-4)
  {
    int extfound = 0;
    for (c = strlen(songfilename)-1; c >= 0; c--)
    {
      if (songfilename[c] == '.') extfound = 1;
    }
    if (!extfound) strcat(songfilename, ".sng");
  }
  if (!cabrita_writesong(songfilename)) return 0;
  strcpy(loadedsongfilename, songfilename);
  rememberdir();
  marksongsaved();
  return 1;
}

int cabrita_writesong(const char *path)
{
  int c;
  char ident[] = {'G', 'T', 'S', '5'};
  SAFEFILE sf;
  FILE *handle = safeopen(&sf, path);

  if (handle)
  {
    int d;
    int length;
    int amount;
    int writebytes;
    fwrite(ident, 4, 1, handle);

    // Determine amount of patterns & instruments
    countpatternlengths();
    for (c = 1; c < MAX_INSTR; c++)
    {
      if ((instr[c].ad) || (instr[c].sr) || (instr[c].ptr[0]) || (instr[c].ptr[1]) ||
          (instr[c].ptr[2]) || (instr[c].vibdelay) || (instr[c].ptr[3]))
      {
        if (c > highestusedinstr) highestusedinstr = c;
      }
    }
    // Cabrita: con más de 63 instrumentos el proyecto se marca «CBS5» para que GoatTracker
    // no lo abra (leería los instrumentos 64 en adelante fuera de su memoria).
    // Hasta 63, el archivo es el mismo GTS5 de siempre.
    if (highestusedinstr >= GT2_MAX_INSTR)
    {
      fseek(handle, 0, SEEK_SET);
      fwrite("CBS5", 4, 1, handle);
      fseek(handle, 0, SEEK_END);
    }

    // Write infotexts
    fwrite(songname, sizeof songname, 1, handle);
    fwrite(authorname, sizeof authorname, 1, handle);
    fwrite(copyrightname, sizeof copyrightname, 1, handle);

    // Determine amount of songs to be saved
    c = MAX_SONGS - 1;
    for (;;)
    {
      if (songhasdata(c)) break;
      if (c == 0) break;
      c--;
    }
    amount = c + 1;

    fwrite8(handle, amount);
    // Write songorderlists
    for (d = 0; d < amount; d++)
    {
      for (c = 0; c < numchannels; c++)
      {
        length = songlen[d][c]+1;
        fwrite8(handle, length);
        writebytes = length;
        writebytes++;
        fwrite(songorder[d][c], writebytes, 1, handle);
      }
    }
    // Write amount of instruments
    fwrite8(handle, highestusedinstr);
    // Write instruments
    for (c = 1; c <= highestusedinstr; c++)
    {
      fwrite8(handle, instr[c].ad);
      fwrite8(handle, instr[c].sr);
      fwrite8(handle, instr[c].ptr[WTBL]);
      fwrite8(handle, instr[c].ptr[PTBL]);
      fwrite8(handle, instr[c].ptr[FTBL]);
      fwrite8(handle, instr[c].ptr[STBL]);
      fwrite8(handle, instr[c].vibdelay);
      fwrite8(handle, instr[c].gatetimer);
      fwrite8(handle, instr[c].firstwave);
      fwrite(&instr[c].name, MAX_INSTRNAMELEN, 1, handle);
    }
    // Write tables
    for (c = 0; c < MAX_TABLES; c++)
    {
      writebytes = gettablelen(c);
      fwrite8(handle, writebytes);
      fwrite(ltable[c], writebytes, 1, handle);
      fwrite(rtable[c], writebytes, 1, handle);
    }
    // Write patterns
    amount = highestusedpattern + 1;
    fwrite8(handle, amount);
    for (c = 0; c < amount; c++)
    {
      length = pattlen[c]+1;
      fwrite8(handle, length);
      fwrite(pattern[c], length * 4, 1, handle);
    }
    songsettings_write(handle);      // Cabrita: per-song settings (ignored by GoatTracker)
    return safeclose(&sf, handle);
  }
  return 0;
}

int saveinstrument(void)
{
  int c;
  char ident[] = {'G', 'T', 'I', '5'};
  SAFEFILE sf;
  FILE *handle;

  if (strlen(instrfilename) < MAX_FILENAME-4)
  {
    int extfound = 0;
    for (c = strlen(instrfilename)-1; c >= 0; c--)
    {
      if (instrfilename[c] == '.') extfound = 1;
    }
    if (!extfound) strcat(instrfilename, ".ins");
  }

  handle = safeopen(&sf, instrfilename);
  if (handle)
  {
    fwrite(ident, 4, 1, handle);

    // Write instrument
    fwrite8(handle, instr[editorInfo.einum].ad);
    fwrite8(handle, instr[editorInfo.einum].sr);
    fwrite8(handle, instr[editorInfo.einum].ptr[WTBL]);
    fwrite8(handle, instr[editorInfo.einum].ptr[PTBL]);
    fwrite8(handle, instr[editorInfo.einum].ptr[FTBL]);
    fwrite8(handle, instr[editorInfo.einum].ptr[STBL]);
    fwrite8(handle, instr[editorInfo.einum].vibdelay);
    fwrite8(handle, instr[editorInfo.einum].gatetimer);
    fwrite8(handle, instr[editorInfo.einum].firstwave);
    fwrite(&instr[editorInfo.einum].name, MAX_INSTRNAMELEN, 1, handle);
    for (c = 0; c < MAX_TABLES; c++)
    {
      if (instr[editorInfo.einum].ptr[c])
      {
        int pos = instr[editorInfo.einum].ptr[c] - 1;
        int len = gettablepartlen(c, pos);
        fwrite8(handle, len);
        fwrite(&ltable[c][pos], len, 1, handle);
        fwrite(&rtable[c][pos], len, 1, handle);
      }
      else fwrite8(handle, 0);
    }
    return safeclose(&sf, handle);
  }
  return 0;
}

int loadsong(void)
{
  int c;
  int ok = 0;
  char ident[4];
  FILE *handle;

  handle = fopen(songfilename, "rb");

  if (handle)
  {
    fread(ident, 4, 1, handle);
    if ((!memcmp(ident, "GTS3", 4)) || (!memcmp(ident, "GTS4", 4)) || (!memcmp(ident, "GTS5", 4)) || (!memcmp(ident, "CBS5", 4)))
    {
      int d;
      int length;
      int amount;
      int loadsize;
      clearsong(1,1,1,1,1);
      ok = 1;

      // Read infotexts
      fread(songname, sizeof songname, 1, handle);
      fread(authorname, sizeof authorname, 1, handle);
      fread(copyrightname, sizeof copyrightname, 1, handle);

      // Cabrita: ¿3 o 6 voces?
      numchannels = determinechannels(handle);

      // Read songorderlists
      amount = fread8(handle);
      for (d = 0; d < amount; d++)
      {
        for (c = 0; c < numchannels; c++)
        {
          length = fread8(handle);
          loadsize = length;
          loadsize++;
          fread(songorder[d][c], loadsize, 1, handle);
        }
      }
      // Read instruments
      amount = fread8(handle);
      for (c = 1; c <= amount; c++)
      {
        if (c >= MAX_INSTR)
        {
          // Cabrita: más instrumentos de los que entran: se saltean
          fseek(handle, 9 + MAX_INSTRNAMELEN, SEEK_CUR);
          continue;
        }
        instr[c].ad = fread8(handle);
        instr[c].sr = fread8(handle);
        instr[c].ptr[WTBL] = fread8(handle);
        instr[c].ptr[PTBL] = fread8(handle);
        instr[c].ptr[FTBL] = fread8(handle);
        instr[c].ptr[STBL] = fread8(handle);
        instr[c].vibdelay = fread8(handle);
        instr[c].gatetimer = fread8(handle);
        instr[c].firstwave = fread8(handle);
        fread(&instr[c].name, MAX_INSTRNAMELEN, 1, handle);
      }
      // Read tables
      for (c = 0; c < MAX_TABLES; c++)
      {
        loadsize = fread8(handle);
        fread(ltable[c], loadsize, 1, handle);
        fread(rtable[c], loadsize, 1, handle);
      }
      // Read patterns
      amount = fread8(handle);
      for (c = 0; c < amount; c++)
      {
        length = fread8(handle) * 4;
        fread(pattern[c], length, 1, handle);
      }
      countpatternlengths();
      songchange();
    }

    // Goattracker v2.xx (3-table) import
    if (!memcmp(ident, "GTS2", 4))
    {
      int d;
      int length;
      int amount;
      int loadsize;
      clearsong(1,1,1,1,1);
      ok = 1;

      // Read infotexts
      fread(songname, sizeof songname, 1, handle);
      fread(authorname, sizeof authorname, 1, handle);
      fread(copyrightname, sizeof copyrightname, 1, handle);

      // Read songorderlists
      amount = fread8(handle);
      for (d = 0; d < amount; d++)
      {
        for (c = 0; c < numchannels; c++)
        {
          length = fread8(handle);
          loadsize = length;
          loadsize++;
          fread(songorder[d][c], loadsize, 1, handle);
        }
      }
      // Read instruments
      amount = fread8(handle);
      for (c = 1; c <= amount; c++)
      {
        instr[c].ad = fread8(handle);
        instr[c].sr = fread8(handle);
        instr[c].ptr[WTBL] = fread8(handle);
        instr[c].ptr[PTBL] = fread8(handle);
        instr[c].ptr[FTBL] = fread8(handle);
        instr[c].vibdelay = fread8(handle);
        instr[c].ptr[STBL] = makespeedtable(fread8(handle), editorInfo.finevibrato, 0) + 1;
        instr[c].gatetimer = fread8(handle);
        instr[c].firstwave = fread8(handle);
        fread(&instr[c].name, MAX_INSTRNAMELEN, 1, handle);
      }
      // Read tables
      for (c = 0; c < MAX_TABLES-1; c++)
      {
        loadsize = fread8(handle);
        fread(ltable[c], loadsize, 1, handle);
        fread(rtable[c], loadsize, 1, handle);
      }
      // Read patterns
      amount = fread8(handle);
      for (c = 0; c < amount; c++)
      {
        int d;
        length = fread8(handle) * 4;
        fread(pattern[c], length, 1, handle);

        // Convert speedtable-requiring commands
        for (d = 0; d < length; d++)
        {
          switch (pattern[c][d*4+2])
          {
            case CMD_FUNKTEMPO:
            pattern[c][d*4+3] = makespeedtable(pattern[c][d*4+3], MST_FUNKTEMPO, 0) + 1;
            break;

            case CMD_PORTAUP:
            case CMD_PORTADOWN:
            case CMD_TONEPORTA:
            pattern[c][d*4+3] = makespeedtable(pattern[c][d*4+3], MST_PORTAMENTO, 0) + 1;
            break;

            case CMD_VIBRATO:
            pattern[c][d*4+3] = makespeedtable(pattern[c][d*4+3], editorInfo.finevibrato, 0) + 1;
            break;
          }
        }
      }
      countpatternlengths();
      songchange();
    }
    // Goattracker 1.xx import
    if (!memcmp(ident, "GTS!", 4))
    {
      int d;
      int length;
      int amount;
      int loadsize;
      int fw = 0;
      int fp = 0;
      int ff = 0;
      int fi = 0;
      int numfilter = 0;
      unsigned char filtertable[256];
      unsigned char filtermap[64];
      int arpmap[32][256];
      unsigned char pulse[32], pulseadd[32], pulselimitlow[32], pulselimithigh[32];
      int filterjumppos[64];

      clearsong(1,1,1,1,1);
      ok = 1;

      // Read infotexts
      fread(songname, sizeof songname, 1, handle);
      fread(authorname, sizeof authorname, 1, handle);
      fread(copyrightname, sizeof copyrightname, 1, handle);

      // Read songorderlists
      amount = fread8(handle);
      for (d = 0; d < amount; d++)
      {
        for (c = 0; c < numchannels; c++)
        {
          length = fread8(handle);
          loadsize = length;
          loadsize++;
          fread(songorder[d][c], loadsize, 1, handle);
        }
      }

      // Convert instruments
      for (c = 1; c < 32; c++)
      {
        unsigned char wavelen;

        instr[c].ad = fread8(handle);
        instr[c].sr = fread8(handle);
        pulse[c] = fread8(handle);
        pulseadd[c] = fread8(handle);
        pulselimitlow[c] = fread8(handle);
        pulselimithigh[c] = fread8(handle);
        instr[c].ptr[FTBL] = fread8(handle); // Will be converted later
        if (instr[c].ptr[FTBL] > numfilter) numfilter = instr[c].ptr[FTBL];
        if (pulse[c] & 1) instr[c].gatetimer |= 0x80; // "No hardrestart" flag
        pulse[c] &= 0xfe;
        wavelen = fread8(handle)/2;
        fread(&instr[c].name, MAX_INSTRNAMELEN, 1, handle);
        instr[c].ptr[WTBL] = fw+1;

        // Convert wavetable
        for (d = 0; d < wavelen; d++)
        {
          if (fw < MAX_TABLELEN)
          {
            ltable[WTBL][fw] = fread8(handle);
            rtable[WTBL][fw] = fread8(handle);
            if (ltable[WTBL][fw] == 0xff)
              if (rtable[WTBL][fw]) rtable[WTBL][fw] += instr[c].ptr[WTBL]-1;
            if ((ltable[WTBL][fw] >= 0x8) && (ltable[WTBL][fw] <= 0xf))
              ltable[WTBL][fw] |= 0xe0;
            fw++;
          }
          else
          {
            fread8(handle);
            fread8(handle);
          }
        }

        // Remove empty wavetable afterwards
        if ((wavelen == 2) && (!ltable[WTBL][fw-2]) && (!rtable[WTBL][fw-2]))
        {
          instr[c].ptr[WTBL] = 0;
          fw -= 2;
          ltable[WTBL][fw] = 0;
          rtable[WTBL][fw] = 0;
          ltable[WTBL][fw+1] = 0;
          rtable[WTBL][fw+1] = 0;
        }

        // Convert pulsetable
        if (pulse[c])
        {
          int pulsetime, pulsedist, hlpos;

          // Check for duplicate pulse settings
          for (d = 1; d < c; d++)
          {
            if ((pulse[d] == pulse[c]) && (pulseadd[d] == pulseadd[c]) && (pulselimitlow[d] == pulselimitlow[c]) &&
                (pulselimithigh[d] == pulselimithigh[c]))
            {
              instr[c].ptr[PTBL] = instr[d].ptr[PTBL];
              goto PULSEDONE;
            }
          }

          // Initial pulse setting
          if (fp >= MAX_TABLELEN) goto PULSEDONE;
          instr[c].ptr[PTBL] = fp+1;
          ltable[PTBL][fp] = 0x80 | (pulse[c] >> 4);
          rtable[PTBL][fp] = pulse[c] << 4;
          fp++;

          // Pulse modulation
          if (pulseadd[c])
          {
            int startpulse = pulse[c]*16;
            int currentpulse = pulse[c]*16;
            // Phase 1: From startpos to high limit
            pulsedist = pulselimithigh[c]*16 - currentpulse;
            if (pulsedist > 0)
            {
              pulsetime = pulsedist/pulseadd[c];
              currentpulse += pulsetime*pulseadd[c];
              while (pulsetime)
              {
                int acttime = pulsetime;
                if (acttime > 127) acttime = 127;
                if (fp >= MAX_TABLELEN) goto PULSEDONE;
                ltable[PTBL][fp] = acttime;
                rtable[PTBL][fp] = pulseadd[c] / 2;
                fp++;
                pulsetime -= acttime;
              }
            }

            hlpos = fp;
            // Phase 2: from high limit to low limit
            pulsedist = currentpulse - pulselimitlow[c]*16;
            if (pulsedist > 0)
            {
              pulsetime = pulsedist/pulseadd[c];
              currentpulse -= pulsetime*pulseadd[c];
              while (pulsetime)
              {
                int acttime = pulsetime;
                if (acttime > 127) acttime = 127;
                if (fp >= MAX_TABLELEN) goto PULSEDONE;
                ltable[PTBL][fp] = acttime;
                rtable[PTBL][fp] = -(pulseadd[c] / 2);
                fp++;
                pulsetime -= acttime;
              }
            }

            // Phase 3: from low limit back to startpos/high limit
            if ((startpulse < pulselimithigh[c]*16) && (startpulse > currentpulse))
            {
              pulsedist = startpulse - currentpulse;
              if (pulsedist > 0)
              {
                pulsetime = pulsedist/pulseadd[c];
                while (pulsetime)
                {
                  int acttime = pulsetime;
                  if (acttime > 127) acttime = 127;
                  if (fp >= MAX_TABLELEN) goto PULSEDONE;
                  ltable[PTBL][fp] = acttime;
                  rtable[PTBL][fp] = pulseadd[c] / 2;
                  fp++;
                  pulsetime -= acttime;
                }
              }
              // Pulse jump back to beginning
              if (fp >= MAX_TABLELEN) goto PULSEDONE;
              ltable[PTBL][fp] = 0xff;
              rtable[PTBL][fp] = instr[c].ptr[PTBL] + 1;
              fp++;
            }
            else
            {
              pulsedist = pulselimithigh[c]*16 - currentpulse;
              if (pulsedist > 0)
              {
                pulsetime = pulsedist/pulseadd[c];
                while (pulsetime)
                {
                  int acttime = pulsetime;
                  if (acttime > 127) acttime = 127;
                  if (fp >= MAX_TABLELEN) goto PULSEDONE;
                  ltable[PTBL][fp] = acttime;
                  rtable[PTBL][fp] = pulseadd[c] / 2;
                  fp++;
                  pulsetime -= acttime;
                }
              }
              // Pulse jump back to beginning
              if (fp >= MAX_TABLELEN) goto PULSEDONE;
              ltable[PTBL][fp] = 0xff;
              rtable[PTBL][fp] = hlpos + 1;
              fp++;
            }
          }
          else
          {
            // Pulse stopped
            if (fp >= MAX_TABLELEN) goto PULSEDONE;
            ltable[PTBL][fp] = 0xff;
            rtable[PTBL][fp] = 0;
            fp++;
          }
          PULSEDONE: {}
        }
      }
      // Convert patterns
      amount = fread8(handle);
      for (c = 0; c < amount; c++)
      {
        length = fread8(handle);
        for (d = 0; d < length/3; d++)
        {
          unsigned char note, cmd, data, instr;
          note = fread8(handle);
          cmd = fread8(handle);
          data = fread8(handle);
          instr = cmd >> 3;
          cmd &= 7;

          switch(note)
          {
            default:
            note += FIRSTNOTE;
            if (note > LASTNOTE) note = REST;
            break;

            case OLDKEYOFF:
            note = KEYOFF;
            break;

            case OLDREST:
            note = REST;
            break;

            case ENDPATT:
            break;
          }
          switch(cmd)
          {
            case 5:
            cmd = CMD_SETFILTERPTR;
            if (data > numfilter) numfilter = data;
            break;

            case 7:
            if (data < 0xf0)
              cmd = CMD_SETTEMPO;
            else
            {
              cmd = CMD_SETMASTERVOL;
              data &= 0x0f;
            }
            break;
          }
          pattern[c][d*4] = note;
          pattern[c][d*4+1] = instr;
          pattern[c][d*4+2] = cmd;
          pattern[c][d*4+3] = data;
        }
      }
      countpatternlengths();
      fi = highestusedinstr + 1;
      songchange();

      // Read filtertable
      fread(filtertable, 256, 1, handle);

      // Convert filtertable
      for (c = 0; c < 64; c++)
      {
        filterjumppos[c] = -1;
        filtermap[c] = 0;
        if (filtertable[c*4+3] > numfilter) numfilter = filtertable[c*4+3];
      }

      if (numfilter > 63) numfilter = 63;

      for (c = 1; c <= numfilter; c++)
      {
        filtermap[c] = ff+1;

        if (filtertable[c*4]|filtertable[c*4+1]|filtertable[c*4+2]|filtertable[c*4+3])
        {
          // Filter set
          if (filtertable[c*4])
          {
            ltable[FTBL][ff] = 0x80 + (filtertable[c*4+1] & 0x70);
            rtable[FTBL][ff] = filtertable[c*4];
            ff++;
            if (filtertable[c*4+2])
            {
              ltable[FTBL][ff] = 0x00;
              rtable[FTBL][ff] = filtertable[c*4+2];
              ff++;
            }
          }
          else
          {
            // Filter modulation
            int time = filtertable[c*4+1];

            while (time)
            {
              int acttime = time;
              if (acttime > 127) acttime = 127;
              ltable[FTBL][ff] = acttime;
              rtable[FTBL][ff] = filtertable[c*4+2];
              ff++;
              time -= acttime;
            }
          }

          // Jump to next step: unnecessary if follows directly
          if (filtertable[c*4+3] != c+1)
          {
            filterjumppos[c] = ff;
            ltable[FTBL][ff] = 0xff;
            rtable[FTBL][ff] = filtertable[c*4+3]; // Fix the jump later
            ff++;
          }
        }
      }

      // Now fix jumps as the filterstep mapping is known
      for (c = 1; c <= numfilter; c++)
      {
        if (filterjumppos[c] != -1)
          rtable[FTBL][filterjumppos[c]] = filtermap[rtable[FTBL][filterjumppos[c]]];
      }

      // Fix filterpointers in instruments
      for (c = 1; c < 32; c++)
        instr[c].ptr[FTBL] = filtermap[instr[c].ptr[FTBL]];

      // Now fix pattern commands
      memset(arpmap, 0, sizeof arpmap);
      for (c = 0; c < MAX_PATT; c++)
      {
        unsigned char i = 0;
        for (d = 0; d <= MAX_PATTROWS; d++)
        {
          if (pattern[c][d*4+1]) i = pattern[c][d*4+1];

          // Convert portamento & vibrato
          if (pattern[c][d*4+2] == CMD_PORTAUP)
            pattern[c][d*4+3] = makespeedtable(pattern[c][d*4+3], MST_PORTAMENTO, 0) + 1;
          if (pattern[c][d*4+2] == CMD_PORTADOWN)
            pattern[c][d*4+3] = makespeedtable(pattern[c][d*4+3], MST_PORTAMENTO, 0) + 1;
          if (pattern[c][d*4+2] == CMD_TONEPORTA)
            pattern[c][d*4+3] = makespeedtable(pattern[c][d*4+3], MST_PORTAMENTO, 0) + 1;
          if (pattern[c][d*4+2] == CMD_VIBRATO)
            pattern[c][d*4+3] = makespeedtable(pattern[c][d*4+3], MST_NOFINEVIB, 0) + 1;

          // Convert filterjump
          if (pattern[c][d*4+2] == CMD_SETFILTERPTR)
            pattern[c][d*4+3] = filtermap[pattern[c][d*4+3]];

          // Convert funktempo
          if ((pattern[c][d*4+2] == CMD_SETTEMPO) && (!pattern[c][d*4+3]))
          {
            pattern[c][d*4+2] = CMD_FUNKTEMPO;
            pattern[c][d*4+3] = makespeedtable((filtertable[2] << 4) | (filtertable[3] & 0x0f), MST_FUNKTEMPO, 0) + 1;
          }
          // Convert arpeggio
          if ((pattern[c][d*4+2] == CMD_DONOTHING) && (pattern[c][d*4+3]))
          {
            // Must be in conjunction with a note
            if ((pattern[c][d*4] >= FIRSTNOTE) && (pattern[c][d*4] <= LASTNOTE))
            {
              unsigned char param = pattern[c][d*4+3];
              if (i)
              {
                // Old arpeggio
                if (arpmap[i][param])
                {
                  // As command, or as instrument?
                  if (arpmap[i][param] < 256)
                  {
                    pattern[c][d*4+2] = CMD_SETWAVEPTR;
                    pattern[c][d*4+3] = arpmap[i][param];
                  }
                  else
                  {
                    pattern[c][d*4+1] = arpmap[i][param] - 256;
                    pattern[c][d*4+3] = 0;
                  }
                }
                else
                {
                  int e;
                  unsigned char arpstart;
                  unsigned char arploop;

                  // New arpeggio
                  // Copy first the instrument's wavetable up to loop/end point
                  arpstart = fw + 1;
                  if (instr[i].ptr[WTBL])
                  {
                    for (e = instr[i].ptr[WTBL]-1;; e++)
                    {
                      if (ltable[WTBL][e] == 0xff) break;
                      if (fw < MAX_TABLELEN)
                      {
                        ltable[WTBL][fw] = ltable[WTBL][e];
                        fw++;
                      }
                    }
                  }
                  // Then make the arpeggio
                  arploop = fw + 1;
                  if (fw < MAX_TABLELEN-3)
                  {
                    ltable[WTBL][fw] = (param & 0x80) >> 7;
                    rtable[WTBL][fw] = (param  & 0x70) >> 4;
                    fw++;
                    ltable[WTBL][fw] = (param & 0x80) >> 7;
                    rtable[WTBL][fw] = (param & 0xf);
                    fw++;
                    ltable[WTBL][fw] = (param & 0x80) >> 7;
                    rtable[WTBL][fw] = 0;
                    fw++;
                    ltable[WTBL][fw] = 0xff;
                    rtable[WTBL][fw] = arploop;
                    fw++;

                    // Create new instrument if possible
                    if (fi < MAX_INSTR)
                    {
                      arpmap[i][param] = fi + 256;
                      instr[fi] = instr[i];
                      instr[fi].ptr[WTBL] = arpstart;
                      // Add arpeggio parameter to new instrument name
                      if (strlen(instr[fi].name) < MAX_INSTRNAMELEN-3)
                      {
                        char arpname[8];
                        sprintf(arpname, "0%02X", param&0x7f);
                        strcat(instr[fi].name, arpname);
                      }
                      fi++;
                    }
                    else
                    {
                      arpmap[i][param] = arpstart;
                    }
                  }

                  if (arpmap[i][param])
                  {
                    // As command, or as instrument?
                    if (arpmap[i][param] < 256)
                    {
                      pattern[c][d*4+2] = CMD_SETWAVEPTR;
                      pattern[c][d*4+3] = arpmap[i][param];
                    }
                    else
                    {
                      pattern[c][d*4+1] = arpmap[i][param] - 256;
                      pattern[c][d*4+3] = 0;
                    }
                  }
                }
              }
            }
            // If arpeggio could not be converted, databyte zero
            if (!pattern[c][d*4+2])
              pattern[c][d*4+3] = 0;
          }
        }
      }
    }
    if (ok) songsettings_read(handle);   // Cabrita: settings block, if present
    fclose(handle);
  }
  if (ok)
  {
    strcpy(loadedsongfilename, songfilename);
    songsettings_apply();

    // Reset table views
    for (c = 0; c < MAX_TABLES; c++) settableview(c, 0);

    // Convert pulsemodulation speed of < v2.4 songs
    if (ident[3] < '4')
    {
      for (c = 0; c < MAX_TABLELEN; c++)
      {
        if ((ltable[PTBL][c] < 0x80) && (rtable[PTBL][c]))
        {
          int speed = ((signed char)rtable[PTBL][c]);
          speed <<= 1;
          if (speed > 127) speed = 127;
          if (speed < -128) speed = -128;
          rtable[PTBL][c] = speed;
        }
      }
    }

    // Convert old legato/nohr parameters
    if (ident[3] < '5')
    {
        for (c = 1; c < MAX_INSTR; c++)
        {
            if (instr[c].firstwave >= 0x80)
            {
                instr[c].gatetimer |= 0x80;
                instr[c].firstwave &= 0x7f;
            }
            if (!instr[c].firstwave) instr[c].gatetimer |= 0x40;
        }
    }
    rememberdir();
    forgetextravoices();  // Cabrita: voices put aside belonged to the previous project
    marksongsaved();      // Cabrita: as it is on disk, no changes yet
  }
  return ok;
}

void loadinstrument(void)
{
  char ident[4];
  FILE *handle;
  int c,d;
  int pulsestart = -1;
  int pulseend = -1;

  handle = fopen(instrfilename, "rb");
  if (handle)
  {
    stopsong();
    fread(ident, 4, 1, handle);

    if ((!memcmp(ident, "GTI3", 4)) || (!memcmp(ident, "GTI4", 4)) || (!memcmp(ident, "GTI5", 4)))
    {
      unsigned char optr[4];

      instr[editorInfo.einum].ad = fread8(handle);
      instr[editorInfo.einum].sr = fread8(handle);
      optr[0] = fread8(handle);
      optr[1] = fread8(handle);
      optr[2] = fread8(handle);
      optr[3] = fread8(handle);
      instr[editorInfo.einum].vibdelay = fread8(handle);
      instr[editorInfo.einum].gatetimer = fread8(handle);
      instr[editorInfo.einum].firstwave = fread8(handle);
      fread(&instr[editorInfo.einum].name, MAX_INSTRNAMELEN, 1, handle);

      // Erase old tabledata
      deleteinstrtable(editorInfo.einum);

      // Load new tabledata
      for (c = 0; c < MAX_TABLES; c++)
      {
        int start = gettablelen(c);
        int len = fread8(handle);

        if (len)
        {
          for (d = start; (d < start+len) && (d < MAX_TABLELEN); d++)
            ltable[c][d] = fread8(handle);
          while (d < start+len)
          {
            fread8(handle);
            d++;
          }
          for (d = start; (d < start+len) && (d < MAX_TABLELEN); d++)
            rtable[c][d] = fread8(handle);
          while (d < start+len)
          {
            fread8(handle);
            d++;
          }
          if (c != STBL)
          {
            for (d = start; (d < start+len) && (d < MAX_TABLELEN); d++)
            {
              if (ltable[c][d] == 0xff)
              {
                if (rtable[c][d])
                  rtable[c][d] = rtable[c][d] - optr[c] + start + 1;
              }
            }
          }
          if (c == PTBL)
          {
            pulsestart = start;
            pulseend = start + len;
          }
          instr[editorInfo.einum].ptr[c] = start + 1;
        }
        else instr[editorInfo.einum].ptr[c] = 0;
      }
    }

    // Goattracker v2.xx (3-table) import
    if (!memcmp(ident, "GTI2", 4))
    {
      unsigned char optr[3];

      instr[editorInfo.einum].ad = fread8(handle);
      instr[editorInfo.einum].sr = fread8(handle);
      optr[0] = fread8(handle);
      optr[1] = fread8(handle);
      optr[2] = fread8(handle);
      instr[editorInfo.einum].vibdelay = fread8(handle);
      instr[editorInfo.einum].ptr[STBL] = makespeedtable(fread8(handle), editorInfo.finevibrato, 0) + 1;
      instr[editorInfo.einum].gatetimer = fread8(handle);
      instr[editorInfo.einum].firstwave = fread8(handle);
      fread(&instr[editorInfo.einum].name, MAX_INSTRNAMELEN, 1, handle);

      // Erase old tabledata
      deleteinstrtable(editorInfo.einum);

      // Load new tabledata
      for (c = 0; c < MAX_TABLES-1; c++)
      {
        int start = gettablelen(c);
        int len = fread8(handle);

        if (len)
        {
          for (d = start; (d < start+len) && (d < MAX_TABLELEN); d++)
            ltable[c][d] = fread8(handle);
          while (d < start+len)
          {
            fread8(handle);
            d++;
          }
          for (d = start; (d < start+len) && (d < MAX_TABLELEN); d++)
            rtable[c][d] = fread8(handle);
          while (d < start+len)
          {
            fread8(handle);
            d++;
          }
          for (d = start; (d < start+len) && (d < MAX_TABLELEN); d++)
          {
            if (ltable[c][d] == 0xff)
            {
              if (rtable[c][d])
                rtable[c][d] = rtable[c][d] - optr[c] + start + 1;
            }
          }
          if (c == PTBL)
          {
            pulsestart = start;
            pulseend = start + len;
          }
          instr[editorInfo.einum].ptr[c] = start + 1;
        }
        else instr[editorInfo.einum].ptr[c] = 0;
      }
    }
    // Goattracker 1.xx import
    if (!memcmp(ident, "GTI!", 4))
    {

      unsigned char pulse, pulseadd, pulselimitlow, pulselimithigh, wavelen;
      unsigned char filtertemp[4];
      int fw, fp, ff;

      // Erase old tabledata
      deleteinstrtable(editorInfo.einum);

      fw = gettablelen(WTBL);
      fp = gettablelen(PTBL);
      ff = gettablelen(FTBL);

      instr[editorInfo.einum].ad = fread8(handle);
      instr[editorInfo.einum].sr = fread8(handle);
      if (editorInfo.multiplier)
        instr[editorInfo.einum].gatetimer = 2 * editorInfo.multiplier;
      else
        instr[editorInfo.einum].gatetimer = 1;
      instr[editorInfo.einum].firstwave = 0x9;
      pulse = fread8(handle);
      pulseadd = fread8(handle);
      pulselimitlow = fread8(handle);
      pulselimithigh = fread8(handle);
      instr[editorInfo.einum].ptr[FTBL] = fread8(handle) ? ff+1 : 0;
      if (pulse & 1) instr[editorInfo.einum].gatetimer |= 0x80; // "No hardrestart" flag
        wavelen = fread8(handle)/2;
      fread(&instr[editorInfo.einum].name, MAX_INSTRNAMELEN, 1, handle);
      instr[editorInfo.einum].ptr[WTBL] = fw+1;

      // Convert wavetable
      for (d = 0; d < wavelen; d++)
      {
        if (fw < MAX_TABLELEN)
        {
          ltable[WTBL][fw] = fread8(handle);
          rtable[WTBL][fw] = fread8(handle);
          if (ltable[WTBL][fw] == 0xff)
            if (rtable[WTBL][fw]) rtable[WTBL][fw] += instr[editorInfo.einum].ptr[WTBL]-1;
          fw++;
        }
        else
        {
          fread8(handle);
          fread8(handle);
        }
      }

      // Remove empty wavetable afterwards
      if ((wavelen == 2) && (!ltable[WTBL][fw-2]) && (!rtable[WTBL][fw-2]))
      {
        instr[editorInfo.einum].ptr[WTBL] = 0;
        fw -= 2;
        ltable[WTBL][fw] = 0;
        rtable[WTBL][fw] = 0;
        ltable[WTBL][fw+1] = 0;
        rtable[WTBL][fw+1] = 0;
      }

      // Convert pulsetable
      pulse &= 0xfe;
      if (pulse)
      {
        int pulsetime, pulsedist, hlpos;

        // Initial pulse setting
        if (fp >= MAX_TABLELEN) goto PULSEDONE;
        pulsestart = fp;
        instr[editorInfo.einum].ptr[PTBL] = fp+1;
        ltable[PTBL][fp] = 0x80 | (pulse >> 4);
        rtable[PTBL][fp] = pulse << 4;
        fp++;

        // Pulse modulation
        if (pulseadd)
        {
          int startpulse = pulse*16;
          int currentpulse = pulse*16;
          // Phase 1: From startpos to high limit
          pulsedist = pulselimithigh*16 - currentpulse;
          if (pulsedist > 0)
          {
            pulsetime = pulsedist/pulseadd;
            currentpulse += pulsetime*pulseadd;
            while (pulsetime)
            {
              int acttime = pulsetime;
              if (acttime > 127) acttime = 127;
              if (fp >= MAX_TABLELEN) goto PULSEDONE;
              ltable[PTBL][fp] = acttime;
              rtable[PTBL][fp] = pulseadd / 2;
              fp++;
              pulsetime -= acttime;
            }
          }

          hlpos = fp;
          // Phase 2: from high limit to low limit
          pulsedist = currentpulse - pulselimitlow*16;
          if (pulsedist > 0)
          {
            pulsetime = pulsedist/pulseadd;
            currentpulse -= pulsetime*pulseadd;
            while (pulsetime)
            {
              int acttime = pulsetime;
              if (acttime > 127) acttime = 127;
              if (fp >= MAX_TABLELEN) goto PULSEDONE;
              ltable[PTBL][fp] = acttime;
              rtable[PTBL][fp] = -(pulseadd / 2);
              fp++;
              pulsetime -= acttime;
            }
          }

          // Phase 3: from low limit back to startpos/high limit
          if ((startpulse < pulselimithigh*16) && (startpulse > currentpulse))
          {
            pulsedist = startpulse - currentpulse;
            if (pulsedist > 0)
            {
              pulsetime = pulsedist/pulseadd;
              while (pulsetime)
              {
                int acttime = pulsetime;
                if (acttime > 127) acttime = 127;
                if (fp >= MAX_TABLELEN) goto PULSEDONE;
                ltable[PTBL][fp] = acttime;
                rtable[PTBL][fp] = pulseadd / 2;
                fp++;
                pulsetime -= acttime;
              }
            }
            // Pulse jump back to beginning
            if (fp >= MAX_TABLELEN) goto PULSEDONE;
            ltable[PTBL][fp] = 0xff;
            rtable[PTBL][fp] = instr[editorInfo.einum].ptr[PTBL] + 1;
            fp++;
          }
          else
          {
            pulsedist = pulselimithigh*16 - currentpulse;
            if (pulsedist > 0)
            {
              pulsetime = pulsedist/pulseadd;
              while (pulsetime)
              {
                int acttime = pulsetime;
                if (acttime > 127) acttime = 127;
                if (fp >= MAX_TABLELEN) goto PULSEDONE;
                ltable[PTBL][fp] = acttime;
                rtable[PTBL][fp] = pulseadd / 2;
                fp++;
                pulsetime -= acttime;
              }
            }
            // Pulse jump back to beginning
            if (fp >= MAX_TABLELEN) goto PULSEDONE;
            ltable[PTBL][fp] = 0xff;
            rtable[PTBL][fp] = hlpos + 1;
            fp++;
          }
        }
        else
        {
          // Pulse stopped
          if (fp >= MAX_TABLELEN) goto PULSEDONE;
          ltable[PTBL][fp] = 0xff;
          rtable[PTBL][fp] = 0;
          fp++;
        }
        PULSEDONE:
        pulseend = fp;
      }

      // Convert filter (if any)
      if ((instr[editorInfo.einum].ptr[FTBL]) && (ff < MAX_TABLELEN-2))
      {
        fread(filtertemp, sizeof filtertemp, 1, handle);
        // Filter set
        if (filtertemp[0])
        {
          ltable[FTBL][ff] = 0x80 + (filtertemp[1] & 0x70);
          rtable[FTBL][ff] = filtertemp[0];
          ff++;
          if (filtertemp[2])
          {
            ltable[FTBL][ff] = 0x00;
            rtable[FTBL][ff] = filtertemp[2];
            ff++;
          }
        }
        else
        {
          // Filter modulation
          int time = filtertemp[1];

          while (time)
          {
            int acttime = time;
            if (acttime > 127) acttime = 127;
            ltable[FTBL][ff] = acttime;
            rtable[FTBL][ff] = filtertemp[2];
            ff++;
            time -= acttime;
          }
        }

        // Jump to next step: always end the filter
        ltable[FTBL][ff] = 0xff;
        rtable[FTBL][ff] = 0;
        ff++;
      }
    }
    
    fclose(handle);

    // Convert pulsemodulation speed of < v2.4 instruments
    if ((ident[3] < '4') && (pulsestart != -1))
    {
      for (c = pulsestart; (c < pulseend) && (c < MAX_TABLELEN); c++)
      {
        if ((ltable[PTBL][c] < 0x80) && (rtable[PTBL][c]))
        {
          int speed = ((signed char)rtable[PTBL][c]);
          speed <<= 1;
          if (speed > 127) speed = 127;
          if (speed < -128) speed = -128;
          rtable[PTBL][c] = speed;
        }
      }
    }
    // Convert old legato/nohr parameters
    if (ident[3] < '5')
    {
      if (instr[editorInfo.einum].firstwave >= 0x80)
      {
        instr[editorInfo.einum].firstwave &= 0x7f;
        instr[editorInfo.einum].gatetimer |= 0x80;
      }
      if (!instr[editorInfo.einum].firstwave) instr[editorInfo.einum].gatetimer |= 0x40;
    }
  }
}

void clearsong(int cs, int cp, int ci, int ct, int cn)
{
  int c;

  if (!(cs | cp | ci | ct | cn)) return;

  stopsong();
  if (cs) numchannels = 3;          // Cabrita: un proyecto nuevo es de un SID (3 voces)

  masterfader = 0x0f;
  editorInfo.epmarkchn = -1;
  editorInfo.etmarknum = -1;
  editorInfo.esmarkchn = -1;
  followplay = 0;

  for (c = 0; c < MAX_CHN; c++)
  {
    int d;
    chn[c].mute = 0;
    chn[c].solo = 0;
    chn[c].solowas = 0;
    if (editorInfo.multiplier)
      chn[c].tempo = editorInfo.multiplier*6-1;
    else
      chn[c].tempo = 6-1;
    // Cabrita: with the player stopped, the position a stop leaves (0x7fffffff: the next
    // pattern is fetched when playback starts). It used to be 0 here and become that value
    // only if the audio thread handled the stop of the load afterwards: a race at startup,
    // and the stopped player skips a pulse table step on a row's first frame when it is 0.
    chn[c].pattptr = isplaying() ? 0 : 0x7fffffff;
    if (cs)
    {
      memset(loadedsongfilename, 0, sizeof loadedsongfilename);
      loadedsongdir[0] = 0;
      for (d = 0; d < MAX_SONGS; d++)
      {
        memset(&songorder[d][c][0], 0, MAX_SONGLEN+2);
        if (!d)
        {
          songorder[d][c][0] = c;
          songorder[d][c][1] = LOOPSONG;
        }
        else
        {
          songorder[d][c][0] = LOOPSONG;
        }
      }
	  editorUndoInfo.editorInfo[c].epnum = songorder[0][c][0];
	  editorUndoInfo.editorInfo[c].espos = 0;
	  editorUndoInfo.editorInfo[c].esend = 0;
    }
  }
  if (cs)
  {
    editorInfo.esview = 0;
    editorInfo.eseditpos = 0;
    editorInfo.escolumn = 0;
    editorInfo.eschn = 0;
    editorInfo.esnum = 0;
    editorInfo.eppos = 0;
    editorInfo.epview =-VISIBLEPATTROWS/2;
    editorInfo.epcolumn = 0;
    editorInfo.epchn = 0;
  }
  if (cn)
  {
    memset(songname, 0, sizeof songname);
    memset(authorname, 0, sizeof authorname);
    memset(copyrightname, 0, sizeof copyrightname);
    editorInfo.enpos = 0;
  }
  if (cp)
  {
    memset(loadedsongfilename, 0, sizeof loadedsongfilename);
    for (c = 0; c < MAX_PATT; c++)
      clearpattern(c);
  }
  if (ci)
  {
    for (c = 0; c < MAX_INSTR; c++)
      clearinstr(c);
    memset(&instrcopybuffer, 0, sizeof(INSTR));
    editorInfo.eipos = 0;
    editorInfo.eicolumn = 0;
    editorInfo.einum = 1;
  }
  if (ct == 1)
  {
    for (c = MAX_TABLES-1; c >= 0; c--)
    {
      memset(ltable[c], 0, MAX_TABLELEN);
      memset(rtable[c], 0, MAX_TABLELEN);
      settableview(c, 0);
    }
  }
  countpatternlengths();

  if (cs)
	  undoInitAllAreas();
  if (cs || cp) forgetextravoices();
  if (cs && cp && ci && ct) marksongsaved();   // Cabrita: a new, empty project has nothing to save
}

void countpatternlengths(void)
{
  int c, d, e;

  highestusedpattern = 0;
  highestusedinstr = 0;
  for (c = 0; c < MAX_PATT; c++)
  {
    for (d = 0; d <= MAX_PATTROWS; d++)
    {
      if (pattern[c][d*4] == ENDPATT) break;
      if ((pattern[c][d*4] != REST) || (pattern[c][d*4+1]) || (pattern[c][d*4+2]) || (pattern[c][d*4+3]))
        highestusedpattern = c;
      if (pattern[c][d*4+1] > highestusedinstr) highestusedinstr = pattern[c][d*4+1];
    }
    pattlen[c] = d;
  }

  for (e = 0; e < MAX_SONGS; e++)
  {
    for (c = 0; c < MAX_CHN; c++)
    {
      for (d = 0; d < MAX_SONGLEN; d++)
      {
        if (songorder[e][c][d] >= LOOPSONG) break;
        if ((songorder[e][c][d] < REPEAT) && (songorder[e][c][d] > highestusedpattern))
          highestusedpattern = songorder[e][c][d];
      }
      songlen[e][c] = d;
    }
  }
}

void countthispattern(void)
{
  int c, d, e;

  c = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;
  for (d = 0; d <= MAX_PATTROWS; d++)
  {
    if (pattern[c][d*4] == ENDPATT) break;
  }
  pattlen[c] = d;

  e = editorInfo.esnum;
  c = editorInfo.eschn;
  for (d = 0; d < MAX_SONGLEN; d++)
  {
    if (songorder[e][c][d] >= LOOPSONG) break;
    if (songorder[e][c][d] > highestusedpattern)
      highestusedpattern = songorder[e][c][d];
  }
  songlen[e][c] = d;
}

int insertpattern(int p)
{
  int c, d, e;

  findusedpatterns();
  if (p >= MAX_PATT-2) return 0;
  if (pattused[MAX_PATT-1]) return 0;

  // Mark all patterns from this point onwards for undo.
  for (int i = p + 1;i < MAX_PATT - p - 2;i++)
  {
	  undoAreaSetCheckForChange(UNDO_AREA_PATTERN, i, UNDO_AREA_DIRTY_CHECK);
  }

  memmove(pattern[p+2], pattern[p+1], (MAX_PATT-p-2)*(MAX_PATTROWS*4+4));  
  countpatternlengths();

  for (c = 0; c < MAX_SONGS; c++)
  {
    if (songhasdata(c))
    {
      for (d = 0; d < numchannels; d++)
      {
        for (e = 0; e < songlen[c][d]; e++)
        {
          if ((songorder[c][d][e] < REPEAT) && (songorder[c][d][e] > p) && (songorder[c][d][e] != MAX_PATT-1))
            songorder[c][d][e]++;
        }
      }
    }
  }
  
  for (c = 0; c < numchannels; c++)
  {
    if ((editorUndoInfo.editorInfo[c].epnum > p) && (editorUndoInfo.editorInfo[c].epnum != MAX_PATT-1)) editorUndoInfo.editorInfo[c].epnum++;
  }

  return 1;
}

void deletepattern(int p)
{
  int c, d, e;

  if (p == MAX_PATT-1) return;

  memmove(pattern[p], pattern[p+1], (MAX_PATT-p-1)*(MAX_PATTROWS*4+4));
  clearpattern(MAX_PATT-1);
  countpatternlengths();

  for (c = 0; c < MAX_SONGS; c++)
  {
    if (songhasdata(c))
    {
      for (d = 0; d < numchannels; d++)
      {
        for (e = 0; e < songlen[c][d]; e++)
        {
          if ((songorder[c][d][e] < REPEAT) && (songorder[c][d][e] > p))
            songorder[c][d][e]--;
        }
      }
    }
  }
  
  for (c = 0; c < numchannels; c++)
  {
    if (editorUndoInfo.editorInfo[c].epnum > p) editorUndoInfo.editorInfo[c].epnum--;
  }
}

void clearpattern(int p)
{
  int c;

  memset(pattern[p], 0, MAX_PATTROWS*4);
  for (c = 0; c < defaultpatternlength; c++) pattern[p][c*4] = REST;
  for (c = defaultpatternlength; c <= MAX_PATTROWS; c++) pattern[p][c*4] = ENDPATT;
}

void findusedpatterns(void)
{
  int c, d, e;

  countpatternlengths();
  memset(pattused, 0, sizeof pattused);
  for (c = 0; c < MAX_SONGS; c++)
  {
    if (songhasdata(c))
    {
      for (d = 0; d < numchannels; d++)
      {
        for (e = 0; e < songlen[c][d]; e++)
        {
          if (songorder[c][d][e] < REPEAT)
            pattused[songorder[c][d][e]] = 1;
        }
      }
    }
  }
}

void findduplicatepatterns(void)
{
  int c, d;

  findusedpatterns();

  for (c = 0; c < MAX_PATT; c++)
  {
    if (pattused[c])
    {
      for (d = c+1; d < MAX_PATT; d++)
      {
        if (pattlen[d] == pattlen[c])
        {
          if (!memcmp(pattern[c], pattern[d], pattlen[c]*4))
          {
            int f, g, h;

            for (f = 0; f < MAX_SONGS; f++)
            {
              if (songhasdata(f))
              {
                for (g = 0; g < numchannels; g++)
                {
                  for (h = 0; h < songlen[f][g]; h++)
                  {
                    if (songorder[f][g][h] == d)
                      songorder[f][g][h] = c;
                  }
                }
              }
            }
            for (f = 0; f < numchannels; f++)
              if (editorUndoInfo.editorInfo[f].epnum == d) editorUndoInfo.editorInfo[f].epnum = c;
          }
        }
      }
    }
  }

  findusedpatterns();
}

void optimizeeverything(int oi, int ot)
{
  int c, d, e;

  stopsong();

  findduplicatepatterns();

  memset(instrused, 0, sizeof instrused);

  for (c = MAX_PATT-1; c >= 0; c--)
  {
    if (pattused[c])
    {
      for (d = 0; d < MAX_PATTROWS; d++)
      {
        if (pattern[c][d*4] == ENDPATT) break;
        if ((pattern[c][d*4+1]) && (pattern[c][d*4+1] < MAX_INSTR))
          instrused[pattern[c][d*4+1]] = 1;
      }
    }
    else deletepattern(c);
  }

  countpatternlengths();

  if (oi)
  {
    // Cabrita: se compactan los instrumentos 1-127 salvo el $3F, que se queda en su lugar
    // (como en GoatTracker, donde era el último: puede ser el instrumento de tempo).
    // Con 63 instrumentos o menos el resultado es el mismo de siempre.
    unsigned char newnum[MAX_INSTR];
    int next = 1;
    memset(newnum, 0, sizeof newnum);
    for (c = 1; c < MAX_INSTR; c++)
    {
      if (c == TEMPO_INSTR) { newnum[c] = c; continue; }
      if (!instrused[c]) continue;
      if (next == TEMPO_INSTR) next++;
      newnum[c] = next++;
    }
    for (c = 1; c < MAX_INSTR; c++)
    {
      if (c == TEMPO_INSTR) continue;
      if (!newnum[c]) clearinstr(c);
      else if (newnum[c] != c)
      {
        instr[newnum[c]] = instr[c];
        clearinstr(c);
      }
    }
    for (d = 0; d < MAX_PATT; d++)
    {
      for (e = 0; e < pattlen[d]; e++)
      {
        int i = pattern[d][e*4+1];
        if ((i > 0) && (i < MAX_INSTR) && (i != TEMPO_INSTR))
          pattern[d][e*4+1] = newnum[i];
      }
    }
  }

  if (ot)
  {
    for (c = 0; c < MAX_TABLES; c++) optimizetable(c);
  }
}

void mergesong(void)
{
  int c;
  char ident[4];
  FILE *handle;
  int songbase;
  int pattbase;
  int instrbase;
  int tablebase[MAX_TABLES];

  // Determine amount of patterns & instruments
  countpatternlengths();
  highestusedinstr = 0;
  for (c = 1; c < MAX_INSTR; c++)
  {
    if ((instr[c].ad) || (instr[c].sr) || (instr[c].ptr[0]) || (instr[c].ptr[1]) ||
        (instr[c].ptr[2]) || (instr[c].vibdelay) || (instr[c].ptr[3]))
    {
      if (c > highestusedinstr) highestusedinstr = c;
    }
  }

  // Determine amount of songs
  c = MAX_SONGS - 1;
  for (;;)
  {
    if (songhasdata(c)) break;
    if (c == 0) break;
    c--;
  }     
  
  pattbase = highestusedpattern + 1;
  instrbase = highestusedinstr;
  songbase = c + 1;

  for (c = 0; c < MAX_TABLES; c++)
  {
    tablebase[c] = gettablelen(c);
  }

  handle = fopen(songfilename, "rb");

  if (handle)
  {
    fread(ident, 4, 1, handle);
    if ((!memcmp(ident, "GTS3", 4)) || (!memcmp(ident, "GTS4", 4)) || (!memcmp(ident, "GTS5", 4)) || (!memcmp(ident, "CBS5", 4)))
    {
      int d;
      int e;
      int length;
      int amount;
      int loadsize;

      // Skip infotexts
      fseek(handle, sizeof songname + sizeof authorname + sizeof copyrightname, SEEK_CUR);

      // Cabrita: solo se combinan proyectos con la misma cantidad de voces
      if (determinechannels(handle) != numchannels)
        goto ABORT;

      // Read songorderlists
      amount = fread8(handle);
      if (amount + songbase > MAX_SONGS)
        goto ABORT;
      for (d = 0; d < amount; d++)
      {
        for (c = 0; c < numchannels; c++)
        {
          length = fread8(handle);
          loadsize = length;
          loadsize++;
          fread(songorder[songbase + d][c], loadsize, 1, handle);
          // Remap patterns
          for (e = 0; e < loadsize - 1; e++)
          {
            if (songorder[songbase + d][c][e] < REPEAT)
              songorder[songbase + d][c][e] += pattbase;
          }
        }
      }
      // Read instruments
      amount = fread8(handle);
      if (amount + instrbase >= MAX_INSTR)
        goto ABORT;
      for (c = 1; c <= amount; c++)
      {
        instr[c + instrbase].ad = fread8(handle);
        instr[c + instrbase].sr = fread8(handle);
        instr[c + instrbase].ptr[WTBL] = fread8(handle);
        instr[c + instrbase].ptr[PTBL] = fread8(handle);
        instr[c + instrbase].ptr[FTBL] = fread8(handle);
        instr[c + instrbase].ptr[STBL] = fread8(handle);
        if (instr[c + instrbase].ptr[WTBL] > 0)
          instr[c + instrbase].ptr[WTBL] += tablebase[WTBL];
        if (instr[c + instrbase].ptr[PTBL] > 0)
          instr[c + instrbase].ptr[PTBL] += tablebase[PTBL];
        if (instr[c + instrbase].ptr[FTBL] > 0)
          instr[c + instrbase].ptr[FTBL] += tablebase[FTBL];
        if (instr[c + instrbase].ptr[STBL] > 0)
          instr[c + instrbase].ptr[STBL] += tablebase[STBL];
        instr[c + instrbase].vibdelay = fread8(handle);
        instr[c + instrbase].gatetimer = fread8(handle);
        instr[c + instrbase].firstwave = fread8(handle);
        fread(&instr[c + instrbase].name, MAX_INSTRNAMELEN, 1, handle);
      }
      // Read tables
      for (c = 0; c < MAX_TABLES; c++)
      {
        loadsize = fread8(handle);
        if (loadsize + tablebase[c] > MAX_TABLELEN)
          goto ABORT;
        fread(&ltable[c][tablebase[c]], loadsize, 1, handle);
        fread(&rtable[c][tablebase[c]], loadsize, 1, handle);
        // Remap jumps and tablecommands
        for (d = tablebase[c]; d < tablebase[c] + loadsize; d++)
        {
          if (ltable[c][d] == 0xff && rtable[c][d] > 0)
            rtable[c][d] += tablebase[c];
          if (c == 0 && (ltable[c][d] >= WAVECMD && ltable[c][d] <= WAVELASTCMD))
          {
            int cmd = ltable[c][d] & 0xf;
            if (cmd == CMD_SETWAVEPTR && rtable[c][d] > 0)
              rtable[c][d] += tablebase[WTBL];
            if (cmd == CMD_SETPULSEPTR && rtable[c][d] > 0)
              rtable[c][d] += tablebase[PTBL];
            if (cmd == CMD_SETFILTERPTR && rtable[c][d] > 0)
              rtable[c][d] += tablebase[FTBL];
            if (((cmd >= CMD_PORTAUP && cmd <= CMD_VIBRATO) || cmd == CMD_FUNKTEMPO) && rtable[c][d] > 0)
              rtable[c][d] += tablebase[STBL];
          }
        }
      }
      // Read patterns
      amount = fread8(handle);
      if (amount + pattbase > MAX_PATT)
        goto ABORT;

      for (c = 0; c < amount; c++)
      {
        length = fread8(handle) * 4;
        fread(pattern[c + pattbase], length, 1, handle);
        // Remap pattern instruments and commands
        for (d = 0; d < length; d += 4)
        {
          if (pattern[c + pattbase][d + 1] > 0)
            pattern[c + pattbase][d + 1] += instrbase;
          if (pattern[c + pattbase][d + 2] == CMD_SETWAVEPTR && pattern[c + pattbase][d + 3] > 0)
            pattern[c + pattbase][d + 3] += tablebase[WTBL];
          if (pattern[c + pattbase][d + 2] == CMD_SETPULSEPTR && pattern[c + pattbase][d + 3] > 0)
            pattern[c + pattbase][d + 3] += tablebase[PTBL];
          if (pattern[c + pattbase][d + 2] == CMD_SETFILTERPTR && pattern[c + pattbase][d + 3] > 0)
            pattern[c + pattbase][d + 3] += tablebase[FTBL];
          if (((pattern[c + pattbase][d + 2] >= CMD_PORTAUP && pattern[c + pattbase][d + 2] <= CMD_VIBRATO) ||
            pattern[c + pattbase][d + 2] == CMD_FUNKTEMPO) && pattern[c + pattbase][d + 3] > 0)
            pattern[c + pattbase][d + 3] += tablebase[STBL];
        }
      }
    }
  }

  ABORT:
  fclose(handle);
  countpatternlengths();
  songchange();
}
