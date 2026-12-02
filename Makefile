# KIC 8462852 DX + the pure build (non-destructive edition)
#
#   make            assemble the boot sector, build both exes
#   make win666     Windows 666 on its own: no disk write, no bugcheck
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

.PHONY: all boot pure dx xp win666 check-win666 clean
all: boot $(BUILD)/KIC8462852DX.exe $(BUILD)/KIC8462852.exe $(BUILD)/xp/KIC8462852DX-xp.exe

# ---- boot sector: assembled, then padded into a 64 MiB bootable GPT image
boot: $(BUILD)/mbr_blob.h
$(BUILD)/mbr_blob.h: src/boot/boot.asm src/boot/mkmbr.py
	@mkdir -p $(BUILD)
	$(PYTHON) src/boot/mkmbr.py --inc $(BUILD)/mbr_blob.h --img $(BOOTIMG)
	@cp $(BOOTIMG) $(BUILD)/kic8462852-boot.img.tmp && mv $(BUILD)/kic8462852-boot.img.tmp $(BOOTIMG)

# ---- the destructive edition
dx: $(BUILD)/KIC8462852DX.exe
$(BUILD)/KIC8462852DX.exe: src/main_dx.cpp src/app.h src/mbr.h $(BUILD)/mbr_blob.h
	$(RC) src/kic8462852dx.rc -O coff -o $(BUILD)/dx.res
	$(CXX) $(CXXFLAGS) -Wl,--subsystem,windows src/main_dx.cpp $(BUILD)/dx.res \
	       -o $@ $(LDLIBS)

# ---- Windows 666 by itself: the show, the warnings, and no disk code at all
win666: $(BUILD)/Windows666.exe
$(BUILD)/Windows666.exe: src/win666_main.cpp src/win666/player.h src/win666.rc src/win666.manifest \
                         src/win666/show.h src/win666/step.h src/win666/sfx.h \
                         src/win666/runner.h src/win666/softrender.h src/win666/warn.h
	@mkdir -p $(BUILD)
	$(RC) src/win666.rc -O coff -o $(BUILD)/win666.res
	$(CXX) $(CXXFLAGS) -Wl,--subsystem,windows src/win666_main.cpp $(BUILD)/win666.res \
	       -o $@ $(LDLIBS)

# a Windows 666 exe must contain the show and must not contain the disk
check-win666: $(BUILD)/Windows666.exe
	python3 tools/check_win666_exe.py $(BUILD)/Windows666.exe

# ---- the pure edition, byte-for-byte the build that has been shipping
pure: $(BUILD)/KIC8462852.exe
$(BUILD)/KIC8462852.exe: src/kic8462852.cpp
	$(RC) src/kic8462852.rc -O coff -o $(BUILD)/pure.res
	$(CXX) $(CXXFLAGS) -Wl,--subsystem,windows src/kic8462852.cpp $(BUILD)/pure.res \
	       -o $@ -lgdi32 -luser32 -lwinmm -lmsimg32

# ---- Windows XP / 2000 edition: 32-bit image, subsystem 5.01
# needs the i686 toolchain (g++-mingw-w64-i686 on debian), not x86_64 -m32
XP_CXX ?= i686-w64-mingw32-g++
XP_RC  ?= i686-w64-mingw32-windres
XP_LIBS = -lgdi32 -luser32 -lwinmm -lmsimg32 -ladvapi32
xp: $(BUILD)/xp/KIC8462852DX-xp.exe
$(BUILD)/xp/KIC8462852DX-xp.exe: src/xp/main_xp.cpp src/xp/launch_xp.h $(BUILD)/xp/mbr_blob.h
	@mkdir -p $(BUILD)/xp
	$(PYTHON) tools/bundle_xp.py --check
	$(XP_RC) src/kic8462852dx_xp.rc -O coff -o $(BUILD)/xp/dx_xp.res
	$(XP_CXX) $(CXXFLAGS) -Isrc/xp/deps -Isrc/xp -I$(BUILD)/xp \
	       -Wl,--subsystem,windows \
	       -Wl,--major-subsystem-version,5 -Wl,--minor-subsystem-version,1 \
	       src/xp/main_xp.cpp $(BUILD)/xp/dx_xp.res \
	       -o $@ $(XP_LIBS)
	$(PYTHON) tools/set_subsystem.py $@ 5 1

$(BUILD)/xp/mbr_blob.h: src/xp/xpboot.asm src/boot/mkmbr.py
	@mkdir -p $(BUILD)/xp
	$(PYTHON) src/boot/mkmbr.py --asm src/xp/xpboot.asm \
	       --inc $(BUILD)/xp/mbr_blob.h --img $(BUILD)/kic8462852-boot-xp.img \
	       --bin $(BUILD)/boot-xp.bin

clean:
	rm -rf $(BUILD)
