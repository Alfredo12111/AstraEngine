# CPU-only fallback build for systems with GNU Make and no CMake installation.
# Run at project root after python3 tools/bootstrap.py --cpu-only.
B := .build/posix
CXX ?= g++
CXXFLAGS ?= -O2 -DNDEBUG
CPPFLAGS := -I. -isystem .deps -isystem .deps/cgltf-1.15 -isystem .deps/stb-f0569113c93ad095470c54bf34a17b36646bbbb5
COMMON := -std=c++20 -pthread -Wall -Wextra -Wpedantic
SOURCES := scenes/orbital-megastructure/factory.cpp scenes/orbital-megastructure/cage.cpp \
    scenes/orbital-megastructure/spindle.cpp scenes/orbital-megastructure/railway.cpp \
    scenes/orbital-megastructure/decks.cpp scenes/orbital-megastructure/trusses.cpp \
    engine/environment/climate.cpp engine/environment/botany.cpp engine/geometry/exterior.cpp scenes/rt64/site.cpp scenes/rt64/reflector.cpp scenes/rt64/bearings.cpp \
    scenes/rt64/van.cpp \
    scenes/rt64/utilities.cpp \
    scenes/rt64/abandoned.cpp \
    scenes/rt64/works.cpp \
    scenes/rt64/aircraft.cpp \
    scenes/rt64/duga.cpp \
    scenes/rt64/monument.cpp \
    scenes/rt64/forest.cpp \
    scenes/rt64/land.cpp \
    engine/environment/hydrology.cpp \
    engine/geometry/geology.cpp \
    engine/geometry/mineral.cpp \
    scenes/crystal-cavern/basin.cpp \
    scenes/crystal-cavern/minerals.cpp \
    scenes/crystal-cavern/passages.cpp \
    scenes/crystal-cavern/reef.cpp \
    scenes/crystal-cavern/water.cpp \
    scenes/crystal-cavern/cameras.cpp \
    scenes/orbital-megastructure/tours.cpp \
    engine/core/performance.cpp engine/animation/clearance.cpp engine/scene/world.cpp engine/scene/project.cpp engine/geometry/builder.cpp scenes/studio.cpp \
    engine/ascii/grid.cpp engine/ascii/mapper.cpp engine/render/cpu/bvh.cpp engine/assets/import.cpp \
    engine/render/cpu/cpu.cpp engine/render/lighting.cpp engine/platform/output.cpp engine/platform/pacer.cpp engine/platform/ffmpeg.cpp apps/export.cpp apps/archive.cpp apps/preview.cpp apps/studio_link.cpp apps/library.cpp apps/config.cpp apps/app.cpp apps/terminal/terminal.cpp \
    engine/assets/libraries.cpp
OBJS := $(patsubst %.cpp,$(B)/%.o,$(SOURCES))
TESTS := core quality import meridian observatory cavern
BINS := $(addprefix $(B)/test-,$(TESTS))
CLI := $(B)/apps/cli/main.o $(B)/apps/cli/benchmark.o
.PHONY: all check data
.SECONDARY:
all: $(B)/ascii-render data
data:
	@mkdir -p $(B)/scenes
	@cp -R assets presets $(B)/
	@cp scenes/*.json $(B)/scenes/
$(B)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(COMMON) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(B)/ascii-render: $(OBJS) $(CLI)
	$(CXX) $(COMMON) $(CXXFLAGS) $^ -o $@
$(B)/test-%: $(B)/tests/%.o $(OBJS)
	$(CXX) $(COMMON) $(CXXFLAGS) $^ -o $@
check: all $(BINS)
	@set -e; for name in $(BINS); do "$$name"; done
	python3 tests/cli.py $(B)/ascii-render
	python3 tests/exports.py $(B)/ascii-render cpu
	python3 tests/posix.py $(B)/ascii-render
-include $(OBJS:.o=.d) $(CLI:.o=.d) $(addsuffix .d,$(addprefix $(B)/tests/,$(TESTS)))
