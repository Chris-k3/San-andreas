// reSA Android Evolved: mas ordenes de CLEO+ (plugin de CLEO de PC), las que no leen la memoria del gta_sa.exe.
//
// Ruido de Perlin, suavizados, textos, listas, variables extendidas de personajes/coches/objetos, y consultas del
// estado de personajes, coches, armas, camara y mando. Las que en PC devuelven un puntero (weaponinfo) devuelven aqui
// un numero, porque en 64 bits un puntero no cabe en una variable de script.
#include "Control/cheat.h"
#include "Control/pickups.h"
#include "Control/script.h"
#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/General.h"
#include "Core/Pad.h"
#include "Core/Pools.h"
#include "Core/Timer.h"
#include "Core/World.h"
#include "Core/player.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/hud.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Objects/CutsceneObject.h"
#include "Objects/Object.h"
#include "Peds/Ped.h"
#include "Peds/PedIntelligence.h"
#include "Peds/PedType.h"
#include "Peds/copped.h"
#include "Renderer/Streaming.h"
#include "Renderer/weather.h"
#include "Task/TaskManager.h"
#include "Vehicles/Heli.h"  // en 32 bits la reserva de vehiculos mide su hueco con CHeli
#include "Vehicles/Vehicle.h"
#include "Vehicles/handlingMgr.h"
#include "Weapons/WeaponInfo.h"
#include "skeleton/skeleton.h"
#include "cleo_interno.h"

#include <math.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

using namespace cleo;

