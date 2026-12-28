// Cabrita: recovery copies of the project (Esteban Sebastiani, December 2026). GPL v2 or later.
//
// While the project has unsaved changes, a copy is kept in ~/.goattrk/recuperacion, at most
// some seconds behind (RECOVER_SECONDS). It goes away when the project is saved or the user
// chooses not to save. If the program ends any other way (power cut, crash), the copy stays,
// and the next start offers it. The project's own file is never touched here.
//
// Each session has <time>-<pid>.sng (the copy), .txt (name and folder of the project's file)
// and .lock, held with flock() while the session lives: the system releases it when the
// process ends in any way, so a copy whose lock is free has no owner.

#include "goattrk2.h"
#include "gskin.h"
#include "grecover.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/file.h>

#define RECOVER_SECONDS 15
#define MAX_ORPHANS 32

typedef struct { char base[64]; time_t when; int lock; } ORPHAN;

static char dir[MAX_PATHNAME];
static char base[64];
static int lockfd = -1;
static int have = 0;                       // there is a copy of this session
static unsigned long long copied = 0;      // state of the project in that copy
static Uint32 lasttick = 0;
static Uint32 interval = RECOVER_SECONDS * 1000;

static void path(char *out, const char *b, const char *ext)
{
  snprintf(out, MAX_PATHNAME, "%s/%s%s", dir, b, ext);
}

static int opendirs(void)
{
  const char *home = getenv("HOME");
  if (dir[0]) return 1;
  if ((!home) || (strlen(home) > MAX_PATHNAME - 128)) return 0;
  snprintf(dir, sizeof dir, "%s/.goattrk", home);
  mkdir(dir, 0700);
  strcat(dir, "/recuperacion");
  if ((mkdir(dir, 0700) != 0) && (errno != EEXIST)) { dir[0] = 0; return 0; }
  return 1;
}

static int takelock(const char *b)
{
  char p[MAX_PATHNAME];
  int fd;
  path(p, b, ".lock");
  fd = open(p, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
  if (fd < 0) return -1;
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) { close(fd); return -1; }
  return fd;
}

static void removefiles(const char *b, int lockaswell)
{
  char p[MAX_PATHNAME];
  path(p, b, ".sng"); unlink(p);
  path(p, b, ".txt"); unlink(p);
  if (lockaswell) { path(p, b, ".lock"); unlink(p); }
}

void recover_drop(void)
{
  if (have) removefiles(base, 0);
  have = 0;
  copied = 0;
}

static void writecopy(void)
{
  char p[MAX_PATHNAME], t[MAX_PATHNAME];
  FILE *f;
  if (!opendirs()) return;
  if (lockfd < 0)
  {
    snprintf(base, sizeof base, "%ld-%d", (long)time(NULL), (int)getpid());
    lockfd = takelock(base);
    if (lockfd < 0) return;
  }
  // the names first: a copy without them can be opened, but it would have to be named again
  path(p, base, ".txt");
  snprintf(t, sizeof t, "%s", p);
  if (strlen(t) + 5 < sizeof t) strcat(t, ".tmp");
  f = fopen(t, "wb");
  if (f)
  {
    int ok;
    fprintf(f, "%s\n%s\n", loadedsongfilename, loadedsongdir);
    ok = (!ferror(f)) && (fflush(f) == 0) && (fsync(fileno(f)) == 0);
    if (fclose(f) != 0) ok = 0;
    if ((!ok) || (rename(t, p) != 0)) unlink(t);
  }
  path(p, base, ".sng");
  if (cabrita_writesong(p))
  {
    have = 1;
    copied = songhash();
  }
}

static void tick(void)
{
  Uint32 now = SDL_GetTicks();
  if (now - lasttick < interval) return;
  lasttick = now;
  if (!songmodified()) { recover_drop(); return; }
  if ((!have) || (songhash() != copied)) writecopy();
}

