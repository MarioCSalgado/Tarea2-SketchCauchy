// exacto.cpp -- Referencia exacta (Actividad 1.3): tabla hash IP → cuenta por intervalo.
//
// Mismos intervalos que cambio.cpp: (t0 + (q-1)T, t0 + qT], el primer paquete va al intervalo 1,
// un paquete atrasado queda en el intervalo en curso y el último intervalo no se cierra.
// Clave: IP de destino.
//
// Modo consecutivo:  exacto -T seg -i traza.bin [-o salida.csv]
//   CSV q,N_q,N_prev,L_q  con L_q = ||x_q − x_{q−1}||_1, para cada intervalo cerrado q >= 2.
// Modo entre días:   exacto -T seg -i a.bin -j b.bin [-o salida.csv] [-t top.csv] [-m 20]
//   Cada traza con su propio t0. CSV q,N_a,N_b,L_q con L_q = ||x_q^a − x_q^b||_1 para los q
//   cerrados en ambas. Por stderr: N y L de las trazas completas (todos los paquetes, también
//   el último intervalo) y de los intervalos cerrados en cada una.
//   -t: las m IPs que más aportan a L de las trazas completas, |x_i^a − x_i^b|, caracterizadas
//   en cada traza por protocolo, puerto destino y origen dominantes, IPs origen distintas y largo medio.
// Resumen clave=valor por stderr. Termina con 1 si las comparaciones (modo consecutivo) no son Q − 2.
#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "traza.hpp"

using Mapa = std::unordered_map<uint32_t, uint64_t>;
// shortcut: memoria estimada en 40 B por IP (nodo de 16 B redondeado a 32 B por malloc + 8 B de
// bucket, libstdc++); medirla con un asignador contador si el informe necesita la cifra exacta.
constexpr size_t BYTES_POR_IP = 40;

// Recorre una traza intervalo por intervalo.
struct Intervalos {
    Lector L;
    uint64_t Tus, t0 = 0, t_max = 0, q = 0, desordenados = 0;
    size_t n = 0, r = 0;
    bool primero = true;

    Intervalos(const char *ruta, uint64_t Tus_) : L(ruta), Tus(Tus_) {}

    // Cuenta en m (vaciado antes) los paquetes del intervalo siguiente, q+1. Devuelve true si el
    // intervalo se cerró (llegó un paquete posterior, que queda pendiente) y false si es el último.
    bool siguiente(Mapa &m, uint64_t &N) {
        ++q;
        m.clear();
        N = 0;
        for (;;) {
            if (r == n) {
                n = L.leer();
                r = 0;
                if (n == 0) return false;
            }
            const uint64_t t = L.buf[r].ts_us;
            if (primero) { t0 = t_max = t; primero = false; }
            if (t > t0 + q * Tus) return true;
            if (t < t_max) ++desordenados; else t_max = t;
            ++m[L.buf[r].dst];
            ++N;
            ++r;
        }
    }

    uint64_t D() const { return t_max - t0; }
};

// ||a − b||_1 sobre la unión de claves.
static uint64_t norma1(const Mapa &a, const Mapa &b) {
    uint64_t L = 0;
    for (auto &[ip, c] : a) {
        auto it = b.find(ip);
        uint64_t d = it == b.end() ? 0 : it->second;
        L += c > d ? c - d : d - c;
    }
    for (auto &[ip, c] : b) if (!a.count(ip)) L += c;
    return L;
}

static void sumar(Mapa &total, const Mapa &m) { for (auto &[ip, c] : m) total[ip] += c; }

