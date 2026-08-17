#include "video_signal.h"

#include <stdio.h>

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
    return ((20.0 / 255.0) * brightness) + 11; 
}

int get_1d_idx(int x, int y, int w) {
    return y * w + x;
}

void map_bmp_to_frame(const uint8_t* bmp, int bmp_w, int bmp_h, uint8_t* cv_frame, int cv_frame_w, int cv_frame_h) {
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

// ********** SCANLINE ASSEMBLY
// NTSC standard has 525 scanlines with interlacing
// so we will do 262 scanlines, each repeated twice
// 
// A single scanline is broken down like this:
// #define HSYNC_SAMPLES       32  (DAC value 0)
// #define BACK_PORCH_SAMPLES  40  (DAC value 10)
// #define IMAGE_DATA_SAMPLES  300  (DAC value based on image pixels)
// #define FRONT_PORCH_SAMPLES 30  (DAC value 10)
//
// **********
void fill_scanline(uint8_t* scanline_buffer, const uint8_t* variable_data_buffer) {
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

void fill_img_data_scanline(uint8_t* scanline_buffer, const uint8_t *cv_frame, int cv_frame_w, int y) {
    uint8_t image_data_buffer[IMAGE_DATA_SAMPLES] = {0};
    
    for (int i = 0; i < IMAGE_DATA_SAMPLES; i++) {
        image_data_buffer[i] = cv_frame[get_1d_idx(i, y, cv_frame_w)];
    }

    fill_scanline(scanline_buffer, image_data_buffer);
}

void fill_vsync_scanline(uint8_t *scanline) {
    for (int i = 0; i < VSYNC_LOW_SAMPLES; i++) {
        scanline[i] = SYNC_LEVEL;
    }

    for (int i = VSYNC_LOW_SAMPLES; i < TOTAL_SAMPLES; i++) {
        scanline[i] = PORCH_LEVEL;
    }
}

void fill_top_blank_scanline(uint8_t* scanline_buffer) {
    uint8_t top_blank_data_buffer[TOTAL_SAMPLES] = {PORCH_LEVEL};
    for (int i = 0; i < TOTAL_SAMPLES; i++) {
        top_blank_data_buffer[i] = PORCH_LEVEL;
    }
    fill_scanline(scanline_buffer, top_blank_data_buffer);
}


/*
To form each equalizing halfline:
    (2.3 / 31.78) * 201 = ~14.5 = ~15 samples at sync level
    201 - 15 = 186 samples at blanking level
*/
void fill_equalizing_half_line(
    uint8_t* half_line_buffer
) {
    const uint8_t sync_samples = 15;
    const uint8_t blank_samples = V2_SAMPLES_PER_HALF_LINE - sync_samples;

    int start_i = 0;
    for (int i = 0; i < sync_samples; i++) {
        half_line_buffer[start_i] = SYNC_LEVEL;
        start_i++;
    }

    for (int i = 0; i < blank_samples; i++) {
        half_line_buffer[start_i] = PORCH_LEVEL;
        start_i++;
    }
}

/*
To form each vertical-sync / broad-sync halfline:
    (27.1 / 31.78) * 201 = ~171.4 = ~171 samples at sync level
    201 - 171 = 30 samples at blanking level
*/
void fill_vsync_half_line(
    uint8_t* half_line_buffer
) {
    const uint8_t sync_samples = 171;
    const uint8_t blank_samples = V2_SAMPLES_PER_HALF_LINE - sync_samples;

    int start_i = 0;
    for (int i = 0; i < sync_samples; i++) {
        half_line_buffer[start_i] = SYNC_LEVEL;
        start_i++;
    }

    for (int i = 0; i < blank_samples; i++) {
        half_line_buffer[start_i] = PORCH_LEVEL;
        start_i++;
    }
}

/*
To form the first half of a blanking line:
    32 HSYNC samples (~5.06 microseconds)
    201 - 32 = 169 blanking level samples (~26.8 microseconds)
*/
void fill_first_half_blanking_line(
    uint8_t* half_line_buffer
) {
    const uint8_t sync_samples = 32;
    const uint8_t blank_samples = V2_SAMPLES_PER_HALF_LINE - sync_samples;

    int start_i = 0;
    for (int i = 0; i < sync_samples; i++) {
        half_line_buffer[start_i] = SYNC_LEVEL;
        start_i++;
    }

    for (int i = 0; i < blank_samples; i++) {
        half_line_buffer[start_i] = PORCH_LEVEL;
        start_i++;
    }
}

/*
Second half is purely blank.
*/
void fill_second_half_blanking_line(
    uint8_t* half_line_buffer
) {
    const uint8_t blank_samples = V2_SAMPLES_PER_HALF_LINE;

    int start_i = 0;
    for (int i = 0; i < blank_samples; i++) {
        half_line_buffer[start_i] = PORCH_LEVEL;
        start_i++;
    }
}

/*
To form each of these full lines:
    32 HSYNC samples (~5.06 microseconds)
    402 - 32 = 370 blanking level samples (~58.5 microseconds)
*/
void fill_vertical_blanking_line(
    uint8_t* scanline_buffer
) {
    fill_first_half_blanking_line(scanline_buffer);
    fill_second_half_blanking_line(scanline_buffer + V2_SAMPLES_PER_HALF_LINE);
}

/*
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
void fill_field(uint8_t* frame_buffer, const uint8_t* cv_frame, int cv_frame_w, bool parity) {
    int start_i = 0;

    // pre equalizing half lines
    for (int i = 0; i < V2_PRE_EQ_PULSE_HALF_LINES_PER_FIELD; i++) {
        fill_equalizing_half_line(frame_buffer + start_i);
        start_i += V2_SAMPLES_PER_HALF_LINE;
    }

    // vsync half lines
    for (int i = 0; i < V2_VSYNC_HALF_LINES_PER_FIELD; i++) {
        fill_vsync_half_line(frame_buffer + start_i);
        start_i += V2_SAMPLES_PER_HALF_LINE;
    }

    // post equalizing half lines
    for (int i = 0; i < V2_POST_EQ_PULSE_HALF_LINES_PER_FIELD; i++) {
        fill_equalizing_half_line(frame_buffer + start_i);
        start_i += V2_SAMPLES_PER_HALF_LINE;
    }

    //***** FIELD 2 ONLY
    if (parity) {
        fill_second_half_blanking_line(frame_buffer + start_i);
        start_i += V2_SAMPLES_PER_HALF_LINE;
    }
    
    // full vertical blanking lines
    for (int i = 0; i < V2_VBLANK_FULL_LINES_PER_FIELD; i++) {
        fill_vertical_blanking_line(frame_buffer + start_i);
        start_i += V2_SAMPLES_PER_LINE;
    }

    // visible image data scanlines
    int y = parity;
    for (int i = 0; i < V2_VISIBLE_LINES_PER_FIELD; i++) {
        fill_img_data_scanline(frame_buffer + start_i, cv_frame, cv_frame_w, y);
        start_i += V2_SAMPLES_PER_LINE;
        y += 2;
    }

    //***** FIELD 1 ONLY
    if (!parity) {
        // full vertical blanking lines
        fill_first_half_blanking_line(frame_buffer + start_i);
        start_i += V2_SAMPLES_PER_HALF_LINE;
    }

}

// fills frame_buffer as a 2d array of scanlines
// composed of two fields
void fill_frame_v2(uint8_t* frame_buffer, const uint8_t* cv_frame, int cv_frame_w) {
    fill_field(frame_buffer, cv_frame, cv_frame_w, 0);
    fill_field(frame_buffer + V2_SAMPLES_PER_FIELD, cv_frame, cv_frame_w, 1);
}

// fills frame_buffer as a 2d array of scanlines
// lines 0–2      vertical sync
// lines 3–21     top blanking
// lines 22–261   visible image
void fill_frame(uint8_t* frame_buffer, const uint8_t* cv_frame, int cv_frame_w) {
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
        fill_img_data_scanline(&frame_buffer[idx], cv_frame, cv_frame_w, i);
    }
}
