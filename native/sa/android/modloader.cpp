// reSA Android Evolved: un modloader con la estructura de carpetas del ModLoader de PC (de LINK/2012), sobre el motor
// de sa_modern. El de PC es un .asi de Windows y no puede funcionar aqui: este hace lo esencial con los mismos mods.
//
// <datos>/modloader/<mod>/... (subcarpetas a cualquier profundidad). Cada archivo vale por su nombre, este donde este:
//   - modelos y lo que va en los .img (.dff .txd .col .ifp .rrr .scm, los .ipl de streaming y los nodes*.dat), y las
//     entradas de los .img que traiga el mod: van a un .img propio (modloader/.resa/modloader.img) que CStreaming
//     registra antes que gta3.img (parche en CStreaming::InitImageList); como gana la primera entrada de cada nombre,
//     sustituyen a las del juego sin tocar sus archivos;
//   - los archivos sueltos (handling.cfg, .ide, .ipl, .dat, .gxt, hud.txd, fonts.txd...): al abrir el juego un
//     archivo de su carpeta con ese nombre, se abre el del mod (parche en gtasa_fopen, platform/win32.cpp);
//   - los archivos de datos de lineas (handling.cfg, .ide, carcols.dat, carmods.dat, weapon.dat, object.dat, gta.dat...)
//     no sustituyen al del juego: sus lineas se fusionan con las del original (modloader_fusion.cpp), como en el
//     ModLoader de PC, asi que vale un mod que solo trae la linea de su coche;
//   - la ropa de CJ (las entradas de player.img): un player.img propio (modloader/.resa/player.img) con las del juego y
//     las de los mods, que se abre en lugar del original;
//   - los sonidos y las radios: un archivo con el nombre de uno de audio/SFX o audio/streams lo sustituye;
//   - los scripts CLEO (.cs, .csa) arrancan con los de la carpeta cleo (cleo.cpp).
// Si dos mods traen el mismo archivo gana el de la carpeta que va antes por orden alfabetico. Las carpetas que empiezan
// por punto o guion bajo se ignoran (para desactivar un mod sin borrarlo). El .img propio solo se rehace si cambian
// los archivos (modloader/.resa/*.firma). Lo que se ha cargado, a logs/modloader.txt (lo ensena MenuMods.java).
#include <dirent.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

// la cabecera del port cambia fopen por gtasa_fopen, que pregunta aqui (resa_modloader_sustituto): este archivo lee y
// escribe rutas reales
#undef fopen
#undef mkdir

extern "C" const char *resa_carpeta_datos();
bool ResaModloaderFusionable(const std::string &nombre);
bool ResaModloaderFusionar(const std::string &nombre, const std::string &original, const std::vector<std::string> &mods,
                           const std::set<std::string> &imgsDeMods, const std::string &destino, std::string *resumen);

