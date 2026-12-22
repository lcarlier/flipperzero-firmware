# Host GUI prototype

This prototype runs the firmware desktop, main menu and selected unchanged firmware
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
./build/host/gui/flipper_gui --app desktop
./build/host/gui/flipper_gui --app menu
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

The firmware desktop with built-in dolphin animations is the default;
`--app desktop` selects it explicitly. Press OK to open the firmware main menu
and Back from that menu to return to the desktop. `--app menu` runs the menu
on its own.
Use the arrow keys to navigate, Enter for OK, and Escape or Backspace for Back.
Settings opens its submenu. Selecting an app or setting, or long-pressing a
setting to pin it, shows an unavailable message; dismiss it with OK or Back.
Back from the standalone main menu or example applications exits. Closing the
window exits in every mode.

The firmware backend runs in an owned child process created before SDL/OpenGL
initialization. The parent exchanges input, frames and status over a local socket.
Closing the window stops and reaps the child, with bounded forced termination if
it stops responding. Permanent desktop services are discarded together at process
exit; they do not have a simulated firmware teardown API. Backend failures are
reported and cause a nonzero exit status.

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

The integration checks cover desktop animation, OK/menu/Back navigation,
unavailable dialogs, repeated startup/shutdown, held keys, disconnected IPC and
child reaping. They deliberately kill or suspend owned test children; the
corresponding backend failure/timeout diagnostics are expected.

For instrumented builds, append `HOST_SANITIZER=address` or
`HOST_SANITIZER=thread` to the build command. ThreadSanitizer reports the
intentional invalid-unlock checks in `runtime_test`; run the other tests
individually when using it.

On 64-bit hosts, the unchanged number-input example and widget assume a 32-bit
`long` in some formatting calls. The host build widens the affected `int32_t`
arguments only in those translation units; format/type checks guard the adapter
against incompatible changes.

The desktop uses host-only adapters with an absent SD card, healthy battery,
normal boot, unlocked startup and ephemeral settings/service state. Only internal
and blocking dolphin assets are generated; external SD animations, persistent
storage, file browsing and actual app launching are not supported. The menu
entries follow the selected firmware build configuration, but cannot be launched.
`furi_hal_crypto_enclave_verify` is a host-only simulation mock, not cryptographic
verification or an emulated secure enclave; device crypto code is unchanged.
Only the two listed example applications are supported in addition to desktop
and menu. Text entry
and animated icons are covered by widget-level checks rather than an additional
full application.
