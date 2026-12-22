#include "host_backend.h"

#include <gui/canvas_i.h>
#include <gui/elements.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static bool wait_for_frame(HostGui* host, uint8_t* frame, const uint8_t* previous) {
    for(unsigned i = 0; i < 500; ++i) {
        if(host_gui_application_frame_ready(host)) {
            uint64_t count = host_gui_copy_frame(host, frame, 1024);
            if(count && (!previous || memcmp(frame, previous, 1024) != 0)) return true;
        }
        usleep(10000);
    }
    return false;
}

static bool wait_for_exit(HostGui* host) {
    for(unsigned i = 0; i < 500; ++i) {
        if(host_gui_application_finished(host)) return true;
        usleep(10000);
    }
    return false;
}

static bool press_and_wait(HostGui* host, HostKey key, uint8_t* frame) {
    uint8_t previous[1024];
    memcpy(previous, frame, sizeof(previous));
    host_gui_key(host, key, true, 0);
    host_gui_key(host, key, false, 10);
    return wait_for_frame(host, frame, previous);
}

static bool matches_text(
    const uint8_t* frame,
    const char* text,
    bool centered,
    unsigned top,
    unsigned bottom) {
    Canvas* canvas = canvas_init();
    canvas_frame_set(canvas, 0, 0, 128, 64);
    canvas_reset(canvas);
    if(centered) {
        elements_multiline_text_aligned(canvas, 64, 29, AlignCenter, AlignCenter, text);
    } else {
        canvas_draw_str(canvas, 8, 25, text);
    }
    const uint8_t* expected = canvas_get_buffer(canvas);
    bool match = true;
    for(unsigned y = top; y < bottom && match; ++y) {
        for(unsigned x = 8; x < 110; ++x) {
            size_t index = y / 8 * 128 + x;
            uint8_t mask = 1u << (y % 8);
            if((frame[index] & mask) != (expected[index] & mask)) {
                match = false;
                break;
            }
        }
    }
    canvas_free(canvas);
    return match;
}

static bool exercise_number_values(void) {
    HostGui* host = host_gui_start(HostApplicationNumberInput);
    uint8_t frame[1024] = {0};
    bool ok = wait_for_frame(host, frame, NULL) &&
              press_and_wait(host, HostKeyLeft, frame) &&
              matches_text(frame, "-2147483648", false, 17, 27) &&
              press_and_wait(host, HostKeyBack, frame) &&
              press_and_wait(host, HostKeyRight, frame) &&
              matches_text(frame, "2147483647", false, 17, 27) &&
              press_and_wait(host, HostKeyBack, frame) &&
              press_and_wait(host, HostKeyOk, frame) &&
              press_and_wait(host, HostKeyDown, frame) &&
              press_and_wait(host, HostKeyLeft, frame) &&
              press_and_wait(host, HostKeyLeft, frame) &&
              press_and_wait(host, HostKeyOk, frame) &&
              matches_text(frame, "-5", false, 17, 27) &&
              press_and_wait(host, HostKeyRight, frame) &&
              press_and_wait(host, HostKeyOk, frame) &&
              matches_text(frame, "-5", true, 20, 38);
    if(host_gui_stop(host) != 0) ok = false;
    if(!ok) fprintf(stderr, "Number input did not render the expected signed values\n");
    return ok;
}

static bool exercise_application(HostApplication application) {
    HostGui* host = host_gui_start(application);
    uint8_t initial[1024] = {0};
    uint8_t changed[1024] = {0};
    bool ok = wait_for_frame(host, initial, NULL);
    memcpy(changed, initial, sizeof(changed));
    if(ok) ok = press_and_wait(host, HostKeyOk, changed);
    if(ok) ok = press_and_wait(host, HostKeyDown, changed);
    if(ok && application == HostApplicationViewDispatcher) {
        ok = press_and_wait(host, HostKeyOk, changed) &&
             memcmp(changed, initial, sizeof(changed)) == 0;
    } else if(ok) {
        ok = press_and_wait(host, HostKeyBack, changed) &&
             memcmp(changed, initial, sizeof(changed)) == 0;
    }
    if(ok) {
        host_gui_key(host, HostKeyBack, true, 0);
        host_gui_key(host, HostKeyBack, false, 10);
        ok = wait_for_exit(host);
    }
    if(host_gui_stop(host) != 0) ok = false;
    if(!ok) fprintf(stderr, "Application %d failed interaction or exit\n", application);
    return ok;
}

int main(void) {
    for(unsigned i = 0; i < 2; ++i) {
        if(!exercise_application(HostApplicationViewDispatcher) ||
           !exercise_application(HostApplicationNumberInput)) {
            return 1;
        }
    }
    if(!exercise_number_values()) return 1;
    HostGui* host = host_gui_start(HostApplicationViewDispatcher);
    host_gui_key(host, HostKeyOk, true, 0);
    return host_gui_stop(host) == 0 ? 0 : 1;
}