namespace {

const uint32_t SECTOR = 2048;
const size_t NOMBRE_IMG = 24;  // CDirectory::DirectoryInfo::name

struct Archivo
{
    std::string ruta;    // completa
    std::string nombre;  // en minusculas
    std::string mod;     // la carpeta de primer nivel
};

struct EntradaImg
{
    std::string nombre;  // como va en el .img (el original, hasta 23 letras)
    std::string origen;  // el archivo del que sale
    uint64_t desde;      // dentro de origen
    uint64_t largo;
    std::string mod;
};

struct InfoMod
{
    int modelos, datos, scripts;
};

pthread_once_t preparado = PTHREAD_ONCE_INIT;
std::map<std::string, std::string> sueltos;  // nombre en minusculas -> ruta del mod
std::vector<std::string> scripts;
std::vector<std::string> plugins;
std::vector<std::string> inisGraficos;  // los resa_graficos.ini de los mods de graficos (graficos.cpp)
std::vector<std::string> textosFxt;  // los .fxt de CLEO (cleo.cpp los lee con los de cleo/cleo_text)  // .asi/.dll/.cleo: de Windows (x86), no se cargan; solo se avisan
std::map<std::string, InfoMod> infoMods;
std::string imagen;  // relativa a la carpeta del juego, para AddImageToList; vacia si no hay
std::map<std::string, std::vector<std::string> > fusiones;  // archivo de datos -> los de los mods (el que gana primero)
std::set<std::string> imgsDeMods;                            // los nombres de los .img de los mods, en minusculas
std::set<std::string> sonidos;                               // los archivos de audio/SFX y audio/streams del juego
pthread_mutex_t candado = PTHREAD_MUTEX_INITIALIZER;
std::map<std::string, std::string> fusionados;  // archivo de datos -> el fusionado ("" si no se pudo)

std::string Minusculas(std::string t)
{
    for (size_t i = 0; i < t.size(); i++)
        t[i] = (char)tolower((unsigned char)t[i]);
    return t;
}

std::string Extension(const std::string &nombre)
{
    size_t p = nombre.find_last_of('.');
    return p == std::string::npos ? "" : nombre.substr(p + 1);
}

std::string Carpeta()
{
    return std::string(resa_carpeta_datos()) + "/modloader";
}

bool AntesSinMayusculas(const std::string &a, const std::string &b)
{
    return strcasecmp(a.c_str(), b.c_str()) < 0;
}

void Recorrer(const std::string &dir, const std::string &mod, std::vector<Archivo> *salida)
{
    DIR *d = opendir(dir.c_str());
    if (!d)
        return;
    std::vector<std::string> nombres;
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        if (e->d_name[0] == '.' || (mod.empty() && e->d_name[0] == '_'))
            continue;
        nombres.push_back(e->d_name);
    }
    closedir(d);
    std::sort(nombres.begin(), nombres.end(), AntesSinMayusculas);
    for (size_t i = 0; i < nombres.size(); i++) {
        std::string ruta = dir + "/" + nombres[i];
        struct stat st;
        if (stat(ruta.c_str(), &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            Recorrer(ruta, mod.empty() ? nombres[i] : mod, salida);
        } else if (S_ISREG(st.st_mode) && !mod.empty()) {
            Archivo a;
            a.ruta = ruta;
            a.nombre = Minusculas(nombres[i]);
            a.mod = mod;
            salida->push_back(a);
        }
    }
}

bool VaEnImg(const std::string &nombre)
{
    // el script principal se abre suelto (data/script/main.scm), no va en ningun .img
    if (nombre == "main.scm")
        return false;
    std::string ext = Extension(nombre);
    if (ext == "dff" || ext == "txd" || ext == "col" || ext == "ifp" || ext == "rrr" || ext == "scm")
        return true;
    if (ext == "ipl")
        return nombre.find("_stream") != std::string::npos;
    if (ext == "dat")
        return nombre.compare(0, 5, "nodes") == 0;
    return false;
}

bool EsSuelto(const std::string &nombre)
{
    if (nombre == "main.scm")
        return true;
    static const char *exts[] = {"dat", "cfg", "ide", "ipl", "txd", "dff", "col", "ifp", "fxp", "gxt", "zon", "grp",
                                 "ped"};
    std::string ext = Extension(nombre);
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++)
        if (ext == exts[i])
            return true;
    return sonidos.count(nombre) > 0;
}

// dir/parte, sin distinguir mayusculas (los datos del juego vienen de Windows); "" si no esta
std::string Buscar(const std::string &dir, const std::string &parte)
{
    DIR *d = opendir(dir.c_str());
    if (!d)
        return "";
    std::string encontrado;
    for (struct dirent *e; (e = readdir(d)) != NULL;)
        if (strcasecmp(e->d_name, parte.c_str()) == 0) {
            encontrado = dir + "/" + e->d_name;
            break;
        }
    closedir(d);
    return encontrado;
}

std::string BuscarRuta(const std::string &base, const char *const *partes, int n)
{
    std::string ruta = base;
    for (int i = 0; i < n && !ruta.empty(); i++)
        ruta = Buscar(ruta, partes[i]);
    return ruta;
}

// los nombres (minusculas) de los archivos de una carpeta
void Nombres(const std::string &dir, std::set<std::string> *salida)
{
    DIR *d = opendir(dir.c_str());
    if (!d)
        return;
    for (struct dirent *e; (e = readdir(d)) != NULL;)
        if (e->d_name[0] != '.')
            salida->insert(Minusculas(e->d_name));
    closedir(d);
}

