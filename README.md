# LAB2_Flores_Zavala

## Integrantes

- **Rodrigo Flores** – 202173523-2  – Paralelo: 201
- **Francisca Zavala** – 202173632-8 – Paralelo: 201

## Cómo ejecutar el programa

Pasos para compilar y ejecutar el programa:

1. Compilar el programa utilizando `make` en la terminal:
  ```sh
  make
  ```
2. Ejecutar el programa con el siguiente comando, reemplazando `<dias_a_simular>` por la cantidad de días que se quiere simular, con un rango de entre 10 y 30:
  ```sh
  ./lab2 <dias_a_simular> 
  ```
  **Ejemplo:**
  ```sh
  ./lab2 10
  ```

## Especificación de algoritmos y desarrollo

### Arquitectura
- **1 Proceso Coordinador:** Gestiona la simulación, coordina equipos, calcula moral y verifica condiciones de fin.
- **4 Procesos Trabajadores:** Creados con `fork()`, cada uno representa un equipo (Agua, Alimentos, Refugio, Señales).

### Comunicación (IPC)
- **Memoria Compartida:** `mmap(MAP_SHARED | MAP_ANONYMOUS)` para compartir datos entre procesos.
- **Semáforos POSIX:** Sincronización mediante arrays `sem_inicio` y `sem_reporte`.

### Funcionamiento
El coordinador señala inicio de día (`sem_post`), los equipos trabajan de forma paralela generando recursos con probabilidades (30% éxito total, 50% parcial, 20% fracaso), reportan finalización (`sem_post`), y el coordinador espera todos los reportes (`sem_wait`) antes de evaluar.

### Sistema de Moral
Disminuye según recursos faltantes. Penalizaciones: Agua (5 pts/unidad), Alimentos (3 pts/unidad), Refugio (2 pts/unidad), Señales (5 pts/unidad).

### Finalización
- **Victoria:** 10 días consecutivos con señales suficientes
- **Derrota:** Moral = 0
- **Límite:** Días máximos alcanzados

## Supuestos realizados

1. **Probabilidades constantes:** Porcentajes de éxito iguales para todos los equipos y días.
2. **Recursos no acumulables:** Cada día comienza desde cero.
3. **Trabajo independiente:** Equipos sin coordinación entre sí.
4. **Penalizaciones proporcionales:** Pérdida de moral basada en unidades faltantes con pesos diferentes.
5. **Memoria anónima:** `MAP_ANONYMOUS` apropiado para procesos padre-hijo.
6. **Terminación ordenada:** Flag `terminar = true` para evitar procesos zombies.
7. **Semillas únicas:** Cada proceso con semilla `time() ^ (PID << 16)`.
8. **Sin persistencia:** Resultados solo en salida estándar.
