# SPDX-License-Identifier: GPL-3.0-or-later
# Cross build with MinGW-w64 (Linux) or MSYS2:
#   make       -> build/x64 (released version)
#   make x86   -> build/x86 (32-bit build, not released)
NAME     = VideoWallScreenSaver
SRC      = src/main.cpp src/config.cpp src/lang.cpp src/vlc.cpp src/image.cpp src/saver.cpp src/dialogs.cpp
CXXFLAGS = -O2 -std=c++17 -municode -DUNICODE -D_UNICODE -Wall -Wno-unknown-pragmas -Wno-cast-function-type
LDFLAGS  = -municode -mwindows -static -static-libgcc -static-libstdc++ -s
LIBS     = -lcomctl32 -lwinhttp -lole32 -lwindowscodecs -lcrypt32 -lshell32 -lshlwapi -lgdi32 -luser32 \
           -ladvapi32 -lmsimg32 -luuid -lversion -lcomdlg32

all: x64

src/catalog.inc: tools/catalog.py
	python3 tools/catalog.py

x64: src/catalog.inc
	mkdir -p build/x64
	x86_64-w64-mingw32-windres -I src src/app.rc -O coff -o build/x64/app.res
	x86_64-w64-mingw32-g++ $(CXXFLAGS) -o build/x64/$(NAME).scr $(SRC) build/x64/app.res $(LDFLAGS) $(LIBS)

x86: src/catalog.inc
	mkdir -p build/x86
	i686-w64-mingw32-windres -I src src/app.rc -O coff -o build/x86/app.res
	i686-w64-mingw32-g++ $(CXXFLAGS) -o build/x86/$(NAME).scr $(SRC) build/x86/app.res $(LDFLAGS) $(LIBS)

clean:
	rm -rf build

.PHONY: all x64 x86 clean
