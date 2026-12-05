# Tarea 2 2026 — Sketch de Cauchy para estimar cuánto cambia el tráfico de una red

Tópicos en Grandes Volúmenes de Datos, Universidad de Concepción.
Franco Ponce Chacana y Mario Salgado Orellana. Informe: [`informe/informe.pdf`](informe/informe.pdf).

Usamos un **sketch de Cauchy** para estimar cuánto cambia el tráfico entre intervalos consecutivos (la norma L1 de la diferencia, ‖x_q − x_{q−1}‖₁) sobre trazas reales de la red MAWI, y lo comparamos con una referencia exacta.

## Resultados principales

- Con k = 512, el error fue el que predice la teoría, π/(2√k) (6 a 7 %), sin sesgo y sin depender del largo del intervalo ni del volumen, usando 40 KiB fijos frente a 18 a 167 MiB de la tabla exacta.
- Un caché de mapeo directo redujo las actualizaciones del sketch al 21 % y subió el throughput de 103 mil a 432 mil paquetes por segundo, suficiente para procesar en tiempo real.
- Entre días distintos, el sketch estimó el cambio total con un error menor al 1 %.

## Estructura

```
datos/       pcap2bin.cpp (de la Tarea 1); aquí van las trazas .bin (no se suben)
src/         cauchy.hpp (Mezclar, Entrada, sketch), cache.hpp (caché de mapeo directo),
             traza.hpp (lector del .bin), cambio.cpp (Algoritmo 2), exacto.cpp (referencia exacta)
tests/       verificar.cpp (Actividad 1.2)
analisis/    scripts Python de tablas y figuras
resultados/  CSV, logs, tablas y figuras que genera reproducir.sh
informe/     informe.tex y informe.pdf
presentacion/ presentacion.pptx (presentación de 10 min)
```

## Dependencias (versiones probadas)

- g++ 15.2 con C++17 y `make` (Ubuntu en WSL2).
- Python 3 con numpy 2.3.5 y matplotlib 3.10.7.
- Para recompilar el informe: `pdflatex`/`latexmk` (TeX Live).

## Trazas

MAWI samplepoint-F, 14:00 h: https://mawi.wide.ad.jp/mawi/samplepoint-F/2018/
`201801251400.pcap.gz`, `201801261400.pcap.gz`, `201801301400.pcap.gz` (6,4 GB en total).

```bash
cd datos
for d in 20180126 20180125 20180130; do curl -L -C - -O https://mawi.wide.ad.jp/mawi/samplepoint-F/2018/${d}1400.pcap.gz; done
g++ -O2 -march=native -o pcap2bin pcap2bin.cpp
for d in 20180126 20180125 20180130; do zcat ${d}1400.pcap.gz | ./pcap2bin > ${d}.bin; done
```

Deben quedar como `datos/20180125.bin`, `datos/20180126.bin` y `datos/20180130.bin` (24 bytes por paquete IPv4, ~2,4 GB cada una).

## Reproducir todo

```bash
./reproducir.sh          # PAR=6 por defecto: corridas en paralelo de la Actividad 2.1 y 2.2
```

Corre, sin intervención, todos los experimentos y genera todas las tablas y figuras del informe en `resultados/`.
Desde un clon limpio tomó **61 minutos** en un i7-10750H (6 núcleos, 12 hilos) bajo WSL2. Por pasos, aproximadamente:

| Paso | Programa | Salida en `resultados/` | Tiempo |
|---|---|---|---|
| Compilar y verificar (Act. 1.2) | `make verificar`, `make cambio`, `make exacto` | (por pantalla) | < 1 min |
| Act. 2.1: día 26, T ∈ {10, 30, 60, 120} s, σ = 1..5, k = 512 (también 32 y 128) | `build/cambio` | `sketch_20180126_T<T>_s<σ>.{csv,log}` | ~20 min |
| φ_B y throughput, T = 60, B ∈ {256, 4096, 65536} y sin caché (1 intervalo) | `build/cambio` | `throughput_B<B>.{csv,log}` | ~15 min |
| Act. 2.2: días 25, 26 (σ = 1 y 2) y 30, T = 60, sketch de cada intervalo | `build/cambio -S` | `sk_*.bin`, `sketch_<día>_T60_s<σ>.*` | ~7 min |
| Referencia exacta: consecutivos y entre días, top IPs | `build/exacto` | `exacto_*`, `entre_*`, `top_*.csv` | ~10 min |
| Análisis | `analisis/*.py` | `tabla_error.csv`, `figura_rq.png`, `entre_dias.txt`, `entre_dias_por_q.csv`, `perfil_dias.txt` | ~5 min |

Todos los resultados son deterministas salvo los tiempos y el throughput de los `.log`. El throughput del informe se midió
con la máquina sin otra carga; en el clon limpio salió ~20 % menor (había otros procesos), con las mismas proporciones entre B.

Semillas: σ ∈ {1, 2, 3, 4, 5} en la Act. 2.1; σ = 1 en la Act. 2.2, y σ = 2 para el día 26 en "semillas distintas".

## Programas

```bash
make verificar   # Actividad 1.2: valores de referencia, determinismo, mediana(|C_ji|) ≈ 1, L̂ ≈ c, caché exacto
make cambio      # Algoritmo 2: build/cambio -T 60 -i datos/20180126.bin -k 512 -s 1 -B 4096 -o resultados/x.csv
make exacto      # referencia exacta: build/exacto -T 60 -i datos/20180126.bin -o resultados/y.csv
```

- `build/cambio -T seg -i traza.bin [-k 512] [-s σ] [-B 4096] [-o csv] [-S sk.bin] [-n N]`: CSV `q,N_A,N_P,Lhat_k32,Lhat_k128,Lhat_k512`;
  `-S` guarda el sketch de cada intervalo (incluido el último tras Vaciar); `-n N` corta tras N intervalos; resumen por stderr
  (D, Q, comparaciones, φ_B, throughput, memoria). Termina con error si las comparaciones no son Q − 2.
- `build/exacto -T seg -i traza.bin [-o csv]`: `q,N_q,N_prev,L_q`. Entre días: `build/exacto -T 60 -i a.bin -j b.bin [-o csv] [-t top.csv -m 20]`.
- `analisis/error.py` (tabla de error), `figura_rq.py` (figura r_q), `entre_dias.py` (Act. 2.2), `perfil_dias.py` (perfil de cada día).
  Se corren desde esta carpeta.

## Informe

```bash
cd informe && latexmk -pdf informe.tex
```
