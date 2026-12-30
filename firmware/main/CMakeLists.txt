set(APP_REQUIRES driver esp_driver_rmt esp_driver_usb_serial_jtag esp_driver_uart nvs_flash esp_timer vfs)
set(APP_SRCS "main.c" "matrix.c" "ch446q.c" "locks.c" "leds.c" "led_engine.c" "ws2812.c" "ledmode.c")
set(APP_PAGES)
if(NOT MATRIX_DIRECT_COLUMNS)
    # hardware builds: USB keyboard mode, Wi-Fi and the web page
    list(APPEND APP_SRCS "usbkbd.c" "wifi.c" "setup.c" "auth.c" "web.c" "ota.c")
    list(APPEND APP_REQUIRES esp_wifi esp_netif esp_event esp_http_server json app_update esp_https_ota
         esp_http_client mbedtls)
    set(APP_PAGES "web/index.html" "web/setup.html")
endif()

idf_component_register(
    SRCS ${APP_SRCS}
    INCLUDE_DIRS "."
    REQUIRES ${APP_REQUIRES}
    EMBED_TXTFILES ${APP_PAGES}
)

# `idf.py -DMATRIX_DIRECT_COLUMNS=1 build`: one GPIO per column, no decoder (Wokwi simulator only)
# `idf.py -DBOARD_REV3=1 build`: the rev 3 board's 6 x 20 matrix instead of the bench rig's
if(BOARD_REV3)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE BOARD_REV3=1)
endif()

if(MATRIX_DIRECT_COLUMNS)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MATRIX_DIRECT_COLUMNS=1)
else()
    # hardware builds: the USB-C is a TinyUSB keyboard + console (main/usbkbd.c)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE USB_KEYBOARD=1 WIFI=1)
endif()
