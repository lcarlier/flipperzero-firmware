#include <gui/view_i.h>

static void on_update(View* view, void* context) {
    furi_check(view);
    ++*(unsigned*)context;
}

static bool on_custom(uint32_t event, void* context) {
    *(uint32_t*)context = event;
    return true;
}

static void check_model(ViewModelType type) {
    View* view = view_alloc();
    unsigned updates = 0;
    uint32_t event = 0;
    view_allocate_model(view, type, sizeof(uint32_t));
    view_set_update_callback(view, on_update);
    view_set_update_callback_context(view, &updates);
    view_set_context(view, &event);
    view_set_custom_callback(view, on_custom);
    uint32_t* model = view_get_model(view);
    *model = 42;
    view_commit_model(view, false);
    furi_check(updates == 0);
    model = view_get_model(view);
    furi_check(*model == 42);
    view_commit_model(view, true);
    furi_check(updates == 1);
    furi_check(view_custom(view, 17) && event == 17);
    view_free(view);
}

int main(void) {
    check_model(ViewModelTypeLockFree);
    check_model(ViewModelTypeLocking);
    return 0;
}
