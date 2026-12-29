# CPU review probes. Supply absolute CPP and RAY directories.
CC := /usr/bin/cc
CFLAGS := -std=c99 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CPPFLAGS := -I$(CPP) -I$(RAY) -DRAYMATH_STATIC_INLINE
LDLIBS := -Wl,--gc-sections -lm
.PHONY: all
all: bismuth halite

bismuth: bismuth.c $(CPP)/crystal_growth.c $(CPP)/crystal_growth.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDLIBS) -o $@

halite: halite.c $(CPP)/crystal_growth.c $(CPP)/crystal_growth_surface.c $(CPP)/crystal_model.c $(CPP)/crystal_render.c $(wildcard $(CPP)/*.h) $(RAY)/raylib.h $(RAY)/raymath.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) $(LDLIBS) -o $@
