# NovaOS — Desktop Environment

A lightweight, modular desktop environment written in C using SDL2.
Designed for team integration — other OS components can use `nova_api.h`
to interact with the GUI/CLI without knowing SDL2 internals.

## Quick Start

```bash
# Install dependencies (Debian/Ubuntu)
sudo apt install libsdl2-dev libsdl2-ttf-dev fonts-dejavu

# Install dependencies (Fedora/RHEL)
sudo dnf install SDL2-devel SDL2_ttf-devel dejavu-fonts-all

# Build
make

# Run (windowed)
make run

# Run (fullscreen)
make run-fullscreen

# Run (CLI mode — no GUI, stdin/stdout terminal)
make run-cli
```

## Architecture

```
include/
  nova_api.h         — Public API for other teams (no SDL2 types)
  theme.h            — Colour palette and sizing constants
  renderer.h         — Drawing primitives (rect, text, circle, etc.)
  window_manager.h   — Window chrome, z-order, drag/resize
  terminal.h         — Terminal emulator + VFS + CLI mode
  desktop.h          — Taskbar, launcher, icons, notifications

src/
  main.c             — Entry point, NovaContext lifecycle, app stubs
  renderer.c         — Renderer implementation
  window_manager.c   — Window manager implementation
  terminal.c         — Terminal + VFS + command interpreter + CLI
  desktop.c          — Desktop environment (taskbar, launcher, etc.)
```

## Integration API

Other teams include only `nova_api.h`. No SDL2 headers required.

```c
#include "nova_api.h"

// Called when the user launches your app from the desktop
void my_app_launch(void *data) {
    printf("My app was launched!\n");
}

int main(void) {
    NovaContext *ctx = nova_init(NOVA_MODE_GUI);
    if (!ctx) return 1;

    // Register your app into the launcher and desktop
    nova_register_app(ctx, "MyApp", "M", my_app_launch, NULL);

    // Post a notification
    nova_notify(ctx, "Hello", "MyApp is ready");

    nova_run(ctx);
    nova_shutdown(ctx);
    return 0;
}
```

### API Functions

| Function | Description |
|---|---|
| `nova_init(mode)` | Initialise (GUI or CLI mode) |
| `nova_run(ctx)` | Run main loop |
| `nova_shutdown(ctx)` | Clean shutdown |
| `nova_register_app(ctx, name, icon, cb, data)` | Add app to launcher |
| `nova_notify(ctx, title, body)` | Post desktop notification |
| `nova_error_string(err)` | Human-readable error message |

### Error Codes

| Code | Meaning |
|---|---|
| `NOVA_OK` | Success |
| `NOVA_ERR_INIT` | SDL init failure |
| `NOVA_ERR_WINDOW` | Window creation failure |
| `NOVA_ERR_RENDERER` | Renderer creation failure |
| `NOVA_ERR_FONT` | No fonts found |
| `NOVA_ERR_ALLOC` | Memory allocation failure |

## CLI Mode

Run the terminal emulator in headless mode (no SDL2 needed at runtime):

```bash
./novaos --cli
```

This starts an interactive shell with the full VFS and command set.
Useful for other teams to test filesystem/process integration without the GUI.

### Built-in Commands

`ls`, `cd`, `pwd`, `cat`, `mkdir`, `touch`, `rm`, `echo`,
`clear`, `date`, `uname`, `whoami`, `hostname`, `ps`,
`history`, `neofetch`, `help`, `exit`

## Command Line Options

```
./novaos              Run GUI desktop (fullscreen)
./novaos --cli        Run headless CLI terminal
./novaos --help       Show usage info
./novaos --version    Show version
```

## Environment Variables

| Variable | Effect |
|---|---|
| `NOVA_WINDOWED=1` | Run GUI in 1280×800 window |

## Build Targets

```
make                  Release build
make debug            Debug build with AddressSanitizer
make run              Build + run in windowed mode
make run-fullscreen   Build + run in fullscreen
make run-cli          Build + run in CLI mode
make clean            Remove build artifacts
make install          Install to /usr/local/bin
make help             Show all targets
```

## Dependencies

- **SDL2** — windowing, rendering, input
- **SDL2_ttf** — font rendering
- **GCC** (or Clang) with C11 support

## Project Structure

The codebase is designed for modularity:

- **Renderer** is a thin wrapper over SDL2 drawing — swap it for framebuffer access when porting to bare metal
- **Window Manager** uses callback-based window content — add new apps by providing `draw`/`event`/`close` callbacks
- **Terminal** has its own VFS and command interpreter — extend with new commands by adding entries to `term_dispatch()`
- **Desktop** manages all UI chrome (taskbar, launcher, notifications) — extend by calling `nova_desktop_add_icon()` or `nova_launcher_add_app()`

## License

NovaOS Project