// las entradas de un .img (VER2) que trae un mod
void LeerImg(const Archivo &a, std::vector<EntradaImg> *entradas)
{
    FILE *f = fopen(a.ruta.c_str(), "rb");
    if (!f)
        return;
    char tag[4];
    uint32_t n = 0;
    if (fread(tag, 1, 4, f) == 4 && memcmp(tag, "VER2", 4) == 0 && fread(&n, 4, 1, f) == 1 && n < 100000) {
        for (uint32_t i = 0; i < n; i++) {
            unsigned char e[32];
            if (fread(e, 1, 32, f) != 32)
                break;
            uint32_t posn;
            uint16_t tam, real;
            memcpy(&posn, e, 4);
            memcpy(&tam, e + 4, 2);
            memcpy(&real, e + 6, 2);
            char nombre[NOMBRE_IMG + 1];
            memcpy(nombre, e + 8, NOMBRE_IMG);
            nombre[NOMBRE_IMG] = 0;
            EntradaImg en;
            en.nombre = nombre;
            en.origen = a.ruta;
            en.desde = (uint64_t)posn * SECTOR;
            en.largo = (uint64_t)(real ? real : tam) * SECTOR;
            en.mod = a.mod;
            entradas->push_back(en);
        }
    } else {
        fprintf(stderr, "modloader: %s no es un .img de SA (VER2)\n", a.ruta.c_str());
    }
    fclose(f);
}

bool Copiar(FILE *destino, const std::string &origen, uint64_t desde, uint64_t largo)
{
    FILE *f = fopen(origen.c_str(), "rb");
    if (!f)
        return false;
    fseeko(f, (off_t)desde, SEEK_SET);
    static char buf[65536];
    uint64_t queda = largo;
    while (queda > 0) {
        size_t n = fread(buf, 1, queda < sizeof(buf) ? (size_t)queda : sizeof(buf), f);
        if (n == 0)
            break;
        fwrite(buf, 1, n, destino);
        queda -= n;
    }
    fclose(f);
    // lo que falte (un .img que miente en su tamano), con ceros
    static const char ceros[4096] = {0};
    while (queda > 0) {
        size_t n = queda < sizeof(ceros) ? (size_t)queda : sizeof(ceros);
        fwrite(ceros, 1, n, destino);
        queda -= n;
    }
    return true;
}

// escribe modloader/.resa/modloader.img con las entradas; false si no se pudo
bool EscribirImg(const std::string &ruta, const std::vector<EntradaImg> &entradas)
{
    FILE *f = fopen((ruta + ".tmp").c_str(), "wb");
    if (!f)
        return false;
    uint32_t n = (uint32_t)entradas.size();
    uint32_t cabecera = 8 + 32 * n;
    uint32_t sector = (cabecera + SECTOR - 1) / SECTOR;
    fwrite("VER2", 1, 4, f);
    fwrite(&n, 4, 1, f);
    std::vector<uint32_t> sectores(n);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t s = (uint32_t)((entradas[i].largo + SECTOR - 1) / SECTOR);
        if (s == 0)
            s = 1;
        sectores[i] = s;
        unsigned char e[32];
        memset(e, 0, sizeof(e));
        uint16_t tam = (uint16_t)s;
        memcpy(e, &sector, 4);
        memcpy(e + 4, &tam, 2);
        strncpy((char *)e + 8, entradas[i].nombre.c_str(), NOMBRE_IMG - 1);
        fwrite(e, 1, 32, f);
        sector += s;
    }
    static const char ceros[SECTOR] = {0};
    fwrite(ceros, 1, ((cabecera + SECTOR - 1) / SECTOR) * SECTOR - cabecera, f);
    for (uint32_t i = 0; i < n; i++) {
        Copiar(f, entradas[i].origen, entradas[i].desde, entradas[i].largo);
        uint64_t relleno = (uint64_t)sectores[i] * SECTOR - entradas[i].largo;
        fwrite(ceros, 1, (size_t)relleno, f);
    }
    bool ok = ferror(f) == 0;
    ok = fclose(f) == 0 && ok;
    if (ok)
        ok = rename((ruta + ".tmp").c_str(), ruta.c_str()) == 0;
    if (!ok)
        remove((ruta + ".tmp").c_str());
    return ok;
}