namespace {

CPed *Pj(Int32 h) { return CPools::GetPedPool().GetAt(h); }
CVehicle *Car(Int32 h) { return CPools::GetVehiclePool().GetAt(h); }
CObject *Obj(Int32 h) { return CPools::GetObjectPool().GetAt(h); }

Int32 AsaPj(CPed *p) { return p ? CPools::GetPedPool().GetIndex(p) : -1; }
Int32 AsaCar(CVehicle *v) { return v ? CPools::GetVehiclePool().GetIndex(v) : -1; }

// ---- ruido de Perlin (el "mejorado" de Ken Perlin), de -1 a 1 ----

const unsigned char PERM[256] = {
    151, 160, 137, 91,  90,  15,  131, 13,  201, 95,  96,  53,  194, 233, 7,   225, 140, 36,  103, 30,  69,  142,
    8,   99,  37,  240, 21,  10,  23,  190, 6,   148, 247, 120, 234, 75,  0,   26,  197, 62,  94,  252, 219, 203,
    117, 35,  11,  32,  57,  177, 33,  88,  237, 149, 56,  87,  174, 20,  125, 136, 171, 168, 68,  175, 74,  165,
    71,  134, 139, 48,  27,  166, 77,  146, 158, 231, 83,  111, 229, 122, 60,  211, 133, 230, 220, 105, 92,  41,
    55,  46,  245, 40,  244, 102, 143, 54,  65,  25,  63,  161, 1,   216, 80,  73,  209, 76,  132, 187, 208, 89,
    18,  169, 200, 196, 135, 130, 116, 188, 159, 86,  164, 100, 109, 198, 173, 186, 3,   64,  52,  217, 226, 250,
    124, 123, 5,   202, 38,  147, 118, 126, 255, 82,  85,  212, 207, 206, 59,  227, 47,  16,  58,  17,  182, 189,
    28,  42,  223, 183, 170, 213, 119, 248, 152, 2,   44,  154, 163, 70,  221, 153, 101, 155, 167, 43,  172, 9,
    129, 22,  39,  253, 19,  98,  108, 110, 79,  113, 224, 232, 178, 185, 112, 104, 218, 246, 97,  228, 251, 34,
    242, 193, 238, 210, 144, 12,  191, 179, 162, 241, 81,  51,  145, 235, 249, 14,  239, 107, 49,  192, 214, 31,
    181, 199, 106, 157, 184, 84,  204, 176, 115, 121, 50,  45,  127, 4,   150, 254, 138, 236, 205, 93,  222, 114,
    67,  29,  24,  72,  243, 141, 128, 195, 78,  66,  215, 61,  156, 180};

inline int P(int i) { return PERM[i & 255]; }
inline float Fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
inline float Mezcla(float a, float b, float t) { return a + t * (b - a); }

float Grad(int h, float x, float y, float z)
{
    h &= 15;
    float u = h < 8 ? x : y, v = h < 4 ? y : (h == 12 || h == 14 ? x : z);
    return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
}

float Perlin(float x, float y, float z)
{
    float fx = floorf(x), fy = floorf(y), fz = floorf(z);
    int X = (int)fx, Y = (int)fy, Z = (int)fz;
    x -= fx;
    y -= fy;
    z -= fz;
    float u = Fade(x), v = Fade(y), w = Fade(z);
    int A = P(X) + Y, AA = P(A) + Z, AB = P(A + 1) + Z, B = P(X + 1) + Y, BA = P(B) + Z, BB = P(B + 1) + Z;
    return Mezcla(Mezcla(Mezcla(Grad(P(AA), x, y, z), Grad(P(BA), x - 1, y, z), u),
                         Mezcla(Grad(P(AB), x, y - 1, z), Grad(P(BB), x - 1, y - 1, z), u), v),
                  Mezcla(Mezcla(Grad(P(AA + 1), x, y, z - 1), Grad(P(BA + 1), x - 1, y, z - 1), u),
                         Mezcla(Grad(P(AB + 1), x, y - 1, z - 1), Grad(P(BB + 1), x - 1, y - 1, z - 1), u), v),
                  w);
}

float Fractal(float x, float y, float z, int octavas, float frecuencia, float amplitud, float lacunaridad,
              float persistencia)
{
    float r = 0.0f;
    if (octavas > 16)
        octavas = 16;
    for (int i = 0; i < octavas; i++) {
        r += Perlin(x * frecuencia, y * frecuencia, z * frecuencia) * amplitud;
        frecuencia *= lacunaridad;
        amplitud *= persistencia;
    }
    return r;
}

// ---- suavizados (0E1F): modo 0 cuadratico .. 9 rebote; forma 0 entrada, 1 salida, 2 las dos ----

float RebotarSalida(float k)
{
    if (k < 1 / 2.75f)
        return 7.5625f * k * k;
    if (k < 2 / 2.75f) {
        k -= 1.5f / 2.75f;
        return 7.5625f * k * k + 0.75f;
    }
    if (k < 2.5f / 2.75f) {
        k -= 2.25f / 2.75f;
        return 7.5625f * k * k + 0.9375f;
    }
    k -= 2.625f / 2.75f;
    return 7.5625f * k * k + 0.984375f;
}

float EaseIn(int modo, float k)
{
    switch (modo) {
    case 0: return k * k;
    case 1: return k * k * k;
    case 2: return k * k * k * k;
    case 3: return k * k * k * k * k;
    case 4: return 1.0f - cosf(k * PI / 2.0f);
    case 5: return k == 0.0f ? 0.0f : powf(1024.0f, k - 1.0f);
    case 6: return 1.0f - sqrtf(std::max(0.0f, 1.0f - k * k));
    case 7:
        if (k == 0.0f || k == 1.0f)
            return k;
        return -powf(2.0f, 10.0f * (k - 1.0f)) * sinf((k - 1.1f) * 5.0f * PI);
    case 8: {
        const float s = 1.70158f;
        return k * k * ((s + 1.0f) * k - s);
    }
    case 9: return 1.0f - RebotarSalida(1.0f - k);
    default: return k;
    }
}

float Ease(float k, int modo, int forma)
{
    if (k < 0.0f)
        k = 0.0f;
    if (k > 1.0f)
        k = 1.0f;
    if (forma == 0)
        return EaseIn(modo, k);
    if (forma == 1)
        return 1.0f - EaseIn(modo, 1.0f - k);
    return k < 0.5f ? EaseIn(modo, k * 2.0f) / 2.0f : 1.0f - EaseIn(modo, (1.0f - k) * 2.0f) / 2.0f;
}

// ---- aleatorio con semilla (0EBC, 0EBD): el mismo resultado para la misma semilla ----

UInt32 Mezclar(UInt32 x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// ---- listas (0E72): de enteros, reales o textos ----

struct Lista
{
    Int32 tipo;  // 0 entero, 1 real, 2 texto
    std::vector<Int32> valores;
    std::vector<std::string> textos;
};

std::map<Int32, Lista> listas;
Int32 siguienteLista = 0x7C000001;

Lista *LaLista(Int32 h)
{
    std::map<Int32, Lista>::iterator l = listas.find(h);
    return l == listas.end() ? NULL : &l->second;
}

// ---- variables extendidas (0E14-0E1C): por entidad y nombre; se olvidan si la entidad del asa cambia ----

struct Extendidas
{
    void *entidad;
    std::vector<Int32> valores;
};

std::map<std::string, Extendidas> extendidas;

std::string ClaveExtendida(char clase, Int32 asa, const char *nombre)
{
    char buf[48];
    snprintf(buf, sizeof(buf), "%c%d:", clase, (int)asa);
    std::string r = buf;
    for (const char *p = nombre; *p; p++)
        r += (char)toupper((unsigned char)*p);
    return r;
}

void *EntidadDe(char clase, Int32 asa)
{
    return clase == 'p' ? (void *)Pj(asa) : clase == 'v' ? (void *)Car(asa) : (void *)Obj(asa);
}

// ---- armas (0E83, 0E84): el numero de un weaponinfo es tipo * 4 + habilidad + 1 ----

Int32 AsaArma(Int32 tipo, Int32 habilidad) { return tipo * 4 + habilidad + 1; }

CWeaponInfo *InfoArma(Int32 asa)
{
    if (asa <= 0)
        return NULL;
    Int32 tipo = (asa - 1) / 4, habilidad = (asa - 1) % 4;
    if (tipo < 0 || tipo >= WEAPONTYPE_LAST_WEAPONTYPE)
        return NULL;
    return CWeaponInfo::GetWeaponInfo((eWeaponType)tipo, (int8)habilidad);
}

// ---- tiempo sin tocar el mando, botones recien pulsados ----

Int16 Boton(const CControllerState &e, Int32 b)
{
    switch (b) {
    case 0: return e.LeftStickX;
    case 1: return e.LeftStickY;
    case 2: return e.RightStickX;
    case 3: return e.RightStickY;
    case 4: return e.LeftShoulder1;
    case 5: return e.LeftShoulder2;
    case 6: return e.RightShoulder1;
    case 7: return e.RightShoulder2;
    case 8: return e.DPadUp;
    case 9: return e.DPadDown;
    case 10: return e.DPadLeft;
    case 11: return e.DPadRight;
    case 12: return e.Start;
    case 13: return e.Select;
    case 14: return e.ButtonSquare;
    case 15: return e.ButtonTriangle;
    case 16: return e.ButtonCross;
    case 17: return e.ButtonCircle;
    case 18: return e.ShockButtonL;
    case 19: return e.ShockButtonR;
    default: return 0;
    }
}

CPad *ElPad(Int32 n) { return CPad::GetPad(n == 1 ? 1 : 0); }

bool CompararTextos(const char *a, const char *b, int max, bool mayusculas, char comodin)
{
    for (int i = 0; max <= 0 || i < max; i++) {
        char x = a[i], y = b[i];
        if (!x && !y)
            return true;
        if (comodin && (x == comodin || y == comodin)) {
            if (!x || !y)
                return false;
            continue;
        }
        if (!mayusculas) {
            x = (char)tolower((unsigned char)x);
            y = (char)tolower((unsigned char)y);
        }
        if (x != y)
            return false;
    }
    return true;
}

void GuardarPruebas(CRunningScript *s, CPhysical *e)
{
    GuardarEntero(s, e && e->m_nPhysicalFlags.bNotDamagedByBullets);
    GuardarEntero(s, e && e->m_nPhysicalFlags.bNotDamagedByFlames);
    GuardarEntero(s, e && e->m_nPhysicalFlags.bIgnoresExplosions);
    GuardarEntero(s, e && e->m_nPhysicalFlags.bNotDamagedByCollisions);
    GuardarEntero(s, e && e->m_nPhysicalFlags.bNotDamagedByMelee);
}

}  // namespace

void CleoPlusMasReiniciar()
{
    listas.clear();
    extendidas.clear();
}

bool CleoPlusMas(CRunningScript *s, Int32 orden, Int8 *)
{
    char t1[MAX_TEXTO], t2[MAX_TEXTO], t3[MAX_TEXTO];
    switch (orden) {
    // ---- ruido, suavizados, calculo ----
    case 0x0E03:  // perlin_noise x -> f
        GuardarReal(s, Perlin(Real(s), 0.0f, 0.0f));
        return true;
    case 0x0E29: {  // perlin_noise_fractal x octavas frecuencia amplitud lacunaridad persistencia -> f
        float x = Real(s);
        Int32 o = Entero(s);
        float f = Real(s), a = Real(s), l = Real(s), p = Real(s);
        GuardarReal(s, Fractal(x, 0.0f, 0.0f, o, f, a, l, p));
        return true;
    }
    case 0x0EF1: {  // perlin_noise_fractal_2d x y octavas frecuencia amplitud lacunaridad persistencia -> f
        float x = Real(s), y = Real(s);
        Int32 o = Entero(s);
        float f = Real(s), a = Real(s), l = Real(s), p = Real(s);
        GuardarReal(s, Fractal(x, y, 0.0f, o, f, a, l, p));
        return true;
    }
    case 0x0EF2: {  // perlin_noise_fractal_3d x y z octavas frecuencia amplitud lacunaridad persistencia -> f
        float x = Real(s), y = Real(s), z = Real(s);
        Int32 o = Entero(s);
        float f = Real(s), a = Real(s), l = Real(s), p = Real(s);
        GuardarReal(s, Fractal(x, y, z, o, f, a, l, p));
        return true;
    }
    case 0x0E1F: {  // ease k modo forma -> f
        float k = Real(s);
        Int32 modo = Entero(s), forma = Entero(s);
        GuardarReal(s, Ease(k, modo, forma));
        return true;
    }
    case 0x0E0F: {  // get_fixed_xy_aspect_ratio x y -> x y (lo que mide x en una pantalla 4:3)
        float x = Real(s), y = Real(s);
        float ar = RsGlobal.screenHeight > 0 ? (float)RsGlobal.screenWidth / RsGlobal.screenHeight : 4.0f / 3.0f;
        GuardarReal(s, x * (4.0f / 3.0f) / ar);
        GuardarReal(s, y);
        return true;
    }
    case 0x0EF0: {  // get_coord_from_angled_distance x y angulo distancia -> x y
        float x = Real(s), y = Real(s), ang = Real(s) * (PI / 180.0f), d = Real(s);
        GuardarReal(s, x + sinf(-ang) * d);
        GuardarReal(s, y + cosf(-ang) * d);
        return true;
    }
    case 0x0EBC: {  // generate_random_int_in_range_with_seed semilla min max -> n
        UInt32 semilla = (UInt32)Entero(s);
        Int32 min = Entero(s), max = Entero(s);
        Int32 r = min;
        if (max > min)
            r = min + (Int32)(Mezclar(semilla) % (UInt32)(max - min));
        GuardarEntero(s, r);
        return true;
    }
    case 0x0EBD: {  // generate_random_float_in_range_with_seed semilla min max -> f
        UInt32 semilla = (UInt32)Entero(s);
        float min = Real(s), max = Real(s);
        GuardarReal(s, min + (max - min) * (Mezclar(semilla) / 4294967296.0f));
        return true;
    }

    // ---- textos ----
    case 0x0D4C:  // get_string_length "texto" -> n
        Texto(s, t1, sizeof(t1));
        GuardarEntero(s, (Int32)strlen(t1));
        return true;
    case 0x0E80: {  // is_string_equal a b max mayusculas "comodin"
        Texto(s, t1, sizeof(t1));
        Texto(s, t2, sizeof(t2));
        Int32 max = Entero(s);
        bool mayusculas = Entero(s) != 0;
        Texto(s, t3, sizeof(t3));
        s->UpdateCompareFlag(CompararTextos(t1, t2, max, mayusculas, t3[0]));
        return true;
    }
    case 0x0E81: {  // is_string_comment "texto": vacio o empieza por # ; //
        Texto(s, t1, sizeof(t1));
        const char *p = t1;
        while (*p == ' ' || *p == '\t')
            p++;
        s->UpdateCompareFlag(!*p || *p == '#' || *p == ';' || (p[0] == '/' && p[1] == '/') || *p == '\r' ||
                             *p == '\n');
        return true;
    }
    case 0x0EC4: {  // string_find modo(0 primero, 1 ultimo) "texto" "buscado" -> indice
        Int32 modo = Entero(s);
        Texto(s, t1, sizeof(t1));
        Texto(s, t2, sizeof(t2));
        std::string a = t1;
        size_t i = modo == 1 ? a.rfind(t2) : a.find(t2);
        GuardarEntero(s, i == std::string::npos ? -1 : (Int32)i);
        s->UpdateCompareFlag(i != std::string::npos);
        return true;
    }
    case 0x0EC6: {  // is_string_character_at "texto" "caracteres" indice
        Texto(s, t1, sizeof(t1));
        Texto(s, t2, sizeof(t2));
        Int32 i = Entero(s);
        s->UpdateCompareFlag(i >= 0 && i < (Int32)strlen(t1) && strchr(t2, t1[i]) != NULL);
        return true;
    }

    // ---- listas ----
    case 0x0E72: {  // create_list tipo -> lista
        Lista l;
        l.tipo = Entero(s);
        Int32 h = siguienteLista++;
        listas[h] = l;
        GuardarEntero(s, h);
        return true;
    }
    case 0x0E73:  // delete_list lista
        listas.erase(Entero(s));
        return true;
    case 0x0E74: {  // list_add lista valor
        Lista *l = LaLista(Entero(s));
        Int32 v = Entero(s);
        if (l)
            l->valores.push_back(v);
        return true;
    }
    case 0x0E75: {  // list_remove_value lista valor
        Lista *l = LaLista(Entero(s));
        Int32 v = Entero(s);
        if (l) {
            std::vector<Int32>::iterator i = std::find(l->valores.begin(), l->valores.end(), v);
            if (i != l->valores.end())
                l->valores.erase(i);
        }
        return true;
    }
    case 0x0E76: {  // list_remove_index lista i
        Lista *l = LaLista(Entero(s));
        Int32 i = Entero(s);
        if (l && l->tipo != 2 && i >= 0 && i < (Int32)l->valores.size())
            l->valores.erase(l->valores.begin() + i);
        if (l && l->tipo == 2 && i >= 0 && i < (Int32)l->textos.size())
            l->textos.erase(l->textos.begin() + i);
        return true;
    }
    case 0x0E77: {  // get_list_size lista -> n
        Lista *l = LaLista(Entero(s));
        GuardarEntero(s, !l ? 0 : l->tipo == 2 ? (Int32)l->textos.size() : (Int32)l->valores.size());
        return true;
    }
    case 0x0E78: {  // get_list_value_by_index lista i -> valor
        Lista *l = LaLista(Entero(s));
        Int32 i = Entero(s);
        GuardarEntero(s, l && i >= 0 && i < (Int32)l->valores.size() ? l->valores[i] : 0);
        return true;
    }
    case 0x0E79: {  // reset_list lista
        Lista *l = LaLista(Entero(s));
        if (l) {
            l->valores.clear();
            l->textos.clear();
        }
        return true;
    }
    case 0x0E7A: {  // get_list_string_value_by_index lista i -> texto
        Lista *l = LaLista(Entero(s));
        Int32 i = Entero(s);
        GuardarTexto(s, l && i >= 0 && i < (Int32)l->textos.size() ? l->textos[i].c_str() : "");
        return true;
    }
    case 0x0E7B: {  // list_add_string lista "texto"
        Lista *l = LaLista(Entero(s));
        Texto(s, t1, sizeof(t1));
        if (l)
            l->textos.push_back(t1);
        return true;
    }
    case 0x0E7C: {  // list_remove_string_value lista "texto"
        Lista *l = LaLista(Entero(s));
        Texto(s, t1, sizeof(t1));
        if (l) {
            std::vector<std::string>::iterator i = std::find(l->textos.begin(), l->textos.end(), std::string(t1));
            if (i != l->textos.end())
                l->textos.erase(i);
        }
        return true;
    }
    case 0x0E7D: {  // list_remove_index_range lista desde hasta (sin incluir hasta)
        Lista *l = LaLista(Entero(s));
        Int32 a = Entero(s), b = Entero(s);
        if (l) {
            Int32 n = l->tipo == 2 ? (Int32)l->textos.size() : (Int32)l->valores.size();
            a = std::max(a, (Int32)0);
            b = std::min(b, n);
            if (a < b) {
                if (l->tipo == 2)
                    l->textos.erase(l->textos.begin() + a, l->textos.begin() + b);
                else
                    l->valores.erase(l->valores.begin() + a, l->valores.begin() + b);
            }
        }
        return true;
    }
    case 0x0E7E: {  // reverse_list lista
        Lista *l = LaLista(Entero(s));
        if (l) {
            std::reverse(l->valores.begin(), l->valores.end());
            std::reverse(l->textos.begin(), l->textos.end());
        }
        return true;
    }
    case 0x0F06:    // replace_list_value_by_index lista i valor
    case 0x0F08: {  // insert_list_value_by_index lista i valor
        Lista *l = LaLista(Entero(s));
        Int32 i = Entero(s), v = Entero(s);
        if (l && orden == 0x0F06 && i >= 0 && i < (Int32)l->valores.size())
            l->valores[i] = v;
        if (l && orden == 0x0F08 && i >= 0 && i <= (Int32)l->valores.size())
            l->valores.insert(l->valores.begin() + i, v);
        return true;
    }
    case 0x0F07:    // replace_list_string_value_by_index lista i "texto"
    case 0x0F09: {  // insert_list_string_value_by_index lista i "texto"
        Lista *l = LaLista(Entero(s));
        Int32 i = Entero(s);
        Texto(s, t1, sizeof(t1));
        if (l && orden == 0x0F07 && i >= 0 && i < (Int32)l->textos.size())
            l->textos[i] = t1;
        if (l && orden == 0x0F09 && i >= 0 && i <= (Int32)l->textos.size())
            l->textos.insert(l->textos.begin() + i, t1);
        return true;
    }

    // ---- variables extendidas ----
    case 0x0E14: case 0x0E17: case 0x0E1A: {  // init_extended_*_vars asa "nombre" cuantas
        char clase = orden == 0x0E14 ? 'p' : orden == 0x0E17 ? 'v' : 'o';
        Int32 asa = Entero(s);
        Texto(s, t1, sizeof(t1));
        Int32 n = Entero(s);
        void *e = EntidadDe(clase, asa);
        std::string clave = ClaveExtendida(clase, asa, t1);
        std::map<std::string, Extendidas>::iterator x = extendidas.find(clave);
        bool nuevas = e && n > 0 && n <= 1024 && (x == extendidas.end() || x->second.entidad != e);
        if (nuevas) {
            Extendidas v;
            v.entidad = e;
            v.valores.assign(n, 0);
            extendidas[clave] = v;
        }
        s->UpdateCompareFlag(nuevas);
        return true;
    }
    case 0x0E15: case 0x0E18: case 0x0E1B: {  // set_extended_*_var asa "nombre" numero valor
        char clase = orden == 0x0E15 ? 'p' : orden == 0x0E18 ? 'v' : 'o';
        Int32 asa = Entero(s);
        Texto(s, t1, sizeof(t1));
        Int32 i = Entero(s), v = Entero(s);
        std::map<std::string, Extendidas>::iterator x = extendidas.find(ClaveExtendida(clase, asa, t1));
        bool bien = x != extendidas.end() && x->second.entidad == EntidadDe(clase, asa) && i >= 1 &&
                    i <= (Int32)x->second.valores.size();
        if (bien)
            x->second.valores[i - 1] = v;
        s->UpdateCompareFlag(bien);
        return true;
    }
    case 0x0E16: case 0x0E19: case 0x0E1C: {  // get_extended_*_var asa "nombre" numero -> valor
        char clase = orden == 0x0E16 ? 'p' : orden == 0x0E19 ? 'v' : 'o';
        Int32 asa = Entero(s);
        Texto(s, t1, sizeof(t1));
        Int32 i = Entero(s);
        std::map<std::string, Extendidas>::iterator x = extendidas.find(ClaveExtendida(clase, asa, t1));
        bool bien = x != extendidas.end() && x->second.entidad == EntidadDe(clase, asa) && i >= 1 &&
                    i <= (Int32)x->second.valores.size();
        GuardarEntero(s, bien ? x->second.valores[i - 1] : 0);
        s->UpdateCompareFlag(bien);
        return true;
    }

    // ---- estado del juego, mando, camara ----
    case 0x0E10:  // is_mouse_wheel_up
    case 0x0E11:  // is_mouse_wheel_down
    case 0x0E20:  // is_on_samp
        s->UpdateCompareFlag(false);
        return true;
    case 0x0E23:  // get_mouse_sensibility -> f
        GuardarReal(s, CCamera::m_fMouseAccelHorzntl);
        return true;
    case 0x0E2C:  // get_current_save_slot -> n
        GuardarEntero(s, 0);
        return true;
    case 0x0EB7:  // is_on_scripted_cutscene
        s->UpdateCompareFlag(TheCamera.m_WideScreenOn);
        return true;
    case 0x0EB8:  // is_radar_visible
        s->UpdateCompareFlag(!CHud::bScriptDontDisplayRadar && FrontEndMenuManager.m_field24 != 2 &&
                             CTheScripts::bDisplayHud && FrontEndMenuManager.m_PrefsDisplayHud);
        return true;
    case 0x0EB9:  // is_hud_visible
        s->UpdateCompareFlag(CTheScripts::bDisplayHud && FrontEndMenuManager.m_PrefsDisplayHud);
        return true;
    case 0x0EC7:  // get_fade_alpha -> f (0 a 255)
        GuardarReal(s, TheCamera.ResaFloatingFade());
        return true;
    case 0x0E64:  // get_current_camera_mode -> modo
        GuardarEntero(s, TheCamera.Cams[TheCamera.ActiveCam].Mode);
        return true;
    case 0x0E6D:  // get_underwaterness -> f
        GuardarReal(s, CWeather::UnderWaterness);
        return true;
    case 0x0E6E:  // is_select_menu_just_pressed
        s->UpdateCompareFlag(false);
        return true;
    case 0x0F0F:  // get_distance_multiplier -> dibujo generacion
        GuardarReal(s, TheCamera.LODDistMultiplier);
        GuardarReal(s, TheCamera.GenerationDistMultiplier);
        return true;
    case 0x0F10: {  // get_active_camera_rotation -> x y z (grados)
        const CVector &f = TheCamera.Cams[TheCamera.ActiveCam].Front;
        float h = sqrtf(f.x * f.x + f.y * f.y);
        GuardarReal(s, atan2f(f.z, h) * (180.0f / PI));
        GuardarReal(s, 0.0f);
        GuardarReal(s, atan2f(-f.x, f.y) * (180.0f / PI));
        return true;
    }
    case 0x0F13:  // get_time_not_touching_pad pad -> ms
        GuardarEntero(s, (Int32)ElPad(Entero(s))->InputHowLongAgo());
        return true;
    case 0x0F16: {  // set_on_mission bool
        Int32 v = Entero(s);
        if (CTheScripts::OnAMissionFlag)
            *(Int32 *)&CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag] = v ? 1 : 0;
        return true;
    }
    case 0x0E60: {  // set_camera_control bool
        Int32 v = Entero(s);
        if (v)
            ElPad(0)->EnableControlsCamera();
        else
            ElPad(0)->DisableControlsCamera();
        return true;
    }
    case 0x0E68:    // set_player_control_pad pad bool
    case 0x0E69: {  // set_player_control_pad_movement pad bool
        CPad *pad = ElPad(Entero(s));
        Int32 v = Entero(s);
        if (v)
            pad->EnableControlsScript();
        else
            pad->DisableControlsScript();
        return true;
    }
    case 0x0E3E: {  // is_button_just_pressed pad boton
        CPad *pad = ElPad(Entero(s));
        Int32 b = Entero(s);
        s->UpdateCompareFlag(Boton(pad->NewState, b) && !Boton(pad->OldState, b));
        return true;
    }
    case 0x0E67: {  // is_aim_button_pressed pad
        CPad *pad = ElPad(Entero(s));
        s->UpdateCompareFlag(pad->GetTarget());
        return true;
    }
    case 0x0E8D: {  // is_any_fire_button_pressed pad
        CPad *pad = ElPad(Entero(s));
        s->UpdateCompareFlag(pad->NewState.ButtonCircle || pad->GetCarGunFired());
        return true;
    }
    case 0x0E5D: {  // is_cheat_active truco
        Int32 c = Entero(s);
        s->UpdateCompareFlag(c >= 0 && c < 92 && CCheat::IsCheatActive(c));
        return true;
    }
    case 0x0EB2: {  // get_offset_from_camera_in_world_coords x y z -> x y z
        float x = Real(s), y = Real(s), z = Real(s);
        CVector v = TheCamera.GetMatrix() * CVector(x, y, z);
        GuardarReal(s, v.x);
        GuardarReal(s, v.y);
        GuardarReal(s, v.z);
        return true;
    }
    case 0x0EBE: {  // locate_camera_distance_to_coordinates x y z radio
        float x = Real(s), y = Real(s), z = Real(s), r = Real(s);
        s->UpdateCompareFlag((TheCamera.GetPosition() - CVector(x, y, z)).Magnitude() <= r);
        return true;
    }
    case 0x0EBB: {  // pass_time minutos
        Int32 m = Entero(s);
        if (m > 0) {
            Int32 total = CClock::ms_nGameClockHours * 60 + CClock::ms_nGameClockMinutes + m;
            CClock::SetGameClock((total / 60) % 24, total % 60, 0);
        }
        return true;
    }

    // ---- personajes ----
    case 0x0E08: case 0x0E0A: case 0x0E0C: {  // is_*_script_controlled asa
        Int32 h = Entero(s);
        bool r = false;
        if (orden == 0x0E08) {
            CVehicle *v = Car(h);
            r = v && v->GetVehicleCreatedBy() == MISSION_VEHICLE;
        } else if (orden == 0x0E0A) {
            CPed *p = Pj(h);
            r = p && p->GetCharCreatedBy() == MISSION_CHAR;
        } else {
            CObject *o = Obj(h);
            r = o && o->ObjectCreatedBy == MISSION_OBJECT;
        }
        s->UpdateCompareFlag(r);
        return true;
    }
    case 0x0E09: {  // mark_car_as_needed coche
        CVehicle *v = Car(Entero(s));
        if (v && v->GetVehicleCreatedBy() != MISSION_VEHICLE)
            v->SetVehicleCreatedBy(MISSION_VEHICLE);
        return true;
    }
    case 0x0E0B: {  // mark_char_as_needed personaje
        CPed *p = Pj(Entero(s));
        if (p && p->GetCharCreatedBy() != MISSION_CHAR && !p->IsPlayer())
            p->SetCharCreatedBy(MISSION_CHAR);
        return true;
    }
    case 0x0E0D: {  // mark_object_as_needed objeto
        CObject *o = Obj(Entero(s));
        if (o)
            o->ObjectCreatedBy = MISSION_OBJECT;
        return true;
    }
    case 0x0E12: {  // get_vehicle_subclass coche -> clase
        CVehicle *v = Car(Entero(s));
        GuardarEntero(s, v ? v->GetVehicleType() : -1);
        return true;
    }
    case 0x0E32:    // set_char_coordinates_simple personaje x y z
    case 0x0EB4: {  // set_car_coordinates_simple coche x y z
        Int32 h = Entero(s);
        float x = Real(s), y = Real(s), z = Real(s);
        CEntity *e = orden == 0x0E32 ? (CEntity *)Pj(h) : (CEntity *)Car(h);
        if (e)
            e->SetPosition(x, y, z);
        return true;
    }
    case 0x0E46: {  // is_char_using_gun personaje
        CPed *p = Pj(Entero(s));
        bool r = false;
        if (p) {
            CWeaponInfo *w = CWeaponInfo::GetWeaponInfo(p->GetWeapon()->GetWeaponType(), p->GetWeaponSkill());
            r = w && w->GetWeaponFireType() != FIRETYPE_MELEE && p->GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED;
        }
        s->UpdateCompareFlag(r);
        return true;
    }
    case 0x0E47: {  // is_char_fighting personaje
        CPed *p = Pj(Entero(s));
        s->UpdateCompareFlag(p && p->GetPedIntelligence()->GetTaskFighting() != NULL);
        return true;
    }
    case 0x0E48: {  // is_char_fallen_on_ground personaje
        CPed *p = Pj(Entero(s));
        s->UpdateCompareFlag(p && (p->GetPedState() == PED_FALL || p->GetPedState() == PED_GETUP ||
                                   p->GetPedState() == PED_DIE || p->GetPedState() == PED_DEAD));
        return true;
    }
    case 0x0E49: {  // is_char_entering_any_car personaje
        CPed *p = Pj(Entero(s));
        s->UpdateCompareFlag(p && (p->GetPedState() == PED_ENTER_CAR || p->GetPedState() == PED_CARJACK ||
                                   p->GetPedState() == PED_DRAGGED_FROM_CAR));
        return true;
    }
    case 0x0E4A: {  // is_char_exiting_any_car personaje
        CPed *p = Pj(Entero(s));
        s->UpdateCompareFlag(p && p->GetPedState() == PED_EXIT_CAR);
        return true;
    }
    case 0x0E4B:    // is_char_playing_any_script_animation personaje incluir_anims
    case 0x0E4C: {  // is_char_doing_any_important_task personaje incluir_anims
        CPed *p = Pj(Entero(s));
        Entero(s);
        bool r = false;
        if (p && orden == 0x0E4B)
            r = p->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM) != NULL;
        if (p && orden == 0x0E4C)
            r = p->GetPedIntelligence()->GetTaskManager().GetTask(TASK_PRIORITY_PRIMARY) != NULL;
        s->UpdateCompareFlag(r);
        return true;
    }
    case 0x0EA4: {  // is_char_on_fire personaje
        CPed *p = Pj(Entero(s));
        s->UpdateCompareFlag(p && p->m_pFire != NULL);
        return true;
    }
    case 0x0EAB: {  // get_char_pedstate personaje -> estado
        CPed *p = Pj(Entero(s));
        GuardarEntero(s, p ? (Int32)p->GetPedState() : 0);
        return true;
    }
    case 0x0ECB: {  // get_char_move_state personaje -> estado
        CPed *p = Pj(Entero(s));
        GuardarEntero(s, p ? (Int32)p->GetMoveState() : 0);
        return true;
    }
    case 0x0EB1: {  // get_char_stat_id personaje -> stat
        CPed *p = Pj(Entero(s));
        GuardarEntero(s, p && p->m_pPedStats ? (Int32)p->m_pPedStats->m_ePedStatType : 0);
        return true;
    }
    case 0x0EFA: {  // get_char_fear personaje -> miedo
        CPed *p = Pj(Entero(s));
        GuardarEntero(s, p && p->m_pPedStats ? p->m_pPedStats->m_nFear : 0);
        return true;
    }
    case 0x0ECE: {  // get_time_char_is_dead personaje -> ms
        CPed *p = Pj(Entero(s));
        Int32 t = 0;
        if (p && (p->GetPedState() == PED_DEAD || p->GetPedState() == PED_DIE) && p->m_nTimeOfDeath)
            t = (Int32)(CTimer::GetTimeInMilliseconds() - p->m_nTimeOfDeath);
        GuardarEntero(s, t);
        return true;
    }
    case 0x0ECF: {  // get_time_car_is_dead coche -> ms
        CVehicle *v = Car(Entero(s));
        Int32 t = 0;
        if (v && v->GetStatus() == STATUS_WRECKED && v->m_nTimeOfDeath)
            t = (Int32)(CTimer::GetTimeInMilliseconds() - v->m_nTimeOfDeath);
        GuardarEntero(s, t);
        return true;
    }
    case 0x0E96:    // clear_char_primary_tasks personaje
    case 0x0E97: {  // clear_char_secondary_tasks personaje
        CPed *p = Pj(Entero(s));
        if (p) {
            p->GetPedIntelligence()->ClearTasks(orden == 0x0E96, orden == 0x0E97);
        }
        return true;
    }
    case 0x0EC8: case 0x0EC9: case 0x0ECA: {  // get_*_random_seed asa -> semilla
        Int32 h = Entero(s);
        CEntity *e = orden == 0x0EC8 ? (CEntity *)Pj(h) : orden == 0x0EC9 ? (CEntity *)Car(h) : (CEntity *)Obj(h);
        GuardarEntero(s, e ? e->RandomSeed : 0);
        return true;
    }
    case 0x0EAC: GuardarPruebas(s, Pj(Entero(s))); return true;   // get_char_proofs
    case 0x0EAD: GuardarPruebas(s, Car(Entero(s))); return true;  // get_car_proofs
    case 0x0EAE: GuardarPruebas(s, Obj(Entero(s))); return true;  // get_object_proofs
    case 0x0E92: {  // is_char_really_in_air personaje
        CPed *p = Pj(Entero(s));
        s->UpdateCompareFlag(p && !p->m_nPedFlags.bIsStanding && !p->m_nPedFlags.bInVehicle && p->m_nPhysicalFlags.bIsInWater == 0 &&
                             p->m_nNoOfCollisionRecords == 0);
        return true;
    }
    case 0x0E93:    // is_car_really_in_air coche
    case 0x0E94: {  // is_object_really_in_air objeto
        Int32 h = Entero(s);
        CPhysical *e = orden == 0x0E93 ? (CPhysical *)Car(h) : (CPhysical *)Obj(h);
        s->UpdateCompareFlag(e && e->m_nNoOfCollisionRecords == 0 && !e->m_nPhysicalFlags.bIsInWater &&
                             !e->GetIsStatic());
        return true;
    }
    case 0x0E8E:    // get_char_collision_surface personaje -> superficie
    case 0x0E90: {  // get_car_collision_surface coche -> superficie
        Int32 h = Entero(s);
        CPhysical *e = orden == 0x0E8E ? (CPhysical *)Pj(h) : (CPhysical *)Car(h);
        GuardarEntero(s, e ? e->m_LastMaterialToHaveBeenStandingOn : 0);
        return true;
    }
    case 0x0E8F:    // get_char_collision_lighting personaje -> f
    case 0x0E91: {  // get_car_collision_lighting coche -> f
        Int32 h = Entero(s);
        CPhysical *e = orden == 0x0E8F ? (CPhysical *)Pj(h) : (CPhysical *)Car(h);
        GuardarReal(s, e ? e->m_lightingFromCollision : 0.0f);
        return true;
    }

