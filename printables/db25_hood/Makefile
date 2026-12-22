# The printed right-angle hood for the keyboard cable's D-sub plug (docs/cable), in the repo's
# openscad container.  `make` here.

PARTS    := front cover fit_test bushing_test
STLS     := $(addprefix stl/,$(addsuffix .stl,$(PARTS)))
OPENSCAD ?= docker compose -f ../../docker-compose.yml run --rm -T -w /repo/printables/db25_hood openscad openscad

all: $(STLS) preview.png preview_back.png

stl/%.stl: hood.scad
	@mkdir -p stl
	$(OPENSCAD) --backend=manifold --export-format=binstl -o $@ -D 'part="$*"' $< </dev/null

preview.png: hood.scad
	$(OPENSCAD) --render --backend=manifold --colorscheme=Tomorrow --imgsize=1400,1000 \
	  --camera=0,0,-8,60,0,35,150 -o $@ $< </dev/null

preview_back.png: hood.scad
	$(OPENSCAD) --render --backend=manifold --colorscheme=Tomorrow --imgsize=1400,1000 \
	  --camera=0,0,-15,70,0,200,150 -o $@ $< </dev/null

clean:
	rm -f $(STLS) preview.png preview_back.png

.PHONY: all clean
