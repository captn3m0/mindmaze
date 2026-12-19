B         ?= build
ISO       ?= orig/iso/microsoft-encarta-96.iso
CD        ?=
SOUNDFONT ?= $(firstword $(wildcard orig/soundfont/*.sf2))
Q         ?= @

CORE_SRCS := $(sort $(wildcard src/core/*.c))
CORE_HDRS := $(wildcard src/core/*.h)
PACK_COLOR := $(B)/pack/color
PACK_MONO  := $(B)/pack/mono
PACK_WEB   := $(B)/pack/web

.PHONY: all assets sdl pdx test clean
all: sdl pdx

include mk/assets.mk
include mk/sdl.mk
include mk/playdate.mk
include mk/core.mk
-include mk/web.mk

clean:
	rm -rf $(B)
