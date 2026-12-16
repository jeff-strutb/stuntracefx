# make -C native/stuntracefx/tools: build/srfx_convert (ROM OUTDIR), the
# builder's converters on their own, for working from the source.
CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
CONVERT  = ../../../builder/src/core/convert
OUT      = ../../../build/srfx_convert

$(OUT): srfx_convert.c $(wildcard $(CONVERT)/*.c $(CONVERT)/*.h ../src/data/formats/*.h ../src/data/object_tables.h)
	@mkdir -p $(dir $(OUT))
	$(CC) -std=gnu11 $(CFLAGS) -I$(CONVERT) -I../src -o $@ srfx_convert.c $(wildcard $(CONVERT)/*.c) -lm
