# Custom code for this config (built as a Zephyr module, see zephyr/module.yml)

target_sources_ifdef(CONFIG_ZMK_BATTERY_UNDERGLOW app PRIVATE src/battery_underglow.c)
