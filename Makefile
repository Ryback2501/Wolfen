# Wolfen build wrapper around CMake. Works under bash on Linux, macOS and Windows (Git Bash).
#   make deps   configure, fetch and build the third-party libraries
#   make build  build everything and stage the game into dist/
#   make test   build and run the unit tests
#   make run    build, then start the game from dist/ (pass options with ARGS="...")
#   make lint   check formatting (clang-format) and code (clang-tidy) of our own code
#   make fmt    format our own code in place

SHELL := bash
BUILD_DIR := build
DIST_DIR := dist
CONFIG := Release

# Ninja on Linux and macOS; on Windows CMake picks the installed Visual Studio.
ifeq ($(OS),Windows_NT)
  GENERATOR :=
  EXE := .exe
else
  GENERATOR := -G Ninja
  EXE :=
endif

CMAKE_CONFIGURE := cmake -S . -B $(BUILD_DIR) $(GENERATOR) \
  -DCMAKE_BUILD_TYPE=$(CONFIG) -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
CMAKE_BUILD := cmake --build $(BUILD_DIR) --config $(CONFIG) --parallel

# Our own C++ files only, never third-party code. Recursive `=` so the search runs only for the
# targets that use it (lint, fmt), not for every target.
SOURCES = $(shell find engine game tests \( -name '*.cpp' -o -name '*.hpp' \) 2>/dev/null)

# How many files clang-tidy checks at once: one per core. nproc on Linux and Windows (Git Bash),
# sysctl on macOS.
CORES = $(shell nproc 2>/dev/null || sysctl -n hw.ncpu)
# One log per file clang-tidy checks, so the findings of files checked at the same time never mix.
LINT_LOGS := $(BUILD_DIR)/lint-logs

.PHONY: deps build test run lint fmt

deps:
	$(CMAKE_CONFIGURE)
	touch $(CONFIGURED)
	$(CMAKE_BUILD) --target SDL3-static bgfx Catch2WithMain

# Configure once; after that CMake re-configures itself when a CMake file or VERSION changes.
# The marker is written only after a configure that succeeded, so a configure that failed halfway
# (for example a network error while fetching) is run again next time.
CONFIGURED := $(BUILD_DIR)/.configured

$(CONFIGURED):
	$(CMAKE_CONFIGURE)
	touch $(CONFIGURED)

build: $(CONFIGURED)
	$(CMAKE_BUILD)
	cmake --install $(BUILD_DIR) --config $(CONFIG) --prefix $(DIST_DIR)

test: $(CONFIGURED)
	$(CMAKE_BUILD)
	ctest --test-dir $(BUILD_DIR) -C $(CONFIG) --output-on-failure --no-tests=error

run: build
	./$(DIST_DIR)/wolfen$(EXE) $(ARGS)

# clang-tidy runs once per file, headers included: misc-include-cleaner only reports on the file
# clang-tidy is given, never on the headers that file includes. A header has no entry in the
# compile database, so clang-tidy borrows the flags of a source file next to it. CORES files run at
# a time, each into its own log. The largest files start first (`ls -S`), so the slowest one runs
# alongside the others instead of alone at the end. When all runs have ended, the logs of this
# run's files are printed one after another; a finding in any file fails lint.
lint: $(CONFIGURED)
	clang-format --dry-run --Werror $(SOURCES)
	mkdir -p $(LINT_LOGS)
	files='$(SOURCES)'; status=0; \
	ls -S $$files | xargs -n 1 -P $(CORES) bash -c \
	  'clang-tidy -p $(BUILD_DIR) --quiet "$$1" > "$(LINT_LOGS)/$${1//\//_}.log" 2>&1' _ \
	  || status=$$?; \
	for file in $$files; do cat "$(LINT_LOGS)/$${file//\//_}.log"; done; \
	exit $$status

fmt:
	clang-format -i $(SOURCES)
