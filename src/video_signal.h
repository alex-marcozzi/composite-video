// video_signal.h
#ifndef VIDEO_SIGNAL_H
#define VIDEO_SIGNAL_H

#include <stdint.h>
#include <stdbool.h>

constexpr int DAC_BASE_PIN = 0;
constexpr int DAC_PIN_COUNT = 5;

constexpr int SYNC_LEVEL  = 0;
constexpr int PORCH_LEVEL = 10;
constexpr int BLACK_LEVEL = 11;
constexpr int WHITE_LEVEL = 31;

constexpr int TOTAL_SAMPLES = 402;
constexpr int HSYNC_SAMPLES = 32;
constexpr int BACK_PORCH_SAMPLES = 40;
constexpr int IMAGE_DATA_SAMPLES = 300;
constexpr int VARIABLE_DATA_SAMPLES = 300;
constexpr int FRONT_PORCH_SAMPLES = 30;

constexpr int TOTAL_LINES = 262;
constexpr int VISIBLE_SCANLINES_PER_FRAME = 240;
constexpr int VSYNC_LINES = 3;
constexpr int TOP_BLANK_LINES = 19;

void set_pins(int value, bool* pin_statuses, int n_pins);

int dac_val_from_brightness(int brightness);
int get_1d_idx(int x, int y, int width);

void map_bmp_to_frame(
    const uint8_t* bmp,
    int bmp_w,
    int bmp_h,
    uint8_t* cv_frame,
    int cv_frame_w,
    int cv_frame_h
);

void fill_scanline(
    uint8_t* scanline_buffer,
    const uint8_t* variable_data_buffer
);

void fill_img_data_scanline(
    uint8_t* scanline_buffer,
    const uint8_t* cv_frame,
    int cv_frame_w,
    int y
);

void fill_vsync_scanline(uint8_t* scanline_buffer);
void fill_top_blank_scanline(uint8_t* scanline_buffer);

void fill_frame(
    uint8_t* frame_buffer,
    const uint8_t* cv_frame,
    int cv_frame_w,
    int cv_frame_h
);


#endif VIDEO_SIGNAL_H