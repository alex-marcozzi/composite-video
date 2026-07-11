#include "composite_video.h"

#include <stdio.h>
#define DAC_BASE_PIN 0
#define DAC_PIN_COUNT 5


#define SYNC_LEVEL   0
#define PORCH_LEVEL  10
#define BLACK_LEVEL  11
#define WHITE_LEVEL  31


#define TOTAL_SAMPLES 402
#define HSYNC_SAMPLES        32
#define BACK_PORCH_SAMPLES  40
#define IMAGE_DATA_SAMPLES      300
#define VARIABLE_DATA_SAMPLES      300
#define FRONT_PORCH_SAMPLES 30

#define TOTAL_LINES        262
#define VISIBLE_SCANLINES_PER_FRAME 240
#define VSYNC_LINES        3
#define TOP_BLANK_LINES    19



void set_pins(int value, bool* pin_statuses, int n_pins) {
    for (int i = 0; i < n_pins; i++) {
        pin_statuses[i] = value & 1;  // true if lowest bit is 1
        value = value >> 1;   // shift bits of our value right
    }
}

// brightness 0-255
// dac val 11-31
int dac_val_from_brightness(int brightness) {
    // first map 0 to 20 then add 11
    return ((20 / 255) * brightness) + 11; 
}

int get_1d_idx(int x, int y, int w) {
    return y * w + x;
}

void map_bmp_to_frame(uint8_t* bmp, int bmp_w, int bmp_h, uint8_t* cv_frame, int cv_frame_w, int cv_frame_h) {
    for (int y = 0; y < cv_frame_h; y++) {
        for (int x = 0; x < cv_frame_w; x++) {
            int bmp_y = ((float) y / (float) cv_frame_h) * bmp_h;
            int bmp_x = ((float) x / (float) cv_frame_w) * bmp_w;

            int cv_idx = get_1d_idx(x, y, cv_frame_w);
            int bmp_idx = get_1d_idx(bmp_x, bmp_y, bmp_w);

            cv_frame[cv_idx] = dac_val_from_brightness(bmp[bmp_idx]);
        }
    }
}

void fill_scanline(uint8_t* scanline_buffer, uint8_t* variable_data_buffer) {
    int start_i = 0;

    // sync samples
    for (int i = 0; i < HSYNC_SAMPLES; i++) {
        scanline_buffer[start_i + i] = SYNC_LEVEL;
    }

    start_i += HSYNC_SAMPLES;

    // back porch samples
    for (int i = 0; i < BACK_PORCH_SAMPLES; i++) {
        scanline_buffer[start_i + i] = PORCH_LEVEL;
    }

    start_i += BACK_PORCH_SAMPLES;

    // variable data samples
    for (int i = 0; i < VARIABLE_DATA_SAMPLES; i++) {
        scanline_buffer[start_i + i] = variable_data_buffer[i];
    }

    start_i += VARIABLE_DATA_SAMPLES;

    // front porch samples
    for (int i = 0; i < FRONT_PORCH_SAMPLES; i++) {
        scanline_buffer[start_i + i] = PORCH_LEVEL;
    }
}

void fill_img_data_scanline(uint8_t* scanline_buffer, uint8_t *cv_frame, int cv_frame_w, int y) {
    uint8_t image_data_buffer[IMAGE_DATA_SAMPLES] = {0};
    
    for (int i = 0; i < IMAGE_DATA_SAMPLES; i++) {
        image_data_buffer[i] = cv_frame[get_1d_idx(i, y, cv_frame_w)];
    }

    fill_scanline(scanline_buffer, image_data_buffer);
}

void fill_vsync_scanline(uint8_t* scanline_buffer) {
    uint8_t vsync_data_buffer[TOTAL_SAMPLES] = {SYNC_LEVEL};
    fill_scanline(scanline_buffer, vsync_data_buffer);
}

void fill_top_blank_scanline(uint8_t* scanline_buffer) {
    uint8_t top_blank_data_buffer[TOTAL_SAMPLES] = {PORCH_LEVEL};
    fill_scanline(scanline_buffer, top_blank_data_buffer);
}

// fills frame_buffer as a 2d array of scanlines
// lines 0–2      vertical sync
// lines 3–21     top blanking
// lines 22–261   visible image
void fill_frame(uint8_t* frame_buffer, uint8_t* cv_frame, int cv_frame_w) {
    int start_i = 0;
    int idx = 0;

    // vsync scanlines
    for (int i = 0; i < VSYNC_LINES; i++) {
        idx = get_1d_idx(0, start_i + i, TOTAL_SAMPLES);
        fill_vsync_scanline(&frame_buffer[idx]);
    }

    start_i += VSYNC_LINES;

    // top blank scanlines
    for (int i = 0; i < TOP_BLANK_LINES; i++) {
        idx = get_1d_idx(0, start_i + i, TOTAL_SAMPLES);
        fill_top_blank_scanline(&frame_buffer[idx]);
    }

    start_i += TOP_BLANK_LINES;

    // visible image data scanlines
    for (int i = 0; i < VISIBLE_SCANLINES_PER_FRAME; i++) {
        idx = get_1d_idx(0, start_i + i, TOTAL_SAMPLES);
        fill_img_data_scanline(&frame_buffer[idx], cv_frame, TOTAL_SAMPLES, i);
    }
}
