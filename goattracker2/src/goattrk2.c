// Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
// GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
//
//
// GOATTRACKER v2.76
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
//

#define GOATTRK2_C

#ifdef __WIN32__
#include <windows.h>
#endif

#include "goattrk2.h"
#include "gcabrita.h"
#include "gskin.h"
#include "bme.h"

int menu = 0;
//int editorInfo.editmode = EDIT_PATTERN;
int recordmode = 1;
int followplay = 0;
int gcmdline = 0;      // Cabrita: -G given on the command line (classic tuning)
void cabrita_settingschanged(void);
void do_sound_init();
void cabrita_openfile(const char *path);
extern int cabrita_lastplay;
int cabrita_toolaction(int a);
static void applymousecycle(int d);
int cabrita_savecopy(const char *dir, const char *name);
int cabrita_settempo(int a, int b);
int hexnybble = -1;
int stepsize = 4;
int autoadvance = 0;
int defaultpatternlength = 64;
int cursorflash = 0;
int cursorcolortable[] = { 1,2,7,2 };
int exitprogram = 0;
//int eacolumn = 0;
int eamode = 0;

unsigned keypreset = KEY_TRACKER;
unsigned playerversion = 0;
int fileformat = FORMAT_PRG;
int zeropageadr = 0xfc;
int playeradr = 0x1000;
//unsigned editorInfo.sidmodel = 0;
//unsigned multiplier = 1;
//unsigned adparam = 0x0f00;
//unsigned ntsc = 0;
unsigned patterndispmode = 0;
unsigned sidaddress = 0xd400;
//unsigned finevibrato = 1;
//unsigned optimizepulse = 1;
//unsigned optimizerealtime = 1;
unsigned customclockrate = 0;
//unsigned usefinevib = 0;
unsigned b = DEFAULTBUF;
unsigned mr = DEFAULTMIXRATE;
unsigned writer = 0;
unsigned hardsid = 0;
unsigned catweasel = 0;
unsigned interpolate = 3;
unsigned residdelay = 0;
unsigned hardsidbufinteractive = 20;
unsigned hardsidbufplayback = 400;
float basepitch = 0.0f;
float equaldivisionsperoctave = 12.0f;
int tuningcount = 0;
double tuning[96];
extern unsigned bigwindow;

char configbuf[MAX_PATHNAME];
char loadedsongfilename[MAX_FILENAME];
char songfilename[MAX_FILENAME];
char songfilter[MAX_FILENAME];
char songpath[MAX_PATHNAME];
char instrfilename[MAX_FILENAME];
char instrfilter[MAX_FILENAME];
char instrpath[MAX_PATHNAME];
char packedpath[MAX_PATHNAME];

extern char *notename[];
char *programname = PROGRAMNAME;
char *patchname = PATCHNAME;
char specialnotenames[186];
char scalatuningfilepath[MAX_PATHNAME];
char tuningname[64];

char textbuffer[MAX_PATHNAME];

unsigned char hexkeytbl[] = { '0', '1', '2', '3', '4', '5', '6', '7',
  '8', '9', 'a', 'b', 'c', 'd', 'e', 'f' };

extern unsigned char datafile[];

char* usage[] = {
	"Usage: goattrk2 [songname] [options]",
	"Options:",
	"-Axx Set ADSR parameter for hardrestart in hex. DEFAULT=0F00",
	"-Bxx Set sound buffer length in milliseconds DEFAULT=100",
	"-Cxx Use CatWeasel MK3 PCI SID (0 = off, 1 = on)",
	"-Dxx Pattern row display (0 = decimal, 1 = hex, 2 = decimal w/dots, 3 = hex w/dots)",
	"-Exx Set emulated SID model (0 = 6581 1 = 8580) DEFAULT=8580",
	"-Fxx Set custom SID clock cycles per second (0 = use PAL/NTSC default)",
	"-Gxx Set pitch of A-4 in Hz (0 = use default frequencytable, close to 440Hz)",
	"-Hxx Use HardSID (0 = off, 1 = HardSID ID0 2 = HardSID ID1 etc.)",
	"-Ixx Set reSID interpolation (0 = off, 1 = on, 2 = distortion, 3 = distortion & on) DEFAULT=3",
	"-Jxx Set special note names (2 chars for every note in an octave/cycle, e.g. C-DbD-EbE-F-GbG-AbA-BbB-)",
	"-Kxx Note-entry mode (0 = Protracker, 1 = DMC, 2 = Janko) DEFAULT=Protracker",
	"-Lxx SID memory location in hex. DEFAULT=D400",
	"-Mxx Set sound mixing rate DEFAULT=44100",
	"-Oxx Set pulseoptimization/skipping (0 = off, 1 = on) DEFAULT=on",
	"-Qxx Set equal divisions per octave (12 = default, 8.2019143 = Bohlen-Pierce)",
	"-Rxx Set realtime-effect optimization/skipping (0 = off, 1 = on) DEFAULT=on",
	"-Sxx Set speed multiplier (0 for 25Hz, 1 for 1x, 2 for 2x etc.)",
	"-Txx Set HardSID interactive mode sound buffer length in milliseconds DEFAULT=20, max.buffering=0",
	"-Uxx Set HardSID playback mode sound buffer length in milliseconds DEFAULT=400, max.buffering=0",
	"-Vxx Set finevibrato conversion (0 = off, 1 = on) DEFAULT=on",
	"-Xxx Set window type (0 = window, 1 = fullscreen) DEFAULT=window",
	"-Yxx Path to a Scala tuning file .scl",
	"-Zxx Set random reSID write delay in cycles (0 = off) DEFAULT=off",
	"-wxx Set window scale factor (1 = no scaling, 2 to 4 = 2 to 4 times bigger window) DEFAULT=1",
	"-N   Use NTSC timing",
	"-P   Use PAL timing (DEFAULT)",
	"-W   Write sound output to a file SIDAUDIO.RAW",
	"-?   Show this info again",
	"-??  Standalone online help window",
};

int usagelen = (sizeof usage / sizeof usage[0]);