// la firma de unas entradas: si no cambia, el .img hecho la otra vez vale
std::string Firma(const std::vector<EntradaImg> &entradas)
{
    std::string firma;
    struct stat st;
    for (size_t i = 0; i < entradas.size(); i++) {
        if (stat(entradas[i].origen.c_str(), &st) != 0)
            st.st_size = st.st_mtime = 0;
        char linea[1200];
        snprintf(linea, sizeof(linea), "%s|%s|%llu|%llu|%lld|%lld\n", entradas[i].nombre.c_str(),
                 entradas[i].origen.c_str(), (unsigned long long)entradas[i].desde,
                 (unsigned long long)entradas[i].largo, (long long)st.st_size, (long long)st.st_mtime);
        firma += linea;
    }
    return firma;
}

std::string LeerTexto(const std::string &ruta);
void EscribirTexto(const std::string &ruta, const std::string &t);

// escribe (si cambio algo) un .img con esas entradas en modloader/.resa; false si no se pudo
bool ImgPropio(const std::string &resa, const std::string &nombre, const std::vector<EntradaImg> &entradas)
{
    mkdir(resa.c_str(), 0775);
    std::string ruta = resa + "/" + nombre;
    std::string firma = Firma(entradas);
    std::string archivoFirma = resa + "/" + nombre + ".firma";
    struct stat st;
    if (stat(ruta.c_str(), &st) == 0 && LeerTexto(archivoFirma) == firma)
        return true;
    fprintf(stderr, "modloader: preparando modloader/.resa/%s (%d entradas)\n", nombre.c_str(), (int)entradas.size());
    bool ok = EscribirImg(ruta, entradas);
    EscribirTexto(archivoFirma, ok ? firma : "");
    return ok;
}

std::string LeerTexto(const std::string &ruta)
{
    std::string t;
    FILE *f = fopen(ruta.c_str(), "rb");
    if (!f)
        return t;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        t.append(buf, n);
    fclose(f);
    return t;
}

void EscribirTexto(const std::string &ruta, const std::string &t)
{
    FILE *f = fopen(ruta.c_str(), "wb");
    if (f) {
        fwrite(t.data(), 1, t.size(), f);
        fclose(f);
    }
}

