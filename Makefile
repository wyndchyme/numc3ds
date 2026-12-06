# NuMC3DS build (MC New 3DS Edition, USA update 9.12, 00040000001B8700)
#
#   make          -> build/out/00040000001B8700/{code.ips,romfs/}
#   make native   -> just native.bin
#   make ips      -> just code.ips
#   make BASE_CODE=path/to/code.bin   also checks static patches against the decrypted update code
#
# needs devkitARM (dkp-pacman -S 3ds-dev), python3, pyelftools

DEVKITPRO  ?= /opt/devkitpro
DEVKITARM  ?= $(DEVKITPRO)/devkitARM
CTRU       ?= $(DEVKITPRO)/libctru
PREFIX     := $(DEVKITARM)/bin/arm-none-eabi-
CC         := $(PREFIX)gcc
CXX        := $(PREFIX)g++
OBJCOPY    := $(PREFIX)objcopy
PYTHON     ?= python3 -I

TITLE_ID     := 00040000001B8700
BUILD_NUMBER ?= 2316
BUILD_DATE   ?= $(shell date +%Y-%m-%d)
BUILD_LABEL  ?= $(BUILD_NUMBER)  $(BUILD_DATE)
BASE_CODE    ?=
# Slack after the relocation table; the hook manager reuses the table and this space for trampolines
NATIVE_SLACK ?= 0x1000
# Force the native.bin file size (e.g. 0x2CD000 to pair with an official code.ips)
NATIVE_FILE_SIZE ?=
# 1: Old 3DS performance diagnostics in the SD log (entity/heap census, client-cost timers, allocation timing)
PERF_DIAGNOSTICS ?= 0
# In-game updater channel: the release root (the manifest is <root>latest/download/update-v1.manifest, files are
# <root>download/<tag>/<sha256>.bin) and the uncompressed P-384 public key (hex) that manifests must be signed with.
# To build for your own channel, set both in update.local.mk (not committed); build/tools/make_update.py makes the key.
-include update.local.mk
UPDATE_RELEASE_ROOT ?= https://github.com/ItsPoofy/NuMC3DS-Releases/releases/
UPDATE_PUBLIC_KEY   ?= 04af98461f3157253d950f7b55b8e705f0de1b25816bd160352de47a756d08d24ecdd840cb80794a051dac5bb743c7728425ff85cbbba98528ee94456d94a5992efef8545954c2f7da59ca2c90ed7be83aa15465638a490cdef4fa4f5c64c1ce30

B    := build
OBJ  := $(B)/obj
GEN  := $(B)/gen
OUT  := $(B)/out
SD   := $(OUT)/$(TITLE_ID)
TOOL := $(B)/tools

seam = $(shell sed -n 's/^\#define $(1) \(0x[0-9A-Fa-f]*\)u.*/\1/p' core/seams.h)

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mfpu=vfp -marm

# ---------------------------------------------------------------------------- core (numc3ds/native.bin)

CORE_DIRS := core diagnostics shared vendor
CORE_EXCLUDE := vendor/gcc-runtime/eh_globals.cc vendor/openwnn/libwnnJpnDic/WnnJpnDic.c core/ui/splash_loader.cpp \
                core/hook_manager.cpp
CORE_SRCS := $(filter-out $(CORE_EXCLUDE),$(shell find $(CORE_DIRS) -name '*.cpp' -o -name '*.c' -o -name '*.cc' | sort))
CORE_OBJS := $(patsubst %,$(OBJ)/core/%.o,$(CORE_SRCS))

CORE_INC := $(GEN) core core/ui/framework core/ui/components core/commands core/commands/infrastructure \
            vendor/heliboard/src core/network/auth/bearssl/src core/network/auth/bearssl/inc \
            vendor/openwnn/libwnnDictionary/include shared/keyboard/heliboard core/ui/screens/keyboard \
            core/ui/overlays diagnostics include . core/ui/screens/command_block core/ui/screens/quick_commands \
            core/ui/screens/chat core/ui/screens/server_browser $(CTRU)/include
