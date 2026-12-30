# Print the cable drawing and spec to PDF with headless Chrome in the repo's container.
# `make` here; the PDFs are what goes to the cable vendor.

CHROME ?= docker compose -f ../../docker-compose.yml run --rm -T -w /repo/docs/cable chrome \
          --no-sandbox --disable-gpu --no-pdf-header-footer --virtual-time-budget=5000

PYTHON ?= docker run --rm --network none -v $(CURDIR):/work -w /work python:3-slim python

all: keyboard-cable-drawing.pdf keyboard-cable-spec.pdf

%.pdf: %.html
	$(CHROME) --print-to-pdf=/repo/docs/cable/$@ file:///repo/docs/cable/$< </dev/null

# The diagrams in flat-cable.md, the flat C128's internal cable.
flat-cable:
	$(PYTHON) gen_flat_cable.py

clean:
	rm -f keyboard-cable-drawing.pdf keyboard-cable-spec.pdf

.PHONY: all flat-cable clean
