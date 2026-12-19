BARE_METAL ?= 0
SCENE ?= default
BARE_LDFLAGS ?= -static
HEADERS := $(wildcard *.h scenes/*.h studio/*.h)
SOURCES := main.cpp $(HEADERS) Makefile

# GCC calls the Linux ppc64le target powerpc64le in its target triple.
TRIPLE := $(shell $(CXX) -dumpmachine)
CPU := $(patsubst powerpc64le,ppc64le,$(firstword $(subst -, ,$(TRIPLE))))
BASE_x86_64 := -march=x86-64 -mtune=generic
BASE_aarch64 := -march=armv8-a
BASE_ppc64le := -mcpu=power8
BASE_s390x := -march=z196
NATIVE_x86_64 := -march=native
NATIVE_aarch64 := -mcpu=native
NATIVE_ppc64le := -mcpu=native
NATIVE_s390x := -march=native

# Keep cross builds separate so switching compilers cannot reuse a host binary.
ifeq ($(CPU),$(shell uname -m))
BUILD_DIR ?= .
CXXFLAGS ?= -O3 $(NATIVE_$(CPU))
else
BUILD_DIR ?= build/$(CPU)
CXXFLAGS ?= -O3 $(BASE_$(CPU))
endif

STANDARD := $(BUILD_DIR)/raytracer
PORTABLE := $(BUILD_DIR)/raytracer-bare-metal
PROGRAM := $(if $(filter 1,$(BARE_METAL)),$(PORTABLE),$(STANDARD))
BARE_ARCH ?= $(BASE_$(CPU))
STANDARD_FLAGS = $(CXXFLAGS) -std=c++17
BARE_CXXFLAGS = $(filter-out -march=% -mtune=% -mcpu=%,$(CXXFLAGS)) $(BARE_ARCH) -std=c++11 -DBARE_METAL_LINUX
GEOMETRY_TEST := $(PROGRAM)-geometry-test

.PHONY: all bare-metal test benchmark
all: $(PROGRAM)
bare-metal: $(PORTABLE)

$(STANDARD): $(SOURCES)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(STANDARD_FLAGS) -pthread main.cpp $(LDFLAGS) $(LDLIBS) -lz -o $@

$(PORTABLE): $(SOURCES)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(BARE_CXXFLAGS) \
		-pthread main.cpp $(LDFLAGS) $(BARE_LDFLAGS) $(LDLIBS) -o $@

$(GEOMETRY_TEST): tests/geometry.cpp $(HEADERS) Makefile
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(if $(filter 1,$(BARE_METAL)),$(BARE_CXXFLAGS),$(STANDARD_FLAGS)) \
		-pthread $< $(LDFLAGS) $(if $(filter 1,$(BARE_METAL)),$(BARE_LDFLAGS)) $(LDLIBS) -o $@

test: $(PROGRAM) $(GEOMETRY_TEST)
	$(RUNNER) $(GEOMETRY_TEST)
	RAYTRACER="$(PROGRAM)" RUNNER="$(RUNNER)" python3 test.py

benchmark: $(PROGRAM)
	RAYTRACER="$(PROGRAM)" RUNNER="$(RUNNER)" SCENE="$(SCENE)" python3 benchmark.py
