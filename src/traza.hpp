// traza.hpp -- Lectura por bloques de las trazas .bin de pcap2bin (registros de 24 B).
// Compartido por cambio.cpp y exacto.cpp. Asume host little-endian (x86), como pcap2bin.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

struct Registro {
    uint64_t ts_us;           // offset 0
    uint32_t src, dst;        // offsets 8 y 12 (la clave de la tarea es dst)
    uint16_t sport, dport;    // offsets 16 y 18
    uint16_t len;             // offset 20
    uint8_t proto, flags;     // offsets 22 y 23
};
static_assert(sizeof(Registro) == 24, "el registro de pcap2bin mide 24 bytes");

struct Lector {
    FILE *f;
    std::vector<Registro> buf;

    explicit Lector(const char *ruta, size_t bloque = 1 << 16) : f(std::fopen(ruta, "rb")), buf(bloque) {
        if (!f) { std::perror(ruta); std::exit(1); }
        std::fseek(f, 0, SEEK_END);
        long long n = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (n % (long long)sizeof(Registro)) {
            std::fprintf(stderr, "%s: %lld bytes, no es múltiplo de 24 (¿traza truncada?)\n", ruta, n);
            std::exit(1);
        }
    }
    ~Lector() { std::fclose(f); }

    // Llena buf y devuelve cuántos registros leyó (0 al terminar).
    size_t leer() { return std::fread(buf.data(), sizeof(Registro), buf.size(), f); }
};
