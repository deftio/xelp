# make file for xelp posix tests (xelp interpreter for embedded systems)
# @author M A Chatterjee <deftio [at] deftio [dot] com>

# C compiler.  An explicit CC (environment, as CI sets it, or command line)
# wins; only make's built-in default "cc" is replaced by gcc.
ifeq ($(origin CC),default)
CC = gcc
endif

# gcov reader matching the compiler: GCC's gcov cannot read clang's coverage
# data, so a clang build uses llvm-cov gcov (the matching version when it
# exists).  Override with GCOV="...".
CC_IS_CLANG := $(shell $(CC) --version 2>/dev/null | grep -qi clang && echo 1)
ifeq ($(origin GCOV),undefined)
ifeq ($(CC_IS_CLANG),1)
CLANG_MAJOR := $(shell $(CC) -dumpversion 2>/dev/null | cut -d. -f1)
GCOV := $(shell \
	if gcov --version 2>/dev/null | grep -q LLVM; then echo gcov; \
	elif command -v llvm-cov-$(CLANG_MAJOR) >/dev/null 2>&1; then echo "llvm-cov-$(CLANG_MAJOR) gcov"; \
	elif command -v llvm-cov >/dev/null 2>&1; then echo "llvm-cov gcov"; \
	elif command -v xcrun >/dev/null 2>&1; then echo "xcrun llvm-cov gcov"; \
	else echo gcov; fi)
else
GCC_MAJOR := $(shell $(CC) -dumpversion 2>/dev/null | cut -d. -f1)
GCOV := $(shell \
	if command -v gcov-$(GCC_MAJOR) >/dev/null 2>&1; then echo gcov-$(GCC_MAJOR); \
	else echo gcov; fi)
endif
endif

C_FLAGS=-I. -Wall -Wextra -Werror -g -O0 -fprofile-arcs -ftest-coverage
CPP_FLAGS=-std=c++11 -Wall

LIB_DIR=src
BUILD_DIR=build

INCLUDES=\
    -I$(LIB_DIR)\

.PHONY: help tests tests-unsigned-char tests-sanitize m0-check clean clean-all coverage version fuzz fuzz-parsekey fuzz-parse fuzz-buf2argv examples example validate prerelease funcsizes sizes size-report lint check-symlinks arduino codeql tests-cpp symcheck tests-profiles tests-compile tests-config clean-cache cpp-examples sdk-examples check tests-release fuzz-release gh-settings release hw-esp32s3 pages pages-check

#=======================================================================
# Default target: print available targets
help:
	@echo "xelp build targets:"
	@echo ""
	@echo "  make validate     Lint + build + run tests + build examples (pre-push check)"
	@echo "  make prerelease   Validate + cross-build sizes + update README tables"
	@echo "  make tests        Build + run unit tests with coverage"
	@echo "  make tests-unsigned-char  Run unit tests built with -funsigned-char"
	@echo "  make tests-cpp    C++ wrapper tests: g++ and clang++, C++11/17, freestanding, Arduino stub"
	@echo "  make tests-profiles  Unit tests rebuilt in other feature profiles (tests/profiles/)"
	@echo "  make tests-sanitize  C and C++ unit suites (and every profile) under ASan + UBSan"
	@echo "  make tests-compile   Positive and negative compile tests (tests/compile/)"
	@echo "  make tests-config    Switch spellings (=0 is off) and app/library settings mismatch (tests/config/)"
	@echo "  make symcheck     Fail on any undefined symbol in standalone xelp.o (SYMCHECK_ARGS=\"--strict --m0\")"
	@echo "  make m0-check     Cortex-M0: symcheck --m0 plus freestanding C and C++ links (Docker)"
	@echo "  make examples     Build all examples (no interactive launch)"
	@echo "  make example      Build + run the posix ncurses demo (interactive)"
	@echo "  make coverage     Tests + coverage summary"
	@echo "  make funcsizes    Per-function compiled sizes (x86-32, ARM32)"
	@echo "  make sizes        Feature profile compiled sizes (ARM + host)"
	@echo "  make size-report  Every architecture: code and RAM, build/sizes.json + .md (Docker)"
	@echo "  make version      Extract and print library version"
	@echo "  make fuzz         Run fuzz tests (requires clang + libFuzzer)"
	@echo "  make fuzz-release Release fuzz campaign: each harness FUZZ_RELEASE_TIME s (default 1800)"
	@echo "  make tests-release Release-script resume tests (stubs, offline)"
	@echo "  make hw-esp32s3   Flash an ESP32-S3 and check its USB + BLE consoles (board attached)"
	@echo "  make pages        Rebuild the generated site guides and live demo HTML"
	@echo "  make lint         Run cppcheck static analysis on src + examples"
	@echo "  make check        gh-settings + validate + pages + arduino + sdk-examples + m0-check + codeql (run before pushing)"
	@echo "  make gh-settings  GitHub settings CI needs: CodeQL default setup off, required checks match (gh)"
	@echo "  make arduino      Compile Arduino examples on the pinned matrix + arduino-lint (slow first run)"
	@echo "  make sdk-examples ESP-IDF, Pico SDK and bare-metal C++ examples in pinned Docker images"
	@echo "  make cpp-examples examples/cpp checks: identical commands, transcript, coverage"
	@echo "  make codeql       CodeQL c-cpp + actions with the shared config (fails on any finding)"
	@echo "  make clean        Remove build artifacts (keeps the pinned tool caches)"
	@echo "  make clean-cache  Remove the pinned tool caches (Arduino cores, arduino-lint)"
	@echo "  make clean-all    Remove all build artifacts including examples"
	@echo ""

