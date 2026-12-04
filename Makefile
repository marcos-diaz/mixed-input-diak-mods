CXX      := x86_64-w64-mingw32-g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0601 -DUNICODE -D_UNICODE
LDFLAGS  := -static -static-libgcc -static-libstdc++ -Wl,--enable-stdcall-fixup -s -luser32 -ldxguid

COMMON  := src/lib/dllmain.cpp src/lib/hook.cpp src/lib/gamepad.cpp
HEADERS := $(wildcard src/headers/*.h)

GAMES   := $(patsubst src/%.cpp,%,$(wildcard src/*.cpp))
VERSION := $(filter horizon_forbidden_west resident_evil_2,$(GAMES))
DINPUT8 := $(filter-out $(VERSION),$(GAMES))
TARGETS := $(VERSION:%=build/%/version.dll) $(DINPUT8:%=build/%/dinput8.dll)

EXE_dead_space             := Dead Space.exe
EXE_enshrouded             := enshrouded.exe
EXE_horizon_forbidden_west := HorizonForbiddenWest.exe
EXE_resident_evil_2        := re2.exe
EXE_the_witcher_3          := bin\x64_dx12\witcher3.exe

ifeq ($(OS),Windows_NT)
  MKDIR   = if not exist "$(subst /,\,$(1))" mkdir "$(subst /,\,$(1))"
  RMDIR   = if exist "$(subst /,\,$(1))" rmdir /S /Q "$(subst /,\,$(1))"
  VERIFY  = objdump -p $(TARGETS) | findstr /I /C:"DLL Name:" | findstr /I "libgcc libstdc++ winpthread mcfgthread" && exit /b 1 || exit /b 0
  INSTALL = winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT --accept-source-agreements --accept-package-agreements
else
  MKDIR   = mkdir -p "$(1)"
  RMDIR   = rm -rf "$(1)"
  VERIFY  = ! x86_64-w64-mingw32-objdump -p $(TARGETS) | grep -iE 'DLL Name:.*(libgcc|libstdc\+\+|winpthread|mcfgthread)'
  INSTALL = sudo apt-get update && sudo apt-get install -y --no-install-recommends g++-mingw-w64-x86-64-win32 binutils-mingw-w64-x86-64
endif

define INSTALL_TXT
Copy '$(@F)' into your game folder next to '$(EXE_$*)'.
To uninstall, delete '$(@F)'.
endef

.PHONY: all clean install verify $(GAMES)
all: $(TARGETS)

$(GAMES:%=build/%):
	$(call MKDIR,$@)

$(DINPUT8): %: build/%/dinput8.dll
$(VERSION): %: build/%/version.dll

build/%/dinput8.dll: src/%.cpp $(COMMON) src/lib/dinput8.cpp src/lib/dinput8.def $(HEADERS) | build/%
	$(CXX) $(CXXFLAGS) -shared $(COMMON) src/lib/dinput8.cpp $< src/lib/dinput8.def $(LDFLAGS) -o $@
	$(file >$(@D)/install.txt,$(INSTALL_TXT))

build/%/version.dll: src/%.cpp $(COMMON) src/lib/version.cpp src/lib/version.def $(HEADERS) | build/%
	$(CXX) $(CXXFLAGS) -shared $(COMMON) src/lib/version.cpp $< src/lib/version.def $(LDFLAGS) -o $@
	$(file >$(@D)/install.txt,$(INSTALL_TXT))

install:
	$(INSTALL)

verify: $(TARGETS)
	$(VERIFY)

clean:
	$(call RMDIR,build)
