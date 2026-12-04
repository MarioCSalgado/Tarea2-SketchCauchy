"""Actividad 2.2: comparación entre días con los sketches guardados por intervalo (T = 60 s, k = 512).

- Por intervalo: L̂_q = mediana_j |y^a_qj − y^b_qj| contra el exacto ||x_q^a − x_q^b||_1 (entre_*.csv),
  solo intervalos cerrados en ambas trazas.
- Trazas completas: por linealidad, el sketch del día es la suma de sus filas (incluido el último
  intervalo, guardado tras Vaciar) y se compara con L_total del exacto.
- r entre días frente a r entre minutos consecutivos del mismo día; L frente a |N_a − N_b|.
- Semillas distintas: día 25 con σ = 1 contra día 26 con σ = 2, y, donde el efecto se ve solo,
  el día 26 contra sí mismo con σ = 1 y σ = 2 (L exacto = 0).
Salidas: resultados/entre_dias_por_q.csv y resultados/entre_dias.txt (también por pantalla).
Uso: python3 analisis/entre_dias.py   (desde codigo/)
"""
import csv
import re
from pathlib import Path

import numpy as np

R, K = Path("resultados"), 512


def sk(dia, s):
    return np.fromfile(R / f"sk_{dia}_T60_s{s}.bin", dtype="<f8").reshape(-1, K)


def leer(p):
    with open(p) as f:
        return list(csv.DictReader(f))


def log(p):
    return {k: float(v) for k, v in re.findall(r"(\w+)=([0-9.]+)\b", p.read_text())}


def lhat(ya, yb):  # EstimarDistancia sobre filas: mediana de |ya − yb|
    return np.median(np.abs(ya - yb), axis=-1)


lineas, por_q = [], []


def p(s=""):
    print(s)
    lineas.append(s)


def r_consecutivo(dia):
    ex = leer(R / f"exacto_{dia}_T60.csv")
    return np.mean([int(r["L_q"]) / (int(r["N_q"]) + int(r["N_prev"])) for r in ex])


def comparar(a, sa, b, sb, etiqueta):
    ex = leer(R / f"entre_{a}_{b}_T60.csv")
    ya, yb = sk(a, sa), sk(b, sb)
    q = np.array([int(r["q"]) for r in ex])
    Na, Nb, L = (np.array([int(r[c]) for r in ex]) for c in ("N_a", "N_b", "L_q"))
    Lh = lhat(ya[q - 1], yb[q - 1])
    err = np.abs(Lh - L) / L
    for i in range(len(q)):
        por_q.append({"par": f"{a}_s{sa}-{b}_s{sb}", "q": q[i], "N_a": Na[i], "N_b": Nb[i], "L_q": L[i],
                      "Lhat_k512": round(Lh[i], 1), "error_rel": round(err[i], 4),
                      "r_q": round(L[i] / (Na[i] + Nb[i]), 4), "Lhat_sobre_NaNb": round(Lh[i] / (Na[i] + Nb[i]), 4)})
    g = log(R / f"entre_{a}_{b}_T60.log")
    Lt, NA, NB = g["L_total"], g["N_a_total"], g["N_b_total"]
    Lht = lhat(ya.sum(0), yb.sum(0))
    p(f"== {etiqueta}: día {a} (σ={sa}) vs día {b} (σ={sb}), T = 60 s, k = {K}")
    p(f"  por intervalo ({len(q)} cerrados en ambos): error relativo medio {err.mean():.3f}, máx {err.max():.3f}")
    p(f"  r_q exacto entre días: media {np.mean(L / (Na + Nb)):.4f}; L̂_q/(N_a+N_b): media {np.mean(Lh / (Na + Nb)):.4f}")
    p(f"  |N_a − N_b| / L_q: media {np.mean(np.abs(Na - Nb) / L):.4f}")
    p(f"  trazas completas: L = {Lt:.0f}, L̂ = {Lht:.0f} (error {abs(Lht - Lt) / Lt:.4f}), "
      f"r = {Lt / (NA + NB):.4f}, |N_a − N_b| = {abs(NA - NB):.0f}")
    p(f"  paquetes a IPs presentes en ambos días (Σ min): {(NA + NB - Lt) / 2:.0f} "
      f"= {100 * (NA + NB - Lt) / 2 / min(NA, NB):.2f}% del día con menos paquetes")


comparar("20180125", 1, "20180126", 1, "Misma semilla")
p(f"  r entre minutos consecutivos (exacto, T = 60): día 25 {r_consecutivo('20180125'):.4f}, "
  f"día 26 {r_consecutivo('20180126'):.4f}, día 30 {r_consecutivo('20180130'):.4f}")
p()
comparar("20180125", 1, "20180126", 2, "Semillas distintas")
p()
comparar("20180126", 1, "20180130", 1, "Contraste")
p()

# Semillas distintas donde el efecto es visible: el mismo día 26 consigo mismo (L exacto = 0) y
# minutos consecutivos (L exacto conocido). Con σ distintas, y_a − y_b ~ (N_a + N_b)·Cauchy por
# 1-estabilidad, así que L̂ tiende a N_a + N_b en vez de L.
ex = leer(R / "exacto_20180126_T60.csv")
y1, y2 = sk("20180126", 1), sk("20180126", 2)
q = np.array([int(r["q"]) for r in ex])
Nq, Np, Lq = (np.array([int(r[c]) for r in ex]) for c in ("N_q", "N_prev", "L_q"))
mismo = lhat(y1[q - 1], y2[q - 1]) / (2 * Nq)
consec_igual = lhat(y1[q - 1], y1[q - 2]) / Lq
consec_dist = lhat(y1[q - 1], y2[q - 2])
p("== Semillas distintas dentro del día 26 (T = 60 s, k = 512)")
p(f"  mismo intervalo, σ=1 vs σ=2 (L exacto = 0): L̂/(2N_q) media {mismo.mean():.3f}")
p(f"  consecutivos, misma σ: L̂/L media {consec_igual.mean():.3f}")
p(f"  consecutivos, σ distintas: L̂/L media {(consec_dist / Lq).mean():.3f}; "
  f"L̂/(N_q+N_(q-1)) media {(consec_dist / (Nq + Np)).mean():.3f}")

with open(R / "entre_dias_por_q.csv", "w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=por_q[0].keys(), lineterminator="\n")  # LF: igual al CSV del repo
    w.writeheader()
    w.writerows(por_q)
(R / "entre_dias.txt").write_text("\n".join(lineas) + "\n", encoding="utf-8")
