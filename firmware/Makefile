# Rev 3 firmware.  Builds run in the ESP-IDF container (see ../docker-compose.yml);
# flashing and the monitor need the USB port and run a small host-side esptool.
#
#   make build        compile for the bench rig (first run pulls the ~2 GB image, a few minutes)
#   make build-rev3   compile for the rev 3 board (6 x 20 matrix) into build-rev3/
#   make build-dongle compile the breadboard dongle (types what the console sends) into build-dongle/
#   make build-wokwi  compile the simulator variant into build-wokwi/ (see wokwi/README.md)
#   make sim          run the simulator build headless in wokwi-cli, console on this terminal
#   make sim-test     run wokwi/smoke.scenario.yaml against the simulator build (CI-style pass/fail)
#   make test         host tests: the LED engine (both boards), the dongle's typist, protocol, USB key map and MCP, with the container's gcc
#   make menuconfig   ESP-IDF configuration UI
#   make flash        write bootloader + partitions + app over the devkit's USB port (BUILD=build-dongle for the dongle)
#   make ota          build the dongle and send it over Wi-Fi: TOKEN=<token> (or C128_TOKEN in the
#                     environment), DONGLE=<address> (default c128-dongle.local); docs/dongle-ota.md
#   make monitor      serial console at 115200 (quit: ctrl-a then k)
#   make c128 ARGS=   drive the dongle's line protocol, e.g. ARGS='file game.bas' (tools/c128.py)
#   make clean

COMPOSE := docker compose -f ../docker-compose.yml
BUILD   ?= build
# the devkit's USB port, else its UART port (the dongle's console in USB host mode)
PORT    ?= $(firstword $(wildcard /dev/cu.usbmodem*) $(wildcard /dev/cu.usbserial* /dev/cu.wchusbserial*))
VENV    := .venv
DONGLE  ?= c128-dongle.local
TOKEN   ?= $(C128_TOKEN)
ESPTOOL := $(VENV)/bin/esptool
# wokwi-cli binary from https://github.com/wokwi/wokwi-cli/releases; needs WOKWI_CLI_TOKEN
# (wokwi.com/dashboard/ci) in the environment
WOKWI   ?= $(firstword $(wildcard $(HOME)/.wokwi/bin/wokwi-cli) wokwi-cli)

build:
	$(COMPOSE) run --rm idf idf.py build

build-rev3:
	$(COMPOSE) run --rm idf idf.py -B build-rev3 -DSDKCONFIG=build-rev3/sdkconfig -DBOARD_REV3=1 build

build-dongle:
	$(COMPOSE) run --rm idf idf.py -B build-dongle -DSDKCONFIG=build-dongle/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.dongle" -DDONGLE=1 build

# simulator build: UART console, columns driven straight from GPIO (no decoder), own build dir
build-wokwi:
	$(COMPOSE) run --rm idf idf.py -B build-wokwi -DSDKCONFIG=build-wokwi/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.wokwi" -DMATRIX_DIRECT_COLUMNS=1 build

sim: build-wokwi
	$(WOKWI) --interactive --timeout 0 wokwi/

sim-test: build-wokwi
	$(WOKWI) --timeout 30000 --scenario smoke.scenario.yaml wokwi/

# The LED engine's frame maths has no ESP-IDF calls, so it is tested on the host.
TEST_CC := gcc -std=c11 -O1 -Wall -Wextra -Werror -Imain -o /tmp/led_test test/test_led_engine.c main/led_engine.c -lm
TYPIST_CC := gcc -std=c11 -O1 -Wall -Wextra -Werror -Imain -o /tmp/typist_test test/test_typist.c main/typist.c
CJSON := /opt/esp/idf/components/json/cJSON
MCP_CC := gcc -std=c11 -D_DEFAULT_SOURCE -O1 -Wall -Wextra -Werror -Imain -I$(CJSON) -o /tmp/mcp_test test/test_mcp.c main/mcp.c $(CJSON)/cJSON.c -lm
HIDMAP_CC := gcc -std=c11 -D_DEFAULT_SOURCE -O1 -Wall -Wextra -Werror -Imain -o /tmp/hidmap_test test/test_hidmap.c main/hidmap.c main/proto.c main/typist.c
PROTO_CC := gcc -std=c11 -D_DEFAULT_SOURCE -O1 -Wall -Wextra -Werror -Imain -o /tmp/proto_test test/test_proto.c main/proto.c main/typist.c
test:
	$(COMPOSE) run --rm --entrypoint sh idf -c '\
		$(TEST_CC) -DBOARD_REV3=1 -DBOARD_NAME=\"rev3\" && /tmp/led_test && \
		$(TEST_CC) -DBOARD_NAME=\"bench\" && /tmp/led_test && \
		$(TYPIST_CC) && /tmp/typist_test && \
		$(PROTO_CC) && /tmp/proto_test && \
		$(HIDMAP_CC) && /tmp/hidmap_test && \
		$(MCP_CC) && /tmp/mcp_test'

menuconfig:
	$(COMPOSE) run --rm idf idf.py menuconfig

clean:
	$(COMPOSE) run --rm idf idf.py fullclean

$(ESPTOOL):
	python3 -m venv $(VENV)
	$(VENV)/bin/pip install --quiet esptool

# The build's own list: bootloader, partition table, the app at its slot, and for the dongle a
# blank otadata, so it boots the app just written and not an older one in the other slot.
flash: $(ESPTOOL)
	@test -n "$(PORT)" || (echo "no /dev/cu.usbmodem* or usbserial* found; plug the devkit in, or pass PORT=" && exit 1)
	@test -f $(BUILD)/flash_args || (echo "no $(BUILD)/flash_args: build first" && exit 1)
	cd $(BUILD) && $(abspath $(ESPTOOL)) --chip esp32s3 --port $(PORT) --baud 921600 write-flash @flash_args

ota: build-dongle
	@test -n "$(TOKEN)" || (echo "no token: TOKEN=<token> or C128_TOKEN (ctrl-] d on the console shows it)" && exit 1)
	@curl -sS --fail-with-body --max-time 180 -H "Authorization: Bearer $(TOKEN)" \
	    -H "Content-Type: application/octet-stream" --data-binary @build-dongle/c128-dongle.bin \
	    http://$(DONGLE)/api/ota

monitor:
	@test -n "$(PORT)" || (echo "no /dev/cu.usbmodem* or usbserial* found" && exit 1)
	screen $(PORT) 115200

# the dongle's line protocol from the Mac (tools/c128.py; pyserial comes with esptool)
c128: $(ESPTOOL)
	@test -n "$(PORT)" || (echo "no /dev/cu.usbmodem* or usbserial* found" && exit 1)
	$(VENV)/bin/python tools/c128.py --port $(PORT) $(ARGS)

keymap:
	python3 tools/gen_keymap.py

.PHONY: test build build-rev3 build-dongle build-wokwi sim sim-test menuconfig clean flash ota monitor keymap c128
