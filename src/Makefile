TARGET=pfred
OBJS=main_psp.o pf.o
CFLAGS=-O3 -G0 -Wall -Wno-misleading-indentation -Wno-unused -Wno-parentheses -Wno-format-truncation -Wno-stringop-truncation -fsingle-precision-constant $(EXTRA)
LIBS=-lpspgu -lpspaudio -lpsppower -lpsprtc -lz -lm
EXTRA_TARGETS=EBOOT.PBP
PSP_EBOOT_TITLE=Powerfox Redemption
PSP_EBOOT_ICON=ICON0.PNG
PSP_EBOOT_PIC1=PIC1.PNG
BUILD_PRX=1
PSP_FW_VERSION=660
PSP_LARGE_MEMORY=1
PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
