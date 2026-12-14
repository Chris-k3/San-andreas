// reSA Android Evolved: los mods de graficos.
//
// Un mod de graficos es una carpeta de modloader con un resa_graficos.ini y sus shaders GLSL (OpenGL ES 2). Cada
// seccion [pase...] del .ini es un shader de fragmentos que se dibuja a pantalla completa sobre la imagen del juego,
// en una etapa de CPostEffects::Render:
//
//   etapa=filtro_color   en lugar del filtro de color del juego (CPostEffects::ColourFilter), con sus colores
//   etapa=final          despues de los demas efectos, antes del HUD
//
// [general] puede encender efectos del juego: radiosidad=1 (el brillo de PS2, CPostEffects::m_bRadiosity).
// Los uniformes que recibe el shader estan en graficos_gl.cpp (CABECERA). Varios mods: sus pases van por el orden de
// los mods en modloader.
#include "Core/Timer.h"
#include "Pipes/MBR/CustomBuildingDNPipeline.h"
#include "Renderer/PostEffects.h"
#include "Renderer/weather.h"
#include "RwStuff/setup.h"
#include "skeleton/skeleton.h"
#include "../../../upstream/sa_modern/port/linux/renderer/glue/resa_fx.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

void ResaModloaderGraficos(std::vector<std::string> *salida);  // modloader.cpp

namespace {

enum Etapa
{
    ETAPA_FILTRO_COLOR,
    ETAPA_FINAL,
};

struct Pase
{
    std::string nombre;  // "mod/pase", para el log
    std::string codigo;
    Etapa etapa;
    float param[8];
};

std::vector<Pase> pases;
bool cargado, hayFiltro, hayFinal;

std::string Recortar(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a]))
        a++;
    while (b > a && isspace((unsigned char)s[b - 1]))
        b--;
    return s.substr(a, b - a);
}

std::string Minusculas(std::string s)
{
    for (size_t i = 0; i < s.size(); i++)
        s[i] = (char)tolower((unsigned char)s[i]);
    return s;
}

bool LeerArchivo(const std::string &ruta, std::string *salida)
{
    FILE *f = fopen(ruta.c_str(), "rb");
    if (!f)
        return false;
    char buf[4096];
    size_t n;
    salida->clear();
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        salida->append(buf, n);
    fclose(f);
    return true;
}

// "1, 0.5 ,2" -> hasta n reales
void LeerReales(const std::string &v, float *salida, int n)
{
    const char *p = v.c_str();
    for (int i = 0; i < n && *p; i++) {
        char *fin;
        salida[i] = strtof(p, &fin);
        if (fin == p)
            break;
        p = fin;
        while (*p == ',' || *p == ' ' || *p == '\t')
            p++;
    }
}

void CargarMod(const std::string &ini)
{
    std::string texto;
    if (!LeerArchivo(ini, &texto))
        return;
    std::string carpeta = ini.substr(0, ini.find_last_of('/') + 1);
    std::string mod = carpeta.substr(0, carpeta.size() - 1);
    mod = mod.substr(mod.find_last_of('/') + 1);

    std::string seccion;
    Pase actual;
    bool enPase = false;
    std::string shader;
    std::vector<std::string> lineas;
    size_t a = 0;
    while (a <= texto.size()) {
        size_t b = texto.find('\n', a);
        if (b == std::string::npos)
            b = texto.size();
        lineas.push_back(texto.substr(a, b - a));
        a = b + 1;
    }
    lineas.push_back("[fin]");

    for (size_t i = 0; i < lineas.size(); i++) {
        std::string l = Recortar(lineas[i]);
        if (l.empty() || l[0] == ';' || l[0] == '#')
            continue;
        if (l[0] == '[') {
            if (enPase) {
                std::string ruta = carpeta + shader;
                for (size_t k = 0; k < ruta.size(); k++)
                    if (ruta[k] == '\\')
                        ruta[k] = '/';
                if (shader.empty() || !LeerArchivo(ruta, &actual.codigo))
                    fprintf(stderr, "graficos: %s: no se pudo leer el shader \"%s\"\n", actual.nombre.c_str(),
                            shader.c_str());
                else
                    pases.push_back(actual);
            }
            seccion = Minusculas(Recortar(l.substr(1, l.find(']') - 1)));
            enPase = seccion.compare(0, 4, "pase") == 0;
            if (enPase) {
                actual = Pase();
                actual.nombre = mod + "/" + seccion;
                actual.etapa = ETAPA_FINAL;
                memset(actual.param, 0, sizeof(actual.param));
                shader.clear();
            }
            continue;
        }
        size_t igual = l.find('=');
        if (igual == std::string::npos)
            continue;
        std::string clave = Minusculas(Recortar(l.substr(0, igual)));
        std::string valor = Recortar(l.substr(igual + 1));
        size_t comentario = valor.find(';');
        if (comentario != std::string::npos)
            valor = Recortar(valor.substr(0, comentario));
        if (seccion == "general") {
            if (clave == "radiosidad")
                CPostEffects::m_bRadiosity = atoi(valor.c_str()) != 0;
        } else if (enPase) {
            if (clave == "shader")
                shader = valor;
            else if (clave == "etapa")
                actual.etapa = Minusculas(valor) == "filtro_color" ? ETAPA_FILTRO_COLOR : ETAPA_FINAL;
            else if (clave == "param")
                LeerReales(valor, actual.param, 4);
            else if (clave == "param2")
                LeerReales(valor, actual.param + 4, 4);
        }
    }
    fprintf(stderr, "graficos: mod %s cargado\n", mod.c_str());
}