int main(int argc, char **argv)
{
	char filename[MAX_PATHNAME];
	FILE *configfile;
	int c, d;

	// Cabrita: opened from the Finder the app starts in "/"; use the home folder instead
	{
		char cwd[MAX_PATHNAME];
		if ((getcwd(cwd, sizeof cwd)) && (!strcmp(cwd, "/")) && (getenv("HOME"))) chdir(getenv("HOME"));
	}

#if GSKIN_AVAILABLE
	skin_importcli(argc, argv);
#endif

	// DEFAULT SETTINGS
	editorInfo.adparam = 0x0f00;
	editorInfo.editmode = EDIT_PATTERN;
	editorInfo.esmarkchn = -1;
	editorInfo.epoctave = 2;
	editorInfo.epmarkchn = -1;
	editorInfo.etmarknum = -1;
	editorInfo.etlock = 1;
	editorInfo.ntsc = 0;
	editorInfo.multiplier = 1;
	editorInfo.sidmodel = 1;
	editorInfo.finevibrato = 1;
	editorInfo.optimizepulse = 1;
	editorInfo.optimizerealtime = 1;

	programname += sizeof "$VER:";
	// Open datafile
	io_openlinkeddatafile(datafile);

	// Load configuration
#ifdef __WIN32__
	GetModuleFileName(NULL, filename, MAX_PATHNAME);
	filename[strlen(filename) - 3] = 'c';
	filename[strlen(filename) - 2] = 'f';
	filename[strlen(filename) - 1] = 'g';
#elif __amigaos__
	strcpy(filename, "PROGDIR:goattrk2.cfg");
#else
	strcpy(filename, getenv("HOME"));
	strcat(filename, "/.goattrk/goattrk2.cfg");
#endif
	specialnotenames[0] = 0;
	scalatuningfilepath[0] = 0;
	configfile = fopen(filename, "rt");
	if (configfile)
	{
		getparam(configfile, &b);
		getparam(configfile, &mr);
		getparam(configfile, &hardsid);
		getparam(configfile, &editorInfo.sidmodel);
		getparam(configfile, &editorInfo.ntsc);
		getparam(configfile, (unsigned *)&fileformat);
		getparam(configfile, (unsigned *)&playeradr);
		getparam(configfile, (unsigned *)&zeropageadr);
		getparam(configfile, &playerversion);
		getparam(configfile, &keypreset);
		getparam(configfile, (unsigned *)&stepsize);
		getparam(configfile, &editorInfo.multiplier);
		getparam(configfile, &catweasel);
		getparam(configfile, &editorInfo.adparam);
		getparam(configfile, &interpolate);
		getparam(configfile, &patterndispmode);
		getparam(configfile, &sidaddress);
		getparam(configfile, &editorInfo.finevibrato);
		getparam(configfile, &editorInfo.optimizepulse);
		getparam(configfile, &editorInfo.optimizerealtime);
		getparam(configfile, &residdelay);
		getparam(configfile, &customclockrate);
		getparam(configfile, &hardsidbufinteractive);
		getparam(configfile, &hardsidbufplayback);
		getfloatparam(configfile, &filterparams.distortionrate);
		getfloatparam(configfile, &filterparams.distortionpoint);
		getfloatparam(configfile, &filterparams.distortioncfthreshold);
		getfloatparam(configfile, &filterparams.type3baseresistance);
		getfloatparam(configfile, &filterparams.type3offset);
		getfloatparam(configfile, &filterparams.type3steepness);
		getfloatparam(configfile, &filterparams.type3minimumfetresistance);
		getfloatparam(configfile, &filterparams.type4k);
		getfloatparam(configfile, &filterparams.type4b);
		getfloatparam(configfile, &filterparams.voicenonlinearity);
		getparam(configfile, (unsigned*)&win_fullscreen);
		getparam(configfile, &bigwindow);
		getfloatparam(configfile, &basepitch);
		getfloatparam(configfile, &equaldivisionsperoctave);
		getstringparam(configfile, specialnotenames);
		getstringparam(configfile, scalatuningfilepath);
		fclose(configfile);
	}

	// Init pathnames
	initpaths();

	// Scan command line
	for (c = 1; c < argc; c++)
	{
#ifdef __WIN32__
		if ((argv[c][0] == '-') || (argv[c][0] == '/'))
#else
		if (argv[c][0] == '-')
#endif
		{
			int y;
			switch (argv[c][1]) //switch (toupper(argv[c][1]))
			{
			case '-':
				if (strcmp(argv[c], "--help"))
					break;
			case '?':
				if (argv[c][2] == '?')
				{
					if (!initscreen())
						return EXIT_FAILURE;
					onlinehelp(1, 0);
					return EXIT_SUCCESS;
				}
#ifdef __WIN32__
				if (!initscreen())
					return EXIT_FAILURE;
				for (y = 0; y < usagelen; ++y)
					printtext(0, y, 15, usage[y]);
				waitkeynoupdate();
#else
				for (y = 0; y < usagelen; ++y)
					printf("%s\n", usage[y]);
#endif
				return EXIT_SUCCESS;

			case 'Z':
				sscanf(&argv[c][2], "%u", &residdelay);
				break;

			case 'A':
				sscanf(&argv[c][2], "%x", &editorInfo.adparam);
				break;

			case 'S':
				sscanf(&argv[c][2], "%u", &editorInfo.multiplier);
				break;

			case 'B':
				sscanf(&argv[c][2], "%u", &b);
				break;

			case 'D':
				sscanf(&argv[c][2], "%u", &patterndispmode);
				break;

			case 'E':
				sscanf(&argv[c][2], "%u", &editorInfo.sidmodel);
				break;

			case 'I':
				sscanf(&argv[c][2], "%u", &interpolate);
				break;

			case 'K':
				sscanf(&argv[c][2], "%u", &keypreset);
				break;

			case 'L':
				sscanf(&argv[c][2], "%x", &sidaddress);
				break;

			case 'N':
				editorInfo.ntsc = 1;
				customclockrate = 0;
				break;

			case 'P':
				editorInfo.ntsc = 0;
				customclockrate = 0;
				break;

			case 'F':
				sscanf(&argv[c][2], "%u", &customclockrate);
				break;

			case 'M':
				sscanf(&argv[c][2], "%u", &mr);
				break;

			case 'O':
				sscanf(&argv[c][2], "%u", &editorInfo.optimizepulse);
				break;

			case 'R':
				sscanf(&argv[c][2], "%u", &editorInfo.optimizerealtime);
				break;

			case 'H':
				sscanf(&argv[c][2], "%u", &hardsid);
				break;

			case 'V':
				sscanf(&argv[c][2], "%u", &editorInfo.finevibrato);
				break;

			case 'T':
				sscanf(&argv[c][2], "%u", &hardsidbufinteractive);
				break;

			case 'U':
				sscanf(&argv[c][2], "%u", &hardsidbufplayback);
				break;

			case 'W':
				writer = 1;
				break;

			case 'X':
				sscanf(&argv[c][2], "%u", &win_fullscreen);
				break;

			case 'C':
				sscanf(&argv[c][2], "%u", &catweasel);
				break;

			case 'G':
				sscanf(&argv[c][2], "%f", &basepitch);
				gcmdline = 1;
				break;

			case 'Q':
				sscanf(&argv[c][2], "%f", &equaldivisionsperoctave);
				break;

			case 'J':
				sscanf(&argv[c][2], "%s", specialnotenames);
				break;

			case 'Y':
				sscanf(&argv[c][2], "%s", scalatuningfilepath);
				break;

			case 'w':
				sscanf(&argv[c][2], "%u", &bigwindow);
				break;
			}
		}
		else
		{
			char startpath[MAX_PATHNAME];
			const char *base = argv[c];

			// Cabrita: split folder and name first and copy with bounds (a full path
			// longer than MAX_FILENAME used to overflow songfilename and crash)
			for (d = strlen(argv[c]) - 1; d >= 0; d--)
			{
				if ((argv[c][d] == '/') || (argv[c][d] == '\\'))
				{
					snprintf(startpath, sizeof startpath, "%.*s", d + 1, argv[c]);
					chdir(startpath);
					initpaths();
					base = &argv[c][d + 1];
					break;
				}
			}
			snprintf(songfilename, MAX_FILENAME, "%s", base);
		}
	}

	// Validate parameters
	editorInfo.sidmodel &= 1;
	editorInfo.adparam &= 0xffff;
	zeropageadr &= 0xff;
	playeradr &= 0xff00;
	sidaddress &= 0xffff;
	if (!stepsize) stepsize = 4;
	if (editorInfo.multiplier > 16) editorInfo.multiplier = 16;
	if (keypreset > 2) keypreset = 0;

	// removing 'usefinevib' since it's not actually being used and is
	// not being saved. Code suggests FV not to be used for multi-speed. 
	// Unfinished implementation?  /RaveGuru
	// if ((editorInfo.finevibrato == 1) && (editorInfo.multiplier < 2)) editorInfo.usefinevib = 1;
	
	if (editorInfo.finevibrato > 1) editorInfo.finevibrato = 1;
	if (editorInfo.optimizepulse > 1) editorInfo.optimizepulse = 1;
	if (editorInfo.optimizerealtime > 1) editorInfo.optimizerealtime = 1;
	if (residdelay > 63) residdelay = 63;
	if (customclockrate < 100) customclockrate = 0;
	if (bigwindow < 1) bigwindow = 1;
	if (bigwindow > 4) bigwindow = 4;

	// Read Scala tuning file
	if (scalatuningfilepath[0] != '0' && scalatuningfilepath[1] != '\0')
	{
		readscalatuningfile();
	}

	// Calculate frequencytable. Cabrita: unless -G is given, tuning is per song
	// (A4 in real Hz, 440 by default) on the real clock, so NTSC is in tune too.
	if (basepitch < 0.0f)
		basepitch = 0.0f;
	if (gcmdline)
	{
		if (basepitch > 0.0f) calculatefreqtable();
	}
	else cabrita_retune();
	songsettings_hook = cabrita_settingschanged;
#if GSKIN_AVAILABLE
	skin_openhook = cabrita_openfile;
	skin_savehook = cabrita_savecopy;
	skin_toolhook = cabrita_toolaction;
	skin_tempohook = cabrita_settempo;
#endif

	// Set special note names
	if (specialnotenames[1] != '\0')
	{
		setspecialnotenames();
	}

	// Set screenmode
	if (!initscreen())
		return EXIT_FAILURE;

	// Reset channels/song
	initchannels();
	clearsong(1, 1, 1, 1, 1);

	undoInitAllAreas();	// Must be called after clearSong. Creates undo buffers, containing duplicates of each GT area.

	// Init sound
	if (!sound_init(b, mr, writer, hardsid, editorInfo.sidmodel, editorInfo.ntsc, editorInfo.multiplier, catweasel, interpolate, customclockrate))
	{
		printtextc(MAX_ROWS / 2 - 1, 15, TR("Sound init failed. Press any key to run without sound (notice that song timer won't start)"));
		waitkeynoupdate();
	}

	// Load song if applicable
	if (strlen(songfilename))
	{
		loadsong();
		undoInitAllAreas();	// recreate undo buffers, using the loaded song as the original info
	}

	// For testing: CABRITA_PROBAR_CLIC=1 applies the mouse value change to each kind of field
	if (getenv("CABRITA_PROBAR_CLIC"))
	{
		int pn = songorder[0][0][0], d;
		unsigned char *p = &pattern[pn][0];
		recordmode = 1;
		editorInfo.editmode = EDIT_PATTERN; editorInfo.epchn = 0; editorInfo.eppos = 0;
		editorUndoInfo.editorInfo[0].epnum = pn;
		for (d = 0; d < 6; d++)
		{
			printf("patron col %d: %02X %02X %02X %02X -> ", d, p[0], p[1], p[2], p[3]);
			editorInfo.epcolumn = d; applymousecycle(1);
			printf("%02X %02X %02X %02X -> ", p[0], p[1], p[2], p[3]);
			applymousecycle(-1);
			printf("%02X %02X %02X %02X\n", p[0], p[1], p[2], p[3]);
		}
		editorInfo.editmode = EDIT_INSTRUMENT; editorInfo.einum = 1; editorInfo.eipos = 1;
		for (d = 0; d < 2; d++)
		{
			editorInfo.eicolumn = d;
			printf("instr SR col %d: %02X -> ", d, instr[1].sr); applymousecycle(1);
			printf("%02X -> ", instr[1].sr); applymousecycle(-1); printf("%02X\n", instr[1].sr);
		}
		editorInfo.editmode = EDIT_TABLES; editorInfo.etnum = WTBL; editorInfo.etpos = 0;
		for (d = 0; d < 4; d++)
		{
			editorInfo.etcolumn = d;
			printf("onda col %d: %02X %02X -> ", d, ltable[0][0], rtable[0][0]); applymousecycle(1);
			printf("%02X %02X -> ", ltable[0][0], rtable[0][0]); applymousecycle(-1); printf("%02X %02X\n", ltable[0][0], rtable[0][0]);
		}
		editorInfo.editmode = EDIT_ORDERLIST; editorInfo.esnum = 0; editorInfo.eschn = 0; editorInfo.eseditpos = 0;
		printf("orden: %02X -> ", songorder[0][0][0]); applymousecycle(-1);
		printf("%02X -> ", songorder[0][0][0]); applymousecycle(1); printf("%02X\n", songorder[0][0][0]);
		exit(0);
	}

	// For testing: CABRITA_PROBAR_TEMPO="a b salida.sng" sets the starting tempo, undoes it
	// and sets it again, saving after each step (salida-1.sng, salida-2.sng, salida-3.sng)
	{
		const char *pt = getenv("CABRITA_PROBAR_TEMPO");
		int ta, tb; char out[MAX_FILENAME];
		if (pt && sscanf(pt, "%d %d %50s", &ta, &tb, out) == 3)
		{
			char *dot = strrchr(out, '.'); if (dot) *dot = 0;
			printf("settempo=%d\n", cabrita_settempo(ta, tb));
			snprintf(songfilename, MAX_FILENAME, "%s-1.sng", out); savesong();
			undoPerform();
			snprintf(songfilename, MAX_FILENAME, "%s-2.sng", out); savesong();
			printf("settempo=%d\n", cabrita_settempo(ta, tb));
			snprintf(songfilename, MAX_FILENAME, "%s-3.sng", out); savesong();
			exit(0);
		}
	}

	// Start editor mainloop
	printmainscreen();
	while (!exitprogram)
	{
		waitkeymouse();
		docommand();
	}

	// Shutdown sound output now
	sound_uninit();

	// Save configuration
#ifndef __WIN32__
#ifdef __amigaos__
	strcpy(filename, "PROGDIR:goattrk2.cfg");
#else
	strcpy(filename, getenv("HOME"));
	strcat(filename, "/.goattrk");
	mkdir(filename, S_IRUSR | S_IWUSR | S_IXUSR);
	strcat(filename, "/goattrk2.cfg");
#endif
#endif
	configfile = fopen(filename, "wt");
	if (configfile)
	{
		fprintf(configfile, ";------------------------------------------------------------------------------\n"
			";GT2 config file. Rows starting with ; are comments. Hexadecimal parameters are\n"
			";to be preceded with $ and decimal parameters with nothing.                    \n"
			";------------------------------------------------------------------------------\n"
			"\n"
			";reSID buffer length (in milliseconds)\n%d\n\n"
			";reSID mixing rate (in Hz)\n%d\n\n"
			";Hardsid device number (0 = off)\n%d\n\n"
			";reSID model (0 = 6581, 1 = 8580)\n%d\n\n"
			";Timing mode (0 = PAL, 1 = NTSC)\n%d\n\n"
			";Packer/relocator fileformat (0 = SID, 1 = PRG, 2 = BIN)\n%d\n\n"
			";Packer/relocator player address\n$%04x\n\n"
			";Packer/relocator zeropage baseaddress\n$%02x\n\n"
			";Packer/relocator player type (0 = standard ... 3 = minimal)\n%d\n\n"
			";Key entry mode (0 = Protracker, 1 = DMC, 2 = Janko)\n%d\n\n"
			";Pattern highlight step size\n%d\n\n"
			";Speed multiplier (0 = 25Hz, 1 = 1X, 2 = 2X etc.)\n%d\n\n"
			";Use CatWeasel SID (0 = off, 1 = on)\n%d\n\n"
			";Hardrestart ADSR parameter\n$%04x\n\n"
			";reSID interpolation (0 = off, 1 = on, 2 = distortion, 3 = distortion & on)\n%d\n\n"
			";Pattern display mode (0 = decimal, 1 = hex, 2 = decimal w/dots, 3 = hex w/dots)\n%d\n\n"
			";SID baseaddress\n$%04x\n\n"
			";Finevibrato mode (0 = off, 1 = on)\n%d\n\n"
			";Pulseskipping (0 = off, 1 = on)\n%d\n\n"
			";Realtime effect skipping (0 = off, 1 = on)\n%d\n\n"
			";Random reSID write delay in cycles (0 = off)\n%d\n\n"
			";Custom SID clock cycles per second (0 = use PAL/NTSC default)\n%d\n\n"
			";HardSID interactive mode buffer size (in milliseconds, 0 = maximum/no flush)\n%d\n\n"
			";HardSID playback mode buffer size (in milliseconds, 0 = maximum/no flush)\n%d\n\n"
			";reSID-fp distortion rate\n%f\n\n"
			";reSID-fp distortion point\n%f\n\n"
			";reSID-fp distortion CF threshold\n%f\n\n"
			";reSID-fp type 3 base resistance\n%f\n\n"
			";reSID-fp type 3 base offset\n%f\n\n"
			";reSID-fp type 3 base steepness\n%f\n\n"
			";reSID-fp type 3 minimum FET resistance\n%f\n\n"
			";reSID-fp type 4 k\n%f\n\n"
			";reSID-fp type 4 b\n%f\n\n"
			";reSID-fp voice nonlinearity\n%f\n\n"
			";Window type (0 = window, 1 = fullscreen)\n%d\n\n"
			";window scale factor (1 = no scaling, 2 to 4 = 2 to 4 times bigger window)\n%d\n\n"
			";Base pitch of A-4 in Hz (0 = use default frequencytable)\n%f\n\n"
			";Equal divisions per octave (12 = default, 8.2019143 = Bohlen-Pierce)\n%f\n\n"
			";Special note names (2 chars for every note in an octave/cycle)\n%s\n\n"
			";Path to a Scala tuning file .scl\n%s\n\n",
			b,
			mr,
			hardsid,
			editorInfo.sidmodel,
			editorInfo.ntsc,
			fileformat,
			playeradr,
			zeropageadr,
			playerversion,
			keypreset,
			stepsize,
			editorInfo.multiplier,
			catweasel,
			editorInfo.adparam,
			interpolate,
			patterndispmode,
			sidaddress,
			editorInfo.finevibrato,
			editorInfo.optimizepulse,
			editorInfo.optimizerealtime,
			residdelay,
			customclockrate,
			hardsidbufinteractive,
			hardsidbufplayback,
			filterparams.distortionrate,
			filterparams.distortionpoint,
			filterparams.distortioncfthreshold,
			filterparams.type3baseresistance,
			filterparams.type3offset,
			filterparams.type3steepness,
			filterparams.type3minimumfetresistance,
			filterparams.type4k,
			filterparams.type4b,
			filterparams.voicenonlinearity,
			win_fullscreen,
			bigwindow,
			basepitch,
			equaldivisionsperoctave,
			specialnotenames,
			scalatuningfilepath);
		fclose(configfile);
	}

	// Exit
	return EXIT_SUCCESS;
}

void waitkey(void)
{
	for (;;)
	{
		displayupdate();
		getkey();
		if ((rawkey) || (key)) break;
		if (win_quitted) break;
	}

	converthex();
}

void waitkeymouse(void)
{
	for (;;)
	{
		displayupdate();
		getkey();
		if ((rawkey) || (key)) break;
		if (win_quitted) break;
		if (mouseb) break;
	}

	converthex();
}

void waitkeymousenoupdate(void)
{
	for (;;)
	{
		fliptoscreen();
		getkey();
		if ((rawkey) || (key)) break;
		if (win_quitted) break;
		if (mouseb) break;
	}

	converthex();
}

void waitkeynoupdate(void)
{
	for (;;)
	{
		fliptoscreen();
		getkey();
		if ((rawkey) || (key)) break;
		if ((mouseb) && (!prevmouseb)) break;
		if (win_quitted) break;
	}
}

void converthex()
{
	int c;

	hexnybble = -1;
	for (c = 0; c < 16; c++)
	{
		if (tolower(key) == hexkeytbl[c])
		{
			if (c >= 10)
			{
				if (!shiftpressed) hexnybble = c;
			}
			else
			{
				hexnybble = c;
			}
		}
	}
}

// Cabrita: set the song's starting tempo to a natural C64 tempo: a frames per row (a == b),
// or a and b alternating (funktempo). Changes the tempo command on the first row of the
// first pattern (Fxx / Exx); funktempo uses a speed table row with those two values,
// reusing an identical one or adding one at the end. Returns 0 if there is no room.
int cabrita_settempo(int a, int b)
{
	int pat[MAX_CHN], c, done = 0, idx = 0;
	GTUNDO_OBJECT *ed;
	if (a < 3 || b < 3 || a > 0x7f || b > 0x7f) return 0;
	for (c = 0; c < MAX_CHN; c++)
	{
		int o = 0;
		pat[c] = -1;
		while (o < songlen[0][c])
		{
			int x = songorder[0][c][o++];
			if (x == LOOPSONG) break;
			if (x < REPEAT) { pat[c] = x; break; }
		}
		if (pat[c] >= MAX_PATT || (pat[c] >= 0 && pattern[pat[c]][0] == ENDPATT)) pat[c] = -1;
	}
	if (a != b)
	{
		int last = -1;
		for (c = 0; c < MAX_TABLELEN; c++)
		{
			if (ltable[STBL][c] == a && rtable[STBL][c] == b) { idx = c + 1; break; }
			if (ltable[STBL][c] || rtable[STBL][c]) last = c;
		}
		if (!idx)
		{
			if (last + 1 >= MAX_TABLELEN) return 0;
			idx = last + 2;
		}
	}
	ed = undoCreateEditorInfo();
	for (c = 0; c < MAX_CHN; c++)
		if (pat[c] >= 0) undoAreaSetCheckForChange(UNDO_AREA_PATTERN, pat[c], UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_TABLES + STBL, 0, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_TABLES + STBL, 1, UNDO_AREA_DIRTY_CHECK);
	if (a != b) { ltable[STBL][idx - 1] = a; rtable[STBL][idx - 1] = b; }
	// replace the existing tempo commands on the first row
	for (c = 0; c < MAX_CHN; c++)
	{
		unsigned char *p;
		if (pat[c] < 0) continue;
		p = &pattern[pat[c]][0];
		if (p[2] == CMD_SETTEMPO || p[2] == CMD_FUNKTEMPO)
		{
			p[2] = (a == b) ? CMD_SETTEMPO : CMD_FUNKTEMPO;
			p[3] = (a == b) ? a : idx;
			done = 1;
		}
	}
	// or put one in the first free command column
	for (c = 0; c < MAX_CHN && !done; c++)
	{
		unsigned char *p;
		if (pat[c] < 0) continue;
		p = &pattern[pat[c]][0];
		if (!p[2] && !p[3])
		{
			p[2] = (a == b) ? CMD_SETTEMPO : CMD_FUNKTEMPO;
			p[3] = (a == b) ? a : idx;
			done = 1;
		}
	}
	if (!done && a != b) { ltable[STBL][idx - 1] = 0; rtable[STBL][idx - 1] = 0; }
	if (undoValidateUndoAreas(ed) == 0) undoFreeUndoObject((GTUNDO_OBJECT *)ed);
	return done;
}

