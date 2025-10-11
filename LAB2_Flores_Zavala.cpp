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

enum EquipoIndice
{
    AGUA = 0,
    ALIMENTOS = 1,
    REFUGIO = 2,
    SENIALES = 3
};

const int cant_equipos = 4;

struct Compartido
{
    sem_t sem_inicio[cant_equipos];
    sem_t sem_reporte[cant_equipos];

    int dia_actual;
    int dias_maximos;
    bool terminar;

    pid_t pid_equipo[cant_equipos];
    int unidades_recolectadas[cant_equipos];
    int porcentaje_exito[cant_equipos];
};

static Compartido *compartido = nullptr;
static pid_t pids_hijos[cant_equipos];

const int MINIMO_REQUERIDO[cant_equipos] = {8, 12, 4, 2};
const int PENALIZACION_POR_FALTA[cant_equipos] = {5, 3, 2, 5}; // Por unidad faltante: Agua, Alimentos, Refugio, Señales

// Frases para storytelling de cada equipo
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

const int NUM_FRASES = 3;

// --- Función que ejecuta cada equipo ---
void ciclo_equipo(int indice)
{
    unsigned semilla = time(nullptr) ^ (getpid() << 16);

    while (true)
    {
        sem_wait(&compartido->sem_inicio[indice]);
        if (compartido->terminar)
            break;

        int meta = MINIMO_REQUERIDO[indice];
        int produccion = 0;
        int porcentaje = 0;

        int aleatorio = rand_r(&semilla) % 100;
        if (aleatorio < 30)
        {
            porcentaje = 100;
            produccion = meta;
        }
        else if (aleatorio < 80)
        {
            int p = 50 + (rand_r(&semilla) % 31); // 50 a 80
            porcentaje = p;
            produccion = ceil(meta * (p / 100.0));
            if (produccion < 1)
                produccion = 1;
        }
        else
        {
            int p = rand_r(&semilla) % 30; // 0 a 29
            porcentaje = p;
            produccion = floor(meta * (p / 100.0));
        }

        compartido->unidades_recolectadas[indice] = produccion;
        compartido->porcentaje_exito[indice] = porcentaje;

        sem_post(&compartido->sem_reporte[indice]);
    }

    _exit(0);
}

// --- Crear los procesos hijos ---
void crear_equipos()
{
    for (int i = 0; i < cant_equipos; ++i)
    {
        pid_t pid = fork();
        if (pid < 0)
        {
            perror("Error al crear proceso hijo");
            exit(1);
        }
        else if (pid == 0)
        {
            ciclo_equipo(i);
        }
        else
        {
            pids_hijos[i] = pid;
            compartido->pid_equipo[i] = pid;
        }
    }
}

