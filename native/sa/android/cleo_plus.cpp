// reSA Android Evolved: una parte de CLEO+ y de newOpcodes (plugins de CLEO de PC), sobre el motor de sa_modern.
//
// No estan todas: CLEO+ tiene mas de 300 ordenes y muchas leen la memoria del gta_sa.exe de PC, que aqui no existe.
// Estan las de consulta y calculo mas usadas, y los modelos especiales con sus objetos de render: un .dff/.txd
// cargado del disco (0F00) que se dibuja pegado a un objeto (0F04), despues de la escena (ResaCleoRenderizar, desde
// RenderScene). Una orden que no esta termina el script, como siempre, con su numero en el log y en la lista de mods.
#include "Animation/CutsceneMgr.h"
#include "Control/script.h"
#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/FileLoader.h"
#include "Core/General.h"
#include "Core/Pools.h"
#include "Vehicles/Heli.h"  // en 32 bits la reserva de vehiculos mide su hueco con CHeli
#include "Core/Timer.h"
#include "Core/World.h"
#include "Core/player.h"
#include "FrontEnd/Frontend.h"
#include "ModelInfo/ModelInfo.h"
#include "Objects/CutsceneObject.h"
#include "Objects/Object.h"
#include "Peds/Ped.h"
#include "Peds/copped.h"
#include "Pipes/MBR/CustomBuildingDNPipeline.h"
#include "Renderer/Streaming.h"
#include "Renderer/weather.h"
#include "Renderer/specialfx.h"
#include "Vehicles/Vehicle.h"
#include "skeleton/skeleton.h"
#include "cleo_interno.h"

#include <math.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include <map>

using namespace cleo;

