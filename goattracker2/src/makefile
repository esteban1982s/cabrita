# Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
# GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
#
#
# Linux makefile
#

CFLAGS+=`sdl-config --cflags`
PREFIX=../linux/
SUFFIX=
LIBS+=`sdl-config --libs`

# macOS: modern renderer (gskin.m) needs Core Text / AppKit
ifeq ($(shell uname),Darwin)
SKINOBJ=gskin.o
LIBS+=-framework CoreText -framework CoreGraphics -framework AppKit -framework Foundation -framework UniformTypeIdentifiers
endif

include makefile.common
