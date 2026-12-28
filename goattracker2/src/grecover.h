// Cabrita: recovery copies of the project (Esteban Sebastiani, December 2026). GPL v2 or later.
#ifndef GRECOVER_H
#define GRECOVER_H
void recover_start(void);         // from here on, a copy is kept while there are unsaved changes
int recover_offer(void);          // copies left by a session that did not end: 1 = one was opened
void recover_drop(void);          // the project was saved or its changes discarded: no copy needed
void recover_end(int keep);       // leaving; keep: there are changes nobody was asked about
#endif
