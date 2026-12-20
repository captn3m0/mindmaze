ASSET_SRC := $(if $(CD),--cd $(CD),--iso $(ISO))
ASSET_SF  := $(if $(SOUNDFONT),--soundfont $(SOUNDFONT))
ASSET_DEPS := $(filter-out tools/web_manifest.py,$(wildcard tools/*.py)) $(wildcard fonts/*)

.PHONY: assets assets-color assets-mono assets-web
assets: assets-color assets-mono assets-web
assets-color: $(PACK_COLOR)/.stamp
assets-mono: $(PACK_MONO)/.stamp

$(PACK_COLOR)/.stamp: $(ASSET_DEPS) mk/assets.mk
	$(Q)rm -rf $(PACK_COLOR)
	$(Q)uv run tools/build_assets.py --target color --out $(PACK_COLOR) $(ASSET_SRC) $(ASSET_SF)
	$(Q)touch $@

$(PACK_MONO)/.stamp: $(ASSET_DEPS) mk/assets.mk
	$(Q)rm -rf $(PACK_MONO)
	$(Q)uv run tools/build_assets.py --target mono --out $(PACK_MONO) $(ASSET_SRC) $(ASSET_SF)
	$(Q)touch $@

assets-web: $(PACK_WEB)/.stamp

$(PACK_WEB)/.stamp: $(ASSET_DEPS) mk/assets.mk
	$(Q)rm -rf $(PACK_WEB)
	$(Q)uv run tools/build_assets.py --target web --out $(PACK_WEB) $(ASSET_SRC) $(ASSET_SF)
	$(Q)touch $@
