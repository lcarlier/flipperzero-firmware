#include <furi.h>
#include <gui/gui.h>
#include <gui/modules/dialog_ex.h>
#include <gui/view_dispatcher.h>
#include <loader/loader.h>

struct Loader {
    bool available;
};

static Loader host_loader;

void host_loader_init(void) {
    furi_record_create(RECORD_LOADER, &host_loader);
}

void host_loader_deinit(void) {
    furi_check(furi_record_destroy(RECORD_LOADER));
}

static uint32_t unavailable_previous(void* context) {
    UNUSED(context);
    return VIEW_NONE;
}

static void unavailable_result(DialogExResult result, void* context) {
    if(result == DialogExResultCenter) view_dispatcher_stop(context);
}

static void show_unavailable(const char* name) {
    Gui* gui = furi_record_open(RECORD_GUI);
    ViewDispatcher* dispatcher = view_dispatcher_alloc();
    DialogEx* dialog = dialog_ex_alloc();
    dialog_ex_set_header(dialog, "Unavailable", 64, 12, AlignCenter, AlignCenter);
    dialog_ex_set_text(dialog, name, 64, 33, AlignCenter, AlignCenter);
    dialog_ex_set_center_button_text(dialog, "OK");
    dialog_ex_set_context(dialog, dispatcher);
    dialog_ex_set_result_callback(dialog, unavailable_result);
    View* view = dialog_ex_get_view(dialog);
    view_set_previous_callback(view, unavailable_previous);
    view_dispatcher_add_view(dispatcher, 0, view);
    view_dispatcher_attach_to_gui(dispatcher, gui, ViewDispatcherTypeFullscreen);
    view_dispatcher_switch_to_view(dispatcher, 0);
    view_dispatcher_run(dispatcher);
    view_dispatcher_remove_view(dispatcher, 0);
    view_dispatcher_free(dispatcher);
    dialog_ex_free(dialog);
    furi_record_close(RECORD_GUI);
}

LoaderStatus loader_start_with_gui_error(Loader* loader, const char* name, const char* args) {
    furi_check(loader == &host_loader && name);
    UNUSED(args);
    show_unavailable(name);
    return LoaderStatusErrorUnknownApp;
}

void archive_favorites_handle_setting_pin_unpin(const char* app_name, const char* setting) {
    UNUSED(app_name);
    UNUSED(setting);
    show_unavailable("Favorites");
}