// Cabrita: toolbar actions (transport 1-4, edit areas 10-14)
int cabrita_toolaction(int a)
{
	switch (a)
	{
	case 1: initsong(editorInfo.esnum, PLAY_BEGINNING); followplay = 1; cabrita_lastplay = 0; break;
	case 2: initsong(editorInfo.esnum, PLAY_POS); followplay = 1; cabrita_lastplay = 1; break;
	case 3: initsong(editorInfo.esnum, PLAY_PATTERN); followplay = 1; cabrita_lastplay = 2; break;
	case 4: stopsong(); break;
	case 10: editorInfo.editmode = EDIT_PATTERN; break;
	case 11: editorInfo.editmode = EDIT_ORDERLIST; break;
	case 12: editorInfo.editmode = EDIT_INSTRUMENT; break;
	case 13: editorInfo.editmode = EDIT_TABLES; break;
	case 14: editorInfo.editmode = EDIT_NAMES; break;
	}
	return 1;
}

// Cabrita: save a copy of the current song (for Check Song and Export WAV) without
// touching its name or folder
int cabrita_savecopy(const char *dir, const char *name)
{
	char cwd[MAX_PATHNAME], saved[MAX_FILENAME];
	int ok;
	if (!getcwd(cwd, sizeof cwd)) return 0;
	memcpy(saved, songfilename, MAX_FILENAME);
	if (chdir(dir) != 0) return 0;
	snprintf(songfilename, MAX_FILENAME, "%s", name);
	ok = savesong();
	memcpy(songfilename, saved, MAX_FILENAME);
	if (chdir(cwd) != 0) ok = 0;
	return ok;
}

// Cabrita: open a .sng (or .ins) chosen in the Finder, dropped on the window or from Open Recent
void cabrita_openfile(const char *path)
{
	const char *name = path;
	const char *slash = strrchr(path, '/');
	const char *ext;
	if (slash)
	{
		char dir[MAX_PATHNAME];
		snprintf(dir, sizeof dir, "%.*s", (int)(slash - path), path);
		if (chdir(dir) == 0) initpaths();
		name = slash + 1;
	}
	ext = strrchr(name, '.');
	if (ext && !strcasecmp(ext, ".ins"))
	{
		snprintf(instrfilename, MAX_FILENAME, "%s", name);
		if (editorInfo.einum) loadinstrument();
	}
	else
	{
		stopsong();
		snprintf(songfilename, MAX_FILENAME, "%s", name);
		loadsong();
		undoInitAllAreas();
		skin_recent(path);
	}
	printmainscreen();
}

// Cabrita: called after a song's settings block is applied or settings change
void cabrita_settingschanged(void)
{
	stopsong();
	do_sound_init();
}

void do_sound_init() {
	sound_init(b, mr, writer, hardsid, editorInfo.sidmodel, editorInfo.ntsc, editorInfo.multiplier, catweasel, interpolate, customclockrate);
}

void toggle_interpolation_mode() {
	interpolate++;
	if (interpolate == 2)  // skip FP only mode
		interpolate++;
	interpolate &= 3;
	stopsong();
	do_sound_init();
}

// Cabrita: a click on the field that already has the cursor changes its value (+1;
// with Option, -1), so the editor can be used with the mouse alone. The first click
// places the cursor as in GoatTracker. Applied inside docommand, after the undo areas
// of the edit mode are marked, so it can be undone like a keyboard edit.
static int mousecycle = 0;
void mousecommands_gt(void);

static int mouseoverfield(void)
{
	int c;
	if (editorInfo.editmode == EDIT_PATTERN)
		for (c = 0; c < MAX_CHN; c++)
			if ((mousey >= 3) && (mousey <= 33) && (mousex >= 6 + c * 15) && (mousex <= 14 + c * 15)) return 1;
	if (editorInfo.editmode == EDIT_ORDERLIST)
		return (mousey >= 3) && (mousey <= 8) && (mousex >= 44 + 10);
	if (editorInfo.editmode == EDIT_INSTRUMENT)
		return ((mousey >= 8) && (mousey <= 12) && (mousex >= 56 + 10) && (mousex <= 57 + 10)) ||
		       ((mousey >= 8) && (mousey <= 11) && (mousex >= 76 + 10) && (mousex <= 77 + 10));
	if (editorInfo.editmode == EDIT_TABLES)
		return (mousey >= 15) && (mousey <= 30) && (mousex >= 43 + 10) && (mousex <= 47 + 10 + 3 * 10);
	return 0;
}

void mousecommands(void)
{
	int before[13], after[13];
	#define CURSORSTATE(a) do { a[0] = editorInfo.editmode; a[1] = editorInfo.epchn; a[2] = editorInfo.eppos; \
		a[3] = editorInfo.epcolumn; a[4] = editorInfo.eschn; a[5] = editorInfo.eseditpos; a[6] = editorInfo.escolumn; \
		a[7] = editorInfo.eipos; a[8] = editorInfo.eicolumn; a[9] = editorInfo.etnum; a[10] = editorInfo.etpos; \
		a[11] = editorInfo.etcolumn; a[12] = editorInfo.einum; } while (0)
	CURSORSTATE(before);
	mousecommands_gt();
	CURSORSTATE(after);
	#undef CURSORSTATE
	if ((mouseb == MOUSEB_LEFT) && (!prevmouseb) && (!memcmp(before, after, sizeof before)) && (mouseoverfield()))
		mousecycle = altpressed ? -1 : 1;
}

