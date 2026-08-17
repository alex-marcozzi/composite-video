#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"

#include "dac_writer.pio.h"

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




///////////////////////////////////////////////////////////////////////
//    N O T E S
// We removed the 110 Ohm resistor in favor of directly connecting to
// the scope + a 75 Ohm terminator. We're seeing 840mV on the high end
// (value 31), so we're going to try building a signal on that.
//
// Sending through PIO is working! Now we need to do the 6 sample
// packing (maybe 5 would be easier?), set up the line buffer, then
// test!
//
//
///////////////////////////////////////////////////////////////////////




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

void fill_img_data_scanline(uint8_t* scanline_buffer, uint8_t *cv_frame, int cv_frame_w, int y) {
    uint8_t image_data_buffer[IMAGE_DATA_SAMPLES] = {0};
    
    for (int i = 0; i < IMAGE_DATA_SAMPLES; i++) {
        image_data_buffer[i] = cv_frame[get_1d_idx(i, y, cv_frame_w)];
    }

    fill_scanline(scanline_buffer, image_data_buffer);
}

void fill_vsync_scanline(uint8_t* scanline_buffer) {
    uint8_t vsync_data_buffer = {SYNC_LEVEL};
    fill_scanline(scanline_buffer, vsync_data_buffer);
}

void fill_top_blank_scanline(uint8_t* scanline_buffer) {
    uint8_t top_blank_data_buffer = {PORCH_LEVEL};
    fill_scanline(scanline_buffer, top_blank_data_buffer);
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

// fills frame_buffer as a 2d array of scanlines
// lines 0–2      vertical sync
// lines 3–21     top blanking
// lines 22–261   visible image
void fill_frame(uint8_t* frame_buffer, uint8_t* cv_frame, int cv_frame_w, int cv_frame_h) {
    int start_i = 0;
    int idx = 0;

    // vsync scanlines
    for (int i = 0; i < VSYNC_LINES; i++) {
        idx = get_1d_idx(0, start_i + i, cv_frame_w);
        fill_vsync_scanline(frame_buffer[idx]);
    }

    start_i += VSYNC_LINES * TOTAL_SAMPLES;

    // top blank scanlines
    for (int i = 0; i < TOP_BLANK_LINES; i++) {
        idx = get_1d_idx(0, start_i + i, cv_frame_w);
        fill_top_blank_scanline(frame_buffer[idx]);
    }

    start_i += TOP_BLANK_LINES;

    // visible image data scanlines
    for (int i = 0; i < VISIBLE_SCANLINES_PER_FRAME; i++) {
        idx = get_1d_idx(0, start_i + i, cv_frame_w);
        fill_img_data_scanline(frame_buffer[idx], cv_frame, cv_frame_w, i);
    }
}

// one scanline contains 402 samples
// each sample is a 5 bit value (0-31)
// we can send 6 of these values to the PIO at once (30 bits)

// TODO: switch to DMA, which means we won't send here, we'll pack into a different array
// then, we'll pack those into a big frame, then set up the DMA
// it works like this: you claim a DMA channel, then each time you want to send a frame
// you give it the address of the packed bytes array and then start the transfer
void send_scanline(uint8_t* scanline, PIO pio, uint sm) {
    int shift = 0;
    uint32_t buffer = 0x00000000;  // holds the 30 bits
    for (int i = 0; i < TOTAL_SAMPLES; i++) {
        buffer = buffer | ((uint32_t) (scanline[i] & 0x1F) << shift);
        shift += 5;

        if (shift >= 30) {
            pio_sm_put_blocking(pio, sm, buffer);
            buffer = 0x00000000;
            shift = 0;
        }
    }

    // make sure the last few bits are sent
    if (shift > 0) {
        pio_sm_put_blocking(pio, sm, buffer);
    }
}

void send_frame(uint8_t* frame, PIO pio, uint sm) {
    int idx = 0;
    for (int i = 0; i < TOTAL_LINES; i++) {
        idx = get_1d_idx(0, i, TOTAL_SAMPLES);
        send_scanline(frame[idx], pio, sm);
    }
}

int main() {
    stdio_init_all(); // Required to initialize USB serial


    // @@@@@@@@@@@@@@@@@@@@@@@@ INITIALIZE PIO STATE MACHINE PROGRAM @@@@@@@@@@@@@@@@@@@@@@@@
    PIO pio = pio0;  // choose state machine 0
    uint sm = 0;     // state machine 0

    uint offset = pio_add_program(pio, &dac_writer_program);  // add the program
    float sample_rate_hz = 6300000.0f;

    pio_sm_config c = dac_writer_program_get_default_config(offset);

    sm_config_set_out_pins(&c, DAC_BASE_PIN, DAC_PIN_COUNT);
    sm_config_set_out_shift(&c, true, true, 30);  // shift right, enable auto-pull, pull 30 bits

    float clkdiv = (float)clock_get_hz(clk_sys) / sample_rate_hz;  // clock div
    sm_config_set_clkdiv(&c, clkdiv);

    // initialize pins for PIO
    for (int i = 0; i < DAC_PIN_COUNT; i++) {
        pio_gpio_init(pio, DAC_BASE_PIN + i);
    }

    // set the pins to "output"
    pio_sm_set_consecutive_pindirs(pio, sm, DAC_BASE_PIN, DAC_PIN_COUNT, true);

    // initialize the state machine
    pio_sm_init(pio, sm, offset, &c);

    // enable the state machine
    pio_sm_set_enabled(pio, sm, true);

    // @@@@@@@@@@@@@@@@@@@@@@@@ PROGRAM EXECUTION @@@@@@@@@@@@@@@@@@@@@@@@

    int bitmap_w = 160;
    int bitmap_h = 120;

    uint8_t bitmap[160 * 120] = {0xFF}; 
    uint8_t cv_frame[IMAGE_DATA_SAMPLES * VISIBLE_SCANLINES_PER_FRAME] = {0x00};
    map_bmp_to_frame(bitmap, bitmap_w, bitmap_h, cv_frame, IMAGE_DATA_SAMPLES, VISIBLE_SCANLINES_PER_FRAME);


    // ********** SCANLINE ASSEMBLY
    // NTSC standard has 525 scanlines with interlacing
    // so we will do 262 scanlines, each repeated twice
    // 
    // A single scanline is broken down like this:
    // #define HSYNC_SAMPLES        30  (DAC value 0)
    // #define BACK_PORCH_SAMPLES  40  (DAC value 10)
    // #define IMAGE_DATA_SAMPLES      300  (DAC value based on image pixels)
    // #define FRONT_PORCH_SAMPLES 30  (DAC value 10)
    //
    // **********
    uint8_t scanline_buffer[HSYNC_SAMPLES] = {0x00};

    while (true) {
        // ONE FRAME
        send_frame(cv_frame, pio, sm);


        // // For now, manually feed test samples.
        // // Later, DMA will do this.
        // for (int i = 0; i < 2500; i++) {
        //     pio_sm_put_blocking(pio, sm, 0xFFFFFFFF);
        // }

        // for (int i = 0; i < 5000; i++) {
        //     pio_sm_put_blocking(pio, sm, 0x00000000);
        // }
    }


    // const uint LED_PIN = 15;
    // gpio_init(LED_PIN);
    // gpio_set_dir(LED_PIN, GPIO_OUT);

    // int n_pins = 5;
    // int pin_mappings[5] = {0, 1, 2, 3, 4};
    // bool pin_statuses[5] = {0, 0, 0, 0, 0};
    // for (int i = 0; i < 5; i++) {
    //     gpio_init(pin_mappings[i]);
    //     gpio_set_dir(pin_mappings[i], GPIO_OUT);
    // }

    // while (true) {
    //     printf("Flickering LED...\n");
    //     for (int i = 0; i < 32; i++) {
    //         set_pins(i, pin_statuses, n_pins);
    //         // activate all pins to make a composite value
    //         for (int j = 0; j < 5; j++) {
    //             gpio_put(LED_PIN, 1);
    //             gpio_put(pin_mappings[j], pin_statuses[j]);
    //         }
            
    //         // sleep 500ms
    //         sleep_ms(500);

    //         // // zero out all pins
    //         // for (int j = 0; j < 5; j++) {
    //         //     gpio_put(LED_PIN, 0);
    //         //     gpio_put(pin_mappings[j], 0);
    //         // }
    //     }
    // }
}