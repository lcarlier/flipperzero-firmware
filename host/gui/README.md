# Host GUI prototype

This prototype runs the firmware main menu and selected unchanged firmware
applications against the firmware GUI, Canvas, widgets and u8g2, displaying
the framebuffer in Dear ImGui. It uses a partial POSIX implementation of the
Furi APIs, not a complete device emulator.

Install native C/C++ development tools, glibc 2.30 or later, SDL2 2.0.18 or
later, OpenGL and pkg-config. The build uses the `lib/imgui`, `lib/mlib` and
`lib/heatshrink` submodules, which `fbt` initializes automatically. From the
firmware repository root:

```sh
./fbt host_gui
./build/host/gui/flipper_gui
./build/host/gui/flipper_gui --app view-dispatcher
./build/host/gui/flipper_gui --app number-input
```

If using `FBT_NO_SYNC=1`, initialize the required submodules first:

```sh
git submodule update --init lib/imgui lib/mlib lib/heatshrink
FBT_NO_SYNC=1 ./fbt host_gui
```

To use a separate Dear ImGui v1.91.9b checkout instead, set
`IMGUI_DIR=/path/to/imgui` on the build command or in the environment.

The firmware main menu is the default; `--app menu` selects it explicitly.
Use the arrow keys to navigate, Enter for OK, and Escape or Backspace for Back.
Settings opens its submenu. Selecting an app or setting, or long-pressing a
setting to pin it, shows an unavailable message; dismiss it with OK or Back.
Back from the main menu or closing the window exits.

The framebuffer, Canvas, runtime and integration checks do not require Dear
ImGui or a display:

```sh
FBT_NO_SYNC=1 ./fbt host_gui_test
./build/host/gui/framebuffer_test
./build/host/gui/canvas_test
./build/host/gui/runtime_test
./build/host/gui/integration_test
./build/host/gui/format_test
./build/host/gui/input_test
./build/host/gui/text_input_test
./build/host/gui/gui_test
./build/host/gui/view_test
```

For instrumented builds, append `HOST_SANITIZER=address` or
`HOST_SANITIZER=thread` to the build command. ThreadSanitizer reports the
intentional invalid-unlock checks in `runtime_test`; run the other tests
individually when using it.

On 64-bit hosts, the unchanged number-input example and widget assume a 32-bit
`long` in some formatting calls. The host build widens the affected `int32_t`
arguments only in those translation units; format/type checks guard the adapter
against incompatible changes.

Storage, file browsing, app launching and other device services are not
implemented. The menu entries follow the selected firmware build
configuration, but cannot be launched. The desktop/home screen is not
simulated. Only the two listed example applications are supported. Text entry
and animated icons are covered by widget-level checks rather than an additional
full application.
