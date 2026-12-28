#ifndef GSONG_H
#define GSONG_H

#ifndef GSONG_C
extern INSTR instr[MAX_INSTR];
extern unsigned char ltable[MAX_TABLES][MAX_TABLELEN];
extern unsigned char rtable[MAX_TABLES][MAX_TABLELEN];
extern unsigned char songorder[MAX_SONGS][MAX_CHN][MAX_SONGLEN+2];
extern unsigned char pattern[MAX_PATT][MAX_PATTROWS*4+4];
extern char songname[MAX_STR];
extern char authorname[MAX_STR];
extern char copyrightname[MAX_STR];
extern int pattlen[MAX_PATT];
extern int songlen[MAX_SONGS][MAX_CHN];
extern int numchannels;          // Cabrita: voces del proyecto, 3 (un SID) o 6 (dos SID)
int songhasdata(int s);
int setnumchannels(int n);        // Cabrita: pasa el proyecto a 3 o 6 voces (0 = no hay patrones libres)
int extravoiceshavedata(void);
extern char loadedsongdir[];      // Cabrita: carpeta del archivo del proyecto
void marksongsaved(void);         // Cabrita: el proyecto queda como está en disco
int songmodified(void);           // Cabrita: hay cambios sin guardar
void getsavedstate(unsigned long long *h);
void setsavedstate(unsigned long long h);    // Cabrita: las voces 4-6 tienen algo escrito           // Cabrita: todas las voces del proyecto tienen lista de orden
extern int highestusedpattern;
extern int highestusedinstr;
#endif

int loadsong(void);                // Cabrita: 1 = loaded
int cabrita_writesong(const char *path);   // Cabrita: writes the .sng; the file is whole or as it was
unsigned long long songhash(void);
void mergesong(void);
void loadinstrument(void);
int savesong(void);
int saveinstrument(void);
void clearsong(int cs, int cp, int ci, int cf, int cn);
void countpatternlengths(void);
void countthispattern(void);
void clearpattern(int p);
int insertpattern(int p);
void deletepattern(int p);
void findusedpatterns(void);
void findduplicatepatterns(void);
void optimizeeverything(int oi, int ot);

#endif
