// reSA Android Evolved: entrada del juego en Android.
//
// SDLActivity (Java) carga libSDL2.so y libmain.so y llama a SDL_main(argc, argv) en su hilo nativo. La main() del
// port de sa_modern (port/linux/platform/osw_linux.cpp) se compila aqui como gtasa_main (-Dmain=gtasa_main en
// native/sa/CMakeLists.txt). Los argumentos los pone SaActivity.getArguments() (--data <carpeta del juego>).
#include <SDL.h>
#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <unwind.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

// del motor: el estado del juego y el ultimo archivo que no encontro (osw_linux.cpp, win32.cpp); weak por si faltan
extern "C" unsigned resa_estado_juego() __attribute__((weak));
extern "C" const char* resa_ultimo_no_encontrado() __attribute__((weak));
extern "C" void resa_script_en_curso(char* texto, int tam) __attribute__((weak));

int gtasa_main(int argc, char** argv);

namespace {
// stdout y stderr del juego hacia logcat (etiqueta reSA): el port informa por stderr (diagnostics:, errores)
// y tambien a <datos>/logs/ultimo.log, para el informe de fallos (InformeFallos.java)
int gTuberia[2];
int gLog = -1;
void* Volcar(void*) {
    char linea[1024];
    FILE* f = fdopen(gTuberia[0], "r");
    while (f && fgets(linea, sizeof(linea), f)) {
        __android_log_write(ANDROID_LOG_INFO, "reSA", linea);
        if (gLog >= 0) {
            write(gLog, linea, strlen(linea));
        }
    }
    return nullptr;
}
void RedirigirSalida() {
    setvbuf(stdout, nullptr, _IOLBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    if (pipe(gTuberia) != 0) {
        return;
    }
    dup2(gTuberia[1], 1);
    dup2(gTuberia[1], 2);
    pthread_t hilo;
    pthread_create(&hilo, nullptr, Volcar, nullptr);
    pthread_detach(hilo);
}

char gDatos[1024] = "/sdcard/reSA";

// Carpeta de usuario (partidas, ajustes): <datos>/Usuario, si no la fija GTASA_USER_DIR. En Android no hay $HOME.
void CarpetaUsuario(int argc, char** argv) {
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--data") == 0) {
            snprintf(gDatos, sizeof(gDatos), "%s", argv[i + 1]);
            if (getenv("GTASA_USER_DIR")) {
                return;
            }
            char ruta[1024];
            snprintf(ruta, sizeof(ruta), "%s/Usuario", argv[i + 1]);
            mkdir(ruta, 0775);
            setenv("GTASA_USER_DIR", ruta, 1);
            return;
        }
    }
}
// ---- los fallos: la senal y la pila al log, y la marca <datos>/logs/fallo para el siguiente arranque ----

char gMarcaFallo[1100];

void Escribir(const char* t) {
    if (gLog >= 0) {
        write(gLog, t, strlen(t));
    }
    __android_log_write(ANDROID_LOG_ERROR, "reSA", t);
}

struct Pila {
    void* direcciones[48];
    int n;
};

_Unwind_Reason_Code Paso(struct _Unwind_Context* contexto, void* datos) {
    Pila* pila = static_cast<Pila*>(datos);
    uintptr_t pc = _Unwind_GetIP(contexto);
    if (pc && pila->n < 48) {
        pila->direcciones[pila->n++] = reinterpret_cast<void*>(pc);
    }
    return pila->n < 48 ? _URC_NO_REASON : _URC_END_OF_STACK;
}

// una direccion como modulo+desplazamiento y su funcion, si dladdr la conoce
void Direccion(const char* etiqueta, void* dir) {
    char t[512];
    Dl_info d = {};
    if (dir && dladdr(dir, &d) && d.dli_fname) {
        const char* modulo = strrchr(d.dli_fname, '/');
        snprintf(t, sizeof(t), "  %s %s+0x%lx %s\n", etiqueta, modulo ? modulo + 1 : d.dli_fname,
                 (unsigned long)((char*)dir - (char*)d.dli_fbase), d.dli_sname ? d.dli_sname : "");
    } else {
        snprintf(t, sizeof(t), "  %s %p\n", etiqueta, dir);
    }
    Escribir(t);
}

