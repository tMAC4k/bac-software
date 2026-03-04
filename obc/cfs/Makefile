# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — cFS GNU Make Wrapper
#
# Convenience wrapper around CMake for the BAC cFS mission build.
# Adapted from cfe/cmake/Makefile.sample for the BAC directory layout.
#
# Targets:
#   prep       — Run CMake to configure (or reconfigure) the build tree
#   all        — Build all cFS targets
#   install    — Install to $(O)/exe
#   clean      — Clean build artifacts (keeps build tree)
#   distclean  — Remove entire build tree
#   test       — Run unit tests (native builds only)
#
# Variables:
#   O          — Build output directory     (default: build)
#   BUILDTYPE  — CMake build type           (default: debug)
#   SIMULATION — Set to "native" for host   (default: empty)

O ?= build
BUILDTYPE ?= debug
INSTALLPREFIX ?= /exe
DESTDIR ?= $(O)

ifeq ($(filter /%, $(DESTDIR)),)
DESTDIR := $(CURDIR)/$(DESTDIR)
endif

PREP_OPTS :=

ifneq ($(BUILDTYPE),)
PREP_OPTS += -DCMAKE_BUILD_TYPE=$(BUILDTYPE)
endif

ifneq ($(INSTALLPREFIX),)
PREP_OPTS += -DCMAKE_INSTALL_PREFIX=$(INSTALLPREFIX)
endif

ifneq ($(SIMULATION),)
PREP_OPTS += -DSIMULATION=$(SIMULATION)
endif

LOCALTGTS := prep all clean install distclean test
OTHERTGTS := $(filter-out $(LOCALTGTS),$(MAKECMDGOALS))

.PHONY: $(LOCALTGTS) $(OTHERTGTS)

prep $(O)/.prep:
	mkdir -p "$(O)"
	(cd "$(O)" && cmake $(PREP_OPTS) "$(CURDIR)")
	echo "$(PREP_OPTS)" > "$(O)/.prep"

all:
	$(MAKE) --no-print-directory -C "$(O)" mission-all

install:
	$(MAKE) --no-print-directory -C "$(O)" DESTDIR="$(DESTDIR)" mission-install

clean:
	$(MAKE) --no-print-directory -C "$(O)" mission-clean

distclean:
	rm -rf "$(O)"

test:
	(cd $(O)/native/default_cpu1 && ctest -O ctest.log)

$(filter-out prep distclean,$(LOCALTGTS)): $(O)/.prep
