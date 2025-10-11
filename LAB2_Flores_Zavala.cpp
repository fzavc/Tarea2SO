/*
 * LAB2: Sistema de Supervivencia en Isla Remota
 * Simulación de gestión de recursos con procesos paralelos
 * Comunicación mediante memoria compartida y semáforos
 */

#include <iostream>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <string>
#include <semaphore.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <unistd.h>

using namespace std;

// ============================================================================
// CONSTANTES Y CONFIGURACIÓN
// ============================================================================

#define CANTIDAD_EQUIPOS 4
#define NUM_FRASES 3

enum EquipoIndice
{
    AGUA = 0,
    ALIMENTOS = 1,
    REFUGIO = 2,
    SENIALES = 3
};

const int MINIMO_REQUERIDO[CANTIDAD_EQUIPOS] = {8, 12, 4, 2};
const int PENALIZACION_POR_FALTA[CANTIDAD_EQUIPOS] = {5, 3, 2, 5};

// ============================================================================
// ESTRUCTURA DE MEMORIA COMPARTIDA
// ============================================================================

struct Compartido
{
    sem_t sem_inicio[CANTIDAD_EQUIPOS];
    sem_t sem_reporte[CANTIDAD_EQUIPOS];

    int dia_actual;
    int dias_maximos;
    bool terminar;

    pid_t pid_equipo[CANTIDAD_EQUIPOS];
    int unidades_recolectadas[CANTIDAD_EQUIPOS];
    int porcentaje_exito[CANTIDAD_EQUIPOS];
};

// ============================================================================
// VARIABLES GLOBALES
// ============================================================================

static Compartido *compartido = nullptr;
static pid_t pids_hijos[CANTIDAD_EQUIPOS];

// ============================================================================
// FRASES PARA STORYTELLING
// ============================================================================

// Equipo Agua
const char *frases_agua_fase1[] = {
    "Explorando fuentes de agua...",
    "Buscando arroyos cercanos...",
    "Inspeccionando pozas naturales..."};

const char *frases_agua_fase2[] = {
    "Recolectando agua del arroyo encontrado...",
    "Llenando recipientes con agua de manantial...",
    "Extrayendo agua de una fuente limpia..."};

const char *frases_agua_fase3[] = {
    "Purificando agua recolectada...",
    "Filtrando agua para consumo...",
    "Hirviendo agua para hacerla potable..."};

// Equipo Alimentos
const char *frases_alimentos_fase1[] = {
    "Explorando territorio para cazar...",
    "Rastreando señales de vida silvestre...",
    "Preparando trampas y anzuelos..."};

const char *frases_alimentos_fase2[] = {
    "Intentando pescar en la laguna...",
    "Siguiendo rastros de animales pequeños...",
    "Recolectando frutas y raíces comestibles..."};

const char *frases_alimentos_fase3[] = {
    "¡Capturado pez pequeño! Preparando...",
    "Procesando alimentos recolectados...",
    "Limpiando y cocinando la pesca del día..."};

// Equipo Refugio
const char *frases_refugio_fase1[] = {
    "Buscando materiales de construcción...",
    "Explorando el bosque en busca de recursos...",
    "Identificando árboles adecuados para madera..."};

const char *frases_refugio_fase2[] = {
    "Cortando ramas útiles...",
    "Reuniendo piedras y troncos resistentes...",
    "Preparando materiales para el refugio..."};

const char *frases_refugio_fase3[] = {
    "Construyendo refugio básico...",
    "Reforzando estructura del campamento...",
    "Mejorando aislamiento del refugio..."};

// Equipo Señales
const char *frases_seniales_fase1[] = {
    "Recolectando combustible seco...",
    "Buscando leña para las fogatas...",
    "Reuniendo material inflamable..."};

const char *frases_seniales_fase2[] = {
    "Manteniendo fogata de señales...",
    "Avivando las llamas de señalización...",
    "Alimentando el fuego de rescate..."};

const char *frases_seniales_fase3[] = {
    "Creando señales de humo...",
    "Generando columnas de humo visibles...",
    "Preparando señales luminosas para la noche..."};

// ============================================================================
// FUNCIONES DE PROCESOS HIJOS
// ============================================================================

/**
 * Ciclo de trabajo de cada equipo (proceso hijo)
 *
 * Descripción:
 * Esta función es ejecutada por cada proceso hijo (equipo). Implementa un bucle
 * infinito donde el proceso espera señales del coordinador, simula la recolección
 * de recursos con probabilidades de éxito variadas (30% éxito total, 50% parcial,
 * 20% fracaso), escribe los resultados en memoria compartida, y notifica al
 * coordinador. El ciclo termina cuando recibe la señal de terminación.
 *
 * Parámetros:
 * @param indice - Índice del equipo (0=AGUA, 1=ALIMENTOS, 2=REFUGIO, 3=SEÑALES)
 *                 que determina qué recursos recolectar y qué semáforos usar.
 *
 * Retorno:
 * @return void - No retorna porque termina con _exit(0). Se usa _exit() en lugar
 *                de return para terminar el proceso hijo sin ejecutar destructores
 *                globales que podrían interferir con el proceso padre.
 */
void ciclo_equipo(int indice)
{
    unsigned semilla = time(nullptr) ^ (getpid() << 16);

    while (true)
    {
        // Esperar señal de inicio del coordinador
        sem_wait(&compartido->sem_inicio[indice]);

        if (compartido->terminar)
            break;

        // Calcular producción basada en probabilidades
        int meta = MINIMO_REQUERIDO[indice];
        int produccion = 0;
        int porcentaje = 0;
        int aleatorio = rand_r(&semilla) % 100;

        if (aleatorio < 30)
        {
            // Éxito total (30% probabilidad)
            porcentaje = 100;
            produccion = meta;
        }
        else if (aleatorio < 80)
        {
            // Éxito parcial (50% probabilidad)
            int p = 50 + (rand_r(&semilla) % 31);
            porcentaje = p;
            produccion = ceil(meta * (p / 100.0));
            if (produccion < 1)
                produccion = 1;
        }
        else
        {
            // Fracaso (20% probabilidad)
            int p = rand_r(&semilla) % 30;
            porcentaje = p;
            produccion = floor(meta * (p / 100.0));
        }

        // Escribir resultados en memoria compartida
        compartido->unidades_recolectadas[indice] = produccion;
        compartido->porcentaje_exito[indice] = porcentaje;

        // Señalar que el trabajo está completo
        sem_post(&compartido->sem_reporte[indice]);
    }

    _exit(0);
}

// ============================================================================
// FUNCIONES DE GESTIÓN DE PROCESOS
// ============================================================================

/**
 * Crear los 4 procesos hijos (equipos de trabajo)
 *
 * Descripción:
 * Utiliza fork() para crear 4 procesos hijos independientes. Cada proceso hijo
 * ejecutará la función ciclo_equipo() con su índice correspondiente. El proceso
 * padre almacena los PIDs de los hijos en arrays globales y en memoria compartida
 * para control y seguimiento. Si fork() falla, el programa termina con error.
 *
 * Parámetros:
 * Ninguno - Usa variables globales: compartido, pids_hijos, y CANTIDAD_EQUIPOS
 *
 * Retorno:
 * @return void - No retorna valor porque su propósito es crear los procesos.
 *                Los efectos se ven en los procesos creados y los arrays de PIDs
 *                modificados. En caso de error, termina el programa con exit(1).
 */
void crear_equipos()
{
    for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
    {
        pid_t pid = fork();

        if (pid < 0)
        {
            perror("Error al crear proceso hijo");
            exit(1);
        }
        else if (pid == 0)
        {
            // Proceso hijo: ejecutar ciclo de equipo
            ciclo_equipo(i);
        }
        else
        {
            // Proceso padre: guardar PID del hijo
            pids_hijos[i] = pid;
            compartido->pid_equipo[i] = pid;
        }
    }
}

/**
 * Terminar todos los procesos hijos de forma ordenada
 *
 * Descripción:
 * Implementa un shutdown graceful (terminación ordenada) de todos los procesos hijos.
 * Primero activa la bandera de terminación en memoria compartida, luego despierta
 * a todos los hijos con sem_post() para que vean la bandera y terminen sus ciclos,
 * finalmente espera a que cada hijo termine con waitpid() para evitar procesos
 * zombies y asegurar limpieza completa.
 *
 * Parámetros:
 * Ninguno - Usa variables globales: compartido y pids_hijos
 *
 * Retorno:
 * @return void - No retorna valor porque su propósito es coordinar la terminación.
 *                La función garantiza que todos los hijos terminen antes de retornar,
 *                previniendo procesos zombies y condiciones de carrera.
 */
void terminar_equipos()
{
    compartido->terminar = true;

    // Despertar a todos los equipos para que vean la señal de terminación
    for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
        sem_post(&compartido->sem_inicio[i]);

    // Esperar a que todos terminen
    for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
        waitpid(pids_hijos[i], nullptr, 0);
}

// ============================================================================
// FUNCIÓN PRINCIPAL
// ============================================================================

/**
 * Función principal del programa - Coordinador de la simulación
 *
 * Descripción:
 * Punto de entrada del programa que actúa como proceso coordinador. Implementa
 * el ciclo completo de simulación de supervivencia:
 * 1. Valida argumentos y obtiene días a simular (10-30)
 * 2. Crea memoria compartida con mmap() para IPC entre procesos
 * 3. Inicializa semáforos POSIX para sincronización
 * 4. Crea 4 procesos hijos (equipos de trabajo)
 * 5. Ejecuta bucle principal coordinando:
 *    - Storytelling con frases aleatorias
 *    - Sincronización de equipos con semáforos
 *    - Cálculo de moral basado en recursos faltantes
 *    - Verificación de condiciones de victoria/derrota
 * 6. Termina procesos hijos ordenadamente
 * 7. Libera recursos (semáforos y memoria compartida)
 *
 * Parámetros:
 * @param argc - Número de argumentos de línea de comandos (debe ser >= 2)
 * @param argv - Array de argumentos. argv[1] debe ser el número de días (10-30)
 *
 * Retorno:
 * @return int - Código de salida del programa:
 *               0 = Ejecución exitosa (rescate, límite de días, o moral agotada)
 *               1 = Error (falta argumento, fallo mmap, etc.)
 *               El código de retorno permite verificar si hubo errores de ejecución,
 *               independientemente del resultado de la simulación.
 */