namespace {

// ---- modelos especiales (0F00): duran lo que el proceso, como en CLEO+ (los scripts guardan el numero en un .ini) ----

struct ModeloEspecial
{
    RpClump *clump;
    RwTexDictionary *txd;
};

std::map<Int32, ModeloEspecial> especiales;
Int32 siguienteEspecial = 0x7B000001;

// ---- objetos de render: un modelo especial dibujado pegado a un objeto ----

struct ObjetoRender
{
    Int32 especial;
    Int32 objeto;
    CVector posicion;  // respecto al objeto
    CVector giro;      // grados
    CVector escala;
    bool visible;
};

std::map<Int32, ObjetoRender> renders;
Int32 siguienteRender = 0x7A000001;

// ---- teclas "recien pulsadas" (0E3D): las de este fotograma de scripts y las del anterior ----

bool teclaAhora[256], teclaAntes[256];

bool Existe(const std::string &ruta)
{
    struct stat st;
    return stat(ruta.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

// "ModelsQa\bird" -> la ruta del juego con la extension, si no la lleva
std::string ConExtension(const char *nombre, const char *ext)
{
    std::string r = Ruta(nombre);
    size_t barra = r.find_last_of('/');
    if (r.find('.', barra == std::string::npos ? 0 : barra) == std::string::npos)
        r += ext;
    return r;
}

Int32 CargarEspecial(const char *dff, const char *txd)
{
    std::string rutaDff = ConExtension(dff, ".dff");
    if (!Existe(rutaDff)) {
        Log("cleo: no existe el modelo %s", rutaDff.c_str());
        return 0;
    }
    ModeloEspecial m;
    m.txd = NULL;
    std::string rutaTxd = txd[0] ? ConExtension(txd, ".txd") : std::string();
    if (!rutaTxd.empty() && Existe(rutaTxd))
        m.txd = CFileLoader::LoadTexDictionary(rutaTxd.c_str());
    // las texturas del .dff se buscan en el diccionario actual
    RwTexDictionary *antes = RwTexDictionaryGetCurrent();
    if (m.txd)
        RwTexDictionarySetCurrent(m.txd);
    m.clump = CFileLoader::LoadAtomicFile2Return(rutaDff.c_str());
    RwTexDictionarySetCurrent(antes);
    if (!m.clump) {
        Log("cleo: no se pudo leer el modelo %s", rutaDff.c_str());
        if (m.txd)
            RwTexDictionaryDestroy(m.txd);
        return 0;
    }
    Int32 asa = siguienteEspecial++;
    especiales[asa] = m;
    return asa;
}

void QuitarEspecial(Int32 asa)
{
    std::map<Int32, ModeloEspecial>::iterator m = especiales.find(asa);
    if (m == especiales.end())
        return;
    for (std::map<Int32, ObjetoRender>::iterator r = renders.begin(); r != renders.end();) {
        if (r->second.especial == asa)
            renders.erase(r++);
        else
            ++r;
    }
    RpClumpDestroy(m->second.clump);
    if (m->second.txd)
        RwTexDictionaryDestroy(m->second.txd);
    especiales.erase(m);
}

CEntity *Personaje(Int32 h) { return CPools::GetPedPool().GetAt(h); }
CEntity *Coche(Int32 h) { return CPools::GetVehiclePool().GetAt(h); }
CEntity *Objeto(Int32 h) { return CPools::GetObjectPool().GetAt(h); }

bool Cerca(CEntity *a, const CVector &b, float radio)
{
    return a && (a->GetPosition() - b).Magnitude() <= radio;
}

// 0EA7, 0EA8, 0EA9: el siguiente del pool desde el indice "progress"
template <typename Pool>
void SiguienteDelPool(CRunningScript *s, Pool &pool)
{
    Int32 desde = Entero(s);
    Int32 hallado = -1, i = desde < 0 ? 0 : desde;
    for (; i < pool.GetSize(); i++) {
        if (pool.GetSlot(i)) {
            hallado = pool.GetIndex(pool.GetSlot(i));
            i++;
            break;
        }
    }
    GuardarEntero(s, i);
    GuardarEntero(s, hallado);
    s->UpdateCompareFlag(hallado != -1);
}

}  // namespace

void CleoPlusReiniciar()
{
    // los objetos de render eran de objetos de la partida de antes; los modelos especiales se quedan
    renders.clear();
}

void CleoPlusFotograma()
{
    memcpy(teclaAntes, teclaAhora, sizeof(teclaAntes));
    for (int i = 0; i < 256; i++)
        teclaAhora[i] = TeclaAbajo(i);
}

// RenderScene, despues de los edificios y las entidades: los objetos de render visibles cerca de la camara
void ResaCleoRenderizar()
{
    if (renders.empty() || CMirrors::bRenderingReflection)
        return;
    // cada 10 s, al log: cuantos hay y cuantos se dibujan (para ver por que no se ve un mod)
    static UInt32 ultimoLog;
    int visibles = 0, dibujados = 0;
    const CVector &camara = TheCamera.GetPosition();
    for (std::map<Int32, ObjetoRender>::iterator r = renders.begin(); r != renders.end();) {
        ObjetoRender &ro = r->second;
        CObject *obj = CPools::GetObjectPool().GetAt(ro.objeto);
        std::map<Int32, ModeloEspecial>::iterator m = especiales.find(ro.especial);
        // el objeto se borro: su objeto de render con el (CLEO+ hace lo mismo)
        if (!obj || m == especiales.end()) {
            renders.erase(r++);
            continue;
        }
        ++r;
        if (!ro.visible)
            continue;
        visibles++;
        if ((obj->GetPosition() - camara).Magnitude() > 250.0f)
            continue;
        dibujados++;
        // la matriz del objeto sin su escala, por el giro y el desplazamiento propios y la escala del render
        CMatrix base(obj->GetMatrix());
        CVector *ejes[3] = {&base.GetRight(), &base.GetForward(), &base.GetUp()};
        for (int k = 0; k < 3; k++) {
            float l = ejes[k]->Magnitude();
            if (l > 0.0001f)
                *ejes[k] = *ejes[k] / l;
        }
        CMatrix local;
        local.SetRotate(ro.giro.x * (PI / 180.0f), ro.giro.y * (PI / 180.0f), ro.giro.z * (PI / 180.0f));
        local.GetTranslate() = ro.posicion;
        local.GetRight() *= ro.escala.x;
        local.GetForward() *= ro.escala.y;
        local.GetUp() *= ro.escala.z;
        CMatrix final = base * local;
        RwFrame *marco = RpClumpGetFrame(m->second.clump);
        final.UpdateRwMatrix(RwFrameGetMatrix(marco));
        RwFrameUpdateObjects(marco);
        bool luz = obj->SetupLighting();
        RpClumpRender(m->second.clump);
        obj->RemoveLighting(luz);
    }
    if (CTimer::m_snTimeInMillisecondsNonClipped - ultimoLog > 10000) {
        ultimoLog = CTimer::m_snTimeInMillisecondsNonClipped;
        Log("cleo+: %d objetos de render, %d visibles, %d dibujados", (int)renders.size(), visibles, dibujados);
    }
}

bool CleoPlus(CRunningScript *s, Int32 orden, Int8 *)
{
    char t1[MAX_TEXTO], t2[MAX_TEXTO];
    switch (orden) {
    // ---- tiempo, clima, ajustes ----
    case 0x0D2D: {  // get_local_time -> ano mes dia_semana dia hora minuto segundo milisegundo
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        struct tm t;
        localtime_r(&ts.tv_sec, &t);
        Int32 v[8] = {t.tm_year + 1900, t.tm_mon + 1, t.tm_wday, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec,
                      (Int32)(ts.tv_nsec / 1000000)};
        for (int i = 0; i < 8; i++)
            GuardarEntero(s, v[i]);
        return true;
    }
    case 0x0D59:  // get_current_weather -> tipo
        GuardarEntero(s, CWeather::OldWeatherType);
        return true;
    case 0x0E04:  // get_next_weather -> tipo
        GuardarEntero(s, CWeather::NewWeatherType);
        return true;
    case 0x0E05:  // set_next_weather tipo
        CWeather::NewWeatherType = (Int16)Entero(s);
        return true;
    case 0x0EB0:  // get_forced_weather -> tipo
        GuardarEntero(s, CWeather::ForcedWeatherType);
        return true;
    case 0x0E06:  // get_rain_intensity -> f
        GuardarReal(s, CWeather::Rain);
        return true;
    case 0x0E07:  // set_rain_intensity f
        CWeather::Rain = Real(s);
        return true;
    case 0x0E40:  // get_current_hour -> h
        GuardarEntero(s, CClock::ms_nGameClockHours);
        return true;
    case 0x0E41:  // get_current_minute -> m
        GuardarEntero(s, CClock::ms_nGameClockMinutes);
        return true;
    case 0x0E6C:  // get_day_night_balance -> f
        GuardarReal(s, CCustomBuildingDNPipeline::GetDNBalanceParam());
        return true;
    case 0x0E0E:  // get_current_resolution -> ancho alto
        GuardarEntero(s, RsGlobal.screenWidth);
        GuardarEntero(s, RsGlobal.screenHeight);
        return true;
    case 0x0D73:  // get_screen_width_and_height tipo -> ancho alto
        Entero(s);
        GuardarReal(s, (float)RsGlobal.screenWidth);
        GuardarReal(s, (float)RsGlobal.screenHeight);
        return true;
    case 0x0E21:  // get_audio_sfx_volume -> f
        GuardarReal(s, FrontEndMenuManager.m_PrefsSfxVolume / 64.0f);
        return true;
    case 0x0E22:  // get_audio_radio_volume -> f
        GuardarReal(s, FrontEndMenuManager.m_PrefsMusicVolume / 64.0f);
        return true;
    case 0x0D72:  // get_game_volume tipo -> efectos radio
        Entero(s);
        GuardarReal(s, FrontEndMenuManager.m_PrefsSfxVolume / 64.0f);
        GuardarReal(s, FrontEndMenuManager.m_PrefsMusicVolume / 64.0f);
        return true;
    case 0x0E2D:  // is_game_first_start: la primera partida desde que se abrio el juego
        // al cargar, los scripts de la carpeta arrancan dos veces (CTheScripts::Init de la partida nueva y el de la
        // cargada): sin modelos especiales cargados aun, sigue siendo "la primera", o los numeros del .ini de otra vez
        // no valdrian
        s->UpdateCompareFlag(Partidas() <= 1 || especiales.empty());
        return true;
    case 0x0E1D:  // is_on_mission
        s->UpdateCompareFlag(CTheScripts::IsPlayerOnAMission());
        return true;
    case 0x0E25:  // is_on_cutscene
        s->UpdateCompareFlag(CCutsceneMgr::IsCutsceneRunning());
        return true;
    case 0x0E45: {  // frame_mod n
        Int32 n = Entero(s);
        s->UpdateCompareFlag(n > 0 && CTimer::m_FrameCounter % n == 0);
        return true;
    }
    case 0x0E3D: {  // is_key_just_pressed vk (los botones extra del mando tactil)
        Int32 vk = Entero(s);
        s->UpdateCompareFlag(vk > 0 && vk < 256 && teclaAhora[vk] && !teclaAntes[vk]);
        return true;
    }

    // ---- calculo ----
    case 0x0E4D: {  // random_percent p
        Int32 p = Entero(s);
        s->UpdateCompareFlag(CGeneral::GetRandomNumberInRange(0, 100) < p);
        return true;
    }
    case 0x0E27: {  // get_angle_from_two_coords x1 y1 x2 y2 -> grados
        float x1 = Real(s), y1 = Real(s), x2 = Real(s), y2 = Real(s);
        GuardarReal(s, CGeneral::GetRadianAngleBetweenPoints(x1, y1, x2, y2) * (180.0f / PI));
        return true;
    }
    case 0x0EF3: {  // lerp a b t -> r
        float a = Real(s), b = Real(s), t = Real(s);
        GuardarReal(s, a + (b - a) * t);
        return true;
    }
    case 0x0EF4: {  // clamp_float v min max -> r
        float v = Real(s), lo = Real(s), hi = Real(s);
        GuardarReal(s, v < lo ? lo : v > hi ? hi : v);
        return true;
    }
    case 0x0EF7: {  // clamp_int v min max -> r
        Int32 v = Entero(s), lo = Entero(s), hi = Entero(s);
        GuardarEntero(s, v < lo ? lo : v > hi ? hi : v);
        return true;
    }

    // ---- personajes, coches, objetos ----
    case 0x0E5C: {  // get_char_health_percent char -> f
        CPed *p = CPools::GetPedPool().GetAt(Entero(s));
        GuardarReal(s, p && p->m_nMaxHealth > 0.0f ? p->m_nHealth * 100.0f / p->m_nMaxHealth : 0.0f);
        return true;
    }
    case 0x0E5E: {  // change_player_money player modo(0 poner, 1 sumar, 2 quitar) valor
        Int32 jugador = Entero(s), modo = Entero(s), valor = Entero(s);
        if (jugador >= 0 && jugador < WORLD_MAX_PLAYERS) {
            Int32 &dinero = CWorld::Players[jugador].Score;
            dinero = modo == 0 ? valor : modo == 1 ? dinero + valor : dinero - valor;
        }
        return true;
    }
    case 0x0EA7:  // get_any_char_no_save_recursive progress -> progress char
        SiguienteDelPool(s, CPools::GetPedPool());
        return true;
    case 0x0EA8:  // get_any_car_no_save_recursive progress -> progress car
        SiguienteDelPool(s, CPools::GetVehiclePool());
        return true;
    case 0x0EA9:  // get_any_object_no_save_recursive progress -> progress obj
        SiguienteDelPool(s, CPools::GetObjectPool());
        return true;
    case 0x0EE4:    // locate_char_distance_to_char a b radio
    case 0x0EE5:    // locate_char_distance_to_car
    case 0x0EE6:    // locate_char_distance_to_object
    case 0x0EE7:    // locate_car_distance_to_object
    case 0x0EE8:    // locate_car_distance_to_car
    case 0x0EE9: {  // locate_object_distance_to_object
        Int32 ha = Entero(s), hb = Entero(s);
        float radio = Real(s);
        CEntity *a = orden == 0x0EE7 || orden == 0x0EE8 ? Coche(ha) : orden == 0x0EE9 ? Objeto(ha) : Personaje(ha);
        CEntity *b = orden == 0x0EE4 ? Personaje(hb) : orden == 0x0EE5 || orden == 0x0EE8 ? Coche(hb) : Objeto(hb);
        s->UpdateCompareFlag(b && Cerca(a, b->GetPosition(), radio));
        return true;
    }
    case 0x0EEA:    // locate_char_distance_to_coordinates char x y z radio
    case 0x0EEB:    // locate_car_distance_to_coordinates
    case 0x0EEC: {  // locate_object_distance_to_coordinates
        Int32 h = Entero(s);
        float x = Real(s), y = Real(s), z = Real(s), radio = Real(s);
        CEntity *a = orden == 0x0EEA ? Personaje(h) : orden == 0x0EEB ? Coche(h) : Objeto(h);
        s->UpdateCompareFlag(Cerca(a, CVector(x, y, z), radio));
        return true;
    }
    case 0x0E01: {  // create_object_no_save modelo x y z con_desplazamiento en_el_suelo -> obj
        Int32 modelo = Entero(s);
        float x = Real(s), y = Real(s), z = Real(s);
        Int32 desplazar = Entero(s), suelo = Entero(s);
        if (modelo < 0)
            modelo = CTheScripts::UsedObjectArray[-modelo].Index;
        Int32 asa = -1;
        if (modelo > 0 && CModelInfo::GetModelInfo(modelo) && CStreaming::HasModelLoaded(modelo)) {
            CObject *o = CObject::Create(modelo, false);
            if (o) {
                o->ObjectCreatedBy = MISSION_OBJECT;
                if (suelo)
                    z = CWorld::FindGroundZForCoord(x, y);
                if (desplazar)
                    z += o->GetDistanceFromCentreOfMassToBaseOfModel();
                o->SetPosition(x, y, z);
                o->SetOrientation(0.0f, 0.0f, 0.0f);
                o->UpdateRwMatrix();
                o->UpdateRwFrame();
                CWorld::Add(o);
                asa = CPools::GetObjectPool().GetIndex(o);
            }
        } else {
            static int dicho;
            if (dicho++ < 5)
                Log("cleo+: %.8s: no se puede crear el objeto %d (modelo sin cargar)", s->ScriptName, (int)modelo);
        }
        GuardarEntero(s, asa);
        return true;
    }

    // ---- modelos especiales y objetos de render ----
    case 0x0F00: {  // load_special_model "dff" "txd" -> especial
        Texto(s, t1, sizeof(t1));
        Texto(s, t2, sizeof(t2));
        Int32 asa = CargarEspecial(t1, t2);
        GuardarEntero(s, asa);
        s->UpdateCompareFlag(asa != 0);
        return true;
    }
    case 0x0F01:  // remove_special_model especial
        QuitarEspecial(Entero(s));
        return true;
    case 0x0F04: {  // create_render_object_to_object_from_special obj especial x y z rx ry rz -> render
        ObjetoRender ro;
        ro.objeto = Entero(s);
        ro.especial = Entero(s);
        ro.posicion.x = Real(s);
        ro.posicion.y = Real(s);
        ro.posicion.z = Real(s);
        ro.giro.x = Real(s);
        ro.giro.y = Real(s);
        ro.giro.z = Real(s);
        ro.escala = CVector(1.0f, 1.0f, 1.0f);
        ro.visible = true;
        Int32 asa = 0;
        if (especiales.count(ro.especial) && CPools::GetObjectPool().GetAt(ro.objeto)) {
            asa = siguienteRender++;
            renders[asa] = ro;
        } else {
            static int dicho;
            if (dicho++ < 5)
                Log("cleo+: %.8s: objeto de render sin %s (objeto %d, modelo especial %d)", s->ScriptName,
                    especiales.count(ro.especial) ? "objeto" : "modelo especial", (int)ro.objeto, (int)ro.especial);
        }
        GuardarEntero(s, asa);
        return true;
    }
    case 0x0E2F:  // delete_render_object render
        renders.erase(Entero(s));
        return true;
    case 0x0E31: {  // set_render_object_visible render bool
        Int32 asa = Entero(s), visible = Entero(s);
        if (renders.count(asa))
            renders[asa].visible = visible != 0;
        return true;
    }
    case 0x0E35:    // set_render_object_position render x y z
    case 0x0E36:    // set_render_object_rotation render x y z
    case 0x0E37: {  // set_render_object_scale render x y z
        Int32 asa = Entero(s);
        CVector v;
        v.x = Real(s);
        v.y = Real(s);
        v.z = Real(s);
        if (renders.count(asa)) {
            ObjetoRender &ro = renders[asa];
            (orden == 0x0E35 ? ro.posicion : orden == 0x0E36 ? ro.giro : ro.escala) = v;
        }
        return true;
    }
    }
    return false;
}
