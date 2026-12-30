# Gap covers for a 6.25u spacebar.  `make` here, or `make gapcovers` at the top, builds the
# STLs and the preview in the openscad container.
OPENSCAD ?= docker compose -f ../../docker-compose.yml run --rm -T -w /repo/printables/spacebar_gap_cover openscad openscad
PARTS    := left right test
STL      := $(PARTS:%=stl/gap_cover_%.stl)

all: $(STL) preview.png

stl/gap_cover_%.stl: cover.scad
	@mkdir -p stl
	$(OPENSCAD) --backend=manifold --export-format=binstl -o $@ -D 'part="$*"' $< </dev/null

preview.png: cover.scad
	$(OPENSCAD) --backend=manifold -o $@ --camera=72,0,-1,115,0,205,95 --projection=o \
	  --imgsize=1400,900 --colorscheme=Tomorrow -D 'part="assembly"' $< </dev/null

clean:
	rm -rf stl preview.png

.PHONY: all clean
