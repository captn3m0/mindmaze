EMCC     ?= $(or $(shell command -v emcc 2>/dev/null),/usr/lib/emscripten/emcc)
EM_CACHE ?= $(HOME)/.cache/emscripten
WEB_OUT  := $(B)/web
WEB_HTML := $(WEB_OUT)/index.html
WEB_FLAGS := -std=gnu11 -O2 -Isrc/core -Isrc/sdl -Isrc/playdate -I$(PD_SDK)/C_API -DTARGET_EXTENSION=1 \
	--use-port=sdl3 -sALLOW_MEMORY_GROWTH=1 -lidbfs.js \
	--pre-js src/sdl/web/pre.js --shell-file src/sdl/web/shell.html

.PHONY: web run-web

web: $(WEB_HTML)

$(WEB_HTML): $(SDL_SRCS) $(SDL_HDRS) $(CORE_SRCS) $(CORE_HDRS) src/sdl/web/shell.html src/sdl/web/pre.js $(PACK_WEB)/.stamp
	$(Q)test -x $(EMCC) || { echo "emcc not found (install Emscripten or set EMCC=)"; exit 1; }
	$(Q)mkdir -p $(WEB_OUT) $(EM_CACHE)
	$(Q)EM_CACHE=$(EM_CACHE) $(EMCC) $(WEB_FLAGS) -o $@ $(SDL_SRCS) $(CORE_SRCS) -lm
	$(Q)rm -rf $(WEB_OUT)/pack $(WEB_OUT)/fonts $(WEB_OUT)/index.data $(WEB_OUT)/NOTO-FONTS-LICENSE.txt
	$(Q)cp -r $(PACK_WEB) $(WEB_OUT)/pack
	$(Q)rm -f $(WEB_OUT)/pack/.stamp
	$(Q)if command -v optipng >/dev/null; then find $(WEB_OUT)/pack -name '*.png' -exec optipng -quiet -o5 -strip all {} +; else echo 'optipng not found, skipping'; fi
	$(Q)command -v ffmpeg >/dev/null || { echo "ffmpeg not found (needed for web OGG audio)"; exit 1; }
	$(Q)for f in $(WEB_OUT)/pack/snd/*.wav $(WEB_OUT)/pack/mus/*.wav; do ffmpeg -loglevel error -y -i $$f -fflags +bitexact -flags:a +bitexact -c:a libvorbis -q:a 3 $${f%.wav}.ogg && rm $$f || exit 1; done
	$(Q)uv run tools/web_manifest.py $(WEB_OUT)

run-web: $(WEB_HTML)
	$(Q)echo "MindMaze on http://localhost:8000/"
	$(Q)uv run --no-project python -m http.server -d $(WEB_OUT) 8000
