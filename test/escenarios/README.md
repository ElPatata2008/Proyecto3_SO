# Escenarios de prueba

Formato de cada archivo (sección 4.3 del enunciado):

```
<Total_Chunks_Escena> <Capacidad_Queue_Local>
<Num_Gamma_Threads>   <Tiempo_Despacho_Gamma>
<Num_Alfa_Threads>    <Paquetes_Alfa_Por_Chunk>
<Num_Beta_Threads>    <Paquetes_Beta_Por_Chunk>
```

Paquetes por lote = `Alfa_Threads × Paquetes_Alfa + Beta_Threads × Paquetes_Beta`.

## Probar todos

```bash
bash test/escenarios/probar_escenarios.sh                # en un solo equipo, 4 procesos
bash test/escenarios/probar_escenarios.sh hostfile 4     # en el clúster
```

O uno solo:

```bash
mpirun -np 4 --hostfile hostfile ./render_cluster test/escenarios/02_balanceo.work
```

## Escenarios normales

| Archivo | Lotes | Paq./lote | Total | Qué prueba |
| --- | ---: | ---: | ---: | --- |
| `01_rapido` | 4 | 4 | 16 | Prueba de humo: comprobar que el clúster conecta. |
| `02_balanceo` | 64 | 20 | 1 280 | Muchos lotes: el reparto dinámico debe dar más lotes al trabajador más rápido. |
| `03_escalabilidad` | 40 | 200 | 8 000 | Estudio de escalabilidad: lotes largos, la comunicación pesa poco. |
| `04_cola_pequena` | 16 | 80 | 1 280 | Cola de capacidad 1: los productores Gamma se bloquean a menudo (BoundedBuffer). |
| `05_solo_cuda` | 16 | 40 | 640 | Solo mallas (CUDA); la energía cinética debe ser 0. |
| `06_solo_openmp` | 16 | 40 | 640 | Solo física (OpenMP); la norma geométrica debe ser 0. |
| `07_menos_lotes_que_trabajadores` | 2 | 10 | 20 | Con 4 o más trabajadores, los que no reciben lote deben recibir STOP y terminar. |
| `08_estres_mensajes` | 200 | 6 | 1 200 | Lotes muy cortos: mucho tráfico MPI entre Maestro, Trabajadores y Colector. |
| `09_lotes_pesados` | 8 | 4 000 | 32 000 | Lotes grandes: 64 hilos CUDA por bloque y 8 hilos OpenMP. |

## Escenarios con error (el clúster debe abortar, sin quedar colgado)

| Archivo | Problema | Lo detecta |
| --- | --- | --- |
| `E1_error_gamma_cero` | 0 hilos productores Gamma | Motor (Trabajador → `TAG_ABORT`) |
| `E2_error_hilos_cuda` | 2048 hilos CUDA (máximo 1024) | Motor |
| `E3_error_paquetes_sin_hilos` | Paquetes Beta sin hilos Beta | Motor |
| `E4_error_despacho_negativo` | Tiempo de despacho negativo | Motor |
| `E5_error_cero_lotes` | 0 lotes | Maestro (lectura del escenario) |
| `E6_error_formato_incompleto` | Faltan líneas | Maestro |
| `E7_error_texto` | Texto en vez de número | Maestro |

## Estudio de escalabilidad

```bash
mpirun -np 3  --hostfile hostfile ./render_cluster test/escenarios/03_escalabilidad.work              # 1 trabajador: anotar el tiempo
mpirun -np 4  --hostfile hostfile ./render_cluster test/escenarios/03_escalabilidad.work --base-ms T  # 2 trabajadores
mpirun -np 6  --hostfile hostfile ./render_cluster test/escenarios/03_escalabilidad.work --base-ms T  # 4 trabajadores
mpirun -np 10 --hostfile hostfile ./render_cluster test/escenarios/03_escalabilidad.work --base-ms T  # 8 trabajadores
```

Para 6 y 10 procesos con 4 equipos, aumentar `slots` en el hostfile.

Nota para el informe: en este escenario cada lote pasa la mayor parte del tiempo en el
`Tiempo_Despacho_Gamma` (espera entre paquetes), así que el speedup sale casi lineal
(en pruebas locales: 2,00x con 2 trabajadores y 3,99x con 4). Con `09_lotes_pesados`
domina el cálculo y el speedup depende de los núcleos de cada equipo.