// --- Finalizar los hijos ---
void terminar_equipos()
{
    compartido->terminar = true;
    for (int i = 0; i < cant_equipos; ++i)
        sem_post(&compartido->sem_inicio[i]);
    for (int i = 0; i < cant_equipos; ++i)
        waitpid(pids_hijos[i], nullptr, 0);
}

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
    if (dias_maximos < 10)
        dias_maximos = 10;
    if (dias_maximos > 30)
        dias_maximos = 30;

    // Crear memoria compartida
    compartido = (Compartido *)mmap(nullptr, sizeof(Compartido),
                                    PROT_READ | PROT_WRITE,
                                    MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (compartido == MAP_FAILED)
    {
        perror("mmap");
        return 1;
    }

    compartido->dia_actual = 0;
    compartido->dias_maximos = dias_maximos;
    compartido->terminar = false;
    for (int i = 0; i < cant_equipos; ++i)
    {
        compartido->unidades_recolectadas[i] = 0;
        compartido->porcentaje_exito[i] = 0;
        compartido->pid_equipo[i] = 0;
        sem_init(&compartido->sem_inicio[i], 1, 0);
        sem_init(&compartido->sem_reporte[i], 1, 0);
    }

    crear_equipos();

    int moral = 100;
    int dias_consecutivos_seniales = 0;
    bool rescate = false;

    for (int dia = 1; dia <= dias_maximos && moral > 0 && !rescate; ++dia)
    {
        compartido->dia_actual = dia;

        // Generar índices aleatorios para las frases (usando el día como semilla)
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

        cout << "\n=== DÍA " << dia << " DE SUPERVIVENCIA ===\n";
        cout << "Iniciando equipos de recolección...\n";

        // Fase 1: Acciones iniciales de cada equipo
        cout << "[EQUIPO AGUA - PID: " << compartido->pid_equipo[AGUA] << "] " << frases_agua_fase1[idx_agua_1] << "\n";
        cout << "[EQUIPO ALIMENTOS - PID: " << compartido->pid_equipo[ALIMENTOS] << "] " << frases_alimentos_fase1[idx_alimentos_1] << "\n";
        cout << "[EQUIPO REFUGIO - PID: " << compartido->pid_equipo[REFUGIO] << "] " << frases_refugio_fase1[idx_refugio_1] << "\n";
        cout << "[EQUIPO SEÑALES - PID: " << compartido->pid_equipo[SENIALES] << "] " << frases_seniales_fase1[idx_seniales_1] << "\n";

        // Señalar a todos los equipos que comiencen el trabajo del día
        for (int i = 0; i < cant_equipos; ++i)
            sem_post(&compartido->sem_inicio[i]);

        // Fase 2: Progreso de trabajo (acciones intermedias)
        cout << "\n";
        cout << "[EQUIPO AGUA - PID: " << compartido->pid_equipo[AGUA] << "] " << frases_agua_fase2[idx_agua_2] << "\n";
        cout << "[EQUIPO REFUGIO - PID: " << compartido->pid_equipo[REFUGIO] << "] " << frases_refugio_fase2[idx_refugio_2] << "\n";
        cout << "[EQUIPO ALIMENTOS - PID: " << compartido->pid_equipo[ALIMENTOS] << "] " << frases_alimentos_fase2[idx_alimentos_2] << "\n";
        cout << "[EQUIPO SEÑALES - PID: " << compartido->pid_equipo[SENIALES] << "] " << frases_seniales_fase2[idx_seniales_2] << "\n";

        // Fase 3: Finalización de tareas
        cout << "\n";
        cout << "[EQUIPO AGUA - PID: " << compartido->pid_equipo[AGUA] << "] " << frases_agua_fase3[idx_agua_3] << "\n";
        cout << "[EQUIPO ALIMENTOS - PID: " << compartido->pid_equipo[ALIMENTOS] << "] " << frases_alimentos_fase3[idx_alimentos_3] << "\n";
        cout << "[EQUIPO REFUGIO - PID: " << compartido->pid_equipo[REFUGIO] << "] " << frases_refugio_fase3[idx_refugio_3] << "\n";
        cout << "[EQUIPO SEÑALES - PID: " << compartido->pid_equipo[SENIALES] << "] " << frases_seniales_fase3[idx_seniales_3] << "\n";

        // Esperar a que todos los equipos reporten
        for (int i = 0; i < cant_equipos; ++i)
            sem_wait(&compartido->sem_reporte[i]);

        // Leer INMEDIATAMENTE los resultados del día desde shared memory
        // (antes de imprimir nada, para evitar race conditions)
        int agua = compartido->unidades_recolectadas[AGUA];
        int comida = compartido->unidades_recolectadas[ALIMENTOS];
        int refugio = compartido->unidades_recolectadas[REFUGIO];
        int seniales = compartido->unidades_recolectadas[SENIALES];
        int porcentajes[cant_equipos];
        for (int i = 0; i < cant_equipos; ++i)
            porcentajes[i] = compartido->porcentaje_exito[i];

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

        // Determinar estado detallado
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

        if (todo_suficiente)
        {
            estado = "TODO BIEN";
        }
        else
        {
            estado = "SUPERVIVENCIA CRÍTICA (" + razon + ")";
        }

        cout << "Estado: " << estado << "\n";
        cout << "Moral del grupo: " << moral << "/100";
        if (perdida_moral > 0)
            cout << " (-" << perdida_moral << " por recursos faltantes)";
        cout << "\n";

        if (seniales >= MINIMO_REQUERIDO[SENIALES])
        {
            dias_consecutivos_seniales++;
            cout << "Días consecutivos con señales suficientes: " << dias_consecutivos_seniales << "\n";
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

    terminar_equipos();

    cout << "\nTodos los procesos terminaron correctamente.\n";

    cout << "\n--- RESUMEN FINAL ---\n";
    cout << "Moral final: " << moral << "/100\n";
    cout << "Resultado: ";
    if (moral <= 0)
        cout << "FRACASO (moral agotada)\n";
    else if (rescate)
        cout << "RESCATE EXITOSO\n";
    else
        cout << "LÍMITE DE DÍAS ALCANZADO\n";

    for (int i = 0; i < cant_equipos; ++i)
    {
        sem_destroy(&compartido->sem_inicio[i]);
        sem_destroy(&compartido->sem_reporte[i]);
    }
    munmap(compartido, sizeof(Compartido));

    return 0;
}
