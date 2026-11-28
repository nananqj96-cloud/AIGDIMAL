# KIC 8462852 DX + the pure build (non-destructive edition)
#
#   make            assemble the boot sector, build both exes
#   make boot       boot sector + bootable image only
#   make clean
#
# Cross-compiling from Linux, which is what CI does:
#   CXX=x86_64-w64-mingw32-g++ RC=x86_64-w64-mingw32-windres make
#
# The pure edition is the same show with no disk code in it at all: it is the
# one to hand to anyone who is not sitting at a snapshot.

CXX    ?= x86_64-w64-mingw32-g++
RC     ?= x86_64-w64-mingw32-windres
AS     ?= as
LD     ?= ld
PYTHON ?= python3

CXXFLAGS = -std=c++17 -O2 -mwindows -Wall -Wextra -Wno-unused-parameter \
           -static -static-libgcc -static-libstdc++ -Isrc -I$(BUILD)
LDLIBS   = -lgdi32 -luser32 -lwinmm -lmsimg32 -ladvapi32

BUILD   = build
BOOTIMG = $(BUILD)/kic8462852-boot.img

.PHONY: all boot pure dx clean
all: boot $(BUILD)/KIC8462852DX.exe $(BUILD)/KIC8462852.exe

# ---- boot sector: assembled, then padded into a 64 MiB bootable GPT image
boot: $(BUILD)/mbr_blob.h
$(BUILD)/mbr_blob.h: src/boot/boot.asm src/boot/mkmbr.py
	@mkdir -p $(BUILD)
	$(PYTHON) src/boot/mkmbr.py --inc $(BUILD)/mbr_blob.h --img $(BOOTIMG)
	@cp $(BOOTIMG) $(BUILD)/kic8462852-boot.img.tmp && mv $(BUILD)/kic8462852-boot.img.tmp $(BOOTIMG)

# ---- the destructive edition
dx: $(BUILD)/KIC8462852DX.exe
$(BUILD)/KIC8462852DX.exe: src/main_dx.cpp src/app.h src/mbr.h $(BUILD)/mbr_blob.h
	$(RC) -I src src/kic8462852dx.rc -O coff -o $(BUILD)/dx.res
	$(CXX) $(CXXFLAGS) -Wl,--subsystem,windows src/main_dx.cpp $(BUILD)/dx.res \
	       -o $@ $(LDLIBS)

# ---- the pure edition, byte-for-byte the build that has been shipping
pure: $(BUILD)/KIC8462852.exe
$(BUILD)/KIC8462852.exe: src/kic8462852.cpp
	$(RC) src/kic8462852.rc -O coff -o $(BUILD)/pure.res
	$(CXX) $(CXXFLAGS) -Wl,--subsystem,windows src/kic8462852.cpp $(BUILD)/pure.res \
	       -o $@ -lgdi32 -luser32 -lwinmm -lmsimg32

clean:
	rm -rf $(BUILD)
