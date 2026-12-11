CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
PIO ?= uvx --with pip --from platformio==6.1.19 pio

.PHONY: sim launch firmware flash check

sim: build/mousse-sim
	./build/mousse-sim

launch: build/Mousse.app/Contents/MacOS/Mousse
	open -a "$(CURDIR)/build/Mousse.app"

build/Mousse.app/Contents/MacOS/Mousse: build/mousse-sim sim/Info.plist
	mkdir -p $(@D)
	cp sim/Info.plist build/Mousse.app/Contents/Info.plist
	cp build/mousse-sim $@

build/mousse-sim: sim/main.cpp sim/window.cpp sim/window.hpp src/game.cpp src/game.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -Isrc $$(pkg-config --cflags sdl2 SDL2_ttf) sim/main.cpp sim/window.cpp src/game.cpp $$(pkg-config --libs sdl2 SDL2_ttf) -o $@

firmware:
	$(PIO) run

flash:
	$(PIO) run -t upload

check: build/mousse-sim
	SDL_VIDEODRIVER=dummy ./build/mousse-sim --check

include sim/jet/jet.mk

.PHONY: cactus-firmware cactus-flash cactus-diag cactus-monitor cactus-stub
cactus-firmware: build/JetConfig.hpp
	$(PIO) run -e cactus
cactus-flash: build/JetConfig.hpp
	$(PIO) run -e cactus -t upload
cactus-diag: build/JetConfig.hpp
	$(PIO) run -e cactus-diag
cactus-stub:
	$(PIO) run -e cactus-stub
cactus-monitor:
	$(PIO) device monitor -b 115200

board_tests := $(patsubst src/board/tests/%.cpp,build/board-tests/%,$(wildcard src/board/tests/*.cpp))

.PHONY: check-board
check-board: $(board_tests)
	@set -e; for test in $(board_tests); do "$$test"; done

build/board-tests/%: src/board/tests/%.cpp $(wildcard src/board/*.hpp) src/touig.hpp src/touig_sound.hpp src/game.hpp
	mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -std=c++17 -Isrc $< -o $@
