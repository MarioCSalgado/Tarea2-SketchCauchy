"""Actividad 2.1: error del sketch contra la referencia exacta (día 26).

Para cada T y k, juntando todos los intervalos q y las 5 semillas:
error relativo |L̂ − L|/L (media y percentil 95), desviación estándar de L̂/L frente a π/(2√k),
y memoria del sketch (2k doubles + caché) frente a la de la tabla exacta.
Entrada: resultados/sketch_20180126_T<T>_s<σ>.csv, exacto_20180126_T<T>.{csv,log}.
Salida: resultados/tabla_error.csv (y la tabla por pantalla).
Uso: python3 analisis/error.py   (desde codigo/)
"""
import csv
import math
import re
from pathlib import Path

import numpy as np

R = Path("resultados")
DIA, TS, KS, SEMILLAS = "20180126", (10, 30, 60, 120), (32, 128, 512), (1, 2, 3, 4, 5)
B = 4096  # caché de las corridas de la Act 2.1: B ranuras de 8 B


def leer(p):
    with open(p) as f:
        return {int(r["q"]): r for r in csv.DictReader(f)}


def log(p):
    return dict(re.findall(r"(\w+)=(\S+)", p.read_text()))


filas = []
for T in TS:
    ex = leer(R / f"exacto_{DIA}_T{T}.csv")
    mem_exacta = int(log(R / f"exacto_{DIA}_T{T}.log")["memoria_bytes_aprox"])
    sk = {s: leer(R / f"sketch_{DIA}_T{T}_s{s}.csv") for s in SEMILLAS}
    for s, filas_s in sk.items():  # mismos intervalos y mismas cuentas que el exacto
        assert filas_s.keys() == ex.keys(), (T, s)
        for q, r in filas_s.items():
            assert (r["N_A"], r["N_P"]) == (ex[q]["N_q"], ex[q]["N_prev"]), (T, s, q)
    for k in KS:
        razon = np.array([float(sk[s][q][f"Lhat_k{k}"]) / int(ex[q]["L_q"])
                          for s in SEMILLAS for q in ex if int(ex[q]["L_q"]) > 0])
        err = np.abs(razon - 1)
        filas.append({
            "T": T, "k": k, "n": len(razon),
            "error_medio": err.mean(), "error_p95": np.percentile(err, 95),
            "media_razon": razon.mean(), "desv_razon": razon.std(ddof=1),
            "pi_2raizk": math.pi / (2 * math.sqrt(k)),
            "mem_sketch_B": 2 * k * 8 + B * 8, "mem_exacta_B": mem_exacta,
        })

with open(R / "tabla_error.csv", "w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=filas[0].keys(), lineterminator="\n")  # LF: igual al CSV del repo
    w.writeheader()
    w.writerows(filas)

print(f"{'T':>4} {'k':>4} {'n':>4} {'err medio':>9} {'err p95':>8} {'media L̂/L':>10} "
      f"{'desv L̂/L':>9} {'π/(2√k)':>8} {'mem sketch':>10} {'mem exacta':>11}")
for r in filas:
    print(f"{r['T']:>4} {r['k']:>4} {r['n']:>4} {r['error_medio']:>9.3f} {r['error_p95']:>8.3f} "
          f"{r['media_razon']:>10.3f} {r['desv_razon']:>9.3f} {r['pi_2raizk']:>8.3f} "
          f"{r['mem_sketch_B'] / 1024:>8.0f} KiB {r['mem_exacta_B'] / 2**20:>7.1f} MiB")
