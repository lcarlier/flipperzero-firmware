#include "host_backend_i.h"

#include <applications.h>
#include <gui/canvas_i.h>
#include <gui/elements.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <time.h>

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

static bool same_region(
    const uint8_t* actual,
    const uint8_t* expected,
    unsigned left,
    unsigned top,
    unsigned right,
    unsigned bottom) {
    for(unsigned y = top; y < bottom; ++y) {
        for(unsigned x = left; x < right; ++x) {
            size_t index = y / 8 * 128 + x;
            uint8_t mask = 1u << (y % 8);
            if((actual[index] & mask) != (expected[index] & mask)) return false;
        }
    }
    return true;
}

typedef enum {
    MenuExpectedPrimary,
    MenuExpectedSettings,
    MenuExpectedUnavailable,
} MenuExpected;

static bool wait_for_menu_text(HostGui* host, MenuExpected type, const char* text) {
    Canvas* canvas = canvas_init();
    canvas_frame_set(canvas, 0, 0, 128, 64);
    canvas_reset(canvas);
    unsigned left, top, right, bottom;
    if(type == MenuExpectedPrimary) {
        canvas_set_font(canvas, FontPrimary);
        canvas_draw_str(canvas, 22, 36, text);
        left = 22;
        top = 25;
        right = 120;
        bottom = 38;
    } else if(type == MenuExpectedSettings) {
        elements_slightly_rounded_box(canvas, 0, 1, 123, 14);
        canvas_set_color(canvas, ColorWhite);
        canvas_set_font(canvas, FontSecondary);
        canvas_draw_str(canvas, 6, 12, text);
        left = 4;
        top = 2;
        right = 110;
        bottom = 14;
    } else {
        canvas_set_font(canvas, FontPrimary);
        elements_multiline_text_aligned(canvas, 64, 12, AlignCenter, AlignCenter, text);
        left = 0;
        top = 4;
        right = 128;
        bottom = 19;
    }
    const uint8_t* expected = canvas_get_buffer(canvas);
    uint8_t actual[1024];
    bool matched = false;
    for(unsigned i = 0; i < 500; ++i) {
        if(host_gui_application_frame_ready(host)) {
            host_gui_copy_frame(host, actual, sizeof(actual));
            if(same_region(actual, expected, left, top, right, bottom)) {
                matched = true;
                break;
            }
        }
        usleep(10000);
    }
    canvas_free(canvas);
    if(!matched) fprintf(stderr, "Menu did not render expected text: %s\n", text);
    return matched;
}

static void press(HostGui* host, HostKey key) {
    host_gui_key(host, key, true, 0);
    host_gui_key(host, key, false, 10);
}

static bool exercise_menu(void) {
    HostGui* host = host_gui_start(HostApplicationMenu);
    const bool has_apps = FLIPPER_EXTERNAL_APPS_COUNT || FLIPPER_APPS_COUNT;
    const char* first = FLIPPER_EXTERNAL_APPS_COUNT ? FLIPPER_EXTERNAL_APPS[0].name :
                        FLIPPER_APPS_COUNT ?          FLIPPER_APPS[0].name :
                                                      "Settings";
    bool ok = wait_for_menu_text(host, MenuExpectedPrimary, first);
    if(ok && has_apps) {
        press(host, HostKeyOk);
        ok = wait_for_menu_text(host, MenuExpectedUnavailable, "Unavailable");
        if(ok) press(host, HostKeyOk);
        if(ok) ok = wait_for_menu_text(host, MenuExpectedPrimary, first);
    }
    if(ok) {
        press(host, HostKeyUp);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, "Apps");
    }
    if(ok) {
        press(host, HostKeyOk);
        ok = wait_for_menu_text(host, MenuExpectedUnavailable, "Unavailable");
    }
    if(ok) {
        press(host, HostKeyOk);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, "Apps");
    }
    if(ok) {
        press(host, HostKeyUp);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, "Settings");
    }
    if(ok && FLIPPER_SETTINGS_APPS_COUNT) {
        press(host, HostKeyOk);
        ok = wait_for_menu_text(host, MenuExpectedSettings, FLIPPER_SETTINGS_APPS[0].name);
        if(ok) {
            press(host, HostKeyOk);
            ok = wait_for_menu_text(host, MenuExpectedUnavailable, "Unavailable");
        }
        if(ok) {
            press(host, HostKeyBack);
            ok = wait_for_menu_text(host, MenuExpectedSettings, FLIPPER_SETTINGS_APPS[0].name);
        }
        if(ok) {
            host_gui_key(host, HostKeyOk, true, 0);
            host_gui_tick(host, 300);
            host_gui_key(host, HostKeyOk, false, 310);
            ok = wait_for_menu_text(host, MenuExpectedUnavailable, "Unavailable");
        }
        if(ok) {
            press(host, HostKeyOk);
            ok = wait_for_menu_text(host, MenuExpectedSettings, FLIPPER_SETTINGS_APPS[0].name);
        }
        if(ok) {
            press(host, HostKeyBack);
            ok = wait_for_menu_text(host, MenuExpectedPrimary, "Settings");
        }
    }
    if(ok) {
        press(host, HostKeyDown);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, "Apps");
    }
    if(ok) {
        press(host, HostKeyDown);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, first);
    }
    if(ok) {
        press(host, HostKeyBack);
        ok = wait_for_exit(host);
    }
    if(host_gui_stop(host) != 0) ok = false;
    if(!ok) fprintf(stderr, "Menu interaction failed\n");
    return ok;
}

