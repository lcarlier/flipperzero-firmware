#include <input/input.h>

const char* input_get_key_name(InputKey key) {
    static const char* const names[] = {"Up", "Down", "Right", "Left", "OK", "Back"};
    return key < InputKeyMAX ? names[key] : "Unknown";
}

const char* input_get_type_name(InputType type) {
    static const char* const names[] = {"Press", "Release", "Short", "Long", "Repeat"};
    return type < InputTypeMAX ? names[type] : "Unknown";
}