int main(int argc, char **argv)
{
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    if (argc < 2)
    {
        cout << "Uso: " << argv[0] << " <dias_a_simular> (entre 10 y 30)\n";
        return 1;
    }

    int dias_maximos = atoi(argv[1]);
    while (dias_maximos < 10 || dias_maximos > 30)
    {
        cout << "El número de días debe estar entre 10 y 30.\n";
        cout << "Por favor, ingrese un número válido: ";
        cin >> dias_maximos;
    }

    // ========================================================================
    // INICIALIZACIÓN DE MEMORIA COMPARTIDA
    // ========================================================================

    compartido = (Compartido *)mmap(
        nullptr, // kernel choose the address where memory will be mapped
        sizeof(Compartido),
        PROT_READ | PROT_WRITE,
        MAP_SHARED | MAP_ANONYMOUS,
        -1,
        0);

    if (compartido == MAP_FAILED)
    {
        perror("Error al crear memoria compartida (mmap)");
        cerr << "Tamaño solicitado: " << sizeof(Compartido) << " bytes\n";
        return 1;
    }

    // Inicializar estructura compartida
    compartido->dia_actual = 0;
    compartido->dias_maximos = dias_maximos;
    compartido->terminar = false;

    for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
    {
        compartido->unidades_recolectadas[i] = 0;
        compartido->porcentaje_exito[i] = 0;
        compartido->pid_equipo[i] = 0;
        sem_init(&compartido->sem_inicio[i], 1, 0);
        sem_init(&compartido->sem_reporte[i], 1, 0);
    }

    // ========================================================================
    // CREAR EQUIPOS Y VARIABLES DE SIMULACIÓN
    // ========================================================================

    crear_equipos();

    int moral = 100;
    int dias_consecutivos_seniales = 0;
    bool rescate = false;

    // ========================================================================
    // BUCLE PRINCIPAL DE SIMULACIÓN
    // ========================================================================

    for (int dia = 1; dia <= dias_maximos && moral > 0 && !rescate; ++dia)
    {
        compartido->dia_actual = dia;

        // Generar índices aleatorios para frases de storytelling
        srand(time(nullptr) + dia);
        int idx_agua_1 = rand() % NUM_FRASES;
        int idx_agua_2 = rand() % NUM_FRASES;
        int idx_agua_3 = rand() % NUM_FRASES;
        int idx_alimentos_1 = rand() % NUM_FRASES;
        int idx_alimentos_2 = rand() % NUM_FRASES;
        int idx_alimentos_3 = rand() % NUM_FRASES;
        int idx_refugio_1 = rand() % NUM_FRASES;
        int idx_refugio_2 = rand() % NUM_FRASES;
        int idx_refugio_3 = rand() % NUM_FRASES;
        int idx_seniales_1 = rand() % NUM_FRASES;
        int idx_seniales_2 = rand() % NUM_FRASES;
        int idx_seniales_3 = rand() % NUM_FRASES;

        // --------------------------------------------------------------------
        // INICIO DEL DÍA - FASE 1: PREPARACIÓN
        // --------------------------------------------------------------------

        cout << "\n=== DÍA " << dia << " DE SUPERVIVENCIA ===\n";
        cout << "Iniciando equipos de recolección...\n";

        cout << "[EQUIPO AGUA - PID: " << compartido->pid_equipo[AGUA] << "] "
             << frases_agua_fase1[idx_agua_1] << "\n";
        cout << "[EQUIPO ALIMENTOS - PID: " << compartido->pid_equipo[ALIMENTOS] << "] "
             << frases_alimentos_fase1[idx_alimentos_1] << "\n";
        cout << "[EQUIPO REFUGIO - PID: " << compartido->pid_equipo[REFUGIO] << "] "
             << frases_refugio_fase1[idx_refugio_1] << "\n";
        cout << "[EQUIPO SEÑALES - PID: " << compartido->pid_equipo[SENIALES] << "] "
             << frases_seniales_fase1[idx_seniales_1] << "\n";

        // Señalar inicio de trabajo a todos los equipos
        for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
            sem_post(&compartido->sem_inicio[i]);

        // --------------------------------------------------------------------
        // FASE 2: EJECUCIÓN DEL TRABAJO
        // --------------------------------------------------------------------

        cout << "\n";
        cout << "[EQUIPO AGUA - PID: " << compartido->pid_equipo[AGUA] << "] "
             << frases_agua_fase2[idx_agua_2] << "\n";
        cout << "[EQUIPO REFUGIO - PID: " << compartido->pid_equipo[REFUGIO] << "] "
             << frases_refugio_fase2[idx_refugio_2] << "\n";
        cout << "[EQUIPO ALIMENTOS - PID: " << compartido->pid_equipo[ALIMENTOS] << "] "
             << frases_alimentos_fase2[idx_alimentos_2] << "\n";
        cout << "[EQUIPO SEÑALES - PID: " << compartido->pid_equipo[SENIALES] << "] "
             << frases_seniales_fase2[idx_seniales_2] << "\n";

        // --------------------------------------------------------------------
        // FASE 3: FINALIZACIÓN
        // --------------------------------------------------------------------

        cout << "\n";
        cout << "[EQUIPO AGUA - PID: " << compartido->pid_equipo[AGUA] << "] "
             << frases_agua_fase3[idx_agua_3] << "\n";
        cout << "[EQUIPO ALIMENTOS - PID: " << compartido->pid_equipo[ALIMENTOS] << "] "
             << frases_alimentos_fase3[idx_alimentos_3] << "\n";
        cout << "[EQUIPO REFUGIO - PID: " << compartido->pid_equipo[REFUGIO] << "] "
             << frases_refugio_fase3[idx_refugio_3] << "\n";
        cout << "[EQUIPO SEÑALES - PID: " << compartido->pid_equipo[SENIALES] << "] "
             << frases_seniales_fase3[idx_seniales_3] << "\n";

        // --------------------------------------------------------------------
        // ESPERAR REPORTES Y LEER RESULTADOS
        // --------------------------------------------------------------------

        for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
            sem_wait(&compartido->sem_reporte[i]);

        // Leer resultados inmediatamente para evitar race conditions
        int agua = compartido->unidades_recolectadas[AGUA];
        int comida = compartido->unidades_recolectadas[ALIMENTOS];
        int refugio = compartido->unidades_recolectadas[REFUGIO];
        int seniales = compartido->unidades_recolectadas[SENIALES];
        int porcentajes[CANTIDAD_EQUIPOS];

        for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
            porcentajes[i] = compartido->porcentaje_exito[i];

        // --------------------------------------------------------------------
        // MOSTRAR REPORTES Y RESULTADOS
        // --------------------------------------------------------------------

        cout << "\nREPORTES FINALES:\n";
        cout << "- Equipo Agua completó ciclo: " << agua << " unidades obtenidas\n";
        cout << "- Equipo Alimentos completó ciclo: " << comida << " unidades obtenidas\n";
        cout << "- Equipo Refugio completó ciclo: " << refugio << " unidades obtenidas\n";
        cout << "- Equipo Señales completó ciclo: " << seniales << " unidades obtenidas\n";

        cout << "\nRESULTADOS DEL DÍA:\n";

        auto mostrar = [](string nombre, int obtenido, int necesario)
        {
            cout << "- " << nombre << ": " << obtenido << "/" << necesario
                 << (obtenido >= necesario ? " (SUFICIENTE)\n" : " (INSUFICIENTE)\n");
        };

        mostrar("Agua recolectada", agua, MINIMO_REQUERIDO[AGUA]);
        mostrar("Alimentos obtenidos", comida, MINIMO_REQUERIDO[ALIMENTOS]);
        mostrar("Materiales de construcción", refugio, MINIMO_REQUERIDO[REFUGIO]);
        mostrar("Señales mantenidas", seniales, MINIMO_REQUERIDO[SENIALES]);

        // --------------------------------------------------------------------
        // CALCULAR PÉRDIDA DE MORAL
        // --------------------------------------------------------------------

        int perdida_moral = 0;

        if (agua < MINIMO_REQUERIDO[AGUA])
            perdida_moral += (MINIMO_REQUERIDO[AGUA] - agua) * PENALIZACION_POR_FALTA[AGUA];
        if (comida < MINIMO_REQUERIDO[ALIMENTOS])
            perdida_moral += (MINIMO_REQUERIDO[ALIMENTOS] - comida) * PENALIZACION_POR_FALTA[ALIMENTOS];
        if (refugio < MINIMO_REQUERIDO[REFUGIO])
            perdida_moral += (MINIMO_REQUERIDO[REFUGIO] - refugio) * PENALIZACION_POR_FALTA[REFUGIO];
        if (seniales < MINIMO_REQUERIDO[SENIALES])
            perdida_moral += (MINIMO_REQUERIDO[SENIALES] - seniales) * PENALIZACION_POR_FALTA[SENIALES];

        moral -= perdida_moral;
        if (moral < 0)
            moral = 0;

        // --------------------------------------------------------------------
        // DETERMINAR Y MOSTRAR ESTADO DEL GRUPO
        // --------------------------------------------------------------------

        string estado;
        string razon = "";
        bool todo_suficiente = true;

        if (agua < MINIMO_REQUERIDO[AGUA])
        {
            todo_suficiente = false;
            razon = "falta agua";
        }
        if (comida < MINIMO_REQUERIDO[ALIMENTOS])
        {
            todo_suficiente = false;
            if (!razon.empty())
                razon += " y ";
            razon += "falta alimento";
        }
        if (refugio < MINIMO_REQUERIDO[REFUGIO])
        {
            todo_suficiente = false;
            if (!razon.empty())
                razon += " y ";
            razon += "falta refugio";
        }
        if (seniales < MINIMO_REQUERIDO[SENIALES])
        {
            todo_suficiente = false;
            if (!razon.empty())
                razon += " y ";
            razon += "faltan señales";
        }

        estado = todo_suficiente ? "TODO BIEN" : "SUPERVIVENCIA CRÍTICA (" + razon + ")";

        cout << "Estado: " << estado << "\n";
        cout << "Moral del grupo: " << moral << "/100";
        if (perdida_moral > 0)
            cout << " (-" << perdida_moral << " por recursos faltantes)";
        cout << "\n";

        // --------------------------------------------------------------------
        // VERIFICAR CONDICIONES DE RESCATE
        // --------------------------------------------------------------------

        if (seniales >= MINIMO_REQUERIDO[SENIALES])
        {
            dias_consecutivos_seniales++;
            cout << "Días consecutivos con señales suficientes: "
                 << dias_consecutivos_seniales << "\n";
        }
        else
        {
            dias_consecutivos_seniales = 0;
        }

        if (dias_consecutivos_seniales >= 10)
        {
            rescate = true;
            cout << "¡RESCATE EXITOSO! Se mantuvieron señales por 10 días consecutivos.\n";
        }
        else if (moral <= 0)
        {
            cout << "La moral ha llegado a 0. El grupo no puede continuar.\n";
        }
    }

    // ========================================================================
    // LIMPIEZA Y FINALIZACIÓN
    // ========================================================================

    terminar_equipos();

    cout << "\nTodos los procesos terminaron correctamente.\n";

    // ========================================================================
    // RESUMEN FINAL
    // ========================================================================

    cout << "\n--- RESUMEN FINAL ---\n";
    cout << "Moral final: " << moral << "/100\n";
    cout << "Resultado: ";

    if (moral <= 0)
        cout << "FRACASO (moral agotada)\n";
    else if (rescate)
        cout << "RESCATE EXITOSO\n";
    else
        cout << "LÍMITE DE DÍAS ALCANZADO\n";

    // Limpiar recursos
    for (int i = 0; i < CANTIDAD_EQUIPOS; ++i)
    {
        sem_destroy(&compartido->sem_inicio[i]);
        sem_destroy(&compartido->sem_reporte[i]);
    }
    munmap(compartido, sizeof(Compartido));

    return 0;
}