CORE_FLAGS := $(ARCH) -Os -ffunction-sections -fdata-sections -fno-strict-aliasing -D__3DS__ -MMD -MP \
              $(addprefix -I,$(CORE_INC)) $(CORE_EXTRA)
CORE_CXXFLAGS := $(CORE_FLAGS) -std=gnu++23 -fno-rtti
CORE_CFLAGS   := $(CORE_FLAGS) -std=gnu17
CORE_LIBS := -L$(CTRU)/lib -lctru -lstdc++ -lc -lm -lgcc
CORE_LD   := $(CXX) $(ARCH) -nostartfiles -T core/core.ld -Wl,--gc-sections -Wl,-q -Wl,--no-warn-rwx-segments

# our own libc routines: stop GCC from turning their loops back into calls to themselves (strlen -> strlen)
$(OBJ)/core/shared/runtime/libc_memory.cpp.o: CORE_CXXFLAGS += -fno-builtin -fno-tree-loop-distribute-patterns

# Hot chunk-generation code: speed over size
$(OBJ)/core/core/opt/levelgen/noise_fast.cpp.o: CORE_CXXFLAGS += -O2

GENERATED := $(GEN)/numc3ds_perf_diagnostics.h $(GEN)/numc3ds_build.h $(GEN)/numc3ds_update_channel.h \
             $(GEN)/numc3ds_resource_content.h $(GEN)/builtin_pack_sizes.h

$(OBJ)/core/%.cpp.o: %.cpp | $(GENERATED)
	@mkdir -p $(@D)
	$(CXX) $(CORE_CXXFLAGS) -c $< -o $@

$(OBJ)/core/%.cc.o: %.cc | $(GENERATED)
	@mkdir -p $(@D)
	$(CXX) $(CORE_CXXFLAGS) -include vendor/gcc-runtime/keyboard_single_thread.h -c $< -o $@

$(OBJ)/core/%.c.o: %.c | $(GENERATED)
	@mkdir -p $(@D)
	$(CC) $(CORE_CFLAGS) -c $< -o $@

# pass 1 sizes the module; pass 2 bakes the file size into the hook manager and the bootstrap
$(OBJ)/hook_manager_sizing.o: core/hook_manager.cpp | $(GENERATED)
	@mkdir -p $(@D)
	$(CXX) $(CORE_CXXFLAGS) -DNUMC3DS_NATIVE_FILE_SIZE=0x80000 -c $< -o $@

# The object list goes to the linker in a response file: ~1000 paths overflow Windows' 32K command line (MSYS2).
$(OBJ)/core_objs.rsp: $(CORE_OBJS)
	$(file >$@,$(CORE_OBJS))

$(OBJ)/core_sizing.elf: $(CORE_OBJS) $(OBJ)/core_objs.rsp $(OBJ)/hook_manager_sizing.o core/core.ld
	$(CORE_LD) @$(OBJ)/core_objs.rsp $(OBJ)/hook_manager_sizing.o $(CORE_LIBS) -o $@

$(GEN)/native_size.h: $(OBJ)/core_sizing.elf $(TOOL)/pack_native.py FORCE
	@size=$(if $(NATIVE_FILE_SIZE),$(NATIVE_FILE_SIZE),$$($(PYTHON) $(TOOL)/pack_native.py $< /dev/null --print-size --slack $(NATIVE_SLACK))) && \
	 echo "#define NUMC3DS_NATIVE_FILE_SIZE $$size" > $@.tmp && \
	 (cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@)

$(OBJ)/hook_manager.o: core/hook_manager.cpp $(GEN)/native_size.h
	$(CXX) $(CORE_CXXFLAGS) -include $(GEN)/native_size.h -c $< -o $@

$(OBJ)/core.elf: $(CORE_OBJS) $(OBJ)/core_objs.rsp $(OBJ)/hook_manager.o core/core.ld
	$(CORE_LD) -Wl,-Map=$(OBJ)/core.map @$(OBJ)/core_objs.rsp $(OBJ)/hook_manager.o $(CORE_LIBS) -o $@

