#---------------------------------------------------------------------------------
# PKSM-inspired save manager. Requires devkitPro: pacman -S 3ds-dev
#   make            -> PKSM.3dsx (+ .smdh)
#   make cia        -> PKSM.cia  (needs makerom and bannertool on PATH)
#   make deploy SD=E:  -> copy the .3dsx to an SD card
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "DEVKITARM is not set. Install devkitPro (3ds-dev) and open its MSYS2 shell.")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

TARGET      := PKSM
BUILD       := build
SOURCES     := source source/core source/platform source/ui source/app source/app/screens
INCLUDES    := include
ROMFS       := romfs
RESOURCES   := resources

APP_TITLE       := PKSM Lite
APP_DESCRIPTION := Pokemon save manager and editor
APP_AUTHOR      := Homebrew
ICON            := $(RESOURCES)/icon.png

BANNERTOOL ?= bannertool
MAKEROM    ?= makerom

ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS  := -g -Wall -Wextra -O2 -mword-relocations -ffunction-sections $(ARCH)
CFLAGS  += $(INCLUDE) -D__3DS__
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++17
ASFLAGS := -g $(ARCH)
LDFLAGS  = -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS    := -lcitro2d -lcitro3d -lctru -lm
LIBDIRS := $(CTRULIB)

ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------
export OUTPUT := $(CURDIR)/$(TARGET)
export TOPDIR := $(CURDIR)
export VPATH  := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)

CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))

export LD := $(CXX)
export OFILES_SOURCES := $(CPPFILES:.cpp=.o)
export OFILES := $(OFILES_SOURCES)
export INCLUDE := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                  $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export APP_ICON := $(TOPDIR)/$(ICON)
export _3DSXFLAGS += --smdh=$(CURDIR)/$(TARGET).smdh --romfs=$(CURDIR)/$(ROMFS)

.PHONY: all clean cia deploy test

all: $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

$(BUILD):
	@mkdir -p $@

cia: all
	$(BANNERTOOL) makebanner -i $(RESOURCES)/banner.png -a $(RESOURCES)/audio.wav -o $(BUILD)/banner.bnr
	$(BANNERTOOL) makesmdh -s "$(APP_TITLE)" -l "$(APP_DESCRIPTION)" -p "$(APP_AUTHOR)" -i $(ICON) -o $(BUILD)/icon.icn
	$(MAKEROM) -f cia -o $(TARGET).cia -target t -exefslogo -elf $(TARGET).elf \
		-rsf $(RESOURCES)/app.rsf -icon $(BUILD)/icon.icn -banner $(BUILD)/banner.bnr \
		-DAPP_ROMFS=$(ROMFS)

deploy: all
	@test -n "$(SD)" || (echo "Usage: make deploy SD=/e" && exit 1)
	mkdir -p $(SD)/3ds/PKSM
	cp $(TARGET).3dsx $(SD)/3ds/PKSM/PKSM.3dsx

test:
	@$(MAKE) -C tests run

clean:
	@rm -rf $(BUILD) $(TARGET).3dsx $(TARGET).smdh $(TARGET).elf $(TARGET).cia

else
#---------------------------------------------------------------------------------
DEPENDS := $(OFILES:.o=.d)

.PHONY: all
all: $(OUTPUT).3dsx

$(OUTPUT).3dsx: $(OUTPUT).elf $(OUTPUT).smdh
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)
endif
