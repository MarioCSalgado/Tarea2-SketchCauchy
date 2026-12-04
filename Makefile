CXX      ?= g++
CXXFLAGS ?= -O3 -march=native -std=c++17 -Wall -Wextra

build/verificar: tests/verificar.cpp src/cauchy.hpp src/cache.hpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $<

verificar: build/verificar
	./build/verificar

.PHONY: verificar

build/cambio: src/cambio.cpp src/cauchy.hpp src/cache.hpp src/traza.hpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $<

cambio: build/cambio

.PHONY: cambio

build/exacto: src/exacto.cpp src/traza.hpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $<

exacto: build/exacto

.PHONY: exacto
