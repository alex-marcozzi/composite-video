#include <stdio.h> // Add this for printf
#include "pico/stdlib.h"

int main() {
    stdio_init_all(); // Required to initialize USB serial
    const uint LED_PIN = 15;
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);

    while (true) {
        printf("Flickering LED...\n");
        gpio_put(LED_PIN, 1);
        sleep_ms(1000);
        gpio_put(LED_PIN, 0);
        sleep_ms(1000);
    }
}