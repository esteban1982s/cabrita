#ifndef GDISPLAY_H
#define GDISPLAY_H

#define CNORMAL 8
#define CMUTE 3
#define CEDIT 10
#define CPLAYING 12
#define CCOMMAND 7
#define CTITLE 15
#define CWARN 2      // Cabrita: a problem found by Verify Project (late attack, filter wrap)
#define CWARNBG 11   // Cabrita: background of a table row with a problem

void printmainscreen(void);
void displayupdate(void);
void printstatus(void);
void resettime(void);
void incrementtime(void);

#endif
