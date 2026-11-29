# Regenerate the printable STLs and the preview from the OpenSCAD source, in the repo's
# openscad container (OpenSCAD dev, manifold backend).  `make` here, or `make case` at the top.

PARTS    := tray_left tray_right bezel_left bezel_right
STLS     := $(addprefix stl/,$(addsuffix .stl,$(PARTS)))
OPENSCAD ?= docker compose -f ../docker-compose.yml run --rm -T -w /repo/case openscad openscad

all: $(STLS) preview.png

stl/%.stl: c128d_case.scad
	@mkdir -p stl
	$(OPENSCAD) --backend=manifold --export-format=binstl -o $@ -D 'part="$*"' $< </dev/null

preview.png: c128d_case.scad
	$(OPENSCAD) --render --backend=manifold --autocenter --viewall --projection=p \
	  --imgsize=2000,900 --camera=0,0,0,60,0,15,0 -o $@ $< </dev/null

clean:
	rm -f $(STLS) preview.png

.PHONY: all clean