    // ---- coches ----
    case 0x0E59: {  // get_trailer_from_car coche -> remolque
        CVehicle *v = Car(Entero(s));
        CVehicle *r = v ? v->m_pVehicleBeingTowed : NULL;
        GuardarEntero(s, AsaCar(r));
        s->UpdateCompareFlag(r != NULL);
        return true;
    }
    case 0x0E5A: {  // get_car_from_trailer remolque -> coche
        CVehicle *v = Car(Entero(s));
        CVehicle *r = v ? v->m_pTowingVehicle : NULL;
        GuardarEntero(s, AsaCar(r));
        s->UpdateCompareFlag(r != NULL);
        return true;
    }
    case 0x0E00: {  // get_car_alarm coche -> 0 sin alarma, 1 puesta, 2 sonando
        CVehicle *v = Car(Entero(s));
        Int32 r = 0;
        if (v && v->CarAlarmState == CAR_ALARM_FITTED)
            r = 1;
        else if (v && v->CarAlarmState)
            r = 2;
        GuardarEntero(s, r);
        return true;
    }
    case 0x0E61: {  // set_car_alarm coche estado
        CVehicle *v = Car(Entero(s));
        Int32 e = Entero(s);
        if (v)
            v->CarAlarmState = e == 0 ? 0 : e == 1 ? CAR_ALARM_FITTED : CAR_ALARM_DURATION;
        return true;
    }
    case 0x0E5F: {  // car_horn coche
        CVehicle *v = Car(Entero(s));
        if (v)
            v->m_cHorn = 30;
        return true;
    }
    case 0x0E65: {  // get_car_collision_intensity coche -> f
        CVehicle *v = Car(Entero(s));
        float f = v ? v->m_fDamageImpulseMagnitude : 0.0f;
        GuardarReal(s, f);
        s->UpdateCompareFlag(f > 0.0f);
        return true;
    }
    case 0x0E66: {  // get_car_collision_coordinates coche -> x y z
        CVehicle *v = Car(Entero(s));
        CVector p = v ? v->m_vecDamagePos : CVector(0.0f, 0.0f, 0.0f);
        GuardarReal(s, p.x);
        GuardarReal(s, p.y);
        GuardarReal(s, p.z);
        return true;
    }
    case 0x0EF5: {  // is_car_owned_by_player coche
        CVehicle *v = Car(Entero(s));
        s->UpdateCompareFlag(v && v->m_nVehicleFlags.bHasBeenOwnedByPlayer);
        return true;
    }
    case 0x0EF6: {  // set_car_owned_by_player coche bool
        CVehicle *v = Car(Entero(s));
        Int32 b = Entero(s);
        if (v)
            v->m_nVehicleFlags.bHasBeenOwnedByPlayer = b ? 1 : 0;
        return true;
    }
    case 0x0EFC: {  // get_car_value coche -> dinero
        CVehicle *v = Car(Entero(s));
        GuardarEntero(s, v && v->pHandling ? (Int32)v->pHandling->nMonetaryValue : 0);
        return true;
    }
    case 0x0EFD: {  // get_car_pedals coche -> acelerador freno
        CVehicle *v = Car(Entero(s));
        GuardarReal(s, v ? v->m_fGasPedal : 0.0f);
        GuardarReal(s, v ? v->m_fBrakePedal : 0.0f);
        return true;
    }

