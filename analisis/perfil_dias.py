"""Actividad 2.2 (contraste): perfil del tráfico de cada día, para ver qué cambió el día 30.

Por día: paquetes, IPs de destino y de origen distintas, mezcla de protocolos, puertos de destino
más frecuentes, cuánto pesan los destinos que reciben 1 solo paquete (típico de un barrido) y cómo
son esos paquetes (protocolo, puerto, SYN sin ACK).
Salida: resultados/perfil_dias.txt (también por pantalla).
Uso: python3 analisis/perfil_dias.py   (desde codigo/; lee las trazas completas, ~1 min por día)
"""
from pathlib import Path

import numpy as np

REG = np.dtype([("ts", "<u8"), ("src", "<u4"), ("dst", "<u4"), ("sport", "<u2"), ("dport", "<u2"),
                ("len", "<u2"), ("proto", "u1"), ("flags", "u1")])
PROTO = {6: "TCP", 17: "UDP", 1: "ICMP"}
lineas = []


def p(s=""):
    print(s, flush=True)
    lineas.append(s)


def top(valores, n=5):
    u, c = np.unique(valores, return_counts=True)
    i = np.argsort(c)[::-1][:n]
    return ", ".join(f"{u[j]} ({100 * c[j] / len(valores):.1f}%)" for j in i)


def mezcla(proto):
    return ", ".join(f"{PROTO.get(int(v), v)} {100 * np.mean(proto == v):.1f}%" for v in (6, 17, 1))


for dia in ("20180125", "20180126", "20180130"):
    m = np.memmap(f"datos/{dia}.bin", dtype=REG, mode="r")
    dst, proto, dport = np.asarray(m["dst"]), np.asarray(m["proto"]), np.asarray(m["dport"])
    syn_sin_ack = (np.asarray(m["flags"]) & 3) == 1
    u, inv, cnt = np.unique(dst, return_inverse=True, return_counts=True)
    uno = cnt[inv] == 1  # paquetes cuyo destino recibe 1 solo paquete en todo el día
    n = len(dst)
    p(f"== día {dia}: {n} paquetes, {len(u)} IPs de destino, {len(np.unique(np.asarray(m['src'])))} IPs de origen")
    p(f"  protocolos: {mezcla(proto)}; SYN sin ACK: {100 * syn_sin_ack.mean():.1f}%")
    p(f"  dport TCP top: {top(dport[proto == 6])}")
    p(f"  dport UDP top: {top(dport[proto == 17])}")
    p(f"  destinos con 1 paquete: {np.sum(cnt == 1)} ({100 * np.mean(cnt == 1):.1f}% de los destinos, "
      f"{100 * uno.mean():.2f}% de los paquetes)")
    p(f"    sus paquetes: {mezcla(proto[uno])}; SYN sin ACK {100 * syn_sin_ack[uno].mean():.1f}%")
    p(f"    dport top: {top(dport[uno])}")
    dns = uno & (proto == 17) & (dport == 53)  # consultas DNS, cada una a un destino distinto
    if dns.any():
        src_dns, c_dns = np.unique(np.asarray(m["src"])[dns], return_counts=True)
        p(f"    UDP/53 a destinos de 1 paquete: {dns.sum()} paquetes ({100 * dns.mean():.2f}% del día), "
          f"{len(src_dns)} IPs de origen; la mayor envía {100 * c_dns.max() / dns.sum():.1f}%, "
          f"largo medio {np.asarray(m['len'])[dns].mean():.0f} B")
    p(f"  destino con más paquetes: {100 * cnt.max() / n:.1f}% del día; 10 mayores: {100 * np.sort(cnt)[-10:].sum() / n:.1f}%")
    p()
    del m, dst, proto, dport, syn_sin_ack, u, inv, cnt, uno

Path("resultados/perfil_dias.txt").write_text("\n".join(lineas) + "\n", encoding="utf-8")
