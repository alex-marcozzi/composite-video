#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"

#include "dac_writer.pio.h"
#include "video_signal.h"
#include "test_pattern.h"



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


// one scanline contains 402 samples
// each sample is a 5 bit value (0-31)
// we can send 6 of these values to the PIO at once (30 bits)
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
    uint8_t scanline[TOTAL_SAMPLES] = {0x00};

    // vsync
    fill_vsync_scanline(scanline);
    for (int i = 0; i < VSYNC_LINES; i++) {
        send_scanline(scanline, pio, sm);
    }
    
    // blanking
    fill_vsync_scanline(scanline);
    for (int i = 0; i < VSYNC_LINES; i++) {
        send_scanline(scanline, pio, sm);
    }

    // image data
    int idx = 0;
    for (int i = 0; i < VISIBLE_SCANLINES_PER_FRAME; i++) {
        idx = get_1d_idx(0, i, TOTAL_SAMPLES);
        send_scanline(&frame[idx], pio, sm);
    }
}


// one raw_scanline contains 402 samples
// each sample is a 5 bit value (0-31)
// we can send 6 of these values to the PIO at once (30 bits)
// pack_scanline packs these 5-bit values into packs of 30-bit values (represented as 32-bit)
// therefore, packed_scanline must have room for 67 32-bit items
// -----------------------------
// raw scanline contains the individual 5-bit (represented as 8-bit) samples (0-31)
// 
void pack_scanline(uint8_t* raw_scanline, uint32_t* packed_scanline) {
    int shift = 0;
    int packed_i = 0;
    uint32_t buffer = 0x00000000;  // holds the 30 bit packs
    for (int i = 0; i < TOTAL_SAMPLES; i++) {
        buffer = buffer | ((uint32_t) (raw_scanline[i] & 0x1F) << shift);
        shift += 5;

        if (shift >= 30) {
            packed_scanline[packed_i] = buffer;
            packed_i++;
            buffer = 0x00000000;
            shift = 0;
        }
    }

    // make sure the last few bits are sent
    if (shift > 0) {
        packed_scanline[packed_i] = buffer;
    }
}

void pack_frame(uint8_t* raw_frame, uint32_t* packed_frame) {
    for (int i = 0; i < V2_LINES_PER_FRAME; i++) {
        pack_scanline(&raw_frame[i * V2_SAMPLES_PER_LINE], &packed_frame[i * V2_WORDS_PER_LINE]);
    }
    // uint8_t raw_scanline[TOTAL_SAMPLES] = {0x00};
    // int raw_idx = 0;
    // int packed_idx = 0;

    // // vsync
    // fill_vsync_scanline(raw_scanline);
    // for (int i = 0; i < VSYNC_LINES; i++) {
    //     // idx = get_1d_idx(0, i, TOTAL_SAMPLES);
    //     pack_scanline(raw_scanline, &packed_frame[packed_idx]);
    //     packed_idx += WORDS_PER_LINE;
    // }
    
    // // blanking
    // uint8_t raw_scanline[TOTAL_SAMPLES] = {0x00};
    // fill_top_blank_scanline(raw_scanline);
    // for (int i = 0; i < TOP_BLANK_LINES; i++) {
    //     pack_scanline(raw_scanline, &packed_frame[packed_idx]);
    //     packed_idx += WORDS_PER_LINE;
    // }

    // // image data
    // for (int y = 0; y < VISIBLE_SCANLINES_PER_FRAME; y++) {

    //     fill_img_data_scanline(
    //         raw_scanline,
    //         &raw_frame[raw_idx]
    //         /* whatever other args your function needs */
    //     );

    //     pack_scanline(
    //         raw_scanline,
    //         &packed_frame[packed_idx]
    //     );

    //     raw_idx += IMAGE_DATA_SAMPLES;  // 300, NOT 402
    //     packed_idx += WORDS_PER_LINE;   // 67
    // }
}

