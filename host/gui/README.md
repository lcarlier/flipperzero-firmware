# Host GUI prototype

This prototype runs selected unchanged firmware applications against the
firmware GUI, Canvas, widgets and u8g2, displaying the framebuffer in Dear
ImGui. It uses a partial POSIX implementation of the Furi APIs, not a complete
device emulator.

Install native C/C++ development tools, glibc 2.30 or later, SDL2 2.0.18 or
later, OpenGL and pkg-config. The build uses the `lib/imgui`, `lib/mlib` and
`lib/heatshrink` submodules, which `fbt` initializes automatically. From the
firmware repository root:

```sh
./fbt host_gui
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

`view-dispatcher` is the default application. Use the arrow keys to navigate,
Enter for OK, and Escape or Backspace for Back. Closing the window stops the
application; exiting the application closes the window.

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

Storage, file browsing and other device services are not implemented. Only the
two listed applications are supported. Text entry and animated icons are
covered by widget-level checks rather than an additional full application.
