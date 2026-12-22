#include <furi.h>
#include <gui/gui.h>
#include <gui/modules/dialog_ex.h>
#include <gui/view_dispatcher.h>
#include <loader/loader.h>
#include <loader/loader_menu.h>
#include <pthread.h>

struct Loader {
    FuriPubSub* pubsub;
    pthread_mutex_t mutex;
    pthread_t menu_thread;
    bool menu_started;
    bool menu_running;
    bool locked;
};

static Loader host_loader;

void host_loader_init(void) {
    host_loader.pubsub = furi_pubsub_alloc();
    furi_check(pthread_mutex_init(&host_loader.mutex, NULL) == 0);
    furi_record_create(RECORD_LOADER, &host_loader);
}

void host_loader_deinit(void) {
    if(host_loader.menu_started) {
        furi_check(pthread_join(host_loader.menu_thread, NULL) == 0);
    }
    furi_check(furi_record_destroy(RECORD_LOADER));
    furi_pubsub_free(host_loader.pubsub);
    furi_check(pthread_mutex_destroy(&host_loader.mutex) == 0);
    memset(&host_loader, 0, sizeof(host_loader));
}

FuriPubSub* loader_get_pubsub(Loader* loader) {
    furi_check(loader == &host_loader);
    return loader->pubsub;
}

bool loader_is_locked(Loader* loader) {
    furi_check(loader == &host_loader);
    furi_check(pthread_mutex_lock(&loader->mutex) == 0);
    bool locked = loader->locked;
    furi_check(pthread_mutex_unlock(&loader->mutex) == 0);
    return locked;
}

static void* run_menu(void* context) {
    Loader* loader = context;
    LoaderMenu* menu = loader_menu_alloc(NULL, NULL);
    loader_menu_free(menu);
    furi_check(pthread_mutex_lock(&loader->mutex) == 0);
    loader->menu_running = false;
    furi_check(pthread_mutex_unlock(&loader->mutex) == 0);
    return NULL;
}

void loader_show_menu(Loader* loader) {
    furi_check(loader == &host_loader);
    furi_check(pthread_mutex_lock(&loader->mutex) == 0);
    if(!loader->menu_running) {
        if(loader->menu_started) {
            furi_check(pthread_join(loader->menu_thread, NULL) == 0);
        }
        loader->menu_running = true;
        furi_check(pthread_create(&loader->menu_thread, NULL, run_menu, loader) == 0);
        loader->menu_started = true;
    }
    furi_check(pthread_mutex_unlock(&loader->mutex) == 0);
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
    furi_check(pthread_mutex_lock(&loader->mutex) == 0);
    if(loader->locked) {
        furi_check(pthread_mutex_unlock(&loader->mutex) == 0);
        FURI_LOG_W("HostLoader", "Another simulated application is already active");
        return LoaderStatusErrorAppStarted;
    }
    loader->locked = true;
    furi_check(pthread_mutex_unlock(&loader->mutex) == 0);
    LoaderEvent event = {.type = LoaderEventTypeApplicationBeforeLoad};
    furi_pubsub_publish(loader->pubsub, &event);
    show_unavailable(name);
    event.type = LoaderEventTypeApplicationLoadFailed;
    furi_pubsub_publish(loader->pubsub, &event);
    furi_check(pthread_mutex_lock(&loader->mutex) == 0);
    loader->locked = false;
    furi_check(pthread_mutex_unlock(&loader->mutex) == 0);
    event.type = LoaderEventTypeNoMoreAppsInQueue;
    furi_pubsub_publish(loader->pubsub, &event);
    return LoaderStatusErrorUnknownApp;
}

typedef struct {
    Loader* loader;
    char* name;
} DetachedLaunch;

static void* run_detached(void* context) {
    DetachedLaunch* launch = context;
    loader_start_with_gui_error(launch->loader, launch->name, NULL);
    free(launch->name);
    free(launch);
    return NULL;
}

void loader_start_detached_with_gui_error(Loader* loader, const char* name, const char* args) {
    furi_check(loader == &host_loader && name);
    UNUSED(args);
    DetachedLaunch* launch = malloc(sizeof(*launch));
    launch->loader = loader;
    launch->name = strdup(name);
    furi_check(launch->name);
    pthread_t thread;
    furi_check(pthread_create(&thread, NULL, run_detached, launch) == 0);
    furi_check(pthread_detach(thread) == 0);
}

void archive_favorites_handle_setting_pin_unpin(const char* app_name, const char* setting) {
    UNUSED(app_name);
    UNUSED(setting);
    loader_start_with_gui_error(&host_loader, "Favorites", NULL);
}
