// verificar.cpp -- Actividad 1.2: verificaciones que no necesitan trazas.
//   1. Valores de referencia del enunciado (Mezclar(0), Entrada(42, 1..3, 192.168.0.1)).
//   2. Determinismo: la misma (σ, j, i) da siempre el mismo valor, y el sketch usa los mismos pesos que entrada().
//   3. mediana(|C_ji|) ≈ 1 sobre 10^6 entradas.
//   4. Sketch de una IP con cuenta c contra uno vacío: L̂ ≈ c.  Y el ejemplo a-b = (3,3,-4): L̂ ≈ 10.
//   5. Caché exacto: con B ∈ {1, 256, 4096} el sketch coincide con Actualizar por paquete (stream sintético).
// La comparación caché vs. sin caché sobre la traza real (T = 10 s) se hace con el driver.
// Sale con código 1 si algún chequeo falla.
#include <cinttypes>
#include <cstdio>
#include <random>

#include "../src/cache.hpp"

static int fallas = 0;
static void chequear(bool ok, const char *que) {
    std::printf("[%s] %s\n", ok ? " OK " : "FALLA", que);
    if (!ok) ++fallas;
}

int main() {
    // 1. Valores de referencia
    std::printf("Mezclar(0) = 0x%016" PRIX64 "\n", mezclar(0));
    chequear(mezclar(0) == 0xE220A8397B1DCDAFull, "Mezclar(0) = 0xE220A8397B1DCDAF");
    const uint32_t ip = 0xC0A80001;  // 192.168.0.1
    const double ref[3] = {-0.889927650, -2.088573016, -26.926917514};
    for (int j = 1; j <= 3; ++j) {
        double v = entrada(42, j, ip);
        std::printf("Entrada(42, %d, 192.168.0.1) = %.9f (ref %.9f)\n", j, v, ref[j - 1]);
        chequear(std::fabs(v - ref[j - 1]) < 1e-8, "valor de referencia");
    }

    // 2. Determinismo
    bool igual = true;
    Sketch s(512, 42);
    for (uint32_t i = 0; i < 1000; ++i)
        for (int j = 1; j <= 512; ++j) {
            double v = entrada(42, j, i);
            igual &= v == entrada(42, j, i) && v == hash_a_cauchy(mezclar(s.g[j - 1] ^ i));
        }
    chequear(igual, "determinismo: misma (σ, j, i) -> mismo valor, también dentro del sketch");

    // 3. mediana(|C_ji|) ≈ 1 sobre 10^6 entradas (100 filas × 10^4 IPs). Desv. de la mediana ≈ π/(2·10^3) ≈ 0.0016.
    std::vector<double> abs_c;
    abs_c.reserve(1000000);
    for (int j = 1; j <= 100; ++j)
        for (uint32_t i = 0; i < 10000; ++i) abs_c.push_back(std::fabs(entrada(7, j, i * 2654435761u)));
    double med = mediana(abs_c);
    std::printf("mediana(|C_ji|) sobre %zu entradas = %.5f\n", abs_c.size(), med);
    chequear(std::fabs(med - 1) < 0.01, "mediana(|C_ji|) ≈ 1 (tolerancia 0.01)");

    // 4. Una IP con cuenta c contra un sketch vacío: error relativo esperado π/(2√k) ≈ 0.07 con k = 512.
    const int k = 512;
    const double tol = 3 * PI / (2 * std::sqrt((double)k));  // 3 desviaciones
    for (double c : {1.0, 7.0, 1000.0, 1e6}) {
        Sketch a(k, 3), vacio(k, 3);
        a.actualizar(ip, c);
        double L = estimar_distancia(a, vacio);
        std::printf("una IP, c = %-8g  L̂ = %-12.4f  L̂/c = %.4f\n", c, L, L / c);
        chequear(std::fabs(L / c - 1) < tol, "L̂ ≈ c");
    }
    {
        Sketch a(k, 3), b(k, 3);  // a = (5,3,0), b = (2,0,4) -> ||a-b||_1 = 10
        a.actualizar(1, 5); a.actualizar(2, 3);
        b.actualizar(1, 2); b.actualizar(3, 4);
        double L = estimar_distancia(a, b);
        std::printf("ejemplo a-b = (3,3,-4): L̂ = %.4f (exacto 10)\n", L);
        chequear(std::fabs(L / 10 - 1) < tol, "L̂ ≈ 10");
    }

    // 5. Caché: stream sintético sesgado (pocas IPs muy frecuentes), dos intervalos.
    std::mt19937_64 rng(123);
    std::uniform_real_distribution<double> U(0, 1);
    std::vector<uint32_t> int1, int2;
    for (int n = 0; n < 200000; ++n) int1.push_back(0x0A000000u + (uint32_t)(std::pow(U(rng), 4) * 50000));
    for (int n = 0; n < 200000; ++n) int2.push_back(0x0A000000u + (uint32_t)(std::pow(U(rng), 3) * 50000));
    Sketch d1(k, 5), d2(k, 5);  // directo: Actualizar(S, i, 1) por paquete
    for (uint32_t i : int1) d1.actualizar(i, 1);
    for (uint32_t i : int2) d2.actualizar(i, 1);
    double L_directo = estimar_distancia(d1, d2);
    for (size_t B : {1, 256, 4096}) {
        Sketch c1(k, 5), c2(k, 5);
        Cache K(B);
        for (uint32_t i : int1) K.registrar(c1, i);
        K.vaciar(c1);
        for (uint32_t i : int2) K.registrar(c2, i);
        K.vaciar(c2);
        double maxdif = 0, maxy = 0;
        for (int r = 0; r < k; ++r) {
            maxdif = std::max(maxdif, std::fabs(c1.y[r] - d1.y[r]));
            maxy = std::max(maxy, std::fabs(d1.y[r]));
        }
        double L = estimar_distancia(c1, c2), dif_rel = std::fabs(L - L_directo) / L_directo;
        double phi = (double)(c1.llamadas + c2.llamadas) / (int1.size() + int2.size());
        std::printf("B = %-5zu  φ_B = %.4f  máx|Δy|/máx|y| = %.2e  |ΔL̂|/L̂ = %.2e\n", B, phi, maxdif / maxy, dif_rel);
        chequear(maxdif / maxy < 1e-9 && dif_rel < 1e-9, "caché = Actualizar por paquete (salvo redondeo)");
    }

    std::printf("\n%s (%d fallas)\n", fallas ? "HAY FALLAS" : "TODO OK", fallas);
    return fallas ? 1 : 0;
}
