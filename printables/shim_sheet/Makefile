# Shim sheet for the rev 3 board.  `make` here, or `make shim` at the top, regenerates the
# .scad from the board file (in the kicad container, for its python) and builds the STLs and
# the preview in the openscad container.
COMPOSE  := docker compose -f ../../docker-compose.yml run --rm -T
PYTHON   ?= $(COMPOSE) kicad python3
OPENSCAD ?= $(COMPOSE) -w /repo/printables/shim_sheet openscad openscad
PARTS    := panel1 panel2 panel3 full test single
STL      := $(PARTS:%=stl/shim_sheet_%.stl)

all: $(STL) preview.png

shim_sheet.scad: gen_shim_sheet.py ../../pcb/C128-keyboard-rev3.kicad_pcb ../../pcb/plate/plate_features.json ../../layout/switches.json
	$(PYTHON) printables/shim_sheet/gen_shim_sheet.py </dev/null

stl/shim_sheet_%.stl: shim_sheet.scad
	@mkdir -p stl
	$(OPENSCAD) --backend=manifold --export-format=binstl -o $@ -D 'part="$*"' $< </dev/null

preview.png: shim_sheet.scad
	$(OPENSCAD) --backend=manifold -o $@ --camera=210,-148,0,0,0,0,880 --projection=o \
	  --imgsize=2400,900 --colorscheme=Tomorrow -D 'part="full"' $< </dev/null

clean:
	rm -rf stl preview.png

.PHONY: all clean
