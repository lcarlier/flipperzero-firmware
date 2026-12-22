#include <furi.h>
#include <string.h>

int main(void) {
    char buffer[64];
    int32_t negative = -5;
    int32_t minimum = INT32_MIN;
    int32_t maximum = INT32_MAX;

    snprintf(buffer, sizeof(buffer), "%ld", negative);
    furi_check(strcmp(buffer, "-5") == 0);
    snprintf(buffer, sizeof(buffer), "Set Number (%ld - %ld)", minimum, maximum);
    furi_check(strcmp(buffer, "Set Number (-2147483648 - 2147483647)") == 0);

    FuriString* string = furi_string_alloc();
    furi_string_printf(string, "%ld", minimum);
    furi_check(strcmp(furi_string_get_cstr(string), "-2147483648") == 0);
    furi_string_printf(string, "%ld", maximum);
    furi_check(strcmp(furi_string_get_cstr(string), "2147483647") == 0);
    furi_string_free(string);
    return 0;
}
