jet_revision := 601143f95a1dfaa2ef9f5e700b462538e9aa7dcb
jet_dir := build/jet
panda_revision := 910146fb1a9e598f9eafd3bf0fa6ef8294d5f693
panda_url := https://raw.githubusercontent.com/Hidencod/tge-assets/$(panda_revision)/packs/cube-pets/animal-panda.glb

.PHONY: panda panda-demo cactus playground check-panda
panda: build/mousse-panda
	./build/mousse-panda

panda-demo: build/mousse-panda
	./build/mousse-panda --demo

cactus: build/mousse-panda
	./build/mousse-panda --cactus

playground: build/mousse-panda
	./build/mousse-panda --playground

check-panda: build/mousse-panda build/mousse-cactus-memory
	./build/mousse-panda --check
	./build/mousse-cactus-memory

$(jet_dir)/.ready-$(jet_revision):
	mkdir -p $(jet_dir)
	curl -fsSL https://codeload.github.com/CubeCoders/Jet/tar.gz/$(jet_revision) -o build/jet.tar.gz
	tar -xzf build/jet.tar.gz --strip-components=1 -C $(jet_dir)
	touch $@

build/JetConfig.hpp: $(jet_dir)/.ready-$(jet_revision) sim/jet/jet.mk
	sed -E 's/^(#define (HALF_WIDTH_BUFFERS|FIELD_BUFFERS|SORT_TRIANGLES|FAST_Z|DEPTH_ALPHA_BLEND|SCREEN_DOOR_ALPHA)) 1/\1 0/; s/^(#define (Z_BUFFERING|TEXTURE_MAPPING|LIGHTING)) 0/\1 1/; s|^// (#define JET_COMPACT_TRIG_TABLE 1)$$|\1|' $(jet_dir)/src/JetConfig.example.hpp > $@.tmp
	mv $@.tmp $@

build/animal-panda.glb:
	mkdir -p build
	curl -fsSL '$(panda_url)' -o $@.tmp
	mv $@.tmp $@

build/panda_asset.hpp: build/animal-panda.glb sim/jet/pack_panda.py
	uv run --with pillow==11.3.0 python sim/jet/pack_panda.py $< $@.tmp
	mv $@.tmp $@

cactus_sources := src/touig.cpp src/touig_play.cpp src/touig_save.cpp src/touig_gestures.cpp src/cactus_mechanics.cpp sim/jet/cactus.cpp
cactus_headers := src/touig.hpp src/touig_model.hpp src/touig_sound.hpp src/cactus_mechanics.hpp src/game.hpp sim/jet/cactus.hpp
jet_includes := -std=c++17 -Isrc -Ibuild -isystem $(jet_dir)/src

build/mousse-panda: src/board/motion.hpp sim/jet/main.cpp sim/jet/cactus_checks.cpp sim/jet/cactus_checks.hpp sim/jet/panda.hpp sim/jet/demo.hpp $(cactus_sources) $(cactus_headers) build/panda_asset.hpp build/JetConfig.hpp sim/jet/jet.mk
	$(CXX) $(CXXFLAGS) $(jet_includes) $$(pkg-config --cflags sdl2) sim/jet/main.cpp sim/jet/cactus_checks.cpp $(cactus_sources) $(jet_dir)/src/*.cpp $$(pkg-config --libs sdl2) -o $@

build/mousse-cactus-memory: sim/jet/cactus_memory.cpp $(cactus_sources) $(cactus_headers) build/JetConfig.hpp sim/jet/jet.mk
	$(CXX) $(CXXFLAGS) $(jet_includes) sim/jet/cactus_memory.cpp $(cactus_sources) $(jet_dir)/src/*.cpp -o $@

.PHONY: panda-wokwi
panda-wokwi: build/JetConfig.hpp build/panda_asset.hpp
	$(PIO) run -e panda-spi-wokwi
	uvx --from esptool==4.9.0 esptool.py --chip esp32s3 merge_bin -o build/panda-spi-wokwi.bin --flash_mode dio --flash_size 16MB 0x0 .pio/build/panda-spi-wokwi/bootloader.bin 0x8000 .pio/build/panda-spi-wokwi/partitions.bin 0x10000 .pio/build/panda-spi-wokwi/firmware.bin
