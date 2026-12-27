/**
 * @author Jaya Satish
 * 
 *@copyright Copyright (c) 2023
 *Licensed under MIT 
 *
 */
#include <driver/gpio.h>

#include "hardware_handler.h"
#include "initialization.h"
#include "utils.h"
#include "led_handler.h"
#include "button_handler.h"
#include "router_globals.h"

#if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32C6
#define PIN_BUTTON (9)
#define DEFAULT_PIN_LED (8)
#elif CONFIG_IDF_TARGET_ESP32S2
#define PIN_BUTTON (0)
#define DEFAULT_PIN_LED (15)
#elif CONFIG_IDF_TARGET_ESP32S3
#define PIN_BUTTON (0)
#define DEFAULT_PIN_LED (2)
#else
#define PIN_BUTTON (0)
#define DEFAULT_PIN_LED (2)
#endif

static bool led_on = false;
static gpio_num_t active_led_pin = DEFAULT_PIN_LED;

static gpio_num_t resolve_led_gpio(void)
{
    int pin = (led_gpio >= 0) ? led_gpio : DEFAULT_PIN_LED;
    return GPIO_IS_VALID_OUTPUT_GPIO(pin) ? (gpio_num_t)pin : (gpio_num_t)DEFAULT_PIN_LED;
}

//-----------------------------------------------------------------------------
bool hardware_user_button_pressed(void)
{
    return !gpio_get_level(PIN_BUTTON);
}

//-----------------------------------------------------------------------------
void hardware_turn_on_led(void)
{
    if (GPIO_IS_VALID_OUTPUT_GPIO(active_led_pin))
    {
        gpio_set_level(active_led_pin, 1);
    }
    led_on = true;
}

//-----------------------------------------------------------------------------
void hardware_turn_off_led(void)
{
    if (GPIO_IS_VALID_OUTPUT_GPIO(active_led_pin))
    {
        gpio_set_level(active_led_pin, 0);
    }
    led_on = false;
}

//-----------------------------------------------------------------------------
void hardware_toggle_led(void)
{
    led_on = !led_on;
    if (GPIO_IS_VALID_OUTPUT_GPIO(active_led_pin))
    {
        gpio_set_level(active_led_pin, led_on);
    }
}

//-----------------------------------------------------------------------------
void hardware_init()
{
    active_led_pin = resolve_led_gpio();

    gpio_config_t io_conf = {0};
    io_conf.pin_bit_mask = (1ULL << PIN_BUTTON);
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.pull_up_en = 1;
    io_conf.pull_down_en = 0;
    gpio_config(&io_conf);

    if (GPIO_IS_VALID_OUTPUT_GPIO(active_led_pin))
    {
        io_conf.pin_bit_mask = (1ULL << active_led_pin);
        io_conf.mode = GPIO_MODE_OUTPUT;
        io_conf.pull_up_en = 0;
        gpio_set_level(active_led_pin, led_on);
        gpio_config(&io_conf);
    }

    start_button_task();
    start_led_status_task();
}
