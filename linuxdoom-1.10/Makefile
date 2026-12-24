################################################################
#
# $Id:$
#
# $Log:$
#
# Needs a C compiler and SDL2, see README.macos.

CC?=		cc

SDL_CONFIG?=	sdl2-config
SDL_CFLAGS:=	$(shell $(SDL_CONFIG) --cflags 2>/dev/null)
SDL_LIBS:=	$(shell $(SDL_CONFIG) --libs 2>/dev/null)

# The code relies on signed chars and on integers that wrap around,
#  and it accesses the same memory through different types.
CFLAGS?=	-g -O2
DOOM_CFLAGS=	-std=gnu99 -Wall -Wno-unused -fsigned-char -fwrapv \
		-fno-strict-aliasing -DNORMALUNIX $(SDL_CFLAGS)
LIBS=		$(SDL_LIBS) -lm

# subdirectory for objects
O=build

# not too sophisticated dependency
OBJS=				\
		$(O)/doomdef.o		\
		$(O)/doomstat.o		\
		$(O)/dstrings.o		\
		$(O)/i_system.o		\
		$(O)/i_sound.o		\
		$(O)/i_video.o		\
		$(O)/i_net.o			\
		$(O)/tables.o			\
		$(O)/f_finale.o		\
		$(O)/f_wipe.o 		\
		$(O)/d_main.o			\
		$(O)/d_net.o			\
		$(O)/d_items.o		\
		$(O)/g_game.o			\
		$(O)/m_menu.o			\
		$(O)/m_misc.o			\
		$(O)/m_argv.o  		\
		$(O)/m_bbox.o			\
		$(O)/m_fixed.o		\
		$(O)/m_swap.o			\
		$(O)/m_cheat.o		\
		$(O)/m_random.o		\
		$(O)/am_map.o			\
		$(O)/p_ceilng.o		\
		$(O)/p_doors.o		\
		$(O)/p_enemy.o		\
		$(O)/p_floor.o		\
		$(O)/p_inter.o		\
		$(O)/p_lights.o		\
		$(O)/p_map.o			\
		$(O)/p_maputl.o		\
		$(O)/p_plats.o		\
		$(O)/p_pspr.o			\
		$(O)/p_setup.o		\
		$(O)/p_sight.o		\
		$(O)/p_spec.o			\
		$(O)/p_switch.o		\
		$(O)/p_mobj.o			\
		$(O)/p_telept.o		\
		$(O)/p_tick.o			\
		$(O)/p_saveg.o		\
		$(O)/p_user.o			\
		$(O)/r_bsp.o			\
		$(O)/r_data.o			\
		$(O)/r_draw.o			\
		$(O)/r_main.o			\
		$(O)/r_plane.o		\
		$(O)/r_segs.o			\
		$(O)/r_sky.o			\
		$(O)/r_things.o		\
		$(O)/w_wad.o			\
		$(O)/wi_stuff.o		\
		$(O)/v_video.o		\
		$(O)/st_lib.o			\
		$(O)/st_stuff.o		\
		$(O)/hu_stuff.o		\
		$(O)/hu_lib.o			\
		$(O)/s_sound.o		\
		$(O)/z_zone.o			\
		$(O)/info.o				\
		$(O)/sounds.o

all:	 $(O)/doom

clean:
	rm -rf $(O)

$(O)/doom:	$(OBJS) $(O)/i_main.o
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) $(O)/i_main.o -o $@ $(LIBS)

$(O)/%.o:	%.c $(wildcard *.h) Makefile | $(O)
	$(CC) $(CFLAGS) $(DOOM_CFLAGS) -c $< -o $@

$(O):
ifeq ($(SDL_LIBS),)
	$(error SDL2 not found. On macOS, install it with: brew install sdl2)
endif
	mkdir -p $(O)

.PHONY:	all clean
