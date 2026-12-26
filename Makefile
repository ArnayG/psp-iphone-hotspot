TARGET = HotspotFix
OBJS = main.o
CFLAGS = -O2 -G0 -Wall
LIBS = -lpspwlan -lpsppower -lpspkubridge
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = iPhone Hotspot Fix
BUILD_PRX = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

main.o: hotspot_fix.h install.h plugin/patch.h
hotspot_fix.h: plugin/main.c plugin/patch.h
	$(MAKE) -C plugin
	bin2c plugin/hotspot_fix.prx $@ hotspot_fix
