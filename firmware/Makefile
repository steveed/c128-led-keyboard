# Rev 3 firmware.  Builds run in the ESP-IDF container (see ../docker-compose.yml);
# flashing and the monitor need the USB port and run a small host-side esptool.
#
#   make build        compile for the bench rig (first run pulls the ~2 GB image, a few minutes)
#   make build-rev3   compile for the rev 3 board (6 x 20 matrix) into build-rev3/
#   make build-wokwi  compile the simulator variant into build-wokwi/ (see wokwi/README.md)
#   make sim          run the simulator build headless in wokwi-cli, console on this terminal
#   make sim-test     run wokwi/smoke.scenario.yaml against the simulator build (CI-style pass/fail)
#   make test         host tests: the LED engine (both boards), with the container's gcc
#   make menuconfig   ESP-IDF configuration UI
#   make flash        write bootloader + partitions + app over the USB port (BUILD=build-rev3 for rev 3)
#   make ota          send the rev 3 app over Wi-Fi; asks for the keyboard's password
#                     (KEYBOARD=address if c128-keyboard.local is not found)
#   make monitor      serial console at 115200 (quit: ctrl-a then k)
#   make clean

COMPOSE := docker compose -f ../docker-compose.yml
BUILD   ?= build
# the devkit's USB port, else its UART port
PORT    ?= $(firstword $(wildcard /dev/cu.usbmodem*) $(wildcard /dev/cu.usbserial* /dev/cu.wchusbserial*))
VENV    := .venv
ESPTOOL := $(VENV)/bin/esptool
# wokwi-cli binary from https://github.com/wokwi/wokwi-cli/releases; needs WOKWI_CLI_TOKEN
# (wokwi.com/dashboard/ci) in the environment
WOKWI   ?= $(firstword $(wildcard $(HOME)/.wokwi/bin/wokwi-cli) wokwi-cli)

build:
	$(COMPOSE) run --rm idf idf.py build

build-rev3:
	$(COMPOSE) run --rm idf idf.py -B build-rev3 -DSDKCONFIG=build-rev3/sdkconfig -DBOARD_REV3=1 build

# simulator build: UART console, columns driven straight from GPIO (no decoder), own build dir
build-wokwi:
	$(COMPOSE) run --rm idf idf.py -B build-wokwi -DSDKCONFIG=build-wokwi/sdkconfig -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.wokwi" -DMATRIX_DIRECT_COLUMNS=1 build

sim: build-wokwi
	$(WOKWI) --interactive --timeout 0 wokwi/

sim-test: build-wokwi
	$(WOKWI) --timeout 30000 --scenario smoke.scenario.yaml wokwi/

# The LED engine's frame maths has no ESP-IDF calls, so it is tested on the host.
TEST_CC := gcc -std=c11 -O1 -Wall -Wextra -Werror -Imain -o /tmp/led_test test/test_led_engine.c main/led_engine.c -lm
test:
	$(COMPOSE) run --rm --entrypoint sh idf -c '\
		$(TEST_CC) -DBOARD_REV3=1 -DBOARD_NAME=\"rev3\" && /tmp/led_test && \
		$(TEST_CC) -DBOARD_NAME=\"bench\" && /tmp/led_test'

menuconfig:
	$(COMPOSE) run --rm idf idf.py menuconfig

clean:
	$(COMPOSE) run --rm idf idf.py fullclean

$(ESPTOOL):
	python3 -m venv $(VENV)
	$(VENV)/bin/pip install --quiet esptool

# The build's own list: bootloader, partition table and the app.  Without PORT= on the command
# line, tools/download_port.py finds the board and, if the firmware is running, sends its
# console B to restart it into download mode first.
FLASH_PORT = $(if $(filter command line,$(origin PORT)),$(PORT),$$($(abspath $(VENV))/bin/python $(abspath tools/download_port.py)))
flash: $(ESPTOOL)
	@test -f $(BUILD)/flash_args || (echo "no $(BUILD)/flash_args: build first" && exit 1)
	cd $(BUILD) && $(abspath $(ESPTOOL)) --chip esp32s3 --port $(FLASH_PORT) --baud 921600 write-flash @flash_args

# Signs in as the web page does.  The password is read without echo and goes to curl on stdin,
# so it is never in a command line or the shell's history.
KEYBOARD ?= c128-keyboard.local
ota: build-rev3
	@bash -c 'set -e -o pipefail; \
	  read -rsp "The keyboard'"'"'s password: " pw; echo; \
	  reply=$$(printf %s "$$pw" | curl -sS --max-time 20 --data-binary @- http://$(KEYBOARD)/api/login); \
	  case "$$reply" in "ok "*) ;; *) echo "$$reply"; exit 1;; esac; \
	  printf "header = \"Authorization: Bearer %s\"\n" "$${reply#ok }" | \
	    curl -sS --fail-with-body --max-time 180 -K - -H "Content-Type: application/octet-stream" \
	    --data-binary @build-rev3/c128-keyboard-rev3.bin http://$(KEYBOARD)/api/ota'

monitor:
	@test -n "$(PORT)" || (echo "no /dev/cu.usbmodem* or usbserial* found" && exit 1)
	screen $(PORT) 115200

keymap:
	python3 tools/gen_keymap.py

.PHONY: test build build-rev3 build-wokwi sim sim-test menuconfig clean flash ota monitor keymap
