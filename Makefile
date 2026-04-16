# ============================================================
#  NovaOS 1.0.0 — Build System
#  Requires: SDL2, SDL2_ttf, gcc (or clang)
# ============================================================

CC      := gcc
TARGET  := novaos
SRCDIR  := src
INCDIR  := include
OBJDIR  := build

SRCS    := $(wildcard $(SRCDIR)/*.c)
OBJS    := $(patsubst $(SRCDIR)/%.c, $(OBJDIR)/%.o, $(SRCS))

# ---- Compiler flags ----------------------------------------
CFLAGS  := -O2 -Wall -Wextra -Wno-unused-parameter \
           -std=c11 -I$(INCDIR) \
           $(shell sdl2-config --cflags)

# ---- Linker flags ------------------------------------------
LDFLAGS := $(shell sdl2-config --libs) -lSDL2_ttf -lm

# ---- Targets -----------------------------------------------
.PHONY: all clean debug run run-windowed run-fullscreen install help

all: $(TARGET)

# ---- Debug build -------------------------------------------
debug: CFLAGS += -g -DNOVA_DEBUG -fsanitize=address
debug: LDFLAGS += -fsanitize=address
debug: $(TARGET)

$(TARGET): $(OBJS)
	@echo "  LD    $@"
	@$(CC) $(OBJS) -o $@ $(LDFLAGS)
	@echo ""
	@echo "  Build complete -> ./$(TARGET)"
	@echo "  Run with:  make run"

$(OBJDIR)/%.o: $(SRCDIR)/%.c
	@mkdir -p $(OBJDIR)
	@echo "  CC    $<"
	@$(CC) $(CFLAGS) -c $< -o $@

# ---- Run targets -------------------------------------------
run: $(TARGET)
	@echo "  RUN   ./$(TARGET) (windowed 1280x800)"
	NOVA_WINDOWED=1 ./$(TARGET)

run-fullscreen: $(TARGET)
	@echo "  RUN   ./$(TARGET) (fullscreen)"
	./$(TARGET)

run-windowed: run

run-cli: $(TARGET)
	@echo "  RUN   ./$(TARGET) --cli"
	./$(TARGET) --cli

# ---- Install -----------------------------------------------
PREFIX  ?= /usr/local
install: $(TARGET)
	install -Dm755 $(TARGET) $(PREFIX)/bin/$(TARGET)
	@echo "  Installed to $(PREFIX)/bin/$(TARGET)"

# ---- Clean -------------------------------------------------
clean:
	@rm -rf $(OBJDIR) $(TARGET)
	@echo "  Cleaned."

# ---- Help --------------------------------------------------
help:
	@echo "NovaOS Build Targets:"
	@echo "  make              - release build"
	@echo "  make debug        - debug build with ASan"
	@echo "  make run          - build + run in 1280x800 window"
	@echo "  make run-fullscreen - build + run fullscreen"
	@echo "  make run-cli      - build + run in CLI mode"
	@echo "  make clean        - remove build artifacts"
	@echo "  make install      - install to PREFIX (default /usr/local)"
	@echo ""
	@echo "Dependencies:"
	@echo "  sudo apt install libsdl2-dev libsdl2-ttf-dev fonts-dejavu"
	@echo "  sudo dnf install SDL2-devel SDL2_ttf-devel dejavu-fonts-all"

# ---- Dependency tracking -----------------------------------
-include $(OBJS:.o=.d)

$(OBJDIR)/%.d: $(SRCDIR)/%.c
	@mkdir -p $(OBJDIR)
	@$(CC) $(CFLAGS) -MM -MT $(OBJDIR)/$*.o $< > $@
