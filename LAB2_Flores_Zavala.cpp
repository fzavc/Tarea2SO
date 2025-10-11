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
const int PENALIZACION_POR_FALTA[cant_equipos] = {0, 0, 0, 0};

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

    const char *nombres_equipos[cant_equipos] = {
        "AGUA", "ALIMENTOS", "REFUGIO", "SEÑALES"};

    for (int dia = 1; dia <= dias_maximos && moral > 0 && !rescate; ++dia)
    {
        compartido->dia_actual = dia;

        cout << "\n=== DÍA " << dia << " DE SUPERVIVENCIA ===\n";
        cout << "Iniciando equipos de recolección...\n";

        for (int i = 0; i < cant_equipos; ++i)
            cout << "[EQUIPO " << nombres_equipos[i]
                 << " - PID: " << compartido->pid_equipo[i] << "] Preparándose...\n";

        // Señalar a todos los equipos que comiencen el trabajo del día
        for (int i = 0; i < cant_equipos; ++i)
            sem_post(&compartido->sem_inicio[i]);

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

        cout << "\nREPORTES DEL DÍA:\n";
        cout << "- Equipo AGUA: " << agua << " unidades (" << porcentajes[AGUA] << "%)\n";
        cout << "- Equipo ALIMENTOS: " << comida << " unidades (" << porcentajes[ALIMENTOS] << "%)\n";
        cout << "- Equipo REFUGIO: " << refugio << " unidades (" << porcentajes[REFUGIO] << "%)\n";
        cout << "- Equipo SEÑALES: " << seniales << " unidades (" << porcentajes[SENIALES] << "%)\n";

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

        string estado = (agua >= MINIMO_REQUERIDO[AGUA] &&
                         comida >= MINIMO_REQUERIDO[ALIMENTOS] &&
                         refugio >= MINIMO_REQUERIDO[REFUGIO] &&
                         seniales >= MINIMO_REQUERIDO[SENIALES])
                            ? "TODO BIEN"
                            : "SUPERVIVENCIA CRÍTICA";

        cout << "Estado del grupo: " << estado << "\n";
        cout << "Moral actual: " << moral << "/100";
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
