#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= .
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# Self-contained Nintendo 3DS Port Makefile (lives in "Port 3DS de NT/")
# Uses relative paths so spaces in the project folder name never break GNU Make.
#---------------------------------------------------------------------------------
TARGET := nt3ds_runtime
APP_TITLE := Nuclear Throne 3DS
APP_DESCRIPTION := Nuclear Throne for Nintendo 3DS
APP_AUTHOR	:=	NessunaFiore
ICON		:=	meta/icon.png
BUILD		:=	build
SOURCES		:=	source source/platform data
DATA		:=
INCLUDES	:=	include data source/platform
GRAPHICS	:=	gfx
ROMFS		:=	romfs
GFXBUILD	:=	$(ROMFS)/gfx
ASSET_MAKEFILE	:=	gfx/nt3ds_area_assets.mk
ASSET_STAMP	:=	gfx/nt3ds_area_assets.stamp
GML_REPO	:=	ref
PYTHON		?=	python
NODE		?=	node
ENEMY_GML	:=	$(wildcard $(GML_REPO)/objects/*/*.gml) $(GML_REPO)/scripts/scrPopEnemies/scrPopEnemies.gml $(GML_REPO)/scripts/scrArea/scrArea.gml
NT3DS_SLICE_HEADERS := include/nt_area_atlases.h include/nt_area_params.h include/nt_levelgen.h

ifeq ($(IN_BUILD),1)
.DEFAULT_GOAL := $(OUTPUT).3dsx
else
.DEFAULT_GOAL := all
endif

ifneq ($(strip $(MAKECMDGOALS)),clean)
ifneq ($(strip $(MAKECMDGOALS)),test)
ifneq ($(IN_BUILD),1)
$(ASSET_MAKEFILE): tools/prepare_area_assets.py
	@$(PYTHON) tools/prepare_area_assets.py
-include $(ASSET_MAKEFILE)
endif
endif
endif

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS := -g -Wall -Wextra -Wformat=2 -Werror=format -Werror=int-conversion \
			-Werror=incompatible-pointer-types -O2 -std=gnu99 -mword-relocations \
			-ffunction-sections -fstack-usage \
			$(ARCH)

CFLAGS	+=	$(INCLUDE) -D__3DS__

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS	:= -lcitro2d -lcitro3d -lctru -lm

LIBDIRS	:= $(CTRULIB)

#---------------------------------------------------------------------------------
ifneq ($(IN_BUILD),1)
#---------------------------------------------------------------------------------

export OUTPUT	:=	../$(TARGET)
export TOPDIR	:=	..

export VPATH	:=	$(foreach dir,$(SOURCES),../$(dir)) \
			$(foreach dir,$(GRAPHICS),../$(dir)) \
			$(foreach dir,$(DATA),../$(dir))

export DEPSDIR	:=	.

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
PICAFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.v.pica)))
SHLISTFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.shlist)))
GFXFILES	:=	$(GENERATED_AREA_GFXFILES) nt3ds_achievements.t3s
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

ifeq ($(GFXBUILD),$(BUILD))
export T3XFILES := $(GFXFILES:.t3s=.t3x)
else
export ROMFS_T3XFILES	:=	$(patsubst %.t3s, $(GFXBUILD)/%.t3x, $(GFXFILES))
export T3XHFILES		:=	$(patsubst %.t3s, $(BUILD)/%.h, $(GFXFILES))
endif

export OFILES_SOURCES	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES)) \
			$(PICAFILES:.v.pica=.shbin.o) $(SHLISTFILES:.shlist=.shbin.o) \
			$(addsuffix .o,$(T3XFILES))

export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES	:=	$(PICAFILES:.v.pica=_shbin.h) $(SHLISTFILES:.shlist=_shbin.h) \
			$(addsuffix .h,$(subst .,_,$(BINFILES))) \
			$(GFXFILES:.t3s=.h)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I../$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I.

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export _3DSXDEPS	:=	$(if $(NO_SMDH),,$(OUTPUT).smdh)

ifeq ($(strip $(ICON)),)
	icons := $(wildcard *.png)
	ifneq (,$(findstring $(TARGET).png,$(icons)))
		export APP_ICON := ../$(TARGET).png
	else
		ifneq (,$(findstring icon.png,$(icons)))
			export APP_ICON := ../icon.png
		endif
	endif
else
	export APP_ICON := ../$(ICON)
endif

ifeq ($(strip $(NO_SMDH)),)
	export _3DSXFLAGS += --smdh=../$(TARGET).smdh
endif

ifneq ($(ROMFS),)
	export _3DSXFLAGS += --romfs=../$(ROMFS)
endif

$(BUILD)/main.o: $(NT3DS_SLICE_HEADERS)
.PHONY: all clean test test-sanitize prepare_assets check_hud_formats

test:
	@sh tools/run_host_tests.sh

test-sanitize: test

all: check_hud_formats prepare_assets $(BUILD) $(GFXBUILD) $(ROMFS_T3XFILES) $(T3XHFILES)
	@$(MAKE) --no-print-directory -C $(BUILD) -f ../Makefile IN_BUILD=1

check_hud_formats:
	@$(NODE) tools/check_hud_formats.js

prepare_assets:
	@test -f $(ASSET_STAMP) || $(PYTHON) tools/prepare_area_assets.py

$(ASSET_STAMP): tools/prepare_area_assets.py tools/generate_enemy_data.js tools/generate_chest_data.js tools/generate_character_data.js tools/enemy_data_overrides.txt $(ENEMY_GML)
	@$(NODE) tools/generate_enemy_data.js
	@$(NODE) tools/generate_chest_data.js
	@$(NODE) tools/generate_character_data.js
	@$(PYTHON) tools/prepare_area_assets.py

$(ROMFS_T3XFILES) $(T3XHFILES): $(ASSET_STAMP)

$(BUILD):
	@mkdir -p $@

ifneq ($(GFXBUILD),$(BUILD))
$(GFXBUILD):
	@mkdir -p $@
endif

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(TARGET).smdh $(TARGET).elf $(TARGET).lst

$(GFXBUILD)/%.t3x	$(BUILD)/%.h	:	gfx/%.t3s
	@echo $(notdir $<)
	@tex3ds -i $< -H $(BUILD)/$*.h -d $(BUILD)/$*.d -o $(GFXBUILD)/$*.t3x

#---------------------------------------------------------------------------------
else

$(OUTPUT).3dsx	:	$(OUTPUT).elf $(_3DSXDEPS)

$(OFILES_SOURCES) : $(HFILES)

$(OUTPUT).elf	:	$(OFILES)

%.bin.o	%_bin.h :	%.bin
	@echo $(notdir $<)
	@$(bin2o)

.PRECIOUS	:	%.t3x %.shbin
%.t3x.o	%_t3x.h :	%.t3x
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

%.shbin.o %_shbin.h : %.shbin
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