# all object files go in build/
$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

#=======================================================================
#build unit tests in /tests folder
TEST_DIR=tests

OBJ_TESTS=\
    $(BUILD_DIR)/xelp.o\
    $(BUILD_DIR)/jumpbug_unit_test_fw.o\
    $(BUILD_DIR)/xelp_unit_tests.o

# The objects depend on the compiler and flags through this stamp, so a
# build with another CC (CC=clang make tests) never links stale objects.
CC_STAMP=$(BUILD_DIR)/cc.stamp
$(CC_STAMP): FORCE | $(BUILD_DIR)
	@echo '$(CC) $(C_FLAGS)' | cmp -s - $@ || echo '$(CC) $(C_FLAGS)' > $@
FORCE:
.PHONY: FORCE

$(BUILD_DIR)/xelp.o: $(LIB_DIR)/xelp.c $(LIB_DIR)/xelp.h $(LIB_DIR)/xelpcfg.h $(CC_STAMP) | $(BUILD_DIR)
	$(CC) $(C_FLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/jumpbug_unit_test_fw.o: $(TEST_DIR)/jumpbug_unit_test_fw.c $(CC_STAMP) | $(BUILD_DIR)
	$(CC) $(C_FLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/xelp_unit_tests.o: $(TEST_DIR)/xelp_unit_tests.c $(LIB_DIR)/xelp.h $(LIB_DIR)/xelpcfg.h $(CC_STAMP) | $(BUILD_DIR)
	$(CC) $(C_FLAGS) $(INCLUDES) -c $< -o $@

tests: $(OBJ_TESTS)
	$(CC) $(C_FLAGS) $(INCLUDES) $(OBJ_TESTS) -o $(BUILD_DIR)/xelp_unit_tests.out
	@# Counters from an older build of xelp.o do not match a rebuilt object
	@# (gcov reports "GCOV_TAG_COUNTER_ARCS mismatch" and a bogus percentage),
	@# so every run starts from fresh counters.
	@find $(BUILD_DIR) -maxdepth 1 -name '*.gcda' -delete
	@$(BUILD_DIR)/xelp_unit_tests.out
	@$(GCOV) -b -o $(BUILD_DIR) $(LIB_DIR)/xelp.c
	@mv -f *.gcov $(BUILD_DIR)/ 2>/dev/null || true

#-----------------------------------------------------------------------
# Unsigned-char build of the test suite.
#
# Plain `char` signedness is implementation-defined.  x86 and Apple ARM64
# default to signed, so the normal matrix (Linux/macOS x GCC/Clang) never
# exercises the unsigned-char case -- which is the default on most ARM
# Linux and embedded MCU toolchains.  Issue #18 (history recall needing
# 3+ UP presses) was exactly this class of bug and was invisible to CI.
#
# Built into a separate object dir so it cannot collide with the coverage
# instrumented objects from the `tests` target.
UC_DIR=$(BUILD_DIR)/unsigned-char
UC_FLAGS=-I. -Wall -Wextra -Werror -g -O0 -funsigned-char

tests-unsigned-char:
	@mkdir -p $(UC_DIR)
	$(CC) $(UC_FLAGS) $(INCLUDES) -DXELP_TEST_LOG='"$(UC_DIR)/xelp-test-log.yaml"' \
		$(LIB_DIR)/xelp.c $(TEST_DIR)/jumpbug_unit_test_fw.c $(TEST_DIR)/xelp_unit_tests.c \
		-o $(UC_DIR)/xelp_unit_tests_uc.out
	@$(UC_DIR)/xelp_unit_tests_uc.out

#-----------------------------------------------------------------------
# The unit suite rebuilt in other feature profiles.  Each directory under
# tests/profiles/ holds an xelp_ovr.h; the suite's #ifdefs pick the cases
# that apply.  No coverage instrumentation (the main `tests` run owns that).
PROFILE_DIRS=$(wildcard $(TEST_DIR)/profiles/*)

tests-profiles: tests-terminal-profiles
	@for d in $(PROFILE_DIRS); do \
		n=$$(basename $$d); mkdir -p $(BUILD_DIR)/profiles/$$n; \
		echo "--- unit tests, profile $$n ---"; \
		$(CC) -I. -Wall -Wextra -Werror -g -O0 -DXELP_CONFIG_OVERRIDE -I$$d $(INCLUDES) \
			$(LIB_DIR)/xelp.c $(TEST_DIR)/jumpbug_unit_test_fw.c $(TEST_DIR)/xelp_unit_tests.c \
			-o $(BUILD_DIR)/profiles/$$n/xelp_unit_tests.out || exit 1; \
		(cd $(BUILD_DIR)/profiles/$$n && ./xelp_unit_tests.out > run.log 2>&1); rc=$$?; \
		grep -E "^Total|passed|failed" $(BUILD_DIR)/profiles/$$n/run.log; \
		if [ $$rc -ne 0 ]; then echo "FAIL: profile $$n exited $$rc (log: $(BUILD_DIR)/profiles/$$n/run.log)"; exit 1; fi; \
	done

.PHONY: tests-terminal-profiles
tests-terminal-profiles:
	@mkdir -p $(BUILD_DIR)/terminal-profiles
	@set -e; dir=$(BUILD_DIR)/terminal-profiles; \
	for profile in key-only thr-only no-cli no-key no-thr cli-only full cr-only lf-only lf-default; do \
		case $$profile in \
			key-only) disabled='CLI THR';; \
			thr-only) disabled='CLI KEY';; \
			no-cli) disabled=CLI;; no-key) disabled=KEY;; no-thr) disabled=THR;; \
			cli-only) disabled='KEY THR';; *) disabled='';; \
		esac; \
		{ for mode in $$disabled; do echo "#undef XELP_ENABLE_$$mode"; done; \
		  case $$profile in cr-only|lf-default) echo '#undef XELP_ENTER_LF';; esac; \
		  case $$profile in lf-only|lf-default) echo '#undef XELP_ENTER_CR';; esac; \
		} > $$dir/xelp_ovr.h; \
		$(CC) -std=c89 -pedantic -Wall -Wextra -Werror -DXELP_CONFIG_OVERRIDE -I$$dir $(INCLUDES) \
			$(LIB_DIR)/xelp.c $(TEST_DIR)/xelp_terminal_profiles.c -o $$dir/$$profile; \
		$$dir/$$profile > $$dir/$$profile.log || { cat $$dir/$$profile.log; echo "FAIL: terminal profile $$profile"; exit 1; }; \
		echo "--- terminal profile $$profile: $$(grep -c '^PASS' $$dir/$$profile.log) checks passed ---"; \
	done

#-----------------------------------------------------------------------
# The C suite (default, unsigned char, every profile) and the C++ suite
# under AddressSanitizer + UndefinedBehaviorSanitizer, every report fatal.
# Catches out-of-bounds and uninitialized-index bugs in tests and core that
# the plain builds pass silently.  SAN_CC / SAN_CXX pick the compiler.
tests-sanitize:
	@bash tools/sanitize-tests.sh

#-----------------------------------------------------------------------
# Compile tests: files that must build, and files that must fail to build
# (for example a 0.3.x callback passed to a 0.4.0 setter).
tests-compile:
	@bash tools/compile-tests.sh

# Settings tests that need their own flags: every spelling of every on/off
# switch, and applications built with other settings than xelp.o, which
# XelpInit must refuse without writing (issue #36).
tests-config:
	@bash tools/config-tests.sh

#-----------------------------------------------------------------------
# C++ wrapper tests.  Needs a real GCC (brew install gcc on macOS, where
# g++ is Apple clang) and clang++.  See tools/cpp-check.sh.
tests-cpp:
	@BUILD_DIR=$(BUILD_DIR) bash tools/cpp-check.sh

#-----------------------------------------------------------------------
# Undefined-symbol check for standalone, non-instrumented xelp.o objects
# (-ffreestanding -fno-stack-protector) across tools/profiles.txt and
# -O0/-Os/-O2/-O3.  Strict: any undefined symbol fails.  Add --m0 for the
# Cortex-M0 objects (Docker), as `make check` and the release do.
SYMCHECK_ARGS ?= --strict
symcheck:
	@bash tools/symcheck.sh $(SYMCHECK_ARGS)

coverage: tests
	@echo "--- Coverage Summary ---"
	@$(GCOV) -b -o $(BUILD_DIR) $(LIB_DIR)/xelp.c 2>/dev/null | grep -E "File|Lines|Branches|Taken"
	@mv -f *.gcov $(BUILD_DIR)/ 2>/dev/null || true
	@echo "See $(BUILD_DIR)/xelp.c.gcov for line-by-line details (gcov -b)"

version:
	@mkdir -p $(BUILD_DIR)
	@$(CC) tools/extract_version.c -I$(LIB_DIR) -o $(BUILD_DIR)/extract_version
	@$(BUILD_DIR)/extract_version $(BUILD_DIR)/xelp_version.yaml
	@cat $(BUILD_DIR)/xelp_version.yaml

#=======================================================================
# Build examples (build-only, no interactive launch)
# posix-simple requires ncurses

examples:
	@echo "--- Building posix-simple ---"
	$(MAKE) -C examples/posix-simple BUILD_DIR=../../build/examples/posix-simple build
	@echo "--- Building cpp/posix ---"
	$(MAKE) -C examples/cpp/posix BUILD=../../../build/examples/cpp-posix
	@echo "--- Building scripting ---"
	$(MAKE) -C examples/scripting BUILD_DIR=../../build/examples/scripting build
	@echo "--- Building posix-argv ---"
	$(MAKE) -C examples/posix-argv BUILD_DIR=../../build/examples/posix-argv build
	@echo "--- All examples built ---"

# Build and run the posix ncurses demo (interactive)
example:
	$(MAKE) -C examples/posix-simple BUILD_DIR=../../build/examples/posix-simple

#=======================================================================
# Static analysis with cppcheck

lint:
	@if command -v cppcheck >/dev/null 2>&1; then \
		echo "--- cppcheck: src + examples (C) ---"; \
		cppcheck --enable=warning,performance,portability \
			--error-exitcode=1 \
			--suppress=missingIncludeSystem \
			-I src \
			src/ examples/posix-simple/ examples/scripting/ examples/posix-argv/ || exit 1; \
		echo "--- cppcheck: examples (C++) ---"; \
		cppcheck --enable=warning,performance,portability \
			--error-exitcode=1 \
			--suppress=missingIncludeSystem \
			-I src \
			--language=c++ \
			examples/cpp/posix/platform.cpp examples/cpp/posix/commands.cpp || exit 1; \
		echo "--- cppcheck passed ---"; \
	else \
		echo "--- cppcheck not found, skipping lint (install: brew/apt install cppcheck) ---"; \
	fi
	@bash tools/script-lint.sh
	@python3 tools/xelp_parser_sm_gen.py --check $(LIB_DIR)/xelp.c
	@python3 tools/readme-links-check.py

#=======================================================================
# Repository hygiene.  The Arduino Library Manager rejects any release that
# contains a symlink (rule LS005); 0.3.1-0.3.5 were never indexed because of
# symlinks under examples/.  Fail fast if one is ever tracked again.
check-symlinks:
	@LINKS=$$(git ls-files -s | awk '$$1 == "120000" { print $$4 }'); \
	if [ -n "$$LINKS" ]; then \
		echo "FAIL: tracked symlinks block Arduino Library Manager indexing:"; \
		echo "$$LINKS" | sed 's/^/  /'; exit 1; \
	fi; echo "--- no tracked symlinks ---"

#=======================================================================
# Arduino gate: every Arduino example on the pinned matrix in
# tools/arduino-matrix.txt, isolated under build/arduino/, plus strict
# arduino-lint.  Not part of validate (needs board cores); the release
# script runs it.  ARDUINO_FILTER=<env-or-sketch> builds a subset.
arduino:
	@bash tools/arduino-check.sh $(ARDUINO_FILTER)

#=======================================================================
# CodeQL gate: same config and query suites as .github/workflows/codeql.yml.
codeql:
	@bash tools/codeql-check.sh

# Trace the full profile once. Tracing the compiler and feature test matrix
# together can create duplicate functions in one CodeQL database (#2).
.PHONY: codeql-build
codeql-build: $(OBJ_TESTS)
	$(CXX) $(CPP_FLAGS) -Wextra -Wpedantic -Werror -fno-exceptions -fno-rtti \
		$(INCLUDES) -I$(TEST_DIR) -I$(TEST_DIR)/cpp/arduino_stub \
		-c $(TEST_DIR)/xelp_cpp_tests.cpp -o $(BUILD_DIR)/xelp_cpp_tests.o

#=======================================================================
# examples/cpp: shared commands identical everywhere, PORT: markers, host
# transcript with 100% coverage of commands.cpp, the posix example end to
# end, and the BLE handoff tests.  Part of validate.
cpp-examples:
	@bash tools/cpp-examples-check.sh

# ESP-IDF, Pico SDK and bare-metal C++ examples, built against this
# checkout in pinned Docker images.  Not part of validate (Docker, large
# images); `make check` and the release run it.
sdk-examples:
	@bash tools/sdk-examples.sh $(SDK_FILTER)

#=======================================================================
# make check -- everything that predicts the cloud result, before pushing:
# the GitHub settings CI depends on, validate, the Arduino matrix, the SDK
# examples, the Cortex-M0 links and CodeQL, stopping at the first failure.
check:
	@$(MAKE) --no-print-directory gh-settings
	@$(MAKE) --no-print-directory validate
	@$(MAKE) --no-print-directory pages-check
	@$(MAKE) --no-print-directory arduino
	@$(MAKE) --no-print-directory sdk-examples
	@$(MAKE) --no-print-directory m0-check
	@$(MAKE) --no-print-directory codeql
	@echo ""
	@echo "=== make check passed: gh-settings + validate + pages-check + arduino + sdk-examples + m0-check + codeql ==="

# GitHub settings that CI depends on (read-only, needs gh): CodeQL default
# setup off, and branch protection requiring exactly the jobs in
# tools/release-required-checks.txt.  First in `make check` and in the
# release preflight, so a settings mismatch fails here, not in CI.
gh-settings:
	@bash tools/gh-settings-check.sh

# Cortex-M0 in the cross-build image: xelp.o has zero undefined symbols in
# every profile and optimization level, and two apps (C, and C++ with
# cmd<&fn>) link with -nostdlib and no -lgcc.  Report: build/linksize/report.txt.
m0-check:
	@bash tools/crossbuild.sh --image
	@bash tools/symcheck.sh --strict --m0
	@bash tools/linksize.sh

#=======================================================================
# Local validation: lint + tests + examples build (no Docker, no release)
# Use this for day-to-day development before pushing.

#=======================================================================
# Release-script resume tests: tools/release.sh state logic against
# stub gh/curl/make/docker/pio/compote and a throwaway local origin.
# Offline, a few seconds; never touches this repository's refs.
tests-release:
	@bash tests/release/run_release_tests.sh

# Site pages generated from docs/ (terminal, quickstart, porting): edit the
# Markdown, then `make pages`.  pages-check (part of make check) fails if a
# page no longer matches its source.  Needs Python-Markdown.
pages:
	@python3 tools/build_pages.py
pages-check:
	@python3 tools/build_pages.py --check

# Hardware checks on an attached ESP32-S3 (tests/hardware/esp32s3/README.md):
# flashes examples/cpp/esp32-arduino-ble, then checks USB serial and BLE.
# Pass options with HW_ARGS, e.g. make hw-esp32s3 HW_ARGS=--no-flash
hw-esp32s3:
	@bash tests/hardware/esp32s3/run.sh $(HW_ARGS)

# The release (tools/release.md): questions first, then unattended
# from the release branch to published.
release:
	@bash tools/release.sh

# Reads the logs of the runs it depends on, so it runs after them, also
# under make -j, and a standalone `make io-contract` makes fresh ones.
.PHONY: io-contract
io-contract: tests tests-profiles tests-cpp
	@python3 tools/check_terminal_rules.py --build-dir $(BUILD_DIR)

validate: check-symlinks lint tests tests-unsigned-char tests-profiles tests-sanitize tests-compile tests-config tests-cpp symcheck examples cpp-examples tests-release io-contract
	@echo ""
	@echo "--- Coverage gate ---"
	@echo "  ($(CC), $(GCOV))"
	@REPORT=$$($(GCOV) -b -o $(BUILD_DIR) $(LIB_DIR)/xelp.c 2>/dev/null); \
	mv -f *.gcov $(BUILD_DIR)/ 2>/dev/null || true; \
	LINE_PCT=$$(echo "$$REPORT" | grep "Lines executed" | head -1 | grep -o '[0-9]*\.[0-9]*'); \
	BRANCH_PCT=$$(echo "$$REPORT" | grep "Taken at least once" | head -1 | grep -o '[0-9]*\.[0-9]*'); \
	echo "  Lines:    $${LINE_PCT}%"; \
	echo "  Branches: $${BRANCH_PCT}% taken at least once"; \
	if [ -z "$$LINE_PCT" ] || [ -z "$$BRANCH_PCT" ]; then echo "FAIL: no coverage figures from $(GCOV) (a failure, not a pass)"; exit 1; fi; \
	awk -v l="$$LINE_PCT" 'BEGIN { exit !(l >= 100.0) }' || { echo "FAIL: line coverage < 100%"; exit 1; }; \
	awk -v b="$$BRANCH_PCT" 'BEGIN { exit !(b >= 96.0) }' || { echo "FAIL: branch coverage < 96%"; exit 1; }
	@echo ""
	@echo "=== Validation passed: lint + tests + coverage + examples build clean ==="

#=======================================================================
# Pre-release: validate + cross-compile sizes + update README tables
# Requires Docker for the cross-build step.

prerelease: validate
	@echo ""
	@echo "--- Cross-compiling all targets (Docker required) ---"
	bash tools/crossbuild.sh
	@echo ""
	@echo "--- Updating size tables in README.md and pages/index.html ---"
	bash tools/update_sizes.sh
	@echo ""
	@echo "=== Pre-release complete: tests passed, sizes updated ==="

#=======================================================================
# Fuzz testing (requires clang with libFuzzer + ASan + UBSan)
# Override FUZZ_CC for your system, e.g.: make fuzz FUZZ_CC=clang
FUZZ_CC ?= /usr/local/opt/llvm/bin/clang
FUZZ_FLAGS = -fsanitize=fuzzer,address,undefined -g -O1 -I$(LIB_DIR)
FUZZ_DIR = tests/fuzz
FUZZ_TIME ?= 60

# New inputs, crash artifacts and logs go under build/fuzz/ so the tracked
# seed corpora in tests/fuzz/corpus_* stay unchanged.  libFuzzer writes
# discoveries to the first corpus directory and only reads the others.
FUZZ_OUT = $(BUILD_DIR)/fuzz

define FUZZ_RULE
fuzz-$(1): | $$(BUILD_DIR)
	@mkdir -p $$(FUZZ_OUT)/corpus_$(1) $$(FUZZ_OUT)/artifacts_$(1)
	$$(FUZZ_CC) $$(FUZZ_FLAGS) $$(LIB_DIR)/xelp.c $$(FUZZ_DIR)/fuzz_$(1).c \
		-o $$(BUILD_DIR)/fuzz_$(1)
	@mkdir -p $$(FUZZ_DIR)/corpus_$(1)
	$$(BUILD_DIR)/fuzz_$(1) $$(FUZZ_OUT)/corpus_$(1) $$(FUZZ_DIR)/corpus_$(1) \
		-artifact_prefix=$$(FUZZ_OUT)/artifacts_$(1)/ -max_total_time=$$(FUZZ_TIME)
endef
$(eval $(call FUZZ_RULE,parsekey))
$(eval $(call FUZZ_RULE,parse))
$(eval $(call FUZZ_RULE,buf2argv))

fuzz: fuzz-parsekey fuzz-parse fuzz-buf2argv

# Fuzz campaign: each harness in FUZZ_RELEASE_HARNESSES for
# FUZZ_RELEASE_TIME seconds, sanitizer reports fatal
# (-fno-sanitize-recover=all), logs in build/fuzz/release-<harness>.log.
# Fails on a crash, timeout, leak or any sanitizer report.  CI runs it on
# every PR, one minute per harness (ci.yml, fuzz job); run the default
# 30-minute campaign by hand after a parser change.
FUZZ_RELEASE_TIME ?= 1800
FUZZ_RELEASE_HARNESSES = parse parsekey buf2argv
fuzz-release: | $(BUILD_DIR)
	@mkdir -p $(FUZZ_OUT)
	@echo "fuzz-release: $$($(FUZZ_CC) --version | head -1); $(FUZZ_RELEASE_TIME)s per harness"
	@for h in $(FUZZ_RELEASE_HARNESSES); do \
		log=$(FUZZ_OUT)/release-$$h.log; \
		echo "--- fuzz-$$h: $(FUZZ_RELEASE_TIME)s (log: $$log) ---"; \
		start=$$(date +%s); \
		if ! $(MAKE) --no-print-directory fuzz-$$h FUZZ_TIME=$(FUZZ_RELEASE_TIME) \
			FUZZ_FLAGS="$(FUZZ_FLAGS) -fno-sanitize-recover=all" > $$log 2>&1; then \
			tail -40 $$log; echo "FAIL: fuzz-$$h crashed or failed (log: $$log, artifacts: $(FUZZ_OUT)/artifacts_$$h/)"; exit 1; \
		fi; \
		if grep -E "runtime error:|ERROR: [A-Za-z]*Sanitizer|SUMMARY: [A-Za-z]*Sanitizer|ERROR: libFuzzer" $$log; then \
			echo "FAIL: sanitizer report in $$log"; exit 1; \
		fi; \
		echo "  fuzz-$$h: clean, $$(( $$(date +%s) - start ))s, $$(ls $(FUZZ_OUT)/corpus_$$h | wc -l | tr -d ' ') corpus files"; \
	done
	@echo "=== fuzz-release passed: $(FUZZ_RELEASE_HARNESSES) ==="

#=======================================================================
# Per-function compiled sizes (x86-32 and ARM32 if available)
funcsizes:
	@bash tools/funcsizes.sh

#=======================================================================
# Feature profile compiled sizes (ARM Cortex-M0 via Docker + host GCC)
sizes:
	@bash dev/size_profiles.sh

# Code and RAM for every cross-compiled architecture, compared with the
# previous release in dev/sizes/.  Writes build/sizes.csv, build/sizes.json
# and build/sizes.md.  Size is reported, not enforced.
size-report:
	@bash tools/crossbuild.sh

#=======================================================================
# clean -- wipe build artifacts (src/ stays clean).  Keeps the downloaded,
# pinned tool caches (build/arduino: board cores, build/tools: arduino-lint),
# which take minutes and gigabytes to fetch again; `make clean-cache` drops them.
CACHE_DIRS = arduino tools
clean:
	-@if [ -d $(BUILD_DIR) ]; then \
		find $(BUILD_DIR) -mindepth 1 -maxdepth 1 $(foreach d,$(CACHE_DIRS),! -name $(d)) -exec rm -rf {} + ; \
	fi
	-rm -f *.gcov *.gcda *.gcno

clean-cache:
	-rm -rf $(foreach d,$(CACHE_DIRS),$(BUILD_DIR)/$(d))

# clean-all -- clean tests + all examples
clean-all: clean
	-$(MAKE) -C examples/posix-simple BUILD_DIR=../../build/examples/posix-simple clean
	-$(MAKE) -C examples/cpp/posix BUILD=../../../build/examples/cpp-posix clean
	-$(MAKE) -C examples/scripting BUILD_DIR=../../build/examples/scripting clean
	-$(MAKE) -C examples/posix-argv BUILD_DIR=../../build/examples/posix-argv clean