static int nib(int v, int d) { return (v + d) & 15; }

static void applymousecycle(int d)
{
	switch (editorInfo.editmode)
	{
	case EDIT_PATTERN:
	{
		int pn = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;
		unsigned char *p;
		if ((!recordmode) || (editorInfo.eppos >= pattlen[pn])) break;
		p = &pattern[pn][editorInfo.eppos * 4];
		switch (editorInfo.epcolumn)
		{
		case 0:   // note: a semitone; an empty row starts at C of the current octave
			if ((p[0] >= FIRSTNOTE) && (p[0] <= LASTNOTE))
			{
				int n = p[0] + d;
				if ((n >= FIRSTNOTE) && (n <= LASTNOTE)) p[0] = n;
			}
			else
			{
				int n = FIRSTNOTE + editorInfo.epoctave * 12;
				if (n > LASTNOTE) n = LASTNOTE;
				p[0] = n;
				if (!p[1]) p[1] = editorInfo.einum;
			}
			break;
		case 1: case 2:   // instrument number
			p[1] = (p[1] + d) & (MAX_INSTR - 1);
			break;
		case 3:           // command
			p[2] = nib(p[2], d);
			if (!p[2]) p[3] = 0;
			break;
		case 4: p[3] = (p[3] & 0x0f) | (nib(p[3] >> 4, d) << 4); break;
		case 5: p[3] = (p[3] & 0xf0) | nib(p[3], d); break;
		}
		break;
	}
	case EDIT_ORDERLIST:
	{
		int e;
		unsigned char *o;
		if (editorInfo.eseditpos >= songlen[editorInfo.esnum][editorInfo.eschn]) break;
		o = &songorder[editorInfo.esnum][editorInfo.eschn][editorInfo.eseditpos];
		e = *o + d;
		if (*o < REPEAT) e = (e + MAX_PATT) % MAX_PATT;          // pattern number
		else if (*o < TRANSDOWN) { if (e < REPEAT) e = REPEAT; if (e > TRANSDOWN - 1) e = TRANSDOWN - 1; }
		else { if (e < TRANSDOWN) e = TRANSDOWN; if (e > LOOPSONG - 1) e = LOOPSONG - 1; }
		*o = e;
		break;
	}
	case EDIT_INSTRUMENT:
		if ((editorInfo.einum) && (editorInfo.eipos < 9))
		{
			unsigned char *ptr = &instr[editorInfo.einum].ad + editorInfo.eipos;
			if (editorInfo.eicolumn == 0) *ptr = (*ptr & 0x0f) | (nib(*ptr >> 4, d) << 4);
			else *ptr = (*ptr & 0xf0) | nib(*ptr, d);
			if (!(instr[editorInfo.einum].gatetimer & 0x3f)) instr[editorInfo.einum].gatetimer |= 1;
		}
		break;
	case EDIT_TABLES:
	{
		unsigned char *t = (editorInfo.etcolumn < 2) ? &ltable[editorInfo.etnum][editorInfo.etpos] : &rtable[editorInfo.etnum][editorInfo.etpos];
		if (editorInfo.etcolumn & 1) *t = (*t & 0xf0) | nib(*t, d);
		else *t = (*t & 0x0f) | (nib(*t >> 4, d) << 4);
		break;
	}
	}
}

void docommand(void)
{
	// "GUI" operation :)
	mousecommands();

	GTUNDO_OBJECT *ed = undoCreateEditorInfo();

	// Mode-specific commands
	switch (editorInfo.editmode)
	{
	case EDIT_ORDERLIST:

		for (int i = 0;i < MAX_CHN;i++)
		{
			undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, i + (editorInfo.esnum*MAX_CHN), UNDO_AREA_DIRTY_CHECK);
		}
		undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);

		orderlistcommands();
		break;

	case EDIT_INSTRUMENT:
		undoAreaSetCheckForChange(UNDO_AREA_INSTRUMENTS, editorInfo.einum, UNDO_AREA_DIRTY_CHECK);
		instrumentcommands();
		break;

	case EDIT_TABLES:
		undoAreaSetCheckForChange(UNDO_AREA_INSTRUMENTS, editorInfo.einum, UNDO_AREA_DIRTY_CHECK);
		undoAreaSetCheckForChange(UNDO_AREA_TABLES + editorInfo.etnum, 0, UNDO_AREA_DIRTY_CHECK);	// left table
		undoAreaSetCheckForChange(UNDO_AREA_TABLES + editorInfo.etnum, 1, UNDO_AREA_DIRTY_CHECK);	// right table
		tablecommands();
		break;

	case EDIT_PATTERN:
		undoAreaSetCheckForChange(UNDO_AREA_PATTERN, editorUndoInfo.editorInfo[editorInfo.epchn].epnum, UNDO_AREA_DIRTY_CHECK);
		undoAreaSetCheckForChange(UNDO_AREA_PATTERN_LEN, 0, UNDO_AREA_DIRTY_CHECK);
		for (int i = 0;i < MAX_CHN;i++)
		{
			undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, i + (editorInfo.esnum*MAX_CHN), UNDO_AREA_DIRTY_CHECK);
		}
		undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);

		patterncommands();
		break;

	case EDIT_NAMES:
		namecommands();
		break;
	}

	if (mousecycle)
	{
		applymousecycle(mousecycle);
		mousecycle = 0;
	}

	if (undoValidateUndoAreas(ed) == 0)
	{
		undoFreeUndoObject((GTUNDO_OBJECT*)ed);
	}
	// General commands
	generalcommands();
}

