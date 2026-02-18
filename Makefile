# LuxotSurvivors - PSP Vampire Survivors
# pspdev traditional Makefile
#
# HOW TO BUILD (in WSL/Linux with pspdev installed):
#
#   make
#
# pspdev installs to /usr/local/pspdev by default, or $PSPDEV if set.
# The build system is included from $(PSPSDK)/lib/build.mak which handles
# cross-compilation, linking, and EBOOT.PBP generation automatically.
#
# If 'make' fails with "No such file or directory" for build.mak, run:
#   export PSPDEV=/usr/local/pspdev   (or wherever pspdev is installed)
#   export PATH=$PATH:$PSPDEV/bin
#   make

TARGET = luxotsurvivors

OBJS = src/main.o       \
       src/player.o     \
       src/enemy.o      \
       src/weapon.o     \
       src/projectile.o \
       src/xp.o         \
       src/render.o     \
       src/input.o      \
       src/utils.o

# Compiler flags
# -O2         : Optimize for speed
# -G0         : No global pointer optimization (required for PSP)
# -Wall       : Enable all warnings
# -Isrc       : Include src/ for headers
CFLAGS   = -O2 -G0 -Wall -Isrc
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS  = $(CFLAGS)

# PSP libraries
LIBS = -lpspgu -lpspge -lpspdisplay -lpspctrl -lpsprtc \
       -lpspkernel -lpspuser -lm

# Build as PRX (Position-independent Relocatable eXecutable)
# Required for proper EBOOT.PBP generation on real PSP
BUILD_PRX = 1

# Firmware version (6.60 = 0x06060010)
# Required for linking against user-mode stubs on custom firmware
PSP_FW_VERSION = 660

# build.mak will produce $(TARGET).prx; EXTRA_TARGETS converts it to EBOOT.PBP
EXTRA_TARGETS = EBOOT.PBP

# EBOOT.PBP metadata shown in PSP XMB menu
PSP_EBOOT_TITLE = LuxotSurvivors
PSP_EBOOT_ICON  = NULL
PSP_EBOOT_PIC1  = NULL

# Locate PSPSDK via psp-config helper tool
# psp-config is installed by pspdev and knows where the SDK lives
PSPSDK = $(shell psp-config --pspsdk-path 2>/dev/null)

ifeq ($(PSPSDK),)
  $(error psp-config not found. Make sure pspdev is installed and in PATH. \
    Try: export PATH=$$PATH:/usr/local/pspdev/bin)
endif

# Include pspdev build system — this defines all the cross-compilation rules,
# the 'all' target that produces EBOOT.PBP, and the 'clean' target.
include $(PSPSDK)/lib/build.mak
