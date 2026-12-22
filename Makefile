.PHONY: all build test test-asan clean help

# Every target resolves to a CMake preset; nothing here knows anything the
# presets don't. BUILD=debug (default) | release | asan
BUILD ?= debug

all: build

help:
	@echo "Targets:  build test test-asan clean"
	@echo "Variable: BUILD=debug (default) | release | asan"

build:
	cmake --preset $(BUILD)
	cmake --build --preset $(BUILD)

test:
	cmake --preset debug
	cmake --build --preset debug
	ctest --preset debug

test-asan:
	cmake --preset asan
	cmake --build --preset asan
	ctest --preset asan

clean:
	rm -rf build
