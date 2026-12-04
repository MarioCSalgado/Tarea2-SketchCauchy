"""Actividad 2.1: r_q exacto y estimado a lo largo de la traza del día 26, un panel por T.

r_q = L_q / (N_q + N_{q-1}). Línea negra: exacto. Bandas: mínimo–máximo de L̂_q entre las 5
semillas, para k = 512 y k = 32 (muestra cómo se angosta con k).
Salida: resultados/figura_rq.png.  Uso: python3 analisis/figura_rq.py   (desde codigo/)
"""
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

R = Path("resultados")
DIA, TS, SEMILLAS = "20180126", (10, 30, 60, 120), (1, 2, 3, 4, 5)
TINTA, TINTA2, GRILLA = "#191919", "#666666", "#e5e5e5"
# Paleta de referencia validada (slots 1 y 2). Bandas opacas: k = 512 (tono 250 del azul) tapa a k = 32.
SERIES = {512: "#84b9f3", 32: "#f9c4a6"}


def leer(p):
    with open(p) as f:
        return list(csv.DictReader(f))


plt.rcParams.update({"font.size": 9, "axes.edgecolor": TINTA2, "axes.labelcolor": TINTA,
                     "xtick.color": TINTA2, "ytick.color": TINTA2, "text.color": TINTA})
fig, ejes = plt.subplots(len(TS), 1, figsize=(7, 8.5), sharex=True, sharey=True)  # misma escala: compara el ruido
for ax, T in zip(ejes, TS):
    ex = leer(R / f"exacto_{DIA}_T{T}.csv")
    q = np.array([int(r["q"]) for r in ex])
    N = np.array([int(r["N_q"]) + int(r["N_prev"]) for r in ex])
    t_min = q * T / 60  # fin del intervalo q, en minutos desde t0
    for k in (32, 512):
        rh = np.array([[float(r[f"Lhat_k{k}"]) for r in leer(R / f"sketch_{DIA}_T{T}_s{s}.csv")] for s in SEMILLAS]) / N
        ax.fill_between(t_min, rh.min(0), rh.max(0), color=SERIES[k], linewidth=0, label=f"estimado, k = {k} (mín–máx de 5 semillas)")
    ax.plot(t_min, np.array([int(r["L_q"]) for r in ex]) / N, color=TINTA, linewidth=2, label="exacto")
    ax.set_ylabel(r"$r_q$")
    ax.set_title(f"T = {T} s  ({len(ex)} comparaciones)", loc="left", fontsize=9, color=TINTA)
    ax.grid(axis="y", color=GRILLA, linewidth=0.8)
    ax.set_axisbelow(True)
    for lado in ("top", "right"):
        ax.spines[lado].set_visible(False)
ejes[-1].set_xlabel("minutos desde el inicio de la traza (fin del intervalo q)")
ejes[-1].set_xlim(0, 15)
h, l = ejes[0].get_legend_handles_labels()
orden = [2, 1, 0]  # exacto, k = 512, k = 32
fig.legend([h[i] for i in orden], [l[i] for i in orden], loc="upper center", bbox_to_anchor=(0.5, 0.965), ncol=3,
           frameon=False, fontsize=8)
fig.suptitle("Día 26: cambio relativo $r_q$ entre intervalos consecutivos", y=0.995, fontsize=10)
fig.tight_layout(rect=(0, 0, 1, 0.94))
fig.savefig(R / "figura_rq.png", dpi=200)
print("resultados/figura_rq.png")