    // ---- armas: weaponinfo ----
    case 0x0E83: {  // get_current_char_weaponinfo personaje -> weaponinfo
        CPed *p = Pj(Entero(s));
        Int32 r = p ? AsaArma(p->GetWeapon()->GetWeaponType(), p->GetWeaponSkill()) : 0;
        GuardarEntero(s, r);
        s->UpdateCompareFlag(InfoArma(r) != NULL);
        return true;
    }
    case 0x0E84: {  // get_weaponinfo tipo habilidad -> weaponinfo
        Int32 tipo = Entero(s), hab = Entero(s);
        Int32 r = hab >= 0 && hab < 4 ? AsaArma(tipo, hab) : 0;
        if (!InfoArma(r))
            r = 0;
        GuardarEntero(s, r);
        s->UpdateCompareFlag(r != 0);
        return true;
    }
    case 0x0E85: {  // get_weaponinfo_models weaponinfo -> modelo1 modelo2
        CWeaponInfo *w = InfoArma(Entero(s));
        GuardarEntero(s, w ? w->GetModelId() : -1);
        GuardarEntero(s, w ? w->GetModelId2() : -1);
        return true;
    }
    case 0x0E86: {  // get_weaponinfo_flags -> flags
        CWeaponInfo *w = InfoArma(Entero(s));
        GuardarEntero(s, w ? w->GetWeaponFlags() : 0);
        return true;
    }
    case 0x0E87: {  // get_weaponinfo_animgroup -> grupo
        CWeaponInfo *w = InfoArma(Entero(s));
        GuardarEntero(s, w ? (Int32)w->GetAnimGroup() : 0);
        return true;
    }
    case 0x0E88: {  // get_weaponinfo_total_clip -> balas
        CWeaponInfo *w = InfoArma(Entero(s));
        GuardarEntero(s, w ? w->GetWeaponAmmo() : 0);
        return true;
    }
    case 0x0E89: {  // get_weaponinfo_fire_type -> tipo
        CWeaponInfo *w = InfoArma(Entero(s));
        GuardarEntero(s, w ? (Int32)w->GetWeaponFireType() : 0);
        return true;
    }
    case 0x0E8A: {  // get_weaponinfo_slot -> ranura
        CWeaponInfo *w = InfoArma(Entero(s));
        GuardarEntero(s, w ? w->m_nWeaponSlot : -1);
        return true;
    }
    case 0x0E8B: {  // get_char_weapon_state personaje -> estado
        CPed *p = Pj(Entero(s));
        GuardarEntero(s, p ? (Int32)p->GetWeapon()->m_eState : 0);
        return true;
    }
    case 0x0E8C: {  // get_char_weapon_clip personaje -> balas en el cargador
        CPed *p = Pj(Entero(s));
        GuardarEntero(s, p ? (Int32)p->GetWeapon()->m_nAmmoInClip : 0);
        return true;
    }
    case 0x0E26: {  // is_weapon_fire_type tipo_arma tipo_disparo
        Int32 tipo = Entero(s), disparo = Entero(s);
        CWeaponInfo *w = InfoArma(AsaArma(tipo, 1));
        s->UpdateCompareFlag(w && (Int32)w->GetWeaponFireType() == disparo);
        return true;
    }

