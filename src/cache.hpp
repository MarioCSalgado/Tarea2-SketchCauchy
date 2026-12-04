// cache.hpp -- Caché de tamaño fijo delante del sketch (sección 3.7).
//
// Diseño: caché de MAPEO DIRECTO con B ranuras (IP, cuenta). La IP i solo puede
// estar en la ranura h(i) = ranura(i) ∈ [0, B). cuenta = 0 marca ranura vacía.
//
//   Registrar(S, K, i):  r ← h(i)
//       si K[r] ocupada por otra IP i':  Actualizar(S, i', c'); vaciar K[r]
//       K[r].ip ← i;  K[r].cuenta ← K[r].cuenta + 1               -- O(1)
//   Vaciar(S, K):  para cada r con K[r].cuenta > 0:
//       Actualizar(S, K[r].ip, K[r].cuenta); K[r].cuenta ← 0      -- O(B)
//
// Invariante: y + C·z = C·x, donde x cuenta los paquetes registrados y z es el
// vector de cuentas guardadas en el caché (z_i = cuenta de la ranura que tiene i).
//   - Registrar, misma IP o ranura vacía: z_i sube 1 y x_i sube 1.
//   - Registrar, otra IP i': y += c'·C_i' y z_i' baja c' (se cancelan); luego como arriba.
//   - Vaciar: cada descarga suma c·C_i a y y quita c de z_i.
// Al terminar Vaciar, z = 0, así que y = C·x: el mismo sketch que con Actualizar(S, i, 1)
// por paquete (salvo redondeo). Ningún paquete se pierde ni se cuenta dos veces.
//
// Memoria: B · 8 bytes (IP de 4 B + cuenta de 4 B), independiente del tráfico.
// B = 0 significa sin caché: cada paquete llama a Actualizar(S, i, 1).
#pragma once
#include "cauchy.hpp"

struct Cache {
    std::vector<uint32_t> ip, cuenta;

    explicit Cache(size_t B) : ip(B), cuenta(B, 0) {}

    size_t ranura(uint32_t i) const {
        // Hash de Fibonacci (32 bits altos) y reducción multiplicativa a [0, B), sirve para B arbitrario.
        uint64_t h = (i * 0x9E3779B97F4A7C15ull) >> 32;
        return (size_t)((h * ip.size()) >> 32);
    }

    void registrar(Sketch &S, uint32_t i) {
        if (ip.empty()) { S.actualizar(i, 1); return; }
        size_t r = ranura(i);
        if (cuenta[r] && ip[r] != i) { S.actualizar(ip[r], cuenta[r]); cuenta[r] = 0; }
        ip[r] = i;
        ++cuenta[r];
    }

    void vaciar(Sketch &S) {
        for (size_t r = 0; r < ip.size(); ++r)
            if (cuenta[r]) { S.actualizar(ip[r], cuenta[r]); cuenta[r] = 0; }
    }

    size_t bytes() const { return ip.size() * (sizeof(uint32_t) * 2); }
};
