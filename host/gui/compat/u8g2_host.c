#include <u8g2_glue.h>

static const u8x8_display_info_t display_info = {
    .tile_width = 16,
    .tile_height = 8,
    .pixel_width = 128,
    .pixel_height = 64,
};

static uint8_t host_display(u8x8_t* u8x8, uint8_t msg, uint8_t arg, void* data) {
    (void)arg;
    (void)data;
    if(msg == U8X8_MSG_DISPLAY_SETUP_MEMORY) {
        u8x8_d_helper_display_setup_memory(u8x8, &display_info);
    }
    return 1;
}

uint8_t u8g2_gpio_and_delay_stm32(u8x8_t* u8x8, uint8_t msg, uint8_t arg, void* data) {
    (void)u8x8;
    (void)msg;
    (void)arg;
    (void)data;
    return 1;
}

uint8_t u8x8_hw_spi_stm32(u8x8_t* u8x8, uint8_t msg, uint8_t arg, void* data) {
    return u8g2_gpio_and_delay_stm32(u8x8, msg, arg, data);
}

void u8g2_Setup_st756x_flipper(
    u8g2_t* u8g2,
    const u8g2_cb_t* rotation,
    u8x8_msg_cb byte_cb,
    u8x8_msg_cb gpio_cb) {
    uint8_t tile_height;
    u8g2_SetupDisplay(u8g2, host_display, u8x8_cad_empty, byte_cb, gpio_cb);
    uint8_t* buffer = u8g2_m_16_8_f(&tile_height);
    u8g2_SetupBuffer(u8g2, buffer, tile_height, u8g2_ll_hvline_vertical_top_lsb, rotation);
}