    // ---- modelos ----
    case 0x0E98: {  // request_priority_model modelo
        Int32 m = Entero(s);
        if (m > 0)
            CStreaming::RequestModel(m, STRFLAG_PRIORITY_LOAD | STRFLAG_MISSION_REQUIRED);
        return true;
    }
    case 0x0E99:  // load_all_priority_models_now
        CStreaming::LoadAllRequestedModels(true);
        return true;
    case 0x0E9C: {  // get_model_by_name "nombre" -> modelo
        Texto(s, t1, sizeof(t1));
        Int32 i = -1;
        CBaseModelInfo *mi = CModelInfo::GetModelInfo(t1, &i);
        GuardarEntero(s, mi ? i : -1);
        s->UpdateCompareFlag(mi != NULL);
        return true;
    }
    case 0x0E9D: {  // is_model_available_by_name "nombre"
        Texto(s, t1, sizeof(t1));
        Int32 i = -1;
        s->UpdateCompareFlag(CModelInfo::GetModelInfo(t1, &i) != NULL);
        return true;
    }
    case 0x0E9E: {  // get_model_doesnt_exist_in_range desde hasta -> modelo libre
        Int32 a = Entero(s), b = Entero(s);
        Int32 r = -1;
        for (Int32 i = a; i <= b && i >= 0 && i < NUM_MODEL_INFOS; i++)
            if (!CModelInfo::GetModelInfo(i)) {
                r = i;
                break;
            }
        GuardarEntero(s, r);
        return true;
    }
    case 0x0E9F:  // remove_all_unused_models
        CStreaming::RemoveAllUnusedModels();
        return true;
    case 0x0EA3: {  // remove_model_if_unused modelo
        Int32 m = Entero(s);
        CBaseModelInfo *mi = m > 0 ? CModelInfo::GetModelInfo(m) : NULL;
        if (mi && mi->GetNumRefs() == 0)
            CStreaming::RemoveModel(m);
        return true;
    }
    case 0x0E7F: {  // get_model_type modelo -> tipo
        Int32 m = Entero(s);
        CBaseModelInfo *mi = m >= 0 ? CModelInfo::GetModelInfo(m) : NULL;
        GuardarEntero(s, mi ? (Int32)mi->GetModelType() : -1);
        return true;
    }

