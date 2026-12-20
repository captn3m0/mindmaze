PD_SDK    ?= $(or $(PLAYDATE_SDK_PATH),/opt/playdate-sdk)
PD_ARM    ?= arm-none-eabi
PD_B      := $(B)/pd
PD_PDX    := $(B)/MindMaze.pdx
PD_VERSION ?= 0.1
PD_BUILD  ?= $(shell expr $$(date +%s) / 60)
PD_FONTS  := $(PD_SDK)/Resources/Fonts
PLAYGHOST_DIR ?= third_party/playghost
PLAYGHOST     ?= $(PLAYGHOST_DIR)/playghost
PD_TEST_PACK := $(B)/testpack-mono

PD_SRCS  := $(sort $(wildcard src/playdate/*.c))
PD_CORE  := $(if $(STUB),tests/stub/game_stub.c,$(filter-out src/core/main_stub.c,$(CORE_SRCS)))
PD_ALL   := $(PD_SRCS) $(PD_CORE)
PD_HDRS  := $(wildcard src/playdate/*.h) $(CORE_HDRS)
PD_FONTLIST := Roobert-10-Bold Roobert-11-Medium Roobert-11-Bold Asheville-Sans-14-Bold Asheville-Sans-14-Light-Oblique Roobert-24-Medium

PD_INCS  := -Isrc/core -Isrc/playdate -I$(PD_SDK)/C_API
PD_WARN  := -Wall -Wextra -Wno-unused-parameter
PD_MFLAGS := -mthumb -mcpu=cortex-m7 -mfloat-abi=hard -mfpu=fpv5-sp-d16 -D__FPU_USED=1
PD_CF_sim := -fPIC -fno-gnu-unique -DTARGET_SIMULATOR=1 -DTARGET_EXTENSION=1
PD_CF_dev := -DTARGET_PLAYDATE=1 -DTARGET_EXTENSION=1 $(PD_MFLAGS) -falign-functions=16 -fomit-frame-pointer -mword-relocations -fno-common -ffunction-sections -fdata-sections
PD_CC_sim := gcc
PD_CC_dev := $(PD_ARM)-gcc
PD_OPT    ?= -O2 -g

pd_obj = $(patsubst %.c,$(PD_B)/$(1)/%.o,$(PD_ALL))
PD_OBJS_sim := $(call pd_obj,sim)
PD_OBJS_dev := $(call pd_obj,dev) $(PD_B)/dev/sdk_setup.o
PD_SIM_SO := $(PD_B)/sim/pdex.so
PD_DEV_ELF := $(PD_B)/dev/pdex.elf
PD_HAVE_ARM := $(shell command -v $(PD_ARM)-gcc 2>/dev/null)
PD_FLAGS_TEXT = $(PD_CC_$(1)) $(PD_CF_$(1)) $(PD_OPT) $(PD_WARN) $(PD_INCS) STUB=$(STUB)

.PHONY: FORCE pdx pdx-sim run-pd test-pd pd-testpack pd-clean
FORCE:

define pd_rules
$(PD_B)/$(1)/flags: FORCE
	$$(Q)mkdir -p $$(@D)
	$$(Q)echo '$$(call PD_FLAGS_TEXT,$(1))' | cmp -s - $$@ || echo '$$(call PD_FLAGS_TEXT,$(1))' > $$@
$(PD_B)/$(1)/%.o: %.c $$(PD_HDRS) $(PD_B)/$(1)/flags
	@mkdir -p $$(@D)
	@echo "  pd-$(1) $$<"
	$$(Q)$$(PD_CC_$(1)) -std=gnu99 $$(PD_CF_$(1)) $$(PD_OPT) $$(PD_WARN) $$(PD_INCS) -MMD -MP -c -o $$@ $$<
endef
$(foreach t,sim dev,$(eval $(call pd_rules,$(t))))

$(PD_B)/dev/sdk_setup.o: $(PD_SDK)/C_API/buildsupport/setup.c $(PD_B)/dev/flags
	@mkdir -p $(@D)
	$(Q)$(PD_CC_dev) -std=gnu11 $(PD_CF_dev) $(PD_OPT) -w $(PD_INCS) -c -o $@ $<

$(PD_SIM_SO): $(PD_OBJS_sim)
	@echo "  pd-link $@"
	$(Q)gcc -shared -Wl,--no-undefined -o $@ $^ -lm

$(PD_B)/dev/pdex.unstripped.elf: $(PD_OBJS_dev)
	@echo "  pd-link $@"
	$(Q)$(PD_CC_dev) -nostartfiles $(PD_MFLAGS) -T$(PD_SDK)/C_API/buildsupport/link_map.ld -Wl,--defsym=__exidx_start=0,--defsym=__exidx_end=0 -Wl,-Map=$(PD_B)/dev/pdex.map,--cref,--gc-sections,--no-warn-mismatch,--emit-relocs,--no-warn-rwx-segments $^ -lm -o $@

# the device loader does not reliably zero .bss, so make it real file contents
$(PD_DEV_ELF): $(PD_B)/dev/pdex.unstripped.elf
	$(Q)$(PD_ARM)-strip --strip-unneeded -R .comment -g $< -o $@.tmp
	$(Q)$(PD_ARM)-objcopy --set-section-flags .bss=alloc,load,contents,data $@.tmp $@
	$(Q)rm -f $@.tmp

# args: pack dir, output pdx, binaries, non-empty to bundle main.lua (system keyboard)
define pd_bundle
	$(Q)rm -rf $(PD_B)/stage-$(notdir $(2)) $(2)
	$(Q)mkdir -p $(PD_B)/stage-$(notdir $(2))/fonts
	$(Q)if [ -d $(1) ]; then cp -r $(1)/. $(PD_B)/stage-$(notdir $(2))/; else echo "  note: no asset pack at $(1)"; fi
	$(Q)for n in $(PD_FONTLIST); do find $(PD_FONTS) \( -name "$$n.fnt" -o -name "$$n-table-*.png" \) -exec cp {} $(PD_B)/stage-$(notdir $(2))/fonts/ \; ; done
	$(Q)printf 'name=MindMaze\nauthor=captnemo\ndescription=MindMaze trivia game, unofficial port.\nbundleID=in.captnemo.mindmaze\nversion=$(PD_VERSION)\nbuildNumber=$(PD_BUILD)\n' > $(PD_B)/stage-$(notdir $(2))/pdxinfo
	$(Q)if [ -d $(1)/launcher ]; then echo imagePath=launcher >> $(PD_B)/stage-$(notdir $(2))/pdxinfo; fi
	$(Q)cp $(3) $(PD_B)/stage-$(notdir $(2))/
	$(if $(4),$(Q)cp src/playdate/main.lua $(PD_B)/stage-$(notdir $(2))/)
	$(Q)$(PD_SDK)/bin/pdc -sdkpath $(PD_SDK) $(PD_B)/stage-$(notdir $(2)) $(2) >$(2).log 2>&1 || { cat $(2).log; exit 1; }
	@echo "  pd-bundle $(2)"
endef

pdx-sim: $(PD_SIM_SO) FORCE
	$(call pd_bundle,$(PACK_MONO),$(PD_PDX),$(PD_SIM_SO),lua)

pdx: $(PD_SIM_SO) $(if $(PD_HAVE_ARM),$(PD_DEV_ELF)) FORCE
	$(call pd_bundle,$(PACK_MONO),$(PD_PDX),$(PD_SIM_SO) $(if $(PD_HAVE_ARM),$(PD_DEV_ELF)),lua)

run-pd: pdx-sim
	$(Q)$(PD_SDK)/bin/PlaydateSimulator $(PD_PDX)

$(PD_TEST_PACK)/.done: tests/playdate/mkpack.py
	$(Q)rm -rf $(PD_TEST_PACK)
	$(Q)uv run --no-project --with pillow python -I -W ignore tests/playdate/mkpack.py $(PD_TEST_PACK)
	$(Q)touch $@

pd-testpack: $(PD_TEST_PACK)/.done

$(PD_B)/fold_test: tests/playdate/fold_test.c src/playdate/pd_fold.c src/playdate/pd_priv.h
	$(Q)gcc -std=gnu99 -DTARGET_EXTENSION=1 $(PD_WARN) -Isrc/playdate -I$(PD_SDK)/C_API -o $@ tests/playdate/fold_test.c src/playdate/pd_fold.c

$(PLAYGHOST): FORCE
	$(Q)test -f $(PLAYGHOST_DIR)/Makefile || git submodule update --init --recursive $(PLAYGHOST_DIR)
	$(Q)$(MAKE) -C $(PLAYGHOST_DIR) SDK=$(PD_SDK)

$(PD_B)/test.pdx: $(PD_SIM_SO) $(PD_TEST_PACK)/.done FORCE
	$(call pd_bundle,$(PD_TEST_PACK),$@,$(PD_SIM_SO))

$(PD_B)/real.pdx: $(PD_SIM_SO) FORCE
	$(call pd_bundle,$(PACK_MONO),$@,$(PD_SIM_SO))

test-pd: $(PD_B)/fold_test $(PD_B)/test.pdx $(if $(wildcard $(PACK_MONO)),$(PD_B)/real.pdx) $(PLAYGHOST)
	$(Q)$(PD_B)/fold_test
	$(Q)rm -rf $(PD_B)/test-data $(PD_B)/test-shots
	$(Q)$(PLAYGHOST) --pdx $(PD_B)/test.pdx --data $(PD_B)/test-data --script tests/playdate/smoke.script --shots $(PD_B)/test-shots --poison > $(PD_B)/test.log 2>&1 || { tail -30 $(PD_B)/test.log; exit 1; }
	@echo "  frames in $(PD_B)/test-shots, log $(PD_B)/test.log"
	$(Q)if [ -d $(PACK_MONO) ]; then rm -rf $(PD_B)/real-data $(PD_B)/real-shots; $(PLAYGHOST) --pdx $(PD_B)/real.pdx --data $(PD_B)/real-data --frames 60 --shots $(PD_B)/real-shots --shot-every 30 > $(PD_B)/real.log 2>&1 || { tail -30 $(PD_B)/real.log; exit 1; }; echo "  real pack frames in $(PD_B)/real-shots"; fi

pd-clean:
	rm -rf $(PD_B) $(PD_PDX) $(PD_TEST_PACK)

-include $(PD_OBJS_sim:.o=.d) $(PD_OBJS_dev:.o=.d)

PD_DEVICE_SH ?= $(abspath $(CURDIR)/../vvvvvv/playdate/tools/device.sh)
PD_MOUNT     ?= /run/media/$(USER)/PLAYDATE
.PHONY: deploy-pd
deploy-pd: pdx
	$(Q)PLAYDATE_MOUNT=$(PD_MOUNT) $(PD_DEVICE_SH) disk
	$(Q)rm -rf $(PD_MOUNT)/Games/$(notdir $(PD_PDX))
	$(Q)cp -r $(PD_PDX) $(PD_MOUNT)/Games/
	$(Q)PLAYDATE_MOUNT=$(PD_MOUNT) $(PD_DEVICE_SH) eject
	$(Q)PLAYDATE_MOUNT=$(PD_MOUNT) $(PD_DEVICE_SH) run /Games/$(notdir $(PD_PDX)) 30
