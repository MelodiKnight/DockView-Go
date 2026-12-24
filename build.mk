# How the three parts are built. A part's own Makefile says what it is and then includes this file:
#
#   OUT        the file to make: dockview-go.nsp, .nro or .ovl
#   APP_JSON   for a module: its rights
#   PACKAGES   libraries, by the name pkg-config knows them
#   LIBRARIES  libraries that pkg-config does not know
#   EXTRA      more flags for the compiler
#   ART ROMFS  for the app: icon, and the folder with files inside

ifeq ($(DEVKITPRO),)
$(error Set DEVKITPRO to the folder of devkitPro)
endif

OUTPUT      := dockview-go
APP_TITLE   := DockView Go
APP_AUTHOR  := MelodiKnight
APP_VERSION := $(shell sed -n 's/^.define GO_VERSION "\(.*\)"/\1/p' ../include/config.h)

.DEFAULT_GOAL := $(OUT)
include $(DEVKITPRO)/libnx/switch_rules

MACHINE  := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
FLAGS     = -O2 -g -Wall -ffunction-sections -fdata-sections $(MACHINE) -D__SWITCH__ -Isource -I../include $(EXTRA) \
            -I$(PORTLIBS)/include -I$(LIBNX)/include $(if $(PACKAGES),$$($(PREFIX)pkg-config --cflags $(PACKAGES)))
LINK      = -specs=$(LIBNX)/switch.specs $(MACHINE) -Wl,--gc-sections -L$(PORTLIBS)/lib -L$(LIBNX)/lib

CODE     := $(wildcard source/*.c source/*.cpp)
OBJECTS  := $(CODE:source/%=build/%.o)
LINKER    = $(if $(filter %.cpp,$(CODE)),$(CXX),$(CC))
NROFLAGS  = $(if $(ART),--icon=$(ART)) --nacp=$(OUTPUT).nacp $(if $(ROMFS),--romfsdir=$(ROMFS))

build/%.c.o: source/%.c
	@mkdir -p build
	$(CC) -std=gnu11 $(FLAGS) -MMD -MP -c $< -o $@

build/%.cpp.o: source/%.cpp
	@mkdir -p build
	$(CXX) -std=gnu++20 -fno-exceptions $(FLAGS) -MMD -MP -c $< -o $@

$(OUTPUT).elf: $(OBJECTS)
	$(LINKER) $(LINK) $^ $(if $(PACKAGES),$$($(PREFIX)pkg-config --libs --static $(PACKAGES))) $(LIBRARIES) -lnx -o $@

$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp $(ART) $(if $(ROMFS),$(wildcard $(ROMFS)/*))

$(OUTPUT).ovl: $(OUTPUT).nro
	cp $< $@

-include $(OBJECTS:.o=.d)
