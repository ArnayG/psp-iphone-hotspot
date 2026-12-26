TARGET = HotspotFix
OBJS = main.o
CFLAGS = -O2 -G0 -Wall
LIBS = -lpspwlan -lpsppower -lpspkubridge
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = iPhone Hotspot Fix
BUILD_PRX = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
