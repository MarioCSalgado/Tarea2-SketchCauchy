// cauchy.hpp -- Sketch de Cauchy (Indyk 2000) para estimar ||a - b||_1.
//
// Sigue el Algoritmo 1 del enunciado (sección 3.5). Las filas j se numeran
// desde 1, como en el pseudocódigo: la fila guardada en y[r] es la j = r + 1.
// La matriz C nunca se guarda: C_ji = entrada(σ, j, i) se regenera por hash.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

constexpr double PI = 3.14159265358979323846;

// splitmix64, aritmética módulo 2^64.
inline uint64_t mezclar(uint64_t z) {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

// 64 bits -> u en (0,1) con los 52 bits altos, centrado en su celda -> Cauchy.
inline double hash_a_cauchy(uint64_t h) {
    double u = ((double)(h >> 12) + 0.5) * 0x1p-52;
    return std::tan(PI * (u - 0.5));
}

// C_ji, con j >= 1. Versión directa (3 mezclas); el sketch precalcula las dos primeras.
inline double entrada(uint64_t sigma, uint64_t j, uint32_t i) {
    uint64_t g = mezclar(mezclar(sigma) ^ j);
    return hash_a_cauchy(mezclar(g ^ i));
}

struct Sketch {
    int k;
    uint64_t sigma;
    std::vector<double> y;    // y[r] corresponde a la fila j = r + 1
    std::vector<uint64_t> g;  // semilla de cada fila: g[r] = Mezclar(Mezclar(σ) ^ (r+1))
    uint64_t llamadas = 0;    // llamadas a actualizar, para medir φ_B

    Sketch(int k_, uint64_t sigma_) : k(k_), sigma(sigma_), y(k_, 0.0), g(k_) {
        uint64_t s = mezclar(sigma);
        for (int r = 0; r < k; ++r) g[r] = mezclar(s ^ (uint64_t)(r + 1));
    }

    // y += c · C_{·,i}
    void actualizar(uint32_t i, double c) {
        ++llamadas;
        for (int r = 0; r < k; ++r) y[r] += c * hash_a_cauchy(mezclar(g[r] ^ i));
    }

    void reiniciar() { std::fill(y.begin(), y.end(), 0.0); }

    size_t bytes() const { return y.size() * sizeof(double); }
};

inline double mediana(std::vector<double> d) {
    size_t n = d.size(), m = n / 2;
    std::nth_element(d.begin(), d.begin() + m, d.end());
    if (n % 2) return d[m];
    double hi = d[m];
    return (*std::max_element(d.begin(), d.begin() + m) + hi) / 2;
}

// L̂ = mediana_j |ya_j - yb_j| sobre las primeras kp filas (kp = 0: todas).
// Las primeras kp filas de un sketch de k filas son un sketch válido de kp filas.
inline double estimar_distancia(const Sketch &a, const Sketch &b, int kp = 0) {
    if (a.sigma != b.sigma) throw std::invalid_argument("sketches con distinta semilla");
    if (kp == 0) {
        if (a.k != b.k) throw std::invalid_argument("sketches con distinto k");
        kp = a.k;
    }
    if (kp > a.k || kp > b.k) throw std::invalid_argument("kp mayor que k");
    std::vector<double> d(kp);
    for (int r = 0; r < kp; ++r) d[r] = std::fabs(a.y[r] - b.y[r]);
    return mediana(std::move(d));
}
