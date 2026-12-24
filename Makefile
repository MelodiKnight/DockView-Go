# DockView Go: the background module, the app and the overlay.
#
#   make        builds all three
#   make dist   out/dockview-go-<version>.zip for the SD card, and the single files for updates inside the app
#
# Needs devkitPro: switch-dev switch-curl switch-libjson-c switch-sdl2 switch-sdl2_ttf switch-sdl2_image

define about
$(shell sed -n 's/^\#define $(1) *"*\(0x\)*\([0-9A-Za-z.]*[0-9A-Za-z]\)\(ULL\)*"*.*/\2/p' include/config.h | sed 's/ULL$$//')
endef
VERSION := $(strip $(call about,GO_VERSION))
MODULE  := $(strip $(call about,SYSMODULE_TID))
CARD    := out/card
HOME_OF := $(CARD)/atmosphere/contents/$(MODULE)
NOTES   := $(CARD)/config/dockview-go
PARTS   := sysmodule app overlay

.PHONY: all dist $(PARTS)
all: $(PARTS)
$(PARTS):
	$(MAKE) --no-print-directory -C $@

dist: all
	rm -rf out
	install -D -m644 sysmodule/dockview-go.nsp $(HOME_OF)/exefs.nsp
	install -D -m644 sysmodule/toolbox.json $(HOME_OF)/toolbox.json
	install -D -m644 /dev/null $(HOME_OF)/flags/boot2.flag
	install -D -m644 app/dockview-go.nro $(CARD)/switch/dockview-go.nro
	install -D -m644 overlay/dockview-go.ovl $(CARD)/switch/.overlays/dockview-go.ovl
	install -D -m644 LICENSE $(NOTES)/LICENSE.txt
	install -D -m644 THIRD_PARTY_NOTICES.md $(NOTES)/THIRD_PARTY_NOTICES.txt
	install -D -m644 overlay/libs/libtesla/LICENSE $(NOTES)/LICENSE-overlay-GPL.txt
	cd $(CARD) && zip -qr ../dockview-go-$(VERSION).zip .
	cp $(HOME_OF)/exefs.nsp $(CARD)/switch/dockview-go.nro $(CARD)/switch/.overlays/dockview-go.ovl $(NOTES)/LICENSE.txt out/
	cd out && sha256sum -b exefs.nsp dockview-go.nro dockview-go.ovl dockview-go-$(VERSION).zip > SHA256SUMS
