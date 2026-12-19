SDL_BIN  := $(B)/sdl/mindmaze
PD_SDK ?= /opt/playdate-sdk
SDL_SRCS := $(wildcard src/sdl/*.c) src/playdate/pd_fold.c
SDL_HDRS := $(wildcard src/sdl/*.h)
SDL_GAME := $(if $(STUB),tests/stub/game_stub.c,$(CORE_SRCS))
SDL_CFLAGS := -std=gnu99 -O2 -g -Wall -Wextra -Isrc/core -Isrc/sdl -DTARGET_EXTENSION=1 -Isrc/playdate -I$(PD_SDK)/C_API $(shell pkg-config --cflags sdl3 sdl3-ttf)
SDL_LIBS := $(shell pkg-config --libs sdl3 sdl3-ttf) -lm
TESTPACK := $(B)/testpack-color

.PHONY: sdl run-sdl test-sdl

sdl: $(SDL_BIN)

$(SDL_BIN): $(SDL_SRCS) $(SDL_HDRS) $(SDL_GAME) $(CORE_HDRS) | $(B)/sdl
	$(Q)cc $(SDL_CFLAGS) -o $@ $(SDL_SRCS) $(SDL_GAME) $(SDL_LIBS)

$(B)/sdl:
	$(Q)mkdir -p $@

run-sdl: $(SDL_BIN)
	$(Q)$(SDL_BIN) --pack $(PACK_COLOR)

test-sdl: $(SDL_BIN)
	$(Q)sh tests/sdl/run.sh $(SDL_BIN) $(B) $(STUB)