void Preparar()
{
    std::string carpeta = Carpeta();
    std::string logs = std::string(resa_carpeta_datos()) + "/logs/modloader.txt";
    struct stat st;
    if (stat(carpeta.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
        remove(logs.c_str());
        return;
    }
    // los sonidos del juego, para reconocer los de los mods (no tienen extension)
    static const char *const sfx[] = {"audio", "sfx"}, *const streams[] = {"audio", "streams"};
    Nombres(BuscarRuta(resa_carpeta_datos(), sfx, 2), &sonidos);
    Nombres(BuscarRuta(resa_carpeta_datos(), streams, 2), &sonidos);
    sonidos.erase("tracklist");  // no es un sonido: el indice de las radios lo da el juego

    std::vector<Archivo> archivos;
    Recorrer(carpeta, "", &archivos);

    std::vector<EntradaImg> entradas;
    std::set<std::string> enImg;  // nombres (minusculas) ya puestos: gana el primero
    std::vector<Archivo> imgs;
    for (size_t i = 0; i < archivos.size(); i++) {
        const Archivo &a = archivos[i];
        InfoMod &info = infoMods[a.mod];
        std::string ext = Extension(a.nombre);
        if (ext == "cs" || ext == "csa") {
            scripts.push_back(a.ruta);
            info.scripts++;
            continue;
        }
        if (ext == "fxt") {
            textosFxt.push_back(a.ruta);
            continue;
        }
        // los mods de graficos (graficos.cpp): su .ini y sus shaders, que lee el .ini
        if (a.nombre == "resa_graficos.ini") {
            inisGraficos.push_back(a.ruta);
            info.datos++;
            continue;
        }
        if (ext == "frag" || ext == "vert" || ext == "glsl")
            continue;
        if (ext == "asi" || ext == "dll" || ext == "cleo") {
            plugins.push_back(a.nombre);
            fprintf(stderr, "modloader: %s (mod %s) es un plugin de Windows (x86): no funciona en Android\n", a.nombre.c_str(), a.mod.c_str());
            continue;
        }
        if (ext == "img") {
            imgs.push_back(a);
            imgsDeMods.insert(a.nombre);
            continue;
        }
        if (ResaModloaderFusionable(a.nombre)) {
            fusiones[a.nombre].push_back(a.ruta);
            info.datos++;
            continue;
        }
        bool usado = false;
        if (VaEnImg(a.nombre)) {
            if (a.nombre.size() >= NOMBRE_IMG) {
                fprintf(stderr, "modloader: %s: nombre de mas de %d letras, no cabe en un .img\n", a.ruta.c_str(),
                        (int)NOMBRE_IMG - 1);
            } else if (enImg.insert(a.nombre).second) {
                EntradaImg en;
                en.nombre = a.ruta.substr(a.ruta.find_last_of('/') + 1);
                en.origen = a.ruta;
                en.desde = 0;
                stat(a.ruta.c_str(), &st);
                en.largo = (uint64_t)st.st_size;
                en.mod = a.mod;
                entradas.push_back(en);
                usado = true;
            }
        }
        if (EsSuelto(a.nombre) && !sueltos.count(a.nombre)) {
            sueltos[a.nombre] = a.ruta;
            usado = true;
        }
        if (usado) {
            if (VaEnImg(a.nombre))
                info.modelos++;
            else
                info.datos++;
        }
    }
    // las entradas de los .img de los mods, despues de los archivos sueltos (estos ganan)
    for (size_t i = 0; i < imgs.size(); i++) {
        std::vector<EntradaImg> desdeImg;
        LeerImg(imgs[i], &desdeImg);
        for (size_t k = 0; k < desdeImg.size(); k++) {
            if (enImg.insert(Minusculas(desdeImg[k].nombre)).second) {
                entradas.push_back(desdeImg[k]);
                infoMods[desdeImg[k].mod].modelos++;
            }
        }
    }

    std::string resa = carpeta + "/.resa";
    // la ropa de CJ: las entradas que player.img tiene van a un player.img propio, con las del juego
    static const char *const player[] = {"models", "player.img"};
    std::string playerImg = BuscarRuta(resa_carpeta_datos(), player, 2);
    if (!playerImg.empty() && !entradas.empty()) {
        Archivo original;
        original.ruta = playerImg;
        original.mod = "";
        std::vector<EntradaImg> delJuego;
        LeerImg(original, &delJuego);
        std::map<std::string, size_t> deMods;
        for (size_t i = 0; i < entradas.size(); i++)
            deMods[Minusculas(entradas[i].nombre)] = i;
        int cambiadas = 0;
        for (size_t i = 0; i < delJuego.size(); i++) {
            std::map<std::string, size_t>::iterator m = deMods.find(Minusculas(delJuego[i].nombre));
            if (m == deMods.end())
                continue;
            std::string nombre = delJuego[i].nombre;
            delJuego[i] = entradas[m->second];
            delJuego[i].nombre = nombre;
            cambiadas++;
        }
        if (cambiadas > 0) {
            if (ImgPropio(resa, "player.img", delJuego)) {
                sueltos["player.img"] = resa + "/player.img";
                fprintf(stderr, "modloader: %d entradas de la ropa de CJ (player.img)\n", cambiadas);
            } else {
                fprintf(stderr, "modloader: no se pudo escribir modloader/.resa/player.img\n");
            }
        }
    }

    // el .img propio, rehecho solo si cambio algo
    if (!entradas.empty()) {
        if (ImgPropio(resa, "modloader.img", entradas))
            imagen = "modloader\\.resa\\modloader.img";
        else
            fprintf(stderr, "modloader: no se pudo escribir modloader/.resa/modloader.img\n");
    }

    std::string texto;
    for (std::map<std::string, InfoMod>::iterator m = infoMods.begin(); m != infoMods.end(); ++m) {
        char linea[600];
        snprintf(linea, sizeof(linea), "%s\t%d\t%d\t%d\n", m->first.c_str(), m->second.modelos, m->second.datos,
                 m->second.scripts);
        texto += linea;
    }
    EscribirTexto(logs, texto);
    fprintf(stderr, "modloader: %d mods, %d entradas de .img, %d archivos sueltos, %d archivos de datos para fusionar, "
            "%d scripts\n", (int)infoMods.size(), (int)entradas.size(), (int)sueltos.size(), (int)fusiones.size(),
            (int)scripts.size());
}

void Asegurar()
{
    pthread_once(&preparado, Preparar);
}

}  // namespace

