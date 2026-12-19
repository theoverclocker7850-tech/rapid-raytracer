BARE_METAL ?= 0
BARE_LDFLAGS ?= -static
SOURCES := main.cpp $(wildcard *.h) Makefile

CXXFLAGS ?= -O3 -march=native
BUILD_DIR ?= .

STANDARD := $(BUILD_DIR)/raytracer
PORTABLE := $(BUILD_DIR)/raytracer-bare-metal
PROGRAM := $(if $(filter 1,$(BARE_METAL)),$(PORTABLE),$(STANDARD))
BARE_CXXFLAGS = $(filter-out -march=% -mtune=% -mcpu=%,$(CXXFLAGS))

.PHONY: all bare-metal test benchmark
all: $(PROGRAM)
bare-metal: $(PORTABLE)

$(STANDARD): $(SOURCES)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -pthread main.cpp $(LDFLAGS) $(LDLIBS) -lz -o $@

$(PORTABLE): $(SOURCES)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(BARE_CXXFLAGS) $(BARE_ARCH) -std=c++11 -DBARE_METAL_LINUX \
		-pthread main.cpp $(LDFLAGS) $(BARE_LDFLAGS) $(LDLIBS) -o $@

test: $(PROGRAM)
	RAYTRACER="$(PROGRAM)" python3 test.py

benchmark: $(PROGRAM)
	RAYTRACER="$(PROGRAM)" python3 benchmark.py
