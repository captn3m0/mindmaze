EMCC     ?= $(or $(shell command -v emcc 2>/dev/null),/usr/lib/emscripten/emcc)
EM_CACHE ?= $(HOME)/.cache/emscripten
WEB_OUT  := $(B)/web
WEB_HTML := $(WEB_OUT)/index.html
WEB_FONTS := /usr/share/fonts/noto/NotoSerif-Regular.ttf /usr/share/fonts/noto/NotoSerif-Bold.ttf /usr/share/fonts/noto/NotoSerif-Italic.ttf
WEB_FLAGS := -std=gnu11 -O2 -Isrc/core -Isrc/sdl -Isrc/playdate -I$(PD_SDK)/C_API -DTARGET_EXTENSION=1 \
	--use-port=sdl3 --use-port=sdl3_ttf -sALLOW_MEMORY_GROWTH=1 -lidbfs.js \
	--pre-js src/sdl/web/pre.js --shell-file src/sdl/web/shell.html \
	--preload-file $(PACK_WEB)@/pack \
	$(foreach f,$(WEB_FONTS),--preload-file $(f)@/fonts/$(notdir $(f)))

.PHONY: web run-web

web: $(WEB_HTML)

$(WEB_HTML): $(SDL_SRCS) $(SDL_HDRS) $(CORE_SRCS) $(CORE_HDRS) src/sdl/web/shell.html src/sdl/web/pre.js $(PACK_WEB)/.stamp
	$(Q)test -x $(EMCC) || { echo "emcc not found (install Emscripten or set EMCC=)"; exit 1; }
	$(Q)mkdir -p $(WEB_OUT) $(EM_CACHE)
	$(Q)EM_CACHE=$(EM_CACHE) $(EMCC) $(WEB_FLAGS) -o $@ $(SDL_SRCS) $(CORE_SRCS) -lm
	$(Q)cp /usr/share/licenses/noto-fonts/LICENSE $(WEB_OUT)/NOTO-FONTS-LICENSE.txt

run-web: $(WEB_HTML)
	$(Q)echo "MindMaze on http://localhost:8000/"
	$(Q)uv run --no-project python -m http.server -d $(WEB_OUT) 8000
