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
    CONTEXTO_MAPA,      // el mapa de la pausa: se arrastra, se amplia y se marca con los dedos (ResaMapaTactil)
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
    if (FrontEndMenuManager.ResaEnMapa())
        return CONTEXTO_MAPA;
    if (FrontEndMenuManager.m_field5c || FrontEndMenuManager.m_MainMenu)
        return CONTEXTO_NINGUNO;
    // el baile manda sobre "saltar escena": mientras el script lee los sticks no hay escena que saltar
    if (lowriderMs && AhoraMs() - lowriderMs < 1500 && FindPlayerPed())
        return CONTEXTO_LOWRIDER;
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
    // en un vehiculo, lo que tiene, en bits (MandoTactil.java, capacidades: los botones que se ven):
    //   1  armas (el Hunter, el Seasparrow, el Hydra, el Rustler): los disparos del helicoptero y del avion
    //   2  suspension hidraulica: las flechas que la mueven
    //   4  mision secundaria (R3): taxi, policia, ambulancia, bomberos, pizzero, tren de carga
    //   8  sirena (el claxon la enciende y la apaga)
    //   16 nitro instalado
    //   32 brazo o pala (grua, tractor, carretilla, camion de rampa): el stick derecho la sube y la baja
    //   64 de pasajero: disparar desde el vehiculo
    if (ped->m_nPedFlags.bInVehicle && ped->m_pMyVehicle) {
        CVehicle *vehiculo = ped->m_pMyVehicle;
        int bits = 0;
        switch (vehiculo->GetModelIndex()) {
        case MODEL_HUNTER:
        case MODEL_SEASPAR:
        case MODEL_HYDRA:
        case MODEL_RUSTLER: bits |= 1; break;
        default: break;
        }
        if (vehiculo->GetVehicleType() == VEHICLE_TYPE_CAR && (vehiculo->hFlagsLocal & HF_HYDRAULICS_INSTALLED))
            bits |= 2;
        switch (vehiculo->GetModelIndex()) {
        case MODEL_TAXI:
        case MODEL_CABBIE:
        case MODEL_AMBULAN:
        case MODEL_FIRETRUK:
        case MODEL_FIRELA:
        case MODEL_PIZZABOY:
        case MODEL_FREIGHT:
        case MODEL_HUNTER:
        case MODEL_POLMAV:
        case MODEL_SEASPAR: bits |= 4; break;
        default:
            if (vehiculo->IsLawEnforcementVehicle())
                bits |= 4;
            break;
        }
        if (vehiculo->UsesSiren())
            bits |= 8;
        if (vehiculo->GetVehicleType() == VEHICLE_TYPE_CAR && (vehiculo->hFlagsLocal & HF_NOS_INSTALLED))
            bits |= 16;
        switch (vehiculo->GetModelIndex()) {
        case MODEL_TOWTRUCK:
        case MODEL_TRACTOR:
        case MODEL_FORKLIFT:
        case MODEL_PACKER:
        case MODEL_DOZER: bits |= 32; break;
        default: break;
        }
        if (vehiculo->pDriver != ped)
            bits |= 64;
        return bits;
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

// ---- el mapa de la pausa con los dedos (MandoTactil.java, mapa): CMenuManager::AdditionalOptionInput (Frontend.cpp)
// llama una vez por fotograma antes de su entrada de raton y mando ----

#include "Audio/AudioEngine.h"
#include "Audio/PC/GameAudioEvents.h"
#include "FrontEnd/Radar.h"

extern "C" int resa_mapa_tomar(float *dx, float *dy, float *zoom, float *cx, float *cy, float *toqueX, float *toqueY);

// la marca se quita al tocar a menos de esto de ella (unidades del menu de 640 x 448)
static const float MARCA_CERCA = 14.0f;

void ResaMapaTactil()
{
    CMenuManager &menu = FrontEndMenuManager;
    float dx, dy, zoom, cx, cy, toqueX, toqueY;
    int hecho = resa_mapa_tomar(&dx, &dy, &zoom, &cx, &cy, &toqueX, &toqueY);
    if (!hecho)
        return;
    // el cursor deja de seguir al raton (la pulsacion que abrio el mapa lo dejo en la pantalla)
    menu.DisplayTheMouse = false;
    if (hecho & 1) {
        float escala = menu.NEW_MAP_SCALE * zoom;
        if (escala > MAP_MAX_SCALE)
            escala = MAP_MAX_SCALE;
        if (escala < RESA_MAP_MIN_SCALE)
            escala = RESA_MAP_MIN_SCALE;
        float k = escala / menu.NEW_MAP_SCALE;
        cx *= DEFAULT_HUD_WIDTH;
        cy *= DEFAULT_HUD_HEIGHT;
        // lo que hay entre los dedos se queda entre los dedos
        menu.MAP_OFFSET_X = cx + (menu.MAP_OFFSET_X + dx * DEFAULT_HUD_WIDTH - cx) * k;
        menu.MAP_OFFSET_Y = cy + (menu.MAP_OFFSET_Y + dy * DEFAULT_HUD_HEIGHT - cy) * k;
        menu.NEW_MAP_SCALE = escala;
        menu.ResaLimitarMapa();
    }
    // del mundo a la pantalla del menu: x = MAP_OFFSET_X + mundo * porUnidad, y = MAP_OFFSET_Y - mundo * porUnidad
    float porUnidad = menu.NEW_MAP_SCALE / RADAR_MAP_HALF_WIDTH;
    if (hecho & 2) {
        toqueX *= DEFAULT_HUD_WIDTH;
        toqueY *= DEFAULT_HUD_HEIGHT;
        menu.m_field70 = (toqueX - menu.MAP_OFFSET_X) / porUnidad;
        menu.m_field74 = (menu.MAP_OFFSET_Y - toqueY) / porUnidad;
    }
    // el cursor, siempre a la vista y dentro del mundo
    float x = menu.MAP_OFFSET_X + menu.m_field70 * porUnidad, y = menu.MAP_OFFSET_Y - menu.m_field74 * porUnidad;
    if (x < MAP_WINDOW_LEFT + MAP_CURSOR_MARGIN)
        x = MAP_WINDOW_LEFT + MAP_CURSOR_MARGIN;
    if (x > MAP_WINDOW_RIGHT - MAP_CURSOR_MARGIN)
        x = MAP_WINDOW_RIGHT - MAP_CURSOR_MARGIN;
    if (y < MAP_WINDOW_TOP + MAP_CURSOR_MARGIN)
        y = MAP_WINDOW_TOP + MAP_CURSOR_MARGIN;
    if (y > MAP_WINDOW_BOTTOM - MAP_CURSOR_MARGIN)
        y = MAP_WINDOW_BOTTOM - MAP_CURSOR_MARGIN;
    menu.m_field70 = CMaths::Clamp((x - menu.MAP_OFFSET_X) / porUnidad, -RADAR_MAP_HALF_WIDTH, RADAR_MAP_HALF_WIDTH);
    menu.m_field74 = CMaths::Clamp((menu.MAP_OFFSET_Y - y) / porUnidad, -RADAR_MAP_HALF_WIDTH, RADAR_MAP_HALF_WIDTH);
    if (!(hecho & 2) || CTheScripts::HideAllFrontEndMapBlips || CTheScripts::bPlayerIsOffTheMap)
        return;

    bool quitar = false;
    if (menu.m_field2c) {
        int i = CRadar::GetActualBlipArrayIndex(menu.m_field2c);
        if (i >= 0) {
            const CVector &marca = CRadar::ms_RadarTrace[i].position;
            float mx = (marca.x - menu.m_field70) * porUnidad, my = (marca.y - menu.m_field74) * porUnidad;
            quitar = mx * mx + my * my < MARCA_CERCA * MARCA_CERCA;
        }
        CRadar::ClearBlip(menu.m_field2c);
        menu.m_field2c = 0;
    }
    if (quitar) {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
        return;
    }
    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
    menu.m_field2c = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(menu.m_field70, menu.m_field74, 0.0f), 0,
                                          BLIPDISPLAY_BLIPONLY, "CODEWAY");
    CRadar::SetBlipSprite(menu.m_field2c, RADAR_SPRITE_WAYPOINT);
}

// ---- los fotogramas por segundo: el bucle del juego (osw_linux.cpp, GS_PLAYING_GAME) llama una vez por fotograma ----

#include <android/log.h>
#include <stdio.h>
#include <time.h>
#include "skeleton/skeleton.h"
#include "Renderer/Streaming.h"

static volatile float gFps;

extern "C" int resa_camara_raton();
extern "C" void resa_pad_fisico(int *start, int *b, int *derecho);
extern "C" unsigned int SDL_GetTicks(void);
void CleoAudioFotograma();
void ResaRendimientoFotograma();

extern "C" void resa_fotograma()
{
    // las pistas de rendimiento (rendimiento.cpp): el trabajo del fotograma que acaba de terminar
    ResaRendimientoFotograma();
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
            fprintf(stderr, "fps: %.1f (%dx%d), streaming %d MB\n", gFps, RsGlobal.screenWidth, RsGlobal.screenHeight,
                    (int)(CStreaming::ResaMemoriaUsada() / (1024 * 1024)));
        }
    }
}

extern "C" float resa_fps()
{
    return gFps;
}
