TARGET = hotspot_fix
OBJS = main.o
CFLAGS = -O2 -G0 -Wall -Wextra -fno-pic
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
PSP_FW_VERSION = 661
LIBS = -lpsploadcore_kernel_660
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
