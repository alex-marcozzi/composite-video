#ifndef VIDEO_SIGNAL_H
#define VIDEO_SIGNAL_H

#include <stdbool.h>
#include <stdint.h>


/*
CURRENT: 262 total lines
NEW:
    - 525 total lines per frame (262.5 lines/field * 2 fields/frame)
    - 525 half-lines per field

    - Each field:
        - pre_equalizing pulses
        - vsync pulses
        - post_equalizing pulses
        - vertical blanking
        - even / odd lines (240 of them)


    append 6 equalizing half-lines
    append 6 broad-sync half-lines
    append 6 equalizing half-lines

    append ordinary blanking equivalent to 27 half-lines
        - mostly full 402-sample blank lines
        - one 201-sample half-line boundary piece

    append 240 full image lines

    To form each equalizing halfline:
        (2.3 / 31.78) * 201 = ~14.5 = ~15 samples at sync level
        201 - 15 = 186 samples at blanking level
    To form each vertical-sync / broad-sync halfline:
        (27.1 / 31.78) * 201 = ~171.4 = ~171 samples at sync level
        201 - 171 = 30 samples at blanking level
    Then, we have 525 - 480 - 6 - 6 - 6 = 27 half-lines leftover.
    This is 13.5 full lines
    To form each of these full lines:
        32 HSYNC samples (~5.06 microseconds)
        402 - 32 = 370 blanking level samples (~58.5 microseconds)
    
    Then, the extra leftover half-line (the extra 0.5)
        32 HSYNC samples (~5.06 microseconds)
        201 - 32 = 169 blanking level samples
        THIS PART DEPENDS ON FIELD 1 OR FIELD 2, SEE BELOW

FIELD 1 ORDERING:
    6 equalizing half-lines
    6 broad-sync half-lines
    6 equalizing half-lines

    normal blank full lines
    240 image full lines

    HALF BLANK LINE A:
        HSYNC + blank
        (first half of a normal line)


FIELD 2 ORDERING:
    6 equalizing half-lines
    6 broad-sync half-lines
    6 equalizing half-lines

    HALF BLANK LINE B:
        blank only (201 samples at blanking level)
        (second half of a normal line)

    normal blank full lines
    240 image full lines

*/

#define DAC_BASE_PIN 0
#define DAC_PIN_COUNT 5


// DAC CONSTANTS
#define SYNC_LEVEL   0
#define PORCH_LEVEL  10
#define BLACK_LEVEL  11
#define WHITE_LEVEL  31


// SCANLINE CONSTANTS
#define TOTAL_SAMPLES 402
#define V2_SAMPLES_PER_LINE 402
#define V2_SAMPLES_PER_HALF_LINE (V2_SAMPLES_PER_LINE / 2)
#define HSYNC_SAMPLES        32
#define BACK_PORCH_SAMPLES  40
#define IMAGE_DATA_SAMPLES      300
#define VARIABLE_DATA_SAMPLES      300
#define FRONT_PORCH_SAMPLES 30

#define VSYNC_LOW_SAMPLES 372

// V2 FRAME CONSTANTS
#define V2_LINES_PER_FRAME 525
#define V2_HALF_LINES_PER_FIELD 525
#define V2_VISIBLE_LINES_PER_FIELD 240
#define V2_VISIBLE_LINES_PER_FRAME \
    (V2_VISIBLE_LINES_PER_FIELD * 2)
#define V2_VISIBLE_HALF_LINES_PER_FIELD \
    (V2_VISIBLE_LINES_PER_FIELD * 2)
#define V2_PRE_EQ_PULSE_HALF_LINES_PER_FIELD 6
#define V2_VSYNC_HALF_LINES_PER_FIELD 6
#define V2_POST_EQ_PULSE_HALF_LINES_PER_FIELD 6
#define V2_VBLANK_FULL_LINES_PER_FIELD 13
#define V2_VBLANK_HALF_LINES_PER_FIELD 27
#define V2_SAMPLES_PER_FIELD \
    (V2_HALF_LINES_PER_FIELD * V2_SAMPLES_PER_HALF_LINE)

#define V2_SAMPLES_PER_WORD        6
#define V2_WORDS_PER_LINE          (TOTAL_SAMPLES / V2_SAMPLES_PER_WORD)
#define V2_WORDS_PER_FRAME         (V2_LINES_PER_FRAME * V2_WORDS_PER_LINE)

// V1 FRAME CONSTANTS
#define TOTAL_LINES        262
#define VISIBLE_SCANLINES_PER_FRAME 240
#define VSYNC_LINES        3
#define TOP_BLANK_LINES    19

#define SAMPLES_PER_WORD        6
#define WORDS_PER_LINE          (TOTAL_SAMPLES / SAMPLES_PER_WORD)
#define WORDS_PER_FRAME         (TOTAL_LINES * WORDS_PER_LINE)

void set_pins(
    int value,
    bool *pin_statuses,
    int n_pins
);

int dac_val_from_brightness(
    int brightness
);

int get_1d_idx(
    int x,
    int y,
    int width
);

void map_bmp_to_frame(
    const uint8_t *bmp,
    int bmp_w,
    int bmp_h,
    uint8_t *cv_frame,
    int cv_frame_w,
    int cv_frame_h
);

void fill_scanline(
    uint8_t *scanline_buffer,
    const uint8_t *variable_data_buffer
);

void fill_img_data_scanline(
    uint8_t *scanline_buffer,
    const uint8_t *cv_frame,
    int cv_frame_w,
    int y
);

void fill_vsync_scanline(
    uint8_t *scanline_buffer
);

void fill_top_blank_scanline(
    uint8_t *scanline_buffer
);

void fill_equalizing_half_line(
    uint8_t* half_line_buffer
);

void fill_vsync_half_line(
    uint8_t* half_line_buffer
);

void fill_first_half_blanking_line(
    uint8_t* half_line_buffer
);

void fill_second_half_blanking_line(
    uint8_t* half_line_buffer
);

void fill_vertical_blanking_line(
    uint8_t* scanline_buffer
);

void fill_field(
    uint8_t *frame_buffer,
    const uint8_t *cv_frame,
    int cv_frame_w,
    bool parity    
);

void fill_frame_v2(
    uint8_t *frame_buffer,
    const uint8_t *cv_frame,
    int cv_frame_w
);

void fill_frame(
    uint8_t *frame_buffer,
    const uint8_t *cv_frame,
    int cv_frame_w
);

#endif