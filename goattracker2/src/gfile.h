#ifndef GFILE_H
#define GFILE_H

#define MAX_DIRFILES 16384
// Cabrita: 60 and 256 in GoatTracker: a project whose name was longer than 59 did not open. macOS
// allows 255 bytes in a name and 1024 in a path (gt2reloc keeps a whole path in the "file name").
#define MAX_FILENAME 1024
#define MAX_PATHNAME 1024
#define MAX_TEXTBUFFER 4096
#define FILESEL_WIDTH 60          // columns for names in the text-mode file selector

typedef struct
{
  char *name;
  int attribute;
} DIRENTRY;

void initpaths(void);
int fileselector(char *name, char *path, char *filter, char *title, int filemode);
void editstring(char *buffer, int maxlength);
int cmpname(char *string1, char *string2);

#endif