void Cargar()
{
    if (cargado)
        return;
    cargado = true;
    std::vector<std::string> inis;
    ResaModloaderGraficos(&inis);
    for (size_t i = 0; i < inis.size(); i++)
        CargarMod(inis[i]);
    for (size_t i = 0; i < pases.size(); i++) {
        if (pases[i].etapa == ETAPA_FILTRO_COLOR)
            hayFiltro = true;
        else
            hayFinal = true;
    }
    fprintf(stderr, "graficos: %d pases de %d mods de graficos\n", (int)pases.size(), (int)inis.size());
}

void Encolar(Etapa etapa, const RwRGBA *c1, const RwRGBA *c2)
{
    RwRaster *camara = RwCameraGetRaster(Scene.camera);
    ResaFxDatos d;
    memset(&d, 0, sizeof(d));
    d.ancho = camara ? RwRasterGetWidth(camara) : RsGlobal.screenWidth;
    d.alto = camara ? RwRasterGetHeight(camara) : RsGlobal.screenHeight;
    if (c1) {
        d.color1[0] = c1->red / 255.0f;
        d.color1[1] = c1->green / 255.0f;
        d.color1[2] = c1->blue / 255.0f;
        d.color1[3] = c1->alpha / 255.0f;
    }
    if (c2) {
        d.color2[0] = c2->red / 255.0f;
        d.color2[1] = c2->green / 255.0f;
        d.color2[2] = c2->blue / 255.0f;
        d.color2[3] = c2->alpha / 255.0f;
    }
    d.clima[0] = CWeather::Rain;
    d.clima[1] = CWeather::UnderWaterness;
    d.clima[2] = CCustomBuildingDNPipeline::GetDNBalanceParam();
    d.clima[3] = CWeather::Foggyness;
    d.tiempo = (float)(CTimer::GetTimeInMilliseconds() % 3600000u) / 1000.0f;
    for (size_t i = 0; i < pases.size(); i++) {
        if (pases[i].etapa != etapa)
            continue;
        d.pase = (int)i;
        memcpy(d.param, pases[i].param, sizeof(d.param));
        resa_fx_encolar(&d);
    }
}

}  // namespace

// graficos_gl.cpp (hilo de OpenGL): el codigo de un pase; los pases no cambian despues de cargarse
const char *ResaGraficosShader(int pase, const char **nombre)
{
    if (pase < 0 || pase >= (int)pases.size())
        return NULL;
    *nombre = pases[pase].nombre.c_str();
    return pases[pase].codigo.c_str();
}

// CPostEffects::Render: true si un mod pone su filtro de color en lugar del del juego
bool ResaGraficosFiltroColor(RwRGBA c1, RwRGBA c2)
{
    Cargar();
    if (!hayFiltro)
        return false;
    Encolar(ETAPA_FILTRO_COLOR, &c1, &c2);
    return true;
}

// CPostEffects::Render, al final: los pases de la etapa final
void ResaGraficosFinal(RwRGBA c1, RwRGBA c2)
{
    Cargar();
    if (hayFinal)
        Encolar(ETAPA_FINAL, &c1, &c2);
}