    // ---- recogidas ----
    case 0x0E33: {  // get_pickup_this_coord x y z solo_validas -> recogida
        float x = Real(s), y = Real(s), z = Real(s);
        Int32 validas = Entero(s);
        Int32 r = -1;
        float mejor = 1.0f;
        for (int i = 0; i < NUMPICKUPS; i++) {
            CPickup &p = CPickups::aPickUps[i];
            if (p.Type == PICKUP_NONE || (validas && p.State == 0))
                continue;
            float d = (p.GetCoors() - CVector(x, y, z)).Magnitude();
            if (d < mejor) {
                mejor = d;
                r = CPickups::GetUniquePickupIndex(i);
            }
        }
        GuardarEntero(s, r);
        s->UpdateCompareFlag(r != -1);
        return true;
    }
    case 0x0E34:    // get_pickup_model recogida -> modelo
    case 0x0E39: {  // get_pickup_type recogida -> tipo
        Int32 i = CPickups::GetActualPickupIndex(Entero(s));
        bool bien = i >= 0 && i < NUMPICKUPS;
        if (orden == 0x0E34) {
            GuardarEntero(s, bien ? CPickups::aPickUps[i].MI : -1);
            s->UpdateCompareFlag(bien);
        } else {
            GuardarEntero(s, bien ? CPickups::aPickUps[i].Type : 0);
        }
        return true;
    }

    default:
        return false;
    }
}
