#!/bin/bash
# reproducir.sh -- Corre todos los experimentos de la Tarea 2 desde un repositorio recién clonado.
# Requiere las trazas en datos/AAAAMMDD.bin (ver README.md). Variable PAR: corridas en paralelo (por defecto 6).
set -euo pipefail
cd "$(dirname "$0")"
PAR=${PAR:-6}
mkdir -p resultados

# --- Compilar y verificar (Actividad 1.2, sin trazas) -------------------------------------
make verificar
make cambio
make exacto

# --- Actividad 2.1: día 26, T ∈ {10, 30, 60, 120} s, semillas σ = 1..5 ---------------------
# Una corrida con k = 512 entrega también k = 32 y 128 (primeras filas). Caché B = 4096.
# Salida: resultados/sketch_20180126_T<T>_s<σ>.csv y su resumen (D, Q, φ_B, ...) en .log.
for T in 10 30 60 120; do for s in 1 2 3 4 5; do echo "$T $s"; done; done |
  xargs -P "$PAR" -n 2 sh -c 'build/cambio -T $0 -k 512 -s $1 -B 4096 -i datos/20180126.bin \
      -o resultados/sketch_20180126_T$0_s$1.csv 2> resultados/sketch_20180126_T$0_s$1.log'

# --- Actividad 2.1: φ_B y throughput (T = 60 s, k = 512, σ = 1) ------------------------------
# De a una corrida, sin nada más en paralelo, para que el throughput no se contamine.
# Sin caché (B = 0) es ~4x más lento: basta el primer intervalo (-n 1).
for B in 256 4096 65536 0; do
  N=""; [ "$B" = 0 ] && N="-n 1"
  build/cambio -T 60 -k 512 -s 1 -B $B $N -i datos/20180126.bin \
      -o resultados/throughput_B$B.csv 2> resultados/throughput_B$B.log
done

# --- Actividad 2.2: días 25, 26 y 30 con T = 60 s, guardando el sketch de cada intervalo -----
# Misma semilla (σ = 1) en los tres días; σ = 2 en el día 26 para "semillas distintas por día".
# sk_<dia>_T60_s<σ>.bin: Q filas de 512 doubles (incluye el último intervalo tras Vaciar).
printf '%s\n' "20180125 1" "20180126 1" "20180126 2" "20180130 1" |
  xargs -P "$PAR" -n 2 sh -c 'build/cambio -T 60 -k 512 -s $1 -B 4096 -i datos/$0.bin \
      -S resultados/sk_$0_T60_s$1.bin -o resultados/sketch_$0_T60_s$1.csv 2> resultados/sketch_$0_T60_s$1.log'

# --- Referencia exacta (Actividad 1.3): tabla hash IP → cuenta por intervalo ------------------
# Consecutivos: día 26 con los 4 T (Act 2.1) y días 25 y 30 con T = 60 (r entre minutos, Act 2.2).
# Salida: resultados/exacto_<dia>_T<T>.csv (q,N_q,N_prev,L_q) y .log (D, Q, IPs, memoria aprox.).
printf '%s\n' "20180126 10" "20180126 30" "20180126 60" "20180126 120" "20180125 60" "20180130 60" |
  xargs -P "$PAR" -n 2 sh -c 'build/exacto -T $1 -i datos/$0.bin \
      -o resultados/exacto_$0_T$1.csv 2> resultados/exacto_$0_T$1.log'

# Entre días (Act 2.2), T = 60, cada traza con su t0: L por intervalo, L de las trazas completas
# (en .log) y las 20 IPs de destino que más aportan a L, con protocolo y puertos (top_*.csv).
# Cada corrida guarda una tabla con todas las IPs de cada día: a lo más 3 en paralelo por memoria.
printf '%s\n' "20180125 20180126" "20180126 20180130" "20180125 20180130" |
  xargs -P 3 -n 2 sh -c 'build/exacto -T 60 -i datos/$0.bin -j datos/$1.bin -m 20 \
      -o resultados/entre_$0_$1_T60.csv -t resultados/top_$0_$1.csv 2> resultados/entre_$0_$1_T60.log'

# --- Análisis -------------------------------------------------------------------------------
python3 analisis/error.py   # Act 2.1: error medio, p95, desv de L̂/L vs π/(2√k), memoria → resultados/tabla_error.csv
python3 analisis/figura_rq.py    # Act 2.1: r_q exacto vs estimado, un panel por T → resultados/figura_rq.png
python3 analisis/entre_dias.py   # Act 2.2: días 25/26/30 desde los sketches guardados → entre_dias.txt, entre_dias_por_q.csv
python3 analisis/perfil_dias.py  # Act 2.2: perfil de tráfico por día (qué cambió el 30) → perfil_dias.txt