void mousecommands_gt(void)
{
	int c;

	if (!mouseb) return;

	// Pattern editpos & pattern number selection
	for (c = 0; c < MAX_CHN; c++)
	{
		if ((mousey == 2) && (mousex >= 13 + c * 15) && (mousex <= 14 + c * 15))
		{
			if ((!prevmouseb) || (mouseheld > HOLDDELAY))
			{
				if (mouseb & MOUSEB_LEFT)
				{
					editorInfo.epchn = c;
					nextpattern();
				}
				if (mouseb & MOUSEB_RIGHT)
				{
					editorInfo.epchn = c;
					prevpattern();
				}
			}
		}
		else
		{
			if ((mousey >= 2) && (mousey <= 34) && (mousex >= 6 + c * 15) && (mousex <= 14 + c * 15))
			{
				int x = mousex - 6 - c * 15;
				int newpos = mousey - 3 + editorInfo.epview;
				if (newpos < 0) newpos = 0;
				if (newpos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) newpos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];

				editorInfo.editmode = EDIT_PATTERN;

				if ((mouseb & (MOUSEB_RIGHT | MOUSEB_MIDDLE)) && (!prevmouseb))
				{
					if ((editorInfo.epmarkchn != c) || (newpos != editorInfo.epmarkend))
					{
						editorInfo.epmarkchn = c;
						editorInfo.epmarkstart = editorInfo.epmarkend = newpos;
					}
				}

				if (mouseb & MOUSEB_LEFT)
				{
					editorInfo.epchn = c;
					if (x < 4) editorInfo.epcolumn = 0;
					if (x >= 4) editorInfo.epcolumn = x - 3;
				}

				if (!prevmouseb)
				{
					if (mouseb & MOUSEB_LEFT)
						editorInfo.eppos = newpos;
				}
				else
				{
					if (mouseb & MOUSEB_LEFT)
					{
						if (mousey == 2) editorInfo.eppos--;
						if (mousey == 34) editorInfo.eppos++;
					}
				}
				if (editorInfo.eppos < 0) editorInfo.eppos = 0;
				if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];

				if (mouseb & (MOUSEB_RIGHT | MOUSEB_MIDDLE)) editorInfo.epmarkend = newpos;
			}
		}
	}

	// Song editpos & songnumber selection
	if ((mousey >= 3) && (mousey <= 8) && (mousex >= 40 + 10))
	{
		int newpos = editorInfo.esview + (mousex - 44 - 10) / 3;
		int newcolumn = (mousex - 44 - 10) % 3;
		int newchn = mousey - 3;
		if (newcolumn < 0) newcolumn = 0;
		if (newcolumn > 1) newcolumn = 1;
		if (newpos < 0)
		{
			newpos = 0;
			newcolumn = 0;
		}
		if (newpos == songlen[editorInfo.esnum][editorInfo.eschn])
		{
			newpos++;
			newcolumn = 0;
		}
		if (newpos > songlen[editorInfo.esnum][editorInfo.eschn] + 1)
		{
			newpos = songlen[editorInfo.esnum][editorInfo.eschn] + 1;
			newcolumn = 1;
		}

		editorInfo.editmode = EDIT_ORDERLIST;

		if ((mouseb & (MOUSEB_RIGHT | MOUSEB_MIDDLE)) && (!prevmouseb) && (newpos < songlen[editorInfo.esnum][editorInfo.eschn]))
		{
			if ((editorInfo.esmarkchn != newchn) || (newpos != editorInfo.esmarkend))
			{
				editorInfo.esmarkchn = newchn;
				editorInfo.esmarkstart = editorInfo.esmarkend = newpos;
			}
		}

		if (mouseb & MOUSEB_LEFT)
		{
			editorInfo.eschn = newchn;
			editorInfo.eseditpos = newpos;
			editorInfo.escolumn = newcolumn;
		}

		if ((mouseb & (MOUSEB_RIGHT | MOUSEB_MIDDLE)) && (newpos < songlen[editorInfo.esnum][editorInfo.eschn])) editorInfo.esmarkend = newpos;
	}
	if (((!prevmouseb) || (mouseheld > HOLDDELAY)) && (mousey == 2) && (mousex >= 63 + 10) && (mousex <= 64 + 10))
	{
		if (mouseb & MOUSEB_LEFT) nextsong();
		if (mouseb & MOUSEB_RIGHT) prevsong();
	}

	// Instrument editpos & instrument number selection
	if ((mousey >= 8) && (mousey <= 12) && (mousex >= 56 + 10) && (mousex <= 57 + 10))
	{
		editorInfo.editmode = EDIT_INSTRUMENT;
		editorInfo.eipos = mousey - 8;
		editorInfo.eicolumn = mousex - 56 - 10;
	}
	if ((mousey >= 8) && (mousey <= 11) && (mousex >= 76 + 10) && (mousex <= 77 + 10))
	{
		editorInfo.editmode = EDIT_INSTRUMENT;
		editorInfo.eipos = mousey - 8 + 5;
		editorInfo.eicolumn = mousex - 76 - 10;
	}
	if ((mousey == 7) && (mousex >= 60 + 10))
	{
		editorInfo.editmode = EDIT_INSTRUMENT;
		editorInfo.eipos = 9;
	}
	if (((!prevmouseb) || (mouseheld > HOLDDELAY)) && (mousey == 7) && (mousex >= 56 + 10) && (mousex <= 57 + 10))
	{
		if (mouseb & MOUSEB_LEFT) nextinstr();
		if (mouseb & MOUSEB_RIGHT) previnstr();
	}


	// Table editpos
	for (c = 0; c < MAX_TABLES; c++)
	{
		if ((mousey >= 14) && (mousey <= 30) && (mousex >= 43 + 10 + c * 10) && (mousex <= 47 + 10 + c * 10))
		{
			int newpos = mousey - 15 + editorInfo.etview[editorInfo.etnum];
			if (newpos < 0) newpos = 0;
			if (newpos >= MAX_TABLELEN) newpos = MAX_TABLELEN - 1;

			editorInfo.editmode = EDIT_TABLES;

			if ((mouseb & (MOUSEB_RIGHT | MOUSEB_MIDDLE)) && (!prevmouseb))
			{
				if ((editorInfo.etmarknum != editorInfo.etnum) || (newpos != editorInfo.etmarkend))
				{
					editorInfo.etmarknum = c;
					editorInfo.etmarkstart = editorInfo.etmarkend = newpos;
				}
			}
			if (mouseb & MOUSEB_LEFT)
			{
				editorInfo.etnum = c;
				editorInfo.etpos = mousey - 15 + editorInfo.etview[editorInfo.etnum];
				editorInfo.etcolumn = mousex - 43 - 10 - c * 10;
			}
			if (editorInfo.etcolumn >= 2) editorInfo.etcolumn--;
			if (editorInfo.etpos < 0) editorInfo.etpos = 0;
			if (editorInfo.etpos > MAX_TABLELEN - 1) editorInfo.etpos = MAX_TABLELEN - 1;

			if (mouseb & (MOUSEB_RIGHT | MOUSEB_MIDDLE)) editorInfo.etmarkend = newpos;
		}
	}

	// Name editpos
	if ((mousey >= 31) && (mousey <= 33) && (mousex >= 47 + 10))
	{
		editorInfo.editmode = EDIT_NAMES;
		editorInfo.enpos = mousey - 31;
	}

	// Status panel
	if ((!prevmouseb) && (mousex == 7) && (mousey == 23 + 3 + 9))
	{
		if (mouseb & (MOUSEB_LEFT))
			if (editorInfo.epoctave < 7) editorInfo.epoctave++;
		if (mouseb & (MOUSEB_RIGHT))
			if (editorInfo.epoctave > 0) editorInfo.epoctave--;
	}
	if ((!prevmouseb) && (mousex <= 7) && (mousey == 24 + 3 + 9))
	{
		recordmode ^= 1;
	}
	for (c = 0; c < MAX_CHN; c++)
	{
		if ((!prevmouseb) && (mousey >= 23 + 3 + 9) && (mousex >= 80 + 7 * c) && (mousex <= 85 + 7 * c))
			mutechannel(c);
	}

	// Titlebar actions
	if (!menu)
	{
		if ((mousey == 0) && (!prevmouseb) && (mouseb == MOUSEB_LEFT))
		{
			if ((mousex >= 40 + 10) && (mousex <= 41 + 10))
			{
				undoCreateEditorInfoBackup();
				editorInfo.finevibrato ^= 1;
				undoAddEditorSettingsToList();
			}
			if ((mousex >= 43 + 10) && (mousex <= 44 + 10))
			{
				undoCreateEditorInfoBackup();
				editorInfo.optimizepulse ^= 1;
				undoAddEditorSettingsToList();
			}
			if ((mousex >= 46 + 10) && (mousex <= 47 + 10))
			{
				undoCreateEditorInfoBackup();
				editorInfo.optimizerealtime ^= 1;
				undoAddEditorSettingsToList();
			}
			if ((mousex >= 49 + 10) && (mousex <= 52 + 10))
			{
				undoCreateEditorInfoBackup();
				editorInfo.ntsc ^= 1;
				undoAddEditorSettingsToList();
				if (!gcmdline) cabrita_retune();   // keep A4 in tune on the new clock
				do_sound_init();
			}
			if ((mousex >= 54 + 10) && (mousex <= 57 + 10))
			{
				undoCreateEditorInfoBackup();
				editorInfo.sidmodel ^= 1;
				undoAddEditorSettingsToList();
				do_sound_init();
			}
			if ((mousex >= 62 + 10) && (mousex <= 65 + 10)) editadsr();
			if ((mousex >= 67 + 10) && (mousex <= 68 + 10))
			{
				undoCreateEditorInfoBackup();
				prevmultiplier();
				undoAddEditorSettingsToList();
			}
			if ((mousex >= 69 + 10) && (mousex <= 70 + 10))
			{
				undoCreateEditorInfoBackup();
				nextmultiplier();
				undoAddEditorSettingsToList();
			}
			if ((mousex >= 72 + 10) && (mousex <= 74 + 10))
			{
				interpolate ^= 1;
				interpolate &= 1 + (interpolate << 1);  // turn off FP if INT is 0
				stopsong();
				do_sound_init();
		}
			if ((mousex >= 76 + 10) && (mousex <= 77 + 10))
			{
				interpolate ^= 2;
				interpolate |= interpolate >> 1;  // turn on INT if FP is 1
				stopsong();
				do_sound_init();
			}
		}
	}
	else
	{
		if ((!mousey) && (mouseb & MOUSEB_LEFT) && (!(prevmouseb & MOUSEB_LEFT)))
		{
			if ((mousex >= 0) && (mousex <= 5))
			{
				initsong(editorInfo.esnum, PLAY_BEGINNING);
				followplay = !shiftpressed;   // follow playback by default; Shift = do not follow
			}
			if ((mousex >= 7) && (mousex <= 15))
			{
				initsong(editorInfo.esnum, PLAY_POS);
				followplay = !shiftpressed;   // follow playback by default; Shift = do not follow
			}
			if ((mousex >= 17) && (mousex <= 26))
			{
				initsong(editorInfo.esnum, PLAY_PATTERN);
				followplay = !shiftpressed;   // follow playback by default; Shift = do not follow
			}
			if ((mousex >= 28) && (mousex <= 33))
				stopsong();
			if ((mousex >= 35) && (mousex <= 40))
				load();
			if ((mousex >= 42) && (mousex <= 47))
				save();
			if ((mousex >= 49) && (mousex <= 57))
				relocator();
			if ((mousex >= 59) && (mousex <= 64))
				onlinehelp(0, 0);
			if ((mousex >= 66) && (mousex <= 72))
				clear();
			if ((mousex >= 74) && (mousex <= 79))
				quit();
		}
	}
}

