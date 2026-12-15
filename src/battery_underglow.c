/*
 * Briefly show the battery level as the RGB underglow colour.
 *
 * Each half reads its own fuel gauge and colours its own LEDs:
 * green 51-100 %, yellow 30-50 %, orange 20-29 %, red 0-19 %
 * (thresholds are CONFIG_ZMK_BATTERY_UNDERGLOW_HIGH / _MID / _LOW).
 * After DURATION_MS the previous colour, effect and on/off state come back.
 *
 * Triggered at power-on (which includes waking from deep sleep, since that
 * is a reboot) and by the &batshow behavior. The behavior has global
 * locality, so a press on either half lights up both halves.
 */

#define DT_DRV_COMPAT zmk_behavior_battery_underglow

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/battery.h>
#include <zmk/rgb_underglow.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

/* Index of the solid effect in rgb_underglow.c (enum rgb_underglow_effect) */
#define EFFECT_SOLID 0

#define HUE_GREEN 120
#define HUE_YELLOW 50
#define HUE_ORANGE 25
#define HUE_RED 0

static struct {
    bool active;
    bool was_on;
    int effect;
    struct zmk_led_hsb color;
} saved;

static uint16_t hue_for_level(uint8_t level) {
    if (level >= CONFIG_ZMK_BATTERY_UNDERGLOW_HIGH) {
        return HUE_GREEN;
    }
    if (level >= CONFIG_ZMK_BATTERY_UNDERGLOW_MID) {
        return HUE_YELLOW;
    }
    if (level >= CONFIG_ZMK_BATTERY_UNDERGLOW_LOW) {
        return HUE_ORANGE;
    }
    return HUE_RED;
}

static void restore_handler(struct k_work *work) {
    if (!saved.active) {
        return;
    }

    zmk_rgb_underglow_set_hsb(saved.color);
    if (saved.effect != EFFECT_SOLID) {
        zmk_rgb_underglow_select_effect(saved.effect);
    }
    if (!saved.was_on) {
        zmk_rgb_underglow_off();
    }

    saved.active = false;
}

static K_WORK_DELAYABLE_DEFINE(restore_work, restore_handler);

static void show_handler(struct k_work *work) {
    if (!saved.active) {
        bool on;
        if (zmk_rgb_underglow_get_state(&on) != 0) {
            return;
        }
        saved.was_on = on;
        saved.color = zmk_rgb_underglow_calc_hue(0); /* current colour */
        saved.effect = zmk_rgb_underglow_calc_effect(0); /* current effect */
        saved.active = true;
    }

    uint8_t level = zmk_battery_state_of_charge();
    struct zmk_led_hsb color = {.h = hue_for_level(level), .s = 100, .b = 100};

    LOG_DBG("Battery %d%%, underglow hue %d", level, color.h);

    /* Only touch what must change: effect and on/off are saved to flash */
    if (saved.effect != EFFECT_SOLID) {
        zmk_rgb_underglow_select_effect(EFFECT_SOLID);
    }
    zmk_rgb_underglow_set_hsb(color);
    if (!saved.was_on) {
        zmk_rgb_underglow_on();
    }

    k_work_reschedule(&restore_work, K_MSEC(CONFIG_ZMK_BATTERY_UNDERGLOW_DURATION_MS));
}

static K_WORK_DELAYABLE_DEFINE(show_work, show_handler);

static void battery_underglow_show(k_timeout_t delay) { k_work_reschedule(&show_work, delay); }

#if IS_ENABLED(CONFIG_ZMK_BATTERY_UNDERGLOW_ON_BOOT)
static int battery_underglow_boot(void) {
    battery_underglow_show(K_MSEC(CONFIG_ZMK_BATTERY_UNDERGLOW_BOOT_DELAY_MS));
    return 0;
}

SYS_INIT(battery_underglow_boot, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
#endif

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    battery_underglow_show(K_NO_WAIT);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_battery_underglow_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
    .locality = BEHAVIOR_LOCALITY_GLOBAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_battery_underglow_api);

#endif