$(OUT)/native.bin: $(OBJ)/core.elf $(GEN)/native_size.h $(TOOL)/pack_native.py
	@mkdir -p $(@D)
	$(PYTHON) $(TOOL)/pack_native.py $< $@ --file-size $$(sed -n 's/.*SIZE //p' $(GEN)/native_size.h)

# ---------------------------------------------------------------------------- generated headers

define write_if_changed
	@mkdir -p $(@D)
	@printf '%b' $(1) > $@.tmp; cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@
endef

$(GEN)/numc3ds_perf_diagnostics.h: FORCE
	$(call write_if_changed,'#pragma once\n#define NUMC3DS_PERF_DIAGNOSTICS $(PERF_DIAGNOSTICS)\n')

$(GEN)/numc3ds_build.h: FORCE
	$(call write_if_changed,'#pragma once\n#define NUMC3DS_BUILD_NUMBER $(BUILD_NUMBER)\n#define NUMC3DS_BUILD_LABEL "$(BUILD_LABEL)"\n')

$(GEN)/numc3ds_update_channel.h: FORCE
	$(call write_if_changed,'#pragma once\n#define NUMC3DS_UPDATE_RELEASE_ROOT "$(UPDATE_RELEASE_ROOT)"\n#define NUMC3DS_UPDATE_PUBLIC_KEY "$(UPDATE_PUBLIC_KEY)"\n')

$(GEN)/numc3ds_resource_content.h: $(B)/recovered/resource_content.h
	@mkdir -p $(@D) && cp $< $@

$(GEN)/builtin_pack_sizes.h: $(B)/recovered/builtin_pack_sizes.h
	@mkdir -p $(@D) && cp $< $@

# ---------------------------------------------------------------------------- code.ips payloads

PAYLOAD_FLAGS := $(ARCH) -Os -ffreestanding -fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables -nostdlib \
                 -std=gnu++20 -I$(CTRU)/include -Icore -I$(GEN) -MMD -MP $(PAYLOAD_EXTRA)
PAYLOAD_LD := $(CXX) $(ARCH) -nostartfiles -Wl,--no-warn-rwx-segments

BOOT_SRCS := bootstrap/bootstrap.cpp bootstrap/achievement_restore.cpp bootstrap/audio/music_catalog.cpp \
             core/runtime/game_heap.cpp
BOOT_OBJS := $(patsubst %,$(OBJ)/boot/%.o,$(BOOT_SRCS))

$(OBJ)/boot/%.cpp.o: %.cpp $(GEN)/native_size.h $(GEN)/old3ds_sound.h
	@mkdir -p $(@D)
	$(CXX) $(PAYLOAD_FLAGS) -include $(GEN)/native_size.h -c $< -o $@

$(OBJ)/bootstrap.elf: $(BOOT_OBJS) bootstrap/bootstrap.ld
	$(PAYLOAD_LD) -T bootstrap/bootstrap.ld -Wl,--defsym=NUMC3DS_BOOTSTRAP_BASE=$(call seam,SEAM_Bootstrap_payloadBase) \
	  $(BOOT_OBJS) -o $@

$(OBJ)/splash.elf: $(OBJ)/boot/core/ui/splash_loader.cpp.o bootstrap/bootstrap.ld
	$(PAYLOAD_LD) -e numc3ds_build_splashes -T bootstrap/bootstrap.ld \
	  -Wl,--defsym=NUMC3DS_BOOTSTRAP_BASE=$(call seam,SEAM_SplashLoader_payloadBase) $< -o $@

$(OBJ)/boot/%.S.o: %.S
	@mkdir -p $(@D)
	$(CC) $(ARCH) -Icore -MMD -MP -c $< -o $@

STARTUP_OBJS := $(OBJ)/boot/bootstrap/platform/old3ds_startup.cpp.o $(OBJ)/boot/bootstrap/platform/old3ds_performance.S.o

$(OBJ)/startup.elf: $(STARTUP_OBJS) bootstrap/platform/old3ds_startup.ld
	$(PAYLOAD_LD) -T bootstrap/platform/old3ds_startup.ld \
	  -Wl,--defsym=NUMC3DS_STARTUP_BASE=$(call seam,SEAM_Old3DS_startupBase) \
	  -Wl,--defsym=NUMC3DS_CAVE_BASE=$(call seam,SEAM_Old3DS_caveBase) $(STARTUP_OBJS) -o $@

$(SD)/code.ips: $(OBJ)/splash.elf $(OBJ)/bootstrap.elf $(OBJ)/startup.elf $(B)/patches/static_patches.tsv \
                $(B)/patches/branches.tsv $(TOOL)/pack_ips.py core/seams.h
	@mkdir -p $(@D)
	$(PYTHON) $(TOOL)/pack_ips.py --seams core/seams.h --static $(B)/patches/static_patches.tsv \
	  --branches $(B)/patches/branches.tsv \
	  --payload $(OBJ)/splash.elf:SEAM_Bootstrap_payloadBase \
	  --payload $(OBJ)/bootstrap.elf:SEAM_Old3DS_startupBase \
	  --payload $(OBJ)/startup.elf:SEAM_ExternalLoader_bridge \
	  $(if $(BASE_CODE),--base-code $(BASE_CODE)) -o $@

# ---------------------------------------------------------------------------- romfs

ROMFS_SRC := $(shell find romfs $(B)/recovered/romfs -type f) $(shell find . -name '*.tsv' -not -path './build/*')

$(OBJ)/romfs.stamp: $(ROMFS_SRC) $(OUT)/native.bin $(OBJ)/CombinedAudioOld3DS.bin $(TOOL)/build_lang.py
	@rm -rf $(SD)/romfs && mkdir -p $(SD)/romfs
	cp -a romfs/. $(SD)/romfs/
	cp -a $(B)/recovered/romfs/. $(SD)/romfs/
	$(PYTHON) $(TOOL)/build_lang.py --src . --out $(SD)/romfs/loc
	cd romfs/resourcepacks/skins/skinpacks && find . -mindepth 1 -maxdepth 1 -type d -printf '%f\n' | LC_ALL=C sort -f \
	  > "$(CURDIR)/$(SD)/romfs/resourcepacks/skins/skinpacks/pack-index.txt"
	mkdir -p $(SD)/romfs/numc3ds && cp $(OUT)/native.bin $(SD)/romfs/numc3ds/native.bin
	cp $(OBJ)/CombinedAudioOld3DS.bin $(SD)/romfs/sounds/CombinedAudioOld3DS.bin
	@touch $@

# old 3DS sound bank: mono sounds above OLD3DS_SOUND_RATE resampled (needs a host C compiler, ffmpeg with soxr, numpy)
HOSTCC ?= cc
OLD3DS_SOUND_RATE ?= 16000
$(OBJ)/dsp: $(TOOL)/soundbank/dsp.c
	@mkdir -p $(@D)
	$(HOSTCC) -O2 -o $@ $< -lm

$(OBJ)/CombinedAudioOld3DS.bin: romfs/sounds/CombinedAudio.bin $(OBJ)/dsp $(TOOL)/soundbank/resample_bank.py
	$(PYTHON) $(TOOL)/soundbank/resample_bank.py $< $@ $(OBJ)/dsp $(OLD3DS_SOUND_RATE)

# FMOD sample pool for the Old 3DS bank: bank size plus the 22 kHz build's 577 KB headroom, in 64 KB steps
$(GEN)/old3ds_sound.h: $(OBJ)/CombinedAudioOld3DS.bin
	@mkdir -p $(@D)
	@size=$$(stat -c %s $<); pool=$$(( (size + 577068 + 0xFFFF) & ~0xFFFF )); \
	 printf '#pragma once\n#define OLD3DS_FMOD_POOL_BYTES 0x%Xu /* bank %d bytes */\n' $$pool $$size > $@

# ---------------------------------------------------------------------------- targets

all: $(SD)/code.ips $(OBJ)/romfs.stamp
	@echo "SD layout: $(SD) -> sdmc:/luma/titles/$(TITLE_ID)/"

native: $(OUT)/native.bin
ips: $(SD)/code.ips

clean:
	rm -rf $(OBJ) $(GEN) $(OUT)

FORCE:
.PHONY: all native ips clean FORCE
.DEFAULT_GOAL := all

-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)