static std::string ip_str(uint32_t ip) {
    char s[16];
    std::snprintf(s, sizeof s, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    return s;
}

// Rasgos de una IP de destino dentro de una traza (segunda pasada, solo para las IPs top).
struct Rasgos {
    uint64_t paquetes = 0, bytes = 0;
    std::unordered_map<uint32_t, uint64_t> proto, dport, sport;
    std::unordered_set<uint32_t> src;
};

// "valor:porcentaje" del valor más frecuente, o "-" si no hay paquetes.
static std::string dominante(const std::unordered_map<uint32_t, uint64_t> &h, uint64_t total) {
    if (!total) return "-";
    auto it = std::max_element(h.begin(), h.end(), [](auto &x, auto &y) { return x.second < y.second; });
    char s[48];
    std::snprintf(s, sizeof s, "%u:%.0f%%", it->first, 100.0 * it->second / total);
    return s;
}

static void caracterizar(const char *ruta, std::unordered_map<uint32_t, Rasgos> &R) {
    Lector L(ruta);
    for (size_t n; (n = L.leer()) > 0;)
        for (size_t r = 0; r < n; ++r) {
            const Registro &p = L.buf[r];
            auto it = R.find(p.dst);
            if (it == R.end()) continue;
            Rasgos &x = it->second;
            ++x.paquetes;
            x.bytes += p.len;
            ++x.proto[p.proto];
            ++x.dport[p.dport];
            ++x.sport[p.sport];
            x.src.insert(p.src);
        }
}

static void uso(const char *p) {
    std::fprintf(stderr, "uso: %s -T seg -i traza.bin [-o salida.csv]\n"
                         "     %s -T seg -i a.bin -j b.bin [-o salida.csv] [-t top.csv] [-m 20]\n", p, p);
    std::exit(2);
}

int main(int argc, char **argv) {
    double T = 0;
    long long m_top = 20;
    const char *ruta_a = nullptr, *ruta_b = nullptr, *ruta_out = nullptr, *ruta_top = nullptr;
    for (int a = 1; a < argc; ++a) {
        std::string o = argv[a];
        if (a + 1 >= argc) uso(argv[0]);
        const char *v = argv[++a];
        if (o == "-T") T = std::atof(v);
        else if (o == "-i") ruta_a = v;
        else if (o == "-j") ruta_b = v;
        else if (o == "-o") ruta_out = v;
        else if (o == "-t") ruta_top = v;
        else if (o == "-m") m_top = std::atoll(v);
        else uso(argv[0]);
    }
    const uint64_t Tus = (uint64_t)std::llround(T * 1e6);
    if (!ruta_a || Tus == 0 || m_top < 1 || (ruta_top && !ruta_b)) uso(argv[0]);
    FILE *out = ruta_out ? std::fopen(ruta_out, "w") : stdout;
    if (!out) { std::perror(ruta_out); return 1; }

    if (!ruta_b) {  // ---------------- modo consecutivo ----------------
        Intervalos A(ruta_a, Tus);
        Mapa cur, prev;
        uint64_t N = 0, Nprev = 0, comparaciones = 0, paquetes = 0;
        size_t ips_max = 0;
        std::fprintf(out, "q,N_q,N_prev,L_q\n");
        for (bool cerrado = true; cerrado;) {
            cerrado = A.siguiente(cur, N);
            paquetes += N;
            ips_max = std::max(ips_max, cur.size() + prev.size());
            if (!cerrado) break;  // el último intervalo no se compara
            if (A.q >= 2) {
                std::fprintf(out, "%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n", A.q, N, Nprev, norma1(cur, prev));
                ++comparaciones;
            }
            std::swap(cur, prev);
            Nprev = N;
        }
        if (out != stdout) std::fclose(out);
        const uint64_t Q = paquetes ? std::max<uint64_t>(1, (A.D() + Tus - 1) / Tus) : 0;
        std::fprintf(stderr,
                     "traza=%s T=%g paquetes=%" PRIu64 " D_s=%.6f Q=%" PRIu64 " comparaciones=%" PRIu64
                     " ips_max=%zu memoria_bytes_aprox=%zu desordenados=%" PRIu64 "\n",
                     ruta_a, T, paquetes, A.D() / 1e6, Q, comparaciones, ips_max, ips_max * BYTES_POR_IP, A.desordenados);
        if (comparaciones != (Q >= 2 ? Q - 2 : 0)) {
            std::fprintf(stderr, "ERROR: %" PRIu64 " comparaciones, se esperaban Q - 2\n", comparaciones);
            return 1;
        }
        return 0;
    }

    // ---------------- modo entre días ----------------
    Intervalos A(ruta_a, Tus), B(ruta_b, Tus);
    // tot_* acumula los intervalos cerrados; al final se le suma el último (ult_*). Así basta una
    // tabla grande por traza para obtener tanto L de los cerrados como L de la traza completa.
    Mapa ma, mb, tot_a, tot_b, ult_a, ult_b;
    uint64_t Na = 0, Nb = 0, comparaciones = 0;
    bool ca = true, cb = true;
    std::fprintf(out, "q,N_a,N_b,L_q\n");
    while (ca || cb) {  // avanza ambas trazas a la par; la que termina antes deja de avanzar
        if (ca) { ca = A.siguiente(ma, Na); if (ca) sumar(tot_a, ma); else std::swap(ma, ult_a); } else ma.clear();
        if (cb) { cb = B.siguiente(mb, Nb); if (cb) sumar(tot_b, mb); else std::swap(mb, ult_b); } else mb.clear();
        if (ca && cb) {
            std::fprintf(out, "%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n", A.q, Na, Nb, norma1(ma, mb));
            ++comparaciones;
        }
    }
    if (out != stdout) std::fclose(out);
    auto suma = [](const Mapa &m) { uint64_t s = 0; for (auto &kv : m) s += kv.second; return s; };
    const uint64_t Na_cer = suma(tot_a), Nb_cer = suma(tot_b), L_cer = norma1(tot_a, tot_b);
    sumar(tot_a, ult_a);
    sumar(tot_b, ult_b);
    Mapa().swap(ult_a);
    Mapa().swap(ult_b);
    const uint64_t L_total = norma1(tot_a, tot_b);
    std::fprintf(stderr,
                 "a=%s b=%s T=%g comparaciones=%" PRIu64 " D_a_s=%.6f D_b_s=%.6f"
                 " N_a_total=%" PRIu64 " N_b_total=%" PRIu64 " L_total=%" PRIu64
                 " N_a_cerrados=%" PRIu64 " N_b_cerrados=%" PRIu64 " L_cerrados=%" PRIu64
                 " ips_a=%zu ips_b=%zu\n",
                 ruta_a, ruta_b, T, comparaciones, A.D() / 1e6, B.D() / 1e6, suma(tot_a), suma(tot_b), L_total,
                 Na_cer, Nb_cer, L_cer, tot_a.size(), tot_b.size());
    if (!ruta_top) return 0;

    // Top IPs por aporte |x_i^a − x_i^b| a L_total.
    std::vector<std::pair<uint64_t, uint32_t>> aporte;  // (aporte, ip)
    aporte.reserve(tot_a.size() + tot_b.size());
    for (auto &[ip, c] : tot_a) {
        auto it = tot_b.find(ip);
        uint64_t d = it == tot_b.end() ? 0 : it->second;
        aporte.push_back({c > d ? c - d : d - c, ip});
    }
    for (auto &[ip, c] : tot_b) if (!tot_a.count(ip)) aporte.push_back({c, ip});
    const size_t m = std::min<size_t>((size_t)m_top, aporte.size());
    std::partial_sort(aporte.begin(), aporte.begin() + m, aporte.end(), std::greater<>());
    aporte.resize(m);

    std::unordered_map<uint32_t, Rasgos> Ra, Rb;
    for (auto &[ap, ip] : aporte) { Ra[ip]; Rb[ip]; }
    caracterizar(ruta_a, Ra);
    caracterizar(ruta_b, Rb);

    FILE *ft = std::fopen(ruta_top, "w");
    if (!ft) { std::perror(ruta_top); return 1; }
    std::fprintf(ft, "rango,ip,x_a,x_b,aporte,frac_L,"
                     "proto_a,dport_a,sport_a,src_distintas_a,len_medio_a,"
                     "proto_b,dport_b,sport_b,src_distintas_b,len_medio_b\n");
    for (size_t k = 0; k < m; ++k) {
        const uint32_t ip = aporte[k].second;
        const Rasgos &a = Ra[ip], &b = Rb[ip];
        std::fprintf(ft, "%zu,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%.6f", k + 1, ip_str(ip).c_str(), a.paquetes,
                     b.paquetes, aporte[k].first, L_total ? (double)aporte[k].first / L_total : 0.0);
        for (const Rasgos *x : {&a, &b})
            std::fprintf(ft, ",%s,%s,%s,%zu,%.1f", dominante(x->proto, x->paquetes).c_str(),
                         dominante(x->dport, x->paquetes).c_str(), dominante(x->sport, x->paquetes).c_str(),
                         x->src.size(), x->paquetes ? (double)x->bytes / x->paquetes : 0.0);
        std::fprintf(ft, "\n");
    }
    std::fclose(ft);
    return 0;
}