void generalcommands(void)
{
	int c;

	switch (key)
	{
	case '?':
	case '-':
		if ((editorInfo.editmode != EDIT_NAMES) && (editorInfo.editmode != EDIT_ORDERLIST))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos == 9))) previnstr();
		}
		break;

	case '+':
	case '_':
		if ((editorInfo.editmode != EDIT_NAMES) && (editorInfo.editmode != EDIT_ORDERLIST))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9))) nextinstr();

		}
		break;

	case '*':
		if (editorInfo.editmode != EDIT_NAMES)
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave < 7) editorInfo.epoctave++;
			}
		}
		break;

	case '/':
	case '\'':
		if (editorInfo.editmode != EDIT_NAMES)
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave > 0) editorInfo.epoctave--;
			}
		}
		break;

	case '<':
		if (((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos != 9)) || (editorInfo.editmode == EDIT_TABLES))
			previnstr();
		break;

	case '>':
		if (((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos != 9)) || (editorInfo.editmode == EDIT_TABLES))
			nextinstr();
		break;

	case ';':
		for (c = 0; c < MAX_CHN; c++)
		{
			if (editorUndoInfo.editorInfo[c].espos) editorUndoInfo.editorInfo[c].espos--;
			if (editorUndoInfo.editorInfo[c].espos < editorInfo.esview)
			{
				editorInfo.esview = editorUndoInfo.editorInfo[c].espos;
				editorInfo.eseditpos = editorUndoInfo.editorInfo[c].espos;
			}
		}
		updateviewtopos();
		rewindsong();
		break;

	case ':':
		for (c = 0; c < MAX_CHN; c++)
		{
			if (editorUndoInfo.editorInfo[c].espos < songlen[editorInfo.esnum][c] - 1)
				editorUndoInfo.editorInfo[c].espos++;
			if (editorUndoInfo.editorInfo[c].espos - editorInfo.esview >= VISIBLEORDERLIST)
			{
				editorInfo.esview = editorUndoInfo.editorInfo[c].espos - VISIBLEORDERLIST + 1;
				editorInfo.eseditpos = editorUndoInfo.editorInfo[c].espos;
			}
		}
		updateviewtopos();
		rewindsong();
		break;

	}
	if (win_quitted) exitprogram = 1;
	switch (rawkey)
	{
	case KEY_ESC:
		if (!shiftpressed)
			quit();
		else
			clear();
		break;

	case KEY_KPMULTIPLY:
		if ((editorInfo.editmode != EDIT_NAMES) && (!key))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave < 7) editorInfo.epoctave++;
			}
		}
		break;

	case KEY_KPDIVIDE:
		if ((editorInfo.editmode != EDIT_NAMES) && (!key))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave > 0) editorInfo.epoctave--;
			}
		}
		break;

	case KEY_Z:
		if (ctrlpressed || metapressed)
			undoPerform();
		break;

	case KEY_F12:
		onlinehelp(0, shiftpressed);
		break;

	case KEY_TAB:
		if (!shiftpressed) editorInfo.editmode++;
		else editorInfo.editmode--;
		if (editorInfo.editmode > EDIT_NAMES) editorInfo.editmode = EDIT_PATTERN;
		if (editorInfo.editmode < EDIT_PATTERN) editorInfo.editmode = EDIT_NAMES;
		break;

	case KEY_F1:
		initsong(editorInfo.esnum, PLAY_BEGINNING);
		followplay = !shiftpressed;   // follow playback by default; Shift = do not follow
		cabrita_lastplay = 0;
		break;

	case KEY_F2:
		initsong(editorInfo.esnum, PLAY_POS);
		followplay = !shiftpressed;   // follow playback by default; Shift = do not follow
		cabrita_lastplay = 1;
		break;

	case KEY_F3:
		initsong(editorInfo.esnum, PLAY_PATTERN);
		followplay = !shiftpressed;   // follow playback by default; Shift = do not follow
		cabrita_lastplay = 2;
		break;

	case KEY_F4:
		if (shiftpressed)
			mutechannel(editorInfo.epchn);
		else
			stopsong();
		break;

	case KEY_F5:
		if (!shiftpressed)
			editorInfo.editmode = EDIT_PATTERN;
		else prevmultiplier();
		break;

	case KEY_F6:
		if (!shiftpressed)
			editorInfo.editmode = EDIT_ORDERLIST;
		else nextmultiplier();
		break;

	case KEY_F7:
		if (!shiftpressed)
		{
			if (editorInfo.editmode == EDIT_INSTRUMENT)
				editorInfo.editmode = EDIT_TABLES;
			else
				editorInfo.editmode = EDIT_INSTRUMENT;
		}
		else editadsr();
		break;

	case KEY_F8:
		if (!shiftpressed)
			editorInfo.editmode = EDIT_NAMES;
		else
		{
			editorInfo.sidmodel ^= 1;
			do_sound_init();
		}
		break;

	case KEY_F9:
		if (!shiftpressed) {
		relocator();
		}
		else
		{
			toggle_interpolation_mode();
		}
		break;

	case KEY_F10:
		load();
		break;

	case KEY_F11:
		save();
		break;
	}
}

void load(void)
{
	if ((editorInfo.editmode != EDIT_INSTRUMENT) && (editorInfo.editmode != EDIT_TABLES))
	{
		if (!shiftpressed)
		{
			if (fileselector(songfilename, songpath, songfilter, "LOAD SONG", 0))
			{
				loadsong();
				undoInitAllAreas();
			}
		}
		else
		{
			if (fileselector(songfilename, songpath, songfilter, "MERGE SONG", 0))
			{
				mergesong();
				undoInitAllAreas();
			}
		}
	}
	else
	{
		if (editorInfo.einum)
		{
			if (fileselector(instrfilename, instrpath, instrfilter, "LOAD INSTRUMENT", 0))
				loadinstrument();
		}
	}
	key = 0;
	rawkey = 0;
}

void save(void)
{
	if ((editorInfo.editmode != EDIT_INSTRUMENT) && (editorInfo.editmode != EDIT_TABLES))
	{
		int done = 0;

		// Repeat until quit or save successful
		while (!done)
		{
			if (strlen(loadedsongfilename)) strcpy(songfilename, loadedsongfilename);
			if (fileselector(songfilename, songpath, songfilter, "SAVE SONG", 3))
				done = savesong();
			else done = 1;
		}
	}
	else
	{
		if (editorInfo.einum)
		{
			int done = 0;
			int useinstrname = 0;
			char tempfilename[MAX_FILENAME];

			// Repeat until quit or save successful
			while (!done)
			{
				if ((!strlen(instrfilename)) && (strlen(instr[editorInfo.einum].name)))
				{
					useinstrname = 1;
					strcpy(instrfilename, instr[editorInfo.einum].name);
					strcat(instrfilename, ".ins");
					strcpy(tempfilename, instrfilename);
				}

				if (fileselector(instrfilename, instrpath, instrfilter, "SAVE INSTRUMENT", 3))
					done = saveinstrument();
				else done = 1;

				if (useinstrname)
				{
					if (!strcmp(tempfilename, instrfilename))
						memset(instrfilename, 0, sizeof instrfilename);
				}
			}
		}
	}
	key = 0;
	rawkey = 0;
}

void quit(void)
{
	if ((!shiftpressed) || (mouseb))
	{
		printblank(20, 35, 58);
		printtextcp(49, 36, 15, TR("Really Quit (y/n)?"));
		waitkey();
		printblank(20, 36, 58);
		if (skin_isyes(key)) exitprogram = 1;
	}
	key = 0;
	rawkey = 0;
}

void clear(void)
{
	int cs = 0;
	int cp = 0;
	int ci = 0;
	int ct = 0;
	int cn = 0;

	printblank(20, 35, 58);
	printtextcp(49, 36, 15, TR("Optimize everything (y/n)?"));
	waitkey();
	printblank(20, 36, 58);
	if (skin_isyes(key))
	{
		optimizeeverything(1, 1);
		key = 0;
		rawkey = 0;
		return;
	}

	printtextcp(49, 36, 15, TR("Clear orderlists (y/n)?"));
	waitkey();
	printblank(20, 36, 58);
	if (skin_isyes(key)) cs = 1;

	printtextcp(49, 36, 15, TR("Clear patterns (y/n)?"));
	waitkey();
	printblank(20, 36, 58);
	if (skin_isyes(key)) cp = 1;

	printtextcp(49, 36, 15, TR("Clear instruments (y/n)?"));
	waitkey();
	printblank(20, 36, 58);
	if (skin_isyes(key)) ci = 1;

	printtextcp(49, 36, 15, TR("Clear tables (y/n)?"));
	waitkey();
	printblank(20, 36, 58);
	if (skin_isyes(key)) ct = 1;

	printtextcp(49, 36, 15, TR("Clear songname (y/n)?"));
	waitkey();
	printblank(20, 36, 58);
	if (skin_isyes(key)) cn = 1;

	if (cp == 1)
	{
		int selectdone = 0;
		int olddpl = defaultpatternlength;

		printtext(40, 36, 15, TR("Pattern length:"));
		while (!selectdone)
		{
			sprintf(textbuffer, "%02d ", defaultpatternlength);
			printtext(55, 36, 15, textbuffer);
			waitkey();
			switch (rawkey)
			{
			case KEY_LEFT:
				defaultpatternlength -= 7;
			case KEY_DOWN:
				defaultpatternlength--;
				if (defaultpatternlength < 1) defaultpatternlength = 1;
				break;

			case KEY_RIGHT:
				defaultpatternlength += 7;
			case KEY_UP:
				defaultpatternlength++;
				if (defaultpatternlength > MAX_PATTROWS) defaultpatternlength = MAX_PATTROWS;
				break;

			case KEY_ESC:
				defaultpatternlength = olddpl;
				selectdone = 1;
				break;

			case KEY_ENTER:
				selectdone = 1;
				break;
			}
		}
		printblank(20, 36, 58);
	}

	if (cs | cp | ci | ct | cn)
		memset(songfilename, 0, sizeof songfilename);
	clearsong(cs, cp, ci, ct, cn);

	key = 0;
	rawkey = 0;
}

