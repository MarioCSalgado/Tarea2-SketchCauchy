// cambio.cpp -- Algoritmo 2 del enunciado: cambio de tráfico entre intervalos consecutivos.
//
// Parte la traza en intervalos (t0 + (q-1)T, t0 + qT] y, al cerrar cada intervalo q >= 2,
// emite q, N_A = N_q, N_P = N_{q-1} y L̂_q = EstimarDistancia(A, P) para kp ∈ {32, 128, 512}
// (las primeras kp filas del sketch de k filas; ver cauchy.hpp). Clave: IP de destino.
// En memoria solo hay dos sketches (A actual, P anterior) y el caché del intervalo actual.
//
// Uso: cambio -T seg -i traza.bin [-k 512] [-s 1] [-B 4096] [-o salida.csv] [-S sk.bin] [-n N]
//   -B 0      sin caché: Actualizar(S, i, 1) por paquete.
//   -S RUTA   guarda el sketch de cada intervalo cerrado (k doubles, tras Vaciar) y, al final,
//             el del último intervalo tras Vaciar: Q filas de k doubles (Actividad 2.2).
//   -n N      cierra los primeros N intervalos y termina (throughput sin caché, prueba con T = 10 s).
// Resumen por stderr en una línea clave=valor: D, Q, comparaciones, φ_B, throughput, memoria.
// Termina con código 1 si las comparaciones emitidas no son Q − 2.
#include <algorithm>
#include <chrono>
#include <cinttypes>
#include <string>

#include "cache.hpp"
#include "traza.hpp"

static void uso(const char *p) {
    std::fprintf(stderr, "uso: %s -T seg -i traza.bin [-k 512] [-s 1] [-B 4096] [-o salida.csv] [-S sk.bin] [-n N]\n", p);
    std::exit(2);
}

int main(int argc, char **argv) {
    double T = 0;
    long long k = 512, B = 4096, max_q = 0;
    uint64_t sigma = 1;
    const char *ruta = nullptr, *ruta_out = nullptr, *ruta_sk = nullptr;
    for (int a = 1; a < argc; ++a) {
        std::string o = argv[a];
        if (a + 1 >= argc) uso(argv[0]);
        const char *v = argv[++a];
        if (o == "-T") T = std::atof(v);
        else if (o == "-k") k = std::atoll(v);
        else if (o == "-s") sigma = std::strtoull(v, nullptr, 10);
        else if (o == "-B") B = std::atoll(v);
        else if (o == "-i") ruta = v;
        else if (o == "-o") ruta_out = v;
        else if (o == "-S") ruta_sk = v;
        else if (o == "-n") max_q = std::atoll(v);
        else uso(argv[0]);
    }
    const uint64_t Tus = (uint64_t)std::llround(T * 1e6);  // timestamps enteros en µs
    if (!ruta || Tus == 0 || k < 1 || B < 0 || max_q < 0) uso(argv[0]);

    FILE *out = ruta_out ? std::fopen(ruta_out, "w") : stdout;
    if (!out) { std::perror(ruta_out); return 1; }
    FILE *fsk = ruta_sk ? std::fopen(ruta_sk, "wb") : nullptr;
    if (ruta_sk && !fsk) { std::perror(ruta_sk); return 1; }

    std::vector<int> kps;
    for (int kp : {32, 128, 512}) if (kp <= k) kps.push_back(kp);
    if (kps.empty() || kps.back() != k) kps.push_back((int)k);
    std::fprintf(out, "q,N_A,N_P");
    for (int kp : kps) std::fprintf(out, ",Lhat_k%d", kp);
    std::fprintf(out, "\n");

    Sketch A((int)k, sigma), P((int)k, sigma);
    Cache K((size_t)B);
    uint64_t NA = 0, NP = 0, q = 1, t0 = 0, t_max = 0, paquetes = 0, comparaciones = 0, desordenados = 0;
    bool cortado = false, primero = true;
    double seg = 0;
    Lector L(ruta);

    for (size_t n; !cortado && (n = L.leer()) > 0;) {
        auto c0 = std::chrono::steady_clock::now();
        for (size_t r = 0; r < n; ++r) {
            const uint64_t t = L.buf[r].ts_us;
            const uint32_t i = L.buf[r].dst;
            if (primero) { t0 = t_max = t; primero = false; }
            // El algoritmo supone orden por t; uno atrasado queda en el intervalo en curso.
            if (t < t_max) ++desordenados; else t_max = t;
            while (t > t0 + q * Tus) {  // while: puede haber intervalos vacíos
                K.vaciar(A);
                if (q >= 2) {
                    std::fprintf(out, "%" PRIu64 ",%" PRIu64 ",%" PRIu64, q, NA, NP);
                    for (int kp : kps) std::fprintf(out, ",%.17g", estimar_distancia(A, P, kp));
                    std::fprintf(out, "\n");
                    ++comparaciones;
                }
                if (fsk) std::fwrite(A.y.data(), sizeof(double), A.y.size(), fsk);
                std::swap(A, P);
                NP = NA;
                A.reiniciar();
                NA = 0;
                if (++q > (uint64_t)max_q && max_q) { cortado = true; break; }
            }
            if (cortado) break;
            K.registrar(A, i);
            ++NA;
            ++paquetes;
        }
        seg += std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count();
    }

    // φ_B según el Algoritmo 2: el último intervalo no se vacía (salvo para guardarlo con -S).
    const uint64_t llamadas = A.llamadas + P.llamadas;
    if (fsk && !cortado && paquetes) {
        K.vaciar(A);
        std::fwrite(A.y.data(), sizeof(double), A.y.size(), fsk);
    }
    if (fsk) std::fclose(fsk);
    if (out != stdout) std::fclose(out);

    const uint64_t D = t_max - t0;
    const uint64_t Q = paquetes ? std::max<uint64_t>(1, (D + Tus - 1) / Tus) : 0;  // Q = ⌈D/T⌉
    std::fprintf(stderr,
                 "traza=%s T=%g k=%lld sigma=%" PRIu64 " B=%lld paquetes=%" PRIu64 " D_s=%.6f Q=%" PRIu64
                 " comparaciones=%" PRIu64 " llamadas=%" PRIu64 " phi_B=%.6f seg_proceso=%.3f throughput_pps=%.0f"
                 " memoria_bytes=%zu desordenados=%" PRIu64 " cortado=%d\n",
                 ruta, T, k, sigma, B, paquetes, D / 1e6, Q, comparaciones, llamadas,
                 paquetes ? (double)llamadas / paquetes : 0.0, seg, seg > 0 ? paquetes / seg : 0.0,
                 A.bytes() + P.bytes() + K.bytes(), desordenados, (int)cortado);

    if (!cortado && comparaciones != (Q >= 2 ? Q - 2 : 0)) {
        std::fprintf(stderr, "ERROR: %" PRIu64 " comparaciones, se esperaban Q - 2 = %" PRIu64 "\n", comparaciones, Q - 2);
        return 1;
    }
    return 0;
}
