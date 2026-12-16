# Catpaq Win32 - pure Win32 C++17, single statically linked executable.
# Toolchain: MinGW-w64 cross compiler (x86_64-w64-mingw32-g++).

# Plain '=' (not '?=') because make predefines CXX=g++ as a default.
# Command-line overrides (make CXX=...) still take precedence.
CXX      = x86_64-w64-mingw32-g++
WINDRES  = x86_64-w64-mingw32-windres
STRIP    = x86_64-w64-mingw32-strip

CXXFLAGS += -std=c++17 -O2 -Wall -Wextra -D_WIN32_WINNT=0x0603 -DWINVER=0x0603 \
            -DUNICODE -D_UNICODE -Isrc -Ires -MMD -MP
LDFLAGS  += -static -static-libgcc -static-libstdc++ -mwindows
LDLIBS   += -lcomctl32 -lcomdlg32 -lole32 -luuid -lshell32 -lshlwapi \
            -lgdi32 -luser32 -ladvapi32 -luxtheme

BUILD    := build
OBJDIR   := $(BUILD)/obj
TARGET   := $(BUILD)/catpaq.exe
RESOBJ   := $(BUILD)/app.res.o

SRCS     := $(shell find src -name '*.cpp' | sort)
OBJS     := $(patsubst src/%.cpp,$(OBJDIR)/%.o,$(SRCS))
DEPS     := $(OBJS:.o=.d)

.PHONY: all clean res

all: $(TARGET)

$(TARGET): $(OBJS) $(RESOBJ)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJDIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(RESOBJ): res/app.rc res/app.manifest res/resource.h res/catpaq.ico
	@mkdir -p $(BUILD)
	$(WINDRES) -I res -I src res/app.rc -O coff -o $@

res: $(RESOBJ)

clean:
	rm -rf $(BUILD)

-include $(DEPS)
