# Pure-C zlib round-trip diagnostic. No AmLang, no AmLang runtime —
# this exists to rule out the AmLang↔zlib bridge as the source of the
# Amiga corruption observed in `../zlib-roundtrip/`.
#
# Targets:
#   make            — build for the local host (works on Linux + macOS).
#   make amigaos    — cross-build inside the amiga-gcc Docker image,
#                     same way amlc invokes it.
#   make clean      — remove ./build/.
#
# After building, the resulting binary prints the same shape of report
# the AmLang version does, so the two outputs can be diff'd.

CC          ?= cc
HOST_OUT    := build/zlib-roundtrip-c
AMIGA_OUT   := build/zlib-roundtrip-c-amiga
SRC         := src/main.c
AMIGA_IMAGE := amiga-gcc

build: $(HOST_OUT)

$(HOST_OUT): $(SRC) Makefile
	@mkdir -p build
	$(CC) -O2 -Wall -Wextra -o $@ $(SRC) -lz

amigaos: build/zlib-roundtrip-c-amiga.uaa

# Cross-build via the same Docker image amlc uses for AmigaOS targets
# (see ../zlib-roundtrip/package.yml). The container mounts the
# current directory at /host so the source + output land in `build/`.
build/zlib-roundtrip-c-amiga.uaa: $(SRC) Makefile
	@mkdir -p build
	docker run --rm -v "$(CURDIR)":/host -w /host $(AMIGA_IMAGE) \
		m68k-amigaos-gcc -O2 -noixemul \
		-o build/zlib-roundtrip-c-amiga $(SRC) -lz
	@echo "Built build/zlib-roundtrip-c-amiga — copy it to the Amiga and run."
	@touch $@

clean:
	rm -rf build

.PHONY: build amigaos clean