void Fallo(int senal, siginfo_t* info, void* contexto) {
    char t[640];
    const char* nombre = senal == SIGSEGV ? "SIGSEGV" : senal == SIGABRT ? "SIGABRT" : senal == SIGBUS ? "SIGBUS"
                       : senal == SIGFPE ? "SIGFPE" : senal == SIGILL ? "SIGILL" : "?";
    snprintf(t, sizeof(t), "\n*** FALLO: senal %d (%s), direccion %p, estado del juego %d ***\n", senal, nombre,
             info ? info->si_addr : nullptr, resa_estado_juego ? (int)resa_estado_juego() : -1);
    Escribir(t);
    // el ultimo archivo que no se encontro: un fread o fgets sobre un archivo que falta acaba aqui (FORTIFY)
    const char* falta = resa_ultimo_no_encontrado ? resa_ultimo_no_encontrado() : nullptr;
    if (falta && falta[0]) {
        snprintf(t, sizeof(t), "  ultimo archivo que no se encontro: %s\n", falta);
        Escribir(t);
    }
    if (resa_script_en_curso) {
        resa_script_en_curso(t, sizeof(t));
        Escribir(t);
    }
    // donde se rompio: el contador de programa y la vuelta, del contexto de la senal (no dependen del desenrollado)
    if (contexto) {
        const ucontext_t* uc = static_cast<const ucontext_t*>(contexto);
#if defined(__aarch64__)
        Direccion("pc", reinterpret_cast<void*>(uc->uc_mcontext.pc));
        Direccion("lr", reinterpret_cast<void*>(uc->uc_mcontext.regs[30]));
#elif defined(__arm__)
        Direccion("pc", reinterpret_cast<void*>(uc->uc_mcontext.arm_pc));
        Direccion("lr", reinterpret_cast<void*>(uc->uc_mcontext.arm_lr));
#endif
    }
    Pila pila = {};
    _Unwind_Backtrace(Paso, &pila);
    for (int i = 0; i < pila.n; i++) {
        Dl_info d = {};
        if (dladdr(pila.direcciones[i], &d) && d.dli_fname) {
            const char* modulo = strrchr(d.dli_fname, '/');
            snprintf(t, sizeof(t), "  #%02d %s+0x%lx %s\n", i, modulo ? modulo + 1 : d.dli_fname,
                     (unsigned long)((char*)pila.direcciones[i] - (char*)d.dli_fbase), d.dli_sname ? d.dli_sname : "");
        } else {
            snprintf(t, sizeof(t), "  #%02d %p\n", i, pila.direcciones[i]);
        }
        Escribir(t);
    }
    if (gLog >= 0) {
        fsync(gLog);
    }
    int marca = open(gMarcaFallo, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (marca >= 0) {
        write(marca, nombre, strlen(nombre));
        close(marca);
    }
    // lo de siempre despues: el volcado del sistema (tombstone) y el cierre
    signal(senal, SIG_DFL);
    raise(senal);
}

void PrepararLog() {
    char carpeta[1100], ruta[1100], anterior[1100];
    snprintf(carpeta, sizeof(carpeta), "%s/logs", gDatos);
    mkdir(carpeta, 0775);
    snprintf(ruta, sizeof(ruta), "%s/ultimo.log", carpeta);
    snprintf(anterior, sizeof(anterior), "%s/anterior.log", carpeta);
    rename(ruta, anterior);
    gLog = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644);
    snprintf(gMarcaFallo, sizeof(gMarcaFallo), "%s/fallo", carpeta);
    static char pilaAlterna[64 * 1024];
    stack_t alterna = {};
    alterna.ss_sp = pilaAlterna;
    alterna.ss_size = sizeof(pilaAlterna);
    sigaltstack(&alterna, nullptr);
    struct sigaction accion = {};
    accion.sa_sigaction = Fallo;
    accion.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&accion.sa_mask);
    int senales[] = {SIGSEGV, SIGABRT, SIGBUS, SIGFPE, SIGILL};
    for (int s : senales) {
        sigaction(s, &accion, nullptr);
    }
}
} // namespace