int configure_video_dma(PIO pio, uint sm) {
    int channel = dma_claim_unused_channel(true);

    dma_channel_config config =
        dma_channel_get_default_config(channel);

    channel_config_set_transfer_data_size(
        &config,
        DMA_SIZE_32
    );

    channel_config_set_read_increment(
        &config,
        true
    );

    channel_config_set_write_increment(
        &config,
        false
    );

    channel_config_set_dreq(
        &config,
        pio_get_dreq(pio, sm, true)
    );

    dma_channel_configure(
        channel,
        &config,
        &pio->txf[sm],  // destination: fixed TX FIFO address
        NULL,           // source supplied later
        0,              // count supplied later
        false           // do not start yet
    );

    return channel;
}

void start_scanline_dma(
    int channel,
    const uint32_t *packed_scanline
) {
    dma_channel_set_read_addr(
        channel,
        packed_scanline,
        false
    );

    dma_channel_set_trans_count(
        channel,
        WORDS_PER_LINE,
        true
    );
}

void start_frame_dma(
    int channel,
    const uint32_t *packed_frame
) {
    dma_channel_set_read_addr(
        channel,
        packed_frame,
        false
    );

    dma_channel_set_trans_count(
        channel,
        V2_WORDS_PER_FRAME,
        true
    );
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

    // @@@@@@@@@@@@@@@@@@@@@@@@ DMA CONFIGURATION @@@@@@@@@@@@@@@@@@@@@@@@

    int dma_channel = configure_video_dma(pio, sm);

    // @@@@@@@@@@@@@@@@@@@@@@@@ PROGRAM EXECUTION @@@@@@@@@@@@@@@@@@@@@@@@

    int bitmap_w = 160;
    int bitmap_h = 120;

    // V1
    // uint8_t bitmap[160 * 120] = {0xFF}; 
    // fill_test_pattern_160x120(bitmap);
    // uint8_t cv_img_data[IMAGE_DATA_SAMPLES * VISIBLE_SCANLINES_PER_FRAME] = {0x00};
    // map_bmp_to_frame(bitmap, bitmap_w, bitmap_h, cv_img_data, IMAGE_DATA_SAMPLES, VISIBLE_SCANLINES_PER_FRAME);

    // uint8_t raw_frame[TOTAL_LINES * TOTAL_SAMPLES];
    // fill_frame(raw_frame, cv_img_data, TOTAL_SAMPLES);

    // V2
    uint8_t bitmap[160 * 120] = {0xFF}; 
    fill_test_pattern_160x120(bitmap);
    uint8_t cv_img_data[IMAGE_DATA_SAMPLES * V2_VISIBLE_LINES_PER_FRAME] = {0x00};
    map_bmp_to_frame(bitmap, bitmap_w, bitmap_h, cv_img_data, IMAGE_DATA_SAMPLES, V2_VISIBLE_LINES_PER_FRAME);

    uint8_t raw_frame[V2_LINES_PER_FRAME * V2_SAMPLES_PER_LINE];
    fill_frame_v2(raw_frame, cv_img_data, IMAGE_DATA_SAMPLES);

    uint32_t packed_frame[V2_WORDS_PER_FRAME];
    pack_frame(raw_frame, packed_frame);

    
    const uint LED_PIN = 15;
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_put(LED_PIN, 1);

    // uint8_t scanline[TOTAL_SAMPLES] = {0xFF};
    // // fill_vsync_scanline(scanline);
    // fill_img_data_scanline(scanline, bitmap, bitmap_w, 40);
    // uint32_t packed_scanline[WORDS_PER_LINE];
    // pack_scanline(scanline, packed_scanline);

    
    uint32_t packed_highs[WORDS_PER_LINE];
    for (int i = 0; i < WORDS_PER_LINE; i++) {
        packed_highs[i] = 0x3FFFFFFF;
    }
    uint32_t packed_lows[WORDS_PER_LINE];
    for (int i = 0; i < WORDS_PER_LINE; i++) {
        packed_lows[i] = 0x00000000;
    }

    while (true) {
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);
        start_scanline_dma(dma_channel, packed_highs);
        dma_channel_wait_for_finish_blocking(dma_channel);

        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);

        start_frame_dma(dma_channel, packed_frame);
        dma_channel_wait_for_finish_blocking(dma_channel);


        // start_scanline_dma(dma_channel, packed_lows);
        // dma_channel_wait_for_finish_blocking(dma_channel);
    }
}