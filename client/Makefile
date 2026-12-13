MAKEFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
PROJECT_DIR := $(abspath $(MAKEFILE_DIR)/..)
BUILD_DIR ?= $(PROJECT_DIR)/build
CMAKE ?= cmake

main:
	$(CMAKE) -S "$(PROJECT_DIR)" -B "$(BUILD_DIR)"
	$(CMAKE) --build "$(BUILD_DIR)" --target client_main

.PHONY: main clean
clean:
	rm -f "$(MAKEFILE_DIR)main"
