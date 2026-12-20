# Regenerate the printable STLs and the preview from the OpenSCAD source, in the repo's
# openscad container (OpenSCAD dev, manifold backend).  `make` here, or `make case` at the top.

PARTS    := tray_left tray_right bezel_left bezel_right port_insert port_insert_split bezel_joint_test tray_joint_test badge_test badge_letters badge_test_letters logo_light logo_light_blue logo_light_red corner_test_tray corner_test_bezel usb_plug power_plug
STLS     := $(addprefix stl/,$(addsuffix .stl,$(PARTS)))
OPENSCAD ?= docker compose -f ../docker-compose.yml run --rm -T -w /repo/case openscad openscad

all: $(STLS) preview.png preview_rear.png

stl/%.stl: c128d_case.scad fonts/Michroma-Regular.ttf
	@mkdir -p stl
	$(OPENSCAD) --backend=manifold --export-format=binstl -o $@ -D 'part="$*"' $< </dev/null

# the assembled case from the front, and from behind without the plate (the rear openings and
# the power bay show through the bezel)
preview.png: c128d_case.scad
	$(OPENSCAD) --render --backend=manifold --projection=p --colorscheme=Tomorrow \
	  --imgsize=2000,1000 --camera=12,8,-10,52,0,12,690 -o $@ $< </dev/null
preview_rear.png: c128d_case.scad
	$(OPENSCAD) --render --backend=manifold --projection=p --colorscheme=Tomorrow \
	  --imgsize=2000,1000 --camera=-20,40,-12,62,0,195,620 -D 'show=["tray","bezel"]' -o $@ $< </dev/null

clean:
	rm -f $(STLS) preview.png preview_rear.png

.PHONY: all clean
