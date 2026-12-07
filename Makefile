# KaunBola build.
#   make host       portable tools for this machine (cc): wavprobe, origin, C tests
#   make qnx        cross-compile everything for QNX 8.0 x86_64 (source qnxsdp-env.sh first)
#   make demo       simulate the cabin and write demo/*.wav
#   make matrix     confusion matrix (CLIPS=50 for the write-up)
#   make test       python + C tests
PY      ?= .venv/bin/python
QCC     ?= qcc
QARCH   ?= gcc_ntox86_64
CLIPS   ?= 5

CORE    := src/core/dsp.c src/core/fft.c src/core/policy.c src/core/utt.c src/core/wav.c
HDRS    := include/kaunbola/core.h include/kaunbola/voiceauth.h
QNXBIN  := wavprobe origin authority vehsim actuators vactl

.PHONY: host qnx demo matrix test clean

host: build/host/wavprobe build/host/origin build/host/test_core
qnx: $(addprefix build/qnx/,$(QNXBIN))

build/host/origin: src/origin/origin.c $(CORE) $(HDRS)
	@mkdir -p $(@D)
	$(CC) -std=c11 -O2 -Wall -Wextra -Iinclude -o $@ src/origin/origin.c $(CORE) -lm

build/host/test_core: tests/c/test_core.c $(CORE) $(HDRS)
	@mkdir -p $(@D)
	$(CC) -std=c11 -O0 -g -Wall -Wextra -Iinclude -o $@ tests/c/test_core.c $(CORE) -lm

build/qnx/origin: src/origin/origin.c $(CORE) $(HDRS)
	@mkdir -p $(@D)
	$(QCC) -V$(QARCH) -O2 -Wall -Iinclude -o $@ src/origin/origin.c $(CORE) -lm

build/qnx/authority: src/authority/authority.c $(CORE) $(HDRS)
	@mkdir -p $(@D)
	$(QCC) -V$(QARCH) -O2 -Wall -Iinclude -o $@ src/authority/authority.c $(CORE) -lsecpol -lm

build/qnx/vehsim: src/vehsim/vehsim.c $(HDRS)
	@mkdir -p $(@D)
	$(QCC) -V$(QARCH) -O2 -Wall -Iinclude -o $@ src/vehsim/vehsim.c

build/qnx/actuators: src/actuators/actuators.c $(CORE) $(HDRS)
	@mkdir -p $(@D)
	$(QCC) -V$(QARCH) -O2 -Wall -Iinclude -o $@ src/actuators/actuators.c $(CORE) -lm

build/qnx/vactl: src/vactl/vactl.c $(CORE) $(HDRS)
	@mkdir -p $(@D)
	$(QCC) -V$(QARCH) -O2 -Wall -Iinclude -o $@ src/vactl/vactl.c $(CORE) -lm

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
	./build/host/test_core
	$(PY) -m pytest -q tests

clean:
	rm -rf build
