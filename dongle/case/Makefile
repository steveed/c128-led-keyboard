# Regenerate the dongle case's STLs and preview from the OpenSCAD source, in the repo's openscad
# container.  `make` here, or `make dongle-case` at the top.

PARTS    := lid inlay led_plug base
STLS     := $(addprefix stl/,$(addsuffix .stl,$(PARTS)))
OPENSCAD ?= docker compose -f ../../docker-compose.yml run --rm -T -w /repo/dongle/case openscad openscad

all: $(STLS) preview.png

stl/%.stl: dongle_case.scad ../../case/fonts/Michroma-Regular.ttf ../../case/c128d_case.scad
	@mkdir -p stl
	$(OPENSCAD) --backend=manifold --export-format=binstl -o $@ -D 'part="$*"' $< </dev/null

preview.png: dongle_case.scad ../../case/c128d_case.scad
	$(OPENSCAD) --render --backend=manifold --projection=p --colorscheme=Tomorrow \
	  --imgsize=1600,1000 --camera=32,22,0,55,0,25,175 -D 'part="assembly"' -o $@ $< </dev/null

# the case against the board's parts: export the models first (see README), then this should
# report an empty object
check:
	$(OPENSCAD) --backend=manifold --export-format=asciistl -o /tmp/check.stl check.scad </dev/null

clean:
	rm -f $(STLS) preview.png

.PHONY: all check clean
