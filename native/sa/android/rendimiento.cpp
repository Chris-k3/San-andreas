// reSA Android Evolved: pistas de rendimiento (ADPF, Android 13+) para sostener el limite de fps.
//
// El hilo del juego (SDL_main) y el de render (GraphicsThread) entran en una sesion de APerformanceHint con el tiempo
// objetivo de un fotograma (1000 / limite ms). Cada fotograma se informa de cuanto trabajo hizo el hilo del juego (sin
// la espera del limitador), y el sistema sube o baja la frecuencia de los nucleos y mueve los hilos a los nucleos
// grandes cuando hace falta. En un Helio G99 (2 nucleos A76 y 6 A55) evita que el juego caiga en los pequenos.
//
// La API se busca con dlsym: el APK es para API 26+ y en Android 12 o anterior no existe; sin ella esto no hace nada.
#include <android/log.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

namespace {

typedef struct APerformanceHintManager APerformanceHintManager;
typedef struct APerformanceHintSession APerformanceHintSession;

typedef APerformanceHintManager *(*FnGetManager)();
typedef APerformanceHintSession *(*FnCreateSession)(APerformanceHintManager *, const int32_t *, size_t, int64_t);
typedef int (*FnReport)(APerformanceHintSession *, int64_t);
typedef int (*FnUpdateTarget)(APerformanceHintSession *, int64_t);

FnGetManager pGetManager;
FnCreateSession pCreateSession;
FnReport pReport;
FnUpdateTarget pUpdateTarget;

APerformanceHintSession *gSesion;
volatile int32_t gHiloJuego;
volatile int32_t gHiloRender;
bool gIntentado;
long long gObjetivo;       // ns por fotograma
long long gInicioTrabajo;  // ns: cuando acabo la espera del fotograma anterior
long long gTrabajo;        // ns: el trabajo del ultimo fotograma (resa_fin_trabajo)

long long Ahora()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000000000ll + t.tv_nsec;
}

long long Objetivo()
{
    const char *v = getenv("RESA_FRAMELIMIT");
    int limite = v ? atoi(v) : 0;
    if (limite <= 0 || limite > 240)
        limite = 60;
    return 1000000000ll / limite;
}

bool Cargar()
{
    void *android = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!android)
        return false;
    pGetManager = (FnGetManager)dlsym(android, "APerformanceHint_getManager");
    pCreateSession = (FnCreateSession)dlsym(android, "APerformanceHint_createSession");
    pReport = (FnReport)dlsym(android, "APerformanceHint_reportActualWorkDuration");
    pUpdateTarget = (FnUpdateTarget)dlsym(android, "APerformanceHint_updateTargetWorkDuration");
    return pGetManager && pCreateSession && pReport && pUpdateTarget;
}

// La sesion con los hilos que ya se conocen; se crea una vez, cuando el juego ya dibuja fotogramas
void CrearSesion()
{
    gIntentado = true;
    if (getenv("RESA_SIN_ADPF") || !Cargar()) {
        __android_log_write(ANDROID_LOG_INFO, "reSA", "rendimiento: sin ADPF (Android 12 o anterior)");
        return;
    }
    APerformanceHintManager *gestor = pGetManager();
    if (!gestor)
        return;
    int32_t hilos[2];
    size_t n = 0;
    if (gHiloJuego)
        hilos[n++] = gHiloJuego;
    if (gHiloRender)
        hilos[n++] = gHiloRender;
    if (n == 0)
        return;
    gObjetivo = Objetivo();
    gSesion = pCreateSession(gestor, hilos, n, gObjetivo);
    __android_log_print(ANDROID_LOG_INFO, "reSA", "rendimiento: ADPF %s (%d hilos, objetivo %.1f ms)",
                        gSesion ? "activo" : "no disponible en este telefono", (int)n, gObjetivo / 1e6);
}

}  // namespace

// sdl_main.cpp: el hilo del juego
extern "C" void resa_hilo_juego()
{
    gHiloJuego = gettid();
}

// RenderQueue.cpp (GraphicsThread): el hilo de render
extern "C" void resa_hilo_render()
{
    gHiloRender = gettid();
}

// osw_linux.cpp, justo antes de WaitForFrameLimit: fin del trabajo de este fotograma
extern "C" void resa_fin_trabajo()
{
    if (gInicioTrabajo)
        gTrabajo = Ahora() - gInicioTrabajo;
}

// estado_juego.cpp (resa_fotograma), justo despues de la espera: se informa y empieza el siguiente
void ResaRendimientoFotograma()
{
    static int fotogramas;
    long long ahora = Ahora();
    if (!gIntentado && ++fotogramas > 120)
        CrearSesion();
    if (gSesion && gTrabajo > 0 && gTrabajo < 1000000000ll)
        pReport(gSesion, gTrabajo);
    gTrabajo = 0;
    gInicioTrabajo = ahora;
}
