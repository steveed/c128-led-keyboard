# Print the cable drawing and spec to PDF with headless Chrome in the repo's container.
# `make` here; the PDFs are what goes to the cable vendor.

CHROME ?= docker compose -f ../../docker-compose.yml run --rm -T -w /repo/docs/cable chrome \
          --no-sandbox --disable-gpu --no-pdf-header-footer --virtual-time-budget=5000

all: keyboard-cable-drawing.pdf keyboard-cable-spec.pdf

%.pdf: %.html
	$(CHROME) --print-to-pdf=/repo/docs/cable/$@ file:///repo/docs/cable/$< </dev/null

clean:
	rm -f keyboard-cable-drawing.pdf keyboard-cable-spec.pdf

.PHONY: all clean
