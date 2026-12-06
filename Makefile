# KaunBola build.
#   make host       build tools for this machine (cc), used by tests
#   make qnx        cross-compile for QNX 8.0 x86_64 (needs qnxsdp-env.sh sourced)
#   make demo       simulate the cabin and write demo/*.wav
#   make matrix     confusion matrix (CLIPS=50 for the write-up)
#   make test       python + C tests
PY      ?= .venv/bin/python
QCC     ?= qcc
QARCH   ?= gcc_ntox86_64
CLIPS   ?= 5

.PHONY: host qnx demo matrix test clean

host: build/host/wavprobe
qnx: build/qnx/wavprobe

build/host/wavprobe: src/wavprobe/wavprobe.c
	@mkdir -p $(@D)
	$(CC) -std=c99 -O2 -Wall -Wextra -o $@ $< -lm

build/qnx/wavprobe: src/wavprobe/wavprobe.c
	@mkdir -p $(@D)
	$(QCC) -V$(QARCH) -O2 -Wall -o $@ $< -lm

demo:
	$(PY) host/make_demo.py --out demo

matrix:
	$(PY) host/eval_matrix.py --clips $(CLIPS)

test: host
	$(PY) -m pytest -q tests

clean:
	rm -rf build
