// reSA Android Evolved: lo que el mando tactil necesita saber del juego para elegir su disposicion (a pie, armado, en
// coche, en moto...). Codigo del juego (C++98, con las cabeceras de sa_modern); se lee desde el hilo de la interfaz de
// Android sin cerrojos: es solo para pintar botones, un fotograma de retraso no importa.
#include "Core/player.h"
#include "Peds/PlayerPed.h"
#include "Vehicles/Vehicle.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "FrontEnd/Frontend.h"
#include "Animation/CutsceneMgr.h"
#include "Weapons/WeaponInfo.h"
#include "Core/Camera.h"
#include "Control/script.h"
#include "Core/ModelIds.h"

// Los valores que lee MandoTactil.java (CONTEXTO_*)
enum {
    CONTEXTO_NINGUNO = 0,  // menu, carga: sin botones (el menu se toca como raton)
    CONTEXTO_A_PIE,
    CONTEXTO_COMBATE,
    CONTEXTO_COCHE,
    CONTEXTO_MOTO,
    CONTEXTO_BICI,
    CONTEXTO_BARCO,
    CONTEXTO_HELICOPTERO,
    CONTEXTO_AVION,
    CONTEXTO_TREN,
    CONTEXTO_CINEMATICA,
    CONTEXTO_TANQUE,    // el Rhino: dispara con el canon (la torreta sigue a la camara)
    CONTEXTO_BOMBEROS,  // camion de bomberos y SWAT: el canon de agua
    CONTEXTO_LOWRIDER,  // el baile de los lowriders (LOWGAME): flechas que mueven los sticks
};

// El script del baile de los lowriders (LOWGAME, en la mision de Cesar y en los concursos) lee los sticks con
// get_position_of_analogue_sticks mientras dura el baile (script6.cpp lo avisa aqui): hasta un rato despues de la
// ultima lectura, el mando tactil pone sus flechas
#include <strings.h>
#include <time.h>

static volatile long long lowriderMs;

static long long AhoraMs()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

void ResaScriptLeeSticks(const char *nombre)
{
    if (strncasecmp(nombre, "lowgame", 8) == 0)
        lowriderMs = AhoraMs();
}

extern "C" int resa_contexto_juego()
{
    if (FrontEndMenuManager.m_field5c || FrontEndMenuManager.m_MainMenu)
        return CONTEXTO_NINGUNO;
    if (CCutsceneMgr::IsCutsceneRunning())
        return CONTEXTO_CINEMATICA;
    // las escenas de las misiones hechas con el script (skip_cutscene_start): tambien se saltan
    // (CRunningScript::Process, CCutsceneMgr::IsCutsceneSkipButtonBeingPressed)
    // (los scripts viven en un vector fijo: la lista se lee sin cerrojo desde la interfaz, con un tope por si cambia a
    // medio recorrer)
    int vueltas = 0;
    for (CRunningScript *s = CTheScripts::pActiveScripts; s && vueltas < 256; s = s->pNext, vueltas++)
        if (s->EndOfScriptedCutscenePC)
            return CONTEXTO_CINEMATICA;
    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return CONTEXTO_NINGUNO;
    if (lowriderMs && AhoraMs() - lowriderMs < 500)
        return CONTEXTO_LOWRIDER;
    CVehicle *vehiculo = ped->m_nPedFlags.bInVehicle ? ped->m_pMyVehicle : NULL;
    if (vehiculo) {
        switch (vehiculo->GetVehicleType()) {
        case VEHICLE_TYPE_BIKE: return CONTEXTO_MOTO;
        case VEHICLE_TYPE_BMX: return CONTEXTO_BICI;
        case VEHICLE_TYPE_BOAT: return CONTEXTO_BARCO;
        case VEHICLE_TYPE_HELI: return CONTEXTO_HELICOPTERO;
        case VEHICLE_TYPE_PLANE: return CONTEXTO_AVION;
        case VEHICLE_TYPE_TRAIN: return CONTEXTO_TREN;
        default:
            switch (vehiculo->GetModelIndex()) {
            case MODEL_RHINO: return CONTEXTO_TANQUE;
            case MODEL_FIRETRUK:
            case MODEL_SWATVAN: return CONTEXTO_BOMBEROS;
            default: return CONTEXTO_COCHE;
            }
        }
    }
    return ped->GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED ? CONTEXTO_COMBATE : CONTEXTO_A_PIE;
}

// El idioma del juego (LANGUAGE: 0 ingles, 1 frances, 2 aleman, 3 italiano, 4 espanol), para los textos del mando
extern "C" int resa_idioma_juego()
{
    return FrontEndMenuManager.m_PrefsLanguage;
}

// La clase del arma que lleva CJ, para el boton de ataque del mando tactil (MandoTactil.java, CLASE_*): sin arma o
// cuerpo a cuerpo (golpear), de fuego (disparar), arrojadiza (lanzar), la camara (foto)
enum {
    CLASE_SIN_ARMA = 0,
    CLASE_CUERPO_A_CUERPO,
    CLASE_FUEGO,
    CLASE_LANZAR,
    CLASE_CAMARA,
};

extern "C" int resa_clase_arma()
{
    CPlayerPed *ped = FindPlayerPed();
    if (!ped)
        return CLASE_SIN_ARMA;
    // en un vehiculo: 1 si lleva armas (el Hunter, el Seasparrow, el Hydra, el Rustler), para los botones de disparo
    // del helicoptero y del avion
    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) {
        switch (ped->m_pMyVehicle->GetModelIndex()) {
        case MODEL_HUNTER:
        case MODEL_SEASPAR:
        case MODEL_HYDRA:
        case MODEL_RUSTLER: return 1;
        default: return 0;
        }
    }
    eWeaponType tipo = ped->GetWeapon()->m_eWeaponType;
    switch (tipo) {
    case WEAPONTYPE_UNARMED:
        return CLASE_SIN_ARMA;
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_TEARGAS:
    case WEAPONTYPE_MOLOTOV:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        return CLASE_LANZAR;
    case WEAPONTYPE_CAMERA:
        return CLASE_CAMARA;
    default:
        break;
    }
    CWeaponInfo *info = CWeaponInfo::GetWeaponInfo(tipo, 1);
    return info && info->m_eFireType == FIRETYPE_MELEE ? CLASE_CUERPO_A_CUERPO : CLASE_FUEGO;
}

// ---- los fotogramas por segundo: el bucle del juego (osw_linux.cpp, GS_PLAYING_GAME) llama una vez por fotograma ----

#include <android/log.h>
#include <stdio.h>
#include <time.h>
#include "skeleton/skeleton.h"

static volatile float gFps;

extern "C" int resa_camara_raton();
extern "C" void resa_pad_fisico(int *start, int *b, int *derecho);
extern "C" unsigned int SDL_GetTicks(void);
void CleoAudioFotograma();

extern "C" void resa_fotograma()
{
    // la camara tactil como raton (MandoTactil.java la cambia a stick mientras se fija un objetivo)
    // y como stick mientras el stick derecho de un mando fisico mueve la camara (con la camara de raton el juego no lo
    // lee: issue #28), hasta un segundo despues de soltarlo
    int start, botonB, derecho;
    resa_pad_fisico(&start, &botonB, &derecho);
    static unsigned int derechoHasta;
    unsigned int ahoraMs = SDL_GetTicks();
    if (derecho)
        derechoHasta = ahoraMs + 1000;
    CCamera::m_bUseMouse3rdPerson = resa_camara_raton() != 0 && ahoraMs >= derechoHasta;
    // el audio de los scripts CLEO sigue a lo suyo y se pausa con el juego
    CleoAudioFotograma();
    static long long inicio, ultimoLog;
    static int cuenta;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    long long ahora = (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
    if (inicio == 0)
        inicio = ultimoLog = ahora;
    cuenta++;
    if (ahora - inicio >= 1000) {
        gFps = cuenta * 1000.0f / (float)(ahora - inicio);
        cuenta = 0;
        inicio = ahora;
        if (ahora - ultimoLog >= 10000) {
            ultimoLog = ahora;
            fprintf(stderr, "fps: %.1f (%dx%d)\n", gFps, RsGlobal.screenWidth, RsGlobal.screenHeight);
        }
    }
}

extern "C" float resa_fps()
{
    return gFps;
}