void editadsr(void)
{
	eamode = 1;
	editorInfo.eacolumn = 0;

	for (;;)
	{
		waitkeymouse();

		if (win_quitted)
		{
			exitprogram = 1;
			key = 0;
			rawkey = 0;
			return;
		}

		if (hexnybble >= 0)
		{
			undoCreateEditorInfoBackup();

			switch (editorInfo.eacolumn)
			{
			case 0:
				editorInfo.adparam &= 0x0fff;
				editorInfo.adparam |= hexnybble << 12;
				break;

			case 1:
				editorInfo.adparam &= 0xf0ff;
				editorInfo.adparam |= hexnybble << 8;
				break;

			case 2:
				editorInfo.adparam &= 0xff0f;
				editorInfo.adparam |= hexnybble << 4;
				break;

			case 3:
				editorInfo.adparam &= 0xfff0;
				editorInfo.adparam |= hexnybble;
				break;
			}
			editorInfo.eacolumn++;
			undoAddEditorSettingsToList();
		}

		switch (rawkey)
		{
		case KEY_F7:
			if (!shiftpressed) break;

		case KEY_ESC:
		case KEY_ENTER:
		case KEY_TAB:
			eamode = 0;
			key = 0;
			rawkey = 0;
			return;

		case KEY_BACKSPACE:
			if (!editorInfo.eacolumn) break;
		case KEY_LEFT:
			editorInfo.eacolumn--;
			break;

		case KEY_RIGHT:
			editorInfo.eacolumn++;
		}
		editorInfo.eacolumn &= 3;

		if ((mouseb) && (!prevmouseb))
		{
			eamode = 0;
			return;
		}
	}
}

void getparam(FILE *handle, unsigned *value)
{
	char *configptr;

	for (;;)
	{
		if (feof(handle)) return;
		fgets(configbuf, MAX_PATHNAME, handle);
		if ((configbuf[0]) && (configbuf[0] != ';') && (configbuf[0] != ' ') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
	}

	configptr = configbuf;
	if (*configptr == '$')
	{
		*value = 0;
		configptr++;
		for (;;)
		{
			char c = tolower(*configptr++);
			int h = -1;

			if ((c >= 'a') && (c <= 'f')) h = c - 'a' + 10;
			if ((c >= '0') && (c <= '9')) h = c - '0';

			if (h >= 0)
			{
				*value *= 16;
				*value += h;
			}
			else break;
		}
	}
	else
	{
		*value = 0;
		for (;;)
		{
			char c = tolower(*configptr++);
			int d = -1;

			if ((c >= '0') && (c <= '9')) d = c - '0';

			if (d >= 0)
			{
				*value *= 10;
				*value += d;
			}
			else break;
		}
	}
}

void getfloatparam(FILE *handle, float *value)
{
	char *configptr;

	for (;;)
	{
		if (feof(handle)) return;
		fgets(configbuf, MAX_PATHNAME, handle);
		if ((configbuf[0]) && (configbuf[0] != ';') && (configbuf[0] != ' ') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
	}

	configptr = configbuf;
	*value = 0.0f;
	sscanf(configptr, "%f", value);
}

void getstringparam(FILE *handle, char *value)
{
	char *configptr;

	for (;;)
	{
		if (feof(handle)) return;
		fgets(configbuf, MAX_PATHNAME, handle);
		if ((configbuf[0]) && (configbuf[0] != ';') && (configbuf[0] != ' ') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
	}

	configptr = configbuf;

	sscanf(configptr, "%s", value);
}

void prevmultiplier(void)
{
	if (editorInfo.multiplier > 0)
	{
		editorInfo.multiplier--;
		do_sound_init();
	}
}

void nextmultiplier(void)
{
	if (editorInfo.multiplier < 16)
	{
		editorInfo.multiplier++;
		do_sound_init();
	}
}

void calculatefreqtable()
{
	double basefreq = (double)basepitch * (16777216.0 / 985248.0) * pow(2.0, 0.25) / 32.0;
	double cyclebasefreq = basefreq;
	double freq = basefreq;
	int c;
	int i;

	if (tuningcount)
	{
		c = 0;
		while (c < 96)
		{
			for (i = 0; i < tuningcount; i++)
			{
				if (c < 96)
				{
					int intfreq = freq + 0.5;
					if (intfreq > 0xffff)
						intfreq = 0xffff;
					freqtbllo[c] = intfreq & 0xff;
					freqtblhi[c] = intfreq >> 8;
					freq = cyclebasefreq * tuning[i];
					c++;
				}
			}
			cyclebasefreq = freq;
		}
	}
	else
	{
		for (c = 0; c < 8 * 12; c++)
		{
			double note = c;
			double freq = basefreq * pow(2.0, note / (double)equaldivisionsperoctave);
			int intfreq = freq + 0.5;
			if (intfreq > 0xffff)
				intfreq = 0xffff;
			freqtbllo[c] = intfreq & 0xff;
			freqtblhi[c] = intfreq >> 8;
		}
	}
}

void setspecialnotenames()
{
	int i;
	int j;
	int oct;
	char *name;
	char octave[11];

	i = 0;
	oct = 0;
	while (i < 93)
	{
		for (j = 0; j < 186; j += 2)
		{
			if (specialnotenames[j] == '\0')
				break;
			if (i < 93)
			{
				name = malloc(4);
				strncpy(name, specialnotenames + j, 2);
				sprintf(octave, "%d", oct);
				strcpy(name + 2, octave);
				notename[i] = name;
				i++;
			}
		}
		oct++;
	}
}

void readscalatuningfile()
{
	FILE *scalatuningfile;
	char *configptr;
	char strbuf[64];
	char name[3];
	int i;
	double numerator;
	double denominator;
	double centvalue;

	scalatuningfile = fopen(scalatuningfilepath, "rt");
	if (scalatuningfile)
	{
		// Tuning name
		for (;;)
		{
			if (feof(scalatuningfile)) return;
			fgets(configbuf, MAX_PATHNAME, scalatuningfile);
			if ((configbuf[0]) && (configbuf[0] != '!') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
		}
		configptr = configbuf;
		sscanf(configptr, "%63[^\t\n]", tuningname);

		// Tuning count
		for (;;)
		{
			if (feof(scalatuningfile)) return;
			fgets(configbuf, MAX_PATHNAME, scalatuningfile);
			if ((configbuf[0]) && (configbuf[0] != '!') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
		}
		configptr = configbuf;
		sscanf(configptr, "%d", &tuningcount);

		// Tunings
		for (i = 0; i < tuningcount; i++)
		{
			for (;;)
			{
				if (feof(scalatuningfile)) return;
				fgets(configbuf, MAX_PATHNAME, scalatuningfile);
				if ((configbuf[0]) && (configbuf[0] != '!') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
			}
			configptr = configbuf;
			name[0] = '\0';
			sscanf(configptr, "%63s %2s", strbuf, name);
			if (!i)
			{
				strcpy(specialnotenames, name);
			}
			else
			{
				if (i == tuningcount - 1)
				{
					char *tmp = strdup(specialnotenames);
					strcpy(specialnotenames, name);
					strcat(specialnotenames, tmp);
					free(tmp);
				}
				else
				{
					strcat(specialnotenames, name);
				}
			}
			if (!strchr(strbuf, '.'))
			{
				sscanf(strbuf, "%lf", &numerator);
				if (strchr(strbuf, '/'))
				{
					sscanf(strchr(strbuf, '/') + 1, "%lf", &denominator);
					tuning[i] = numerator / denominator;
				}
			}
			else
			{
				sscanf(configptr, "%lf", &centvalue);
				tuning[i] = pow(2.0, centvalue / 1200.0);
			}
		}
		fclose(scalatuningfile);
	}
}