// La carpeta de datos del juego (--data): la de CLEO cuelga de ella
extern "C" const char* resa_carpeta_datos() {
    return gDatos;
}

extern "C" void resa_mando_tactil_crear();
extern "C" void resa_hilo_juego();
void PortHangWaitForUser(bool waiting);

// En segundo plano SDL deja el hilo del juego parado en SDL_PollEvent hasta volver: no es un cuelgue, y el watchdog
// de sa_modern no debe contarlo (escribia un hang-*.txt cada vez que se cambiaba de app mas de 10 s)
extern "C" int IsAndroidPaused;
extern "C" int AndroidGLReleased;
void PortRenderQueueWake();

static int VigiaSegundoPlano(void*, SDL_Event* evento) {
    static volatile int fuera = 0;
    if (evento->type == SDL_APP_WILLENTERBACKGROUND) {
        // El hilo de render suelta el contexto GL antes de que Android destruya la superficie; si no, al volver
        // seguiria dibujando en la vieja (BufferQueue abandonada: pantalla negra)
        __atomic_store_n(&IsAndroidPaused, 1, __ATOMIC_SEQ_CST);
        PortRenderQueueWake();
        for (int i = 0; i < 200 && !__atomic_load_n(&AndroidGLReleased, __ATOMIC_SEQ_CST); i++)
            usleep(5000);
        if (!__atomic_load_n(&AndroidGLReleased, __ATOMIC_SEQ_CST))
            fprintf(stderr, "pausa: el hilo de render no solto el contexto GL a tiempo\n");
        if (__atomic_exchange_n(&fuera, 1, __ATOMIC_ACQ_REL) == 0)
            PortHangWaitForUser(true);
    } else if (evento->type == SDL_APP_DIDENTERFOREGROUND) {
        // la superficie nueva ya existe (SDLActivity reanuda solo con ella lista): el hilo de render la toma
        __atomic_store_n(&IsAndroidPaused, 0, __ATOMIC_SEQ_CST);
        if (__atomic_exchange_n(&fuera, 0, __ATOMIC_ACQ_REL) == 1)
            PortHangWaitForUser(false);
    }
    return 1;
}

extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char** argv) {
    // El motor solo arranca una vez por proceso (SaActivity.onDestroy cierra el proceso); si aun asi vuelve, mejor
    // salir que fallar con "Android only supports one window"
    static int vueltas = 0;
    if (vueltas++ > 0) {
        __android_log_print(ANDROID_LOG_WARN, "reSA", "SDL_main otra vez en el mismo proceso: se cierra");
        _exit(0);
    }
    RedirigirSalida();
    resa_hilo_juego();  // las pistas de rendimiento (rendimiento.cpp): este es el hilo del juego
    CarpetaUsuario(argc, argv);
    PrepararLog();
    // Sin la ventana de seleccion de PC (en el movil no hay nada que elegir): GL ES 2 directo
    setenv("GTASA_PORT_SELECT", "skip", 0);
    setenv("GTASA_RENDERER", "gles2", 0);
    // Mandos: ni el acelerometro ni el lector de huellas (uinput-fpc, 0000:0000) son mandos; el tactil es el primero
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES, "0x0000/0x0000");
    // Los toques que no son botones llegan al juego como raton (el menu de PC), no como dedos
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    resa_mando_tactil_crear();
    SDL_AddEventWatch(VigiaSegundoPlano, nullptr);
    __android_log_print(ANDROID_LOG_INFO, "reSA", "reSA Android Evolved (sa_modern): %d argumentos", argc);
    return gtasa_main(argc, argv);
}