// gtasa_fopen (platform/win32.cpp), para leer: el archivo del mod que sustituye a ese, o NULL
extern "C" const char *resa_modloader_sustituto(const char *ruta)
{
    Asegurar();
    if ((sueltos.empty() && fusiones.empty()) || !ruta)
        return NULL;
    // ni los propios archivos de modloader ni los de la carpeta de usuario (partidas, ajustes)
    if (strstr(ruta, "/modloader/") || strncasecmp(ruta, "modloader/", 10) == 0 || strstr(ruta, "/Usuario/"))
        return NULL;
    const char *barra = strrchr(ruta, '/');
    const char *barraW = strrchr(ruta, '\\');
    if (barraW > barra)
        barra = barraW;
    std::string nombre = Minusculas(barra ? barra + 1 : ruta);
    std::map<std::string, std::vector<std::string> >::iterator f = fusiones.find(nombre);
    if (f != fusiones.end()) {
        // el original con las lineas de los mods, hecho la primera vez que el juego lo abre
        pthread_mutex_lock(&candado);
        std::map<std::string, std::string>::iterator hecho = fusionados.find(nombre);
        if (hecho == fusionados.end()) {
            std::string dir = Carpeta() + "/.resa/datos";
            mkdir((Carpeta() + "/.resa").c_str(), 0775);
            mkdir(dir.c_str(), 0775);
            std::string resumen;
            std::string destino = dir + "/" + nombre;
            bool ok = ResaModloaderFusionar(nombre, ruta, f->second, imgsDeMods, destino, &resumen);
            fprintf(stderr, "modloader: %s fusionado con los mods: %s\n", nombre.c_str(),
                    ok ? resumen.c_str() : "no se pudo escribir");
            hecho = fusionados.insert(std::make_pair(nombre, ok ? destino : std::string())).first;
        }
        const char *resultado = hecho->second.empty() ? NULL : hecho->second.c_str();
        pthread_mutex_unlock(&candado);
        return resultado;
    }
    std::map<std::string, std::string>::iterator s = sueltos.find(nombre);
    if (s == sueltos.end())
        return NULL;
    static int dichos;
    if (dichos++ < 200)
        fprintf(stderr, "modloader: %s -> %s\n", ruta, s->second.c_str());
    return s->second.c_str();
}

// CStreaming::InitImageList: el .img de los mods, para registrarlo antes que gta3.img; NULL si no hay
extern "C" const char *resa_modloader_imagen()
{
    Asegurar();
    return imagen.empty() ? NULL : imagen.c_str();
}

// cleo.cpp: los scripts CLEO de los mods
void ResaModloaderScripts(std::vector<std::string> *salida)
{
    Asegurar();
    salida->insert(salida->end(), scripts.begin(), scripts.end());
}

// cleo.cpp: los .fxt de los mods
void ResaModloaderFxt(std::vector<std::string> *salida)
{
    Asegurar();
    salida->insert(salida->end(), textosFxt.begin(), textosFxt.end());
}

// graficos.cpp: los resa_graficos.ini de los mods de graficos
void ResaModloaderGraficos(std::vector<std::string> *salida)
{
    Asegurar();
    salida->insert(salida->end(), inisGraficos.begin(), inisGraficos.end());
}

// cleo.cpp: los plugins de Windows de los mods, para la lista de mods
void ResaModloaderPlugins(std::vector<std::string> *salida)
{
    Asegurar();
    salida->insert(salida->end(), plugins.begin(), plugins.end());
}
