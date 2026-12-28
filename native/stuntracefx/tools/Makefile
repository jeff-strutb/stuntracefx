# make -C native/stuntracefx/tools: build/srfx_convert (ROM [OUT]), the
# game's own converters without the game, for working from the source.
CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
SETUP    = ../../setup
OUT      = ../../../build/srfx_convert
SOURCES  = srfx_convert.c $(SETUP)/files.c $(SETUP)/md5.c $(wildcard $(SETUP)/convert/*.c)

$(OUT): $(SOURCES) $(SETUP)/setup.h $(wildcard $(SETUP)/convert/convert.h ../src/data/formats/*.h ../src/data/object_tables.h)
	@mkdir -p $(dir $(OUT))
	$(CC) -std=gnu11 $(CFLAGS) -I$(SETUP) -I$(SETUP)/convert -I../src -o $@ $(SOURCES) -lm
