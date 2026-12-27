PYTHON ?= python
COMPILER ?= llvm-mos
MESEN ?= Mesen
.PHONY: all assets test release
all:
	$(PYTHON) python/build.py
assets:
	$(PYTHON) python/build_assets.py
test:
	$(PYTHON) tests/run_tests.py
release:
	$(PYTHON) scripts/prepare_release.py --mesen "$(MESEN)"
