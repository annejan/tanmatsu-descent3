# SPDX-FileCopyrightText: 2024 Nicolai Electronics
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
#
# From tanmatsu-rct: the Makefile of tanmatsu-port-kit's examples/minimal,
# by way of tanmatsu-homm2, for the Tanmatsu only, with the badge targets from port-kit.mk.
# There are no flash, flashmonitor, erase or monitor targets of its own: a
# Tanmatsu app goes on the badge over badgelink, never over a serial port.

# Device parameters
DEVICE ?= tanmatsu

# Application metadata
APP_SLUG ?= com.annejan.descent3
APP_TITLE ?= Descent 3 engine test
APP_REVISION ?= 1
APP_DIR ?= /int/apps/$(APP_SLUG)

# Build parameters
# PLAY=1: the game for a person, with keys and sound; without it the engine flies by script and measures. Its plugin goes
# on the card as d3play.plg.
PLAY ?= 0
ifeq ($(PLAY), 1)
VARIANT := -play
VARIANT_SDKCONFIG := ;sdkconfigs/play
APP_SLUG := com.annejan.descent3.play
APP_TITLE := Descent 3
PLAY_PARAMS := -DD3_PLAY=ON -DD3_PLUGIN_AREA_KB=7680
endif
# RELEASE=1: PLAY=1 for the app repository. It has its own name, finds its files in the app's folder too, and does not
# read the tests' settings (d3play.txt). `make release` builds it and puts its files in dist/.
RELEASE ?= 0
ifeq ($(RELEASE), 1)
VARIANT := -release
VARIANT_SDKCONFIG := ;sdkconfigs/play
APP_TITLE := Descent 3
# TEST_VOLUME=0: the release for a test at night, with that volume in percent and nothing else changed
TEST_VOLUME ?=
# KEYS_TEST=1: the release with a player of keys from a file in the app (port/play/d3_keys.c); the engine is the same
KEYS_TEST ?= 0
PLAY_PARAMS := -DD3_PLAY=ON -DD3_RELEASE=ON -DD3_PLUGIN_AREA_KB=7680 -DD3_TEST_VOLUME=$(TEST_VOLUME) -DD3_KEYS_TEST=$(KEYS_TEST)
endif
IDF_VERSION ?= v6.0.2
BUILD ?= build/$(DEVICE)$(VARIANT)
SDKCONFIG_DEFAULTS ?= sdkconfigs/general;sdkconfigs/$(DEVICE)$(VARIANT_SDKCONFIG)
SDKCONFIG ?= sdkconfig_$(DEVICE)$(VARIANT)

# SDK: a .IDF_PATH file, then ./esp-idf, then an EIM install
IDF_PATH ?= $(shell if [ -f .IDF_PATH ]; then cat .IDF_PATH; elif [ -d "`pwd`/esp-idf" ]; then echo "`pwd`/esp-idf"; else echo '$(HOME)/.espressif/$(IDF_VERSION)/esp-idf'; fi)
IDF_TOOLS_PATH ?= $(shell if [ -f .IDF_TOOLS_PATH ]; then cat .IDF_TOOLS_PATH; elif [ -d "`pwd`/esp-idf-tools" ]; then echo "`pwd`/esp-idf-tools"; else echo '$(HOME)/.espressif/tools'; fi)
IDF_SOURCE ?= $(shell if [ -f .IDF_PATH ] || [ -d "`pwd`/esp-idf" ]; then echo '$(IDF_PATH)/export.sh'; else echo '$(HOME)/.espressif/tools/activate_idf_$(IDF_VERSION).sh'; fi)
IDF_EXPORT_QUIET ?= 1
# Fewer compiler jobs at a time: make build NINJA_FLAGS=-j5. The environment
# variable IDF_CCACHE_ENABLE=1 makes a second full build short.
NINJA_FLAGS ?=
IDF_GITHUB_ASSETS ?= dl.espressif.com/github_assets

MAKEFLAGS += --silent
SHELL := /usr/bin/env bash

ifeq ($(DEVICE), tanmatsu)
IDF_TARGET ?= esp32p4
else
$(error "This port runs on the Tanmatsu only: DEVICE=tanmatsu")
endif

IDF_PARAMS := -B $(BUILD) -DDEVICE=$(DEVICE) -DSDKCONFIG_DEFAULTS="$(SDKCONFIG_DEFAULTS)" -DSDKCONFIG=$(SDKCONFIG) -DIDF_TARGET=$(IDF_TARGET) $(PLAY_PARAMS)

export IDF_PATH
export IDF_TOOLS_PATH
export IDF_GITHUB_ASSETS
export IDF_EXPORT_QUIET

.PHONY: all
all: build

.PHONY: check-sdk
check-sdk:
	@if test -d $(IDF_PATH); then \
		printf '%s\n' "ESP-IDF $(IDF_VERSION) found!"; \
	else \
		printf 'ESP-IDF SDK not found. %s\n' "Install ESP-IDF $(IDF_VERSION) and put its path in .IDF_PATH." >&2; \
		exit 1; \
	fi

.PHONY: build
build: check-sdk
ifeq ($(NINJA_FLAGS),)
	source "$(IDF_SOURCE)" >/dev/null && idf.py $(IDF_PARAMS) build
else
	source "$(IDF_SOURCE)" >/dev/null && idf.py $(IDF_PARAMS) reconfigure && nice ninja -C $(BUILD) $(NINJA_FLAGS) all
endif

.PHONY: reconfigure
reconfigure: check-sdk
	source "$(IDF_SOURCE)" >/dev/null && idf.py $(IDF_PARAMS) reconfigure

.PHONY: menuconfig
menuconfig:
	source "$(IDF_SOURCE)" && idf.py $(IDF_PARAMS) menuconfig

.PHONY: size
size:
	source "$(IDF_SOURCE)" && idf.py $(IDF_PARAMS) size

# An existing sdkconfig_<device> wins over the fragments: delete it with the
# build folder.
.PHONY: clean
clean:
	rm -rf $(BUILD)
	rm -f sdkconfig_*

.PHONY: fullclean
fullclean: clean
	rm -rf build managed_components

APP_EXECUTABLE ?= descent3.bin

# What a player gets: the app, the engine that belongs to this one build of it, and the engine's own texts
.PHONY: release
release:
	$(MAKE) build RELEASE=1
	mkdir -p dist
	cp build/$(DEVICE)-release/application.bin dist/descent3.bin
	cp build/$(DEVICE)-release/d3.plg build/$(DEVICE)-release/d3-tanmatsu.hog dist/
	cd dist && sha256sum descent3.bin d3.plg d3-tanmatsu.hog

include port-kit/port-kit.mk
