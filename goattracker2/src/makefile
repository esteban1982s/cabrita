# Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
# GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
#
#
# Linux makefile
#

# Cabrita: with the SDL libraries of compilar-sdl.sh, everything is built for macOS 11 or later;
# without them, with Homebrew's, for the macOS of this Mac
SDLDIR=../../bibliotecas
ifneq ($(wildcard $(SDLDIR)/lib/libSDL-1.2.0.dylib),)
export MACOSX_DEPLOYMENT_TARGET=11.0
CFLAGS+=-I$(SDLDIR)/include/SDL -D_THREAD_SAFE
SDLLIBS=$(SDLDIR)/lib/libSDLmain.a $(SDLDIR)/lib/libSDL-1.2.0.dylib -Wl,-rpath,@executable_path/../../bibliotecas/lib -framework Cocoa
else
CFLAGS+=`sdl-config --cflags`
SDLLIBS=`sdl-config --libs`
endif
PREFIX=../linux/
# Cabrita: git does not keep empty folders
$(shell mkdir -p $(PREFIX))
SUFFIX=
LIBS+=$(SDLLIBS)

# macOS: modern renderer (gskin.m) needs Core Text / AppKit
ifeq ($(shell uname),Darwin)
SKINOBJ=gskin.o
LIBS+=-framework CoreText -framework CoreGraphics -framework AppKit -framework Foundation -framework UniformTypeIdentifiers -framework CoreAudio
# Cabrita: leave out the functions nothing calls (leftovers of GoatTracker's other platforms)
LIBS+=-Wl,-dead_strip
endif

include makefile.common
