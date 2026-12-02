# `idf.py -DDONGLE=1 build`: the breadboard dongle (dongle.c types what the USB console sends)
# instead of the keyboard; bench rig pins, no scan, no LEDs
# Requirements are read in an early pass that doesn't see -DDONGLE, so they're the same for
# every build; Wi-Fi and the web server are only linked where they're used.
set(APP_REQUIRES driver esp_driver_rmt esp_driver_usb_serial_jtag esp_driver_uart nvs_flash esp_timer vfs
    esp_wifi esp_netif esp_event esp_http_server json usb app_update esp_https_ota esp_http_client mbedtls)
if(DONGLE)
    # Wi-Fi, mDNS (espressif/mdns, main/idf_component.yml), the web page, and the USB keyboard
    # (espressif/usb_host_hid)
    set(APP_SRCS "dongle.c" "core.c" "typist.c" "proto.c" "ch446q.c" "locks.c" "wifi.c" "web.c" "auth.c" "mcp.c"
        "usbkbd.c" "hidmap.c" "ota.c" "setup.c")
    set(APP_EMBED "web/index.html" "web/keymap.html" "web/setup.html")
else()
    set(APP_SRCS "main.c" "matrix.c" "ch446q.c" "locks.c" "leds.c" "led_engine.c" "ws2812.c")
    set(APP_EMBED "")
endif()

idf_component_register(
    SRCS ${APP_SRCS}
    INCLUDE_DIRS "."
    REQUIRES ${APP_REQUIRES}
    EMBED_TXTFILES ${APP_EMBED}
)

# `idf.py -DMATRIX_DIRECT_COLUMNS=1 build`: one GPIO per column, no decoder (Wokwi simulator only)
# `idf.py -DBOARD_REV3=1 build`: the rev 3 board's 6 x 20 matrix instead of the bench rig's
if(BOARD_REV3)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BOARD_REV3=1)
endif()

if(DONGLE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE DONGLE=1 LOCK_4080_DEFAULT=0)
endif()

if(MATRIX_DIRECT_COLUMNS)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MATRIX_DIRECT_COLUMNS=1)
endif()