void recover_start(void)
{
  // For testing: CABRITA_RECUPERACION_MS changes how often the project is looked at
  const char *ms = getenv("CABRITA_RECUPERACION_MS");
  if (ms && (atoi(ms) > 0)) interval = atoi(ms);
  lasttick = SDL_GetTicks();
  cabrita_tick = tick;
}

void recover_end(int keep)
{
  cabrita_tick = NULL;
  if (keep) writecopy();
  else recover_drop();
  if (lockfd >= 0)
  {
    if (!have) removefiles(base, 1);
    close(lockfd);
    lockfd = -1;
  }
}

static int newestfirst(const void *a, const void *b)
{
  time_t x = ((const ORPHAN *)a)->when, y = ((const ORPHAN *)b)->when;
  return (x < y) - (x > y);
}

static void readnames(const char *b, char *name, char *folder)
{
  char p[MAX_PATHNAME];
  FILE *f;
  name[0] = folder[0] = 0;
  path(p, b, ".txt");
  f = fopen(p, "rb");
  if (!f) return;
  if (fgets(name, MAX_FILENAME, f)) name[strcspn(name, "\n")] = 0;
  if (fgets(folder, MAX_PATHNAME, f)) folder[strcspn(folder, "\n")] = 0;
  fclose(f);
}

static int opencopy(const char *b, const char *name, const char *folder)
{
  path(songfilename, b, ".sng");
  if (!loadsong())
  {
    skin_alert(TR("Could not open the recovery copy"), songfilename);
    return 0;
  }
  if (folder[0] && (chdir(folder) == 0)) initpaths();
  // it is the project it was: Save writes over its file (or asks, if it never had one)
  snprintf(loadedsongfilename, MAX_FILENAME, "%s", name);
  snprintf(songfilename, MAX_FILENAME, "%s", name);
  snprintf(loadedsongdir, MAX_PATHNAME, "%s", folder);
  setsavedstate(0);                        // with unsaved changes
  return 1;
}

int recover_offer(void)
{
  ORPHAN o[MAX_ORPHANS];
  int n = 0, c, opened = 0, stop = 0;
  DIR *d;
  struct dirent *de;

#if GSKIN_AVAILABLE
  if (!skin_active) return 0;
#else
  return 0;
#endif
  if (!opendirs()) return 0;
  d = opendir(dir);
  if (!d) return 0;
  while ((de = readdir(d)) && (n < MAX_ORPHANS))
  {
    size_t l = strlen(de->d_name);
    char p[MAX_PATHNAME];
    struct stat st;
    int fd;
    if ((l < 5) || (l >= sizeof o[0].base) || strcmp(de->d_name + l - 4, ".sng")) continue;
    snprintf(o[n].base, sizeof o[n].base, "%.*s", (int)(l - 4), de->d_name);
    path(p, o[n].base, ".sng");
    if ((stat(p, &st) != 0) || (!S_ISREG(st.st_mode))) continue;
    fd = takelock(o[n].base);
    if (fd < 0) continue;                  // another Cabrita is working on it
    o[n].when = st.st_mtime;
    o[n].lock = fd;
    n++;
  }
  closedir(d);
  qsort(o, n, sizeof o[0], newestfirst);

  for (c = 0; c < n; c++)
  {
    if (!stop)
    {
      char name[MAX_FILENAME], folder[MAX_PATHNAME];
      int a;
      readnames(o[c].base, name, folder);
      a = skin_askrecover(name, (long)o[c].when);
      if (a == 0)
      {
        stop = 1;
        if (opencopy(o[c].base, name, folder))
        {
          opened = 1;
          writecopy();                     // this session's own copy, and only then remove the old one
          if (have) removefiles(o[c].base, 1);
        }
      }
      else if (a == 2) removefiles(o[c].base, 1);
      else stop = 1;                       // not now: it is offered again next time
    }
    close(o[c].lock);
  }
  return opened;
}