static bool exercise_menu_shutdown(void) {
    HostGui* host = host_gui_start(HostApplicationMenu);
    const char* first = FLIPPER_EXTERNAL_APPS_COUNT ? FLIPPER_EXTERNAL_APPS[0].name :
                        FLIPPER_APPS_COUNT ?          FLIPPER_APPS[0].name :
                                                      "Settings";
    bool ok = wait_for_menu_text(host, MenuExpectedPrimary, first);
    if(ok && !FLIPPER_EXTERNAL_APPS_COUNT && !FLIPPER_APPS_COUNT) {
        press(host, HostKeyUp);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, "Apps");
    }
    if(ok) {
        press(host, HostKeyOk);
        ok = wait_for_menu_text(host, MenuExpectedUnavailable, "Unavailable");
    }
    if(ok) host_gui_key(host, HostKeyOk, true, 0);
    if(host_gui_stop(host) != 0) ok = false;
    return ok;
}

static uint64_t milliseconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static bool stop_and_check_child(HostGui* host, bool success) {
    pid_t child = host_gui_child_pid(host);
    uint64_t start = milliseconds();
    int32_t result = host_gui_stop(host);
    bool ok = (result == 0) == success && milliseconds() - start < 3000;
    int status;
    errno = 0;
    ok = waitpid(child, &status, WNOHANG) == -1 && errno == ECHILD && ok;
    if(!ok) fprintf(stderr, "Host child shutdown failed result, deadline or reaping check\n");
    return ok;
}

static bool wait_for_desktop(HostGui* host, uint8_t* frame) {
    for(unsigned i = 0; i < 500; ++i) {
        if(host_gui_desktop_active(host) && host_gui_copy_frame(host, frame, 1024)) return true;
        if(host_gui_application_finished(host)) break;
        usleep(10000);
    }
    fprintf(stderr, "Desktop did not become the active GUI layer\n");
    return false;
}

static bool wait_for_desktop_animation(HostGui* host, uint8_t* previous) {
    uint8_t frame[1024];
    for(unsigned i = 0; i < 500; ++i) {
        if(host_gui_desktop_active(host)) {
            host_gui_copy_frame(host, frame, sizeof(frame));
            if(!same_region(frame, previous, 0, 14, 128, 64)) {
                memcpy(previous, frame, sizeof(frame));
                return true;
            }
        }
        if(host_gui_application_finished(host)) break;
        usleep(10000);
    }
    fprintf(stderr, "Desktop dolphin region did not animate\n");
    return false;
}

static bool exercise_desktop(void) {
    HostGui* host = host_gui_start(HostApplicationDesktop);
    uint8_t initial[1024];
    bool ok = wait_for_desktop(host, initial) && wait_for_desktop_animation(host, initial) &&
              wait_for_desktop_animation(host, initial);
    const char* first = FLIPPER_EXTERNAL_APPS_COUNT ? FLIPPER_EXTERNAL_APPS[0].name :
                        FLIPPER_APPS_COUNT ? FLIPPER_APPS[0].name : "Settings";
    for(unsigned i = 0; i < 2 && ok; ++i) {
        press(host, HostKeyOk);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, first);
        if(ok && (FLIPPER_EXTERNAL_APPS_COUNT || FLIPPER_APPS_COUNT)) {
            press(host, HostKeyOk);
            ok = wait_for_menu_text(host, MenuExpectedUnavailable, "Unavailable");
            if(ok) {
                press(host, HostKeyBack);
                ok = wait_for_menu_text(host, MenuExpectedPrimary, first);
            }
        }
        if(ok) {
            press(host, HostKeyBack);
            ok = wait_for_desktop(host, initial) && !host_gui_application_finished(host);
        }
    }
    if(ok) {
        host_gui_key(host, HostKeyOk, true, 0);
        host_gui_release_keys(host);
    }
    ok = stop_and_check_child(host, true) && ok;
    if(!ok) fprintf(stderr, "Desktop animation, menu navigation or shutdown failed\n");
    return ok;
}

static bool exercise_desktop_menu_shutdown(bool modal) {
    HostGui* host = host_gui_start(HostApplicationDesktop);
    uint8_t frame[1024];
    bool ok = wait_for_desktop(host, frame);
    if(ok) {
        press(host, HostKeyOk);
        const char* first = FLIPPER_EXTERNAL_APPS_COUNT ? FLIPPER_EXTERNAL_APPS[0].name :
                            FLIPPER_APPS_COUNT ? FLIPPER_APPS[0].name : "Settings";
        ok = wait_for_menu_text(host, MenuExpectedPrimary, first);
    }
    if(!modal) {
        if(ok) host_gui_key(host, HostKeyOk, true, 0);
        return stop_and_check_child(host, true) && ok;
    }
    if(ok && !FLIPPER_EXTERNAL_APPS_COUNT && !FLIPPER_APPS_COUNT) {
        press(host, HostKeyUp);
        ok = wait_for_menu_text(host, MenuExpectedPrimary, "Apps");
    }
    if(ok) {
        press(host, HostKeyOk);
        ok = wait_for_menu_text(host, MenuExpectedUnavailable, "Unavailable");
        host_gui_key(host, HostKeyOk, true, 0);
    }
    return stop_and_check_child(host, true) && ok;
}

static bool exercise_child_failure(bool hung) {
    HostGui* host = host_gui_start(HostApplicationDesktop);
    uint8_t frame[1024];
    bool ok = wait_for_desktop(host, frame);
    if(kill(host_gui_child_pid(host), hung ? SIGSTOP : SIGKILL) != 0) {
        perror("Test child signal");
        ok = false;
    }
    if(!hung) {
        for(unsigned i = 0; i < 100 && !host_gui_application_finished(host); ++i) usleep(10000);
        ok = host_gui_application_finished(host) && ok;
    }
    return stop_and_check_child(host, false) && ok;
}

static bool exercise_child_disconnect(void) {
    HostGui* host = host_gui_start(HostApplicationDesktop);
    uint8_t frame[1024];
    bool ok = wait_for_desktop(host, frame);
    if(shutdown(host_gui_child_socket(host), SHUT_RDWR) != 0) {
        perror("Test backend disconnect");
        ok = false;
    }
    return stop_and_check_child(host, false) && ok;
}

int main(void) {
    for(unsigned i = 0; i < 2; ++i) {
        if(!exercise_menu() || !exercise_application(HostApplicationViewDispatcher) ||
           !exercise_application(HostApplicationNumberInput)) {
            return 1;
        }
    }
    if(!exercise_number_values() || !exercise_menu_shutdown()) return 1;
    if(!exercise_desktop() || !exercise_desktop() || !exercise_desktop_menu_shutdown(false) ||
       !exercise_desktop_menu_shutdown(true) ||
       !exercise_child_failure(false) || !exercise_child_failure(true)) return 1;
    if(!exercise_child_disconnect()) return 1;
    HostGui* host = host_gui_start(HostApplicationViewDispatcher);
    host_gui_key(host, HostKeyOk, true, 0);
    return host_gui_stop(host) == 0 ? 0 : 1;
}
