// reSA Android Evolved: la fusion de archivos de datos del modloader (modloader.cpp), como hace el ModLoader de PC con
// los suyos: un mod que trae un handling.cfg, un .ide, carcols.dat... con solo sus lineas no sustituye al archivo entero
// del juego (que dejaria al juego sin el resto), sino que sus lineas se mezclan con las del original, linea a linea por
// su clave (el vehiculo, el id del modelo, el arma...): la del mod sustituye a la del juego con la misma clave, y las
// nuevas se anaden en su seccion. Un mod que trae el archivo completo da el mismo resultado que sustituirlo.
//
// Claves:
//   handling.cfg         el nombre del vehiculo (las lineas de moto "!", avion "$", barco "%" y animacion "^" aparte)
//   *.ide                la seccion y el id (o el nombre, en txdp)
//   carcols.dat          col: la posicion en la tabla; car/car3/car4: el vehiculo
//   carmods.dat          link: la pareja; mods/wheel: el vehiculo o el id
//   weapon.dat           el arma (y el nivel de habilidad en las lineas "$")
//   object.dat, pedstats.dat, melee.dat, surfinfo.dat...: la primera palabra
//   gta.dat, default.dat la linea entera (se anaden las nuevas detras de las de su tipo: IDE con IDE, IPL con IPL...)
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#undef fopen

namespace {

enum Tipo
{
    NINGUNO,
    HANDLING,
    SECCIONES,  // .ide, carcols.dat, carmods.dat
    ARMAS,
    PRIMERA,
    LISTA_DAT,
};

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

Tipo TipoDe(const std::string &nombre)
{
    if (nombre == "handling.cfg")
        return HANDLING;
    if (Extension(nombre) == "ide" || nombre == "carcols.dat" || nombre == "carmods.dat")
        return SECCIONES;
    if (nombre == "weapon.dat")
        return ARMAS;
    if (nombre == "object.dat" || nombre == "pedstats.dat" || nombre == "melee.dat" || nombre == "surfinfo.dat" ||
        nombre == "ar_stats.dat" || nombre == "statdisp.dat")
        return PRIMERA;
    if (nombre == "gta.dat" || nombre == "default.dat")
        return LISTA_DAT;
    return NINGUNO;
}

std::vector<std::string> Palabras(const std::string &linea)
{
    std::vector<std::string> p;
    std::string actual;
    for (size_t i = 0; i <= linea.size(); i++) {
        char c = i < linea.size() ? linea[i] : ' ';
        if (c == ' ' || c == '\t' || c == ',' || c == '\r' || c == '\n') {
            if (!actual.empty())
                p.push_back(actual);
            actual.clear();
        } else {
            actual += c;
        }
    }
    return p;
}

std::string Recortar(const std::string &t)
{
    size_t a = t.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return "";
    size_t b = t.find_last_not_of(" \t\r\n");
    return t.substr(a, b - a + 1);
}

struct Linea
{
    std::string texto;
    std::string seccion;  // SECCIONES: en la que esta ("" fuera de ellas)
    std::string clave;    // "" si no es una linea de datos
    bool fin;             // el cierre: "end" de una seccion, ";the end", ENDWEAPONDATA, "*"
};

bool EsTerminador(const std::string &recortada)
{
    std::string l = Minusculas(recortada);
    return l == ";the end" || l.compare(0, 13, "endweapondata") == 0 || (!l.empty() && l[0] == '*');
}

bool EsComentario(const std::string &recortada)
{
    return recortada.empty() || recortada[0] == '#' || recortada[0] == ';' || recortada.compare(0, 2, "//") == 0;
}

std::string NombreDeRuta(std::string ruta)
{
    for (size_t i = 0; i < ruta.size(); i++)
        if (ruta[i] == '/')
            ruta[i] = '\\';
    size_t p = ruta.find_last_of('\\');
    return Minusculas(p == std::string::npos ? ruta : ruta.substr(p + 1));
}

// las lineas de un archivo, con su seccion y su clave
std::vector<Linea> Leer(const std::string &ruta, Tipo tipo, bool *existe)
{
    std::vector<Linea> lineas;
    FILE *f = fopen(ruta.c_str(), "rb");
    *existe = f != NULL;
    if (!f)
        return lineas;
    std::string todo;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        todo.append(buf, n);
    fclose(f);

    std::string seccion;
    int posicion = 0;  // carcols.dat, col: la posicion en la tabla
    size_t desde = 0;
    while (desde < todo.size()) {
        size_t hasta = todo.find('\n', desde);
        if (hasta == std::string::npos)
            hasta = todo.size();
        Linea l;
        l.texto = todo.substr(desde, hasta - desde);
        if (!l.texto.empty() && l.texto[l.texto.size() - 1] == '\r')
            l.texto.erase(l.texto.size() - 1);
        desde = hasta + 1;
        l.fin = false;
        std::string r = Recortar(l.texto);
        std::vector<std::string> p = Palabras(r);
        if (tipo == SECCIONES) {
            std::string primera = p.empty() ? "" : Minusculas(p[0]);
            if (seccion.empty() && p.size() == 1 && !EsComentario(r) && isalpha((unsigned char)primera[0]) &&
                primera.size() <= 6) {
                seccion = primera;
                posicion = 0;
                l.seccion = seccion;
                lineas.push_back(l);
                continue;
            }
            l.seccion = seccion;
            if (!seccion.empty() && primera == "end") {
                l.fin = true;
                seccion.clear();
                lineas.push_back(l);
                continue;
            }
            if (!seccion.empty() && !EsComentario(r) && !p.empty()) {
                if (seccion == "col")
                    l.clave = "col:" + std::to_string(posicion++);
                else if (seccion == "link" && p.size() >= 2)
                    l.clave = "link:" + primera + "," + Minusculas(p[1]);
                else
                    l.clave = seccion + ":" + primera;
            }
            lineas.push_back(l);
            continue;
        }
        if (EsTerminador(r)) {
            l.fin = true;
            lineas.push_back(l);
            continue;
        }
        if (EsComentario(r) || p.empty()) {
            lineas.push_back(l);
            continue;
        }
        switch (tipo) {
        case HANDLING:
            if (p[0].size() == 1 && strchr("!$%^", p[0][0]) && p.size() >= 2)
                l.clave = p[0] + Minusculas(p[1]);
            else
                l.clave = Minusculas(p[0]);
            break;
        case ARMAS:
            if (p.size() >= 2) {
                l.clave = p[0] + Minusculas(p[1]);
                // los niveles de habilidad de un arma de fuego: una linea "$" cada uno
                if (p[0] == "$" && p.size() > 14)
                    l.clave += "#" + p[14];
            }
            break;
        case PRIMERA:
            l.clave = Minusculas(p[0]);
            break;
        case LISTA_DAT: {
            std::string clave;
            for (size_t i = 0; i < p.size(); i++) {
                std::string palabra = p[i];
                for (size_t k = 0; k < palabra.size(); k++)
                    palabra[k] = palabra[k] == '/' ? '\\' : (char)toupper((unsigned char)palabra[k]);
                clave += (i ? " " : "") + palabra;
            }
            l.clave = clave;
            break;
        }
        default:
            break;
        }
        lineas.push_back(l);
    }
    return lineas;
}

std::string Primera(const Linea &l)
{
    std::vector<std::string> p = Palabras(l.texto);
    return p.empty() ? "" : Minusculas(p[0]);
}

// donde va una linea nueva
size_t Hueco(const std::vector<Linea> &base, const Linea &nueva, Tipo tipo)
{
    if (tipo == SECCIONES) {
        // antes del "end" del ultimo bloque de su seccion
        for (size_t i = base.size(); i-- > 0;)
            if (base[i].fin && base[i].seccion == nueva.seccion)
                return i;
        return base.size();
    }
    if (tipo == LISTA_DAT) {
        // detras de la ultima de su tipo (IDE, IPL, IMG, COLFILE...)
        std::string clase = Primera(nueva);
        for (size_t i = base.size(); i-- > 0;)
            if (!base[i].clave.empty() && Primera(base[i]) == clase)
                return i + 1;
    }
    // antes del cierre del archivo
    for (size_t i = 0; i < base.size(); i++)
        if (base[i].fin)
            return i;
    return base.size();
}

}  // namespace

// true si el archivo (nombre en minusculas) se fusiona en lugar de sustituirse
bool ResaModloaderFusionable(const std::string &nombre)
{
    return TipoDe(nombre) != NINGUNO;
}

// Escribe en destino el original con las lineas de los mods (mods: el que gana primero). imgsDeMods: los .img de los
// mods (sus entradas ya van en el .img del modloader), que no se anaden a gta.dat. false si no se pudo
bool ResaModloaderFusionar(const std::string &nombre, const std::string &original, const std::vector<std::string> &mods,
                           const std::set<std::string> &imgsDeMods, const std::string &destino, std::string *resumen)
{
    Tipo tipo = TipoDe(nombre);
    bool existe;
    std::vector<Linea> base = Leer(original, tipo, &existe);
    int cambiadas = 0, nuevas = 0;
    // del que menos manda al que mas: el ultimo en escribir una clave gana
    for (size_t m = mods.size(); m-- > 0;) {
        bool hay;
        std::vector<Linea> delMod = Leer(mods[m], tipo, &hay);
        std::vector<Linea> seccionesNuevas;
        for (size_t i = 0; i < delMod.size(); i++) {
            const Linea &l = delMod[i];
            if (l.clave.empty())
                continue;
            if (tipo == LISTA_DAT) {
                std::vector<std::string> p = Palabras(l.texto);
                if (p.size() >= 2 && Minusculas(p[0]) == "img" && imgsDeMods.count(NombreDeRuta(p[1])))
                    continue;
            }
            bool puesta = false;
            for (size_t k = 0; k < base.size(); k++) {
                if (base[k].clave == l.clave) {
                    if (base[k].texto != l.texto)
                        cambiadas++;
                    base[k].texto = l.texto;
                    puesta = true;
                    break;
                }
            }
            if (puesta)
                continue;
            nuevas++;
            bool haySeccion = false;
            if (tipo == SECCIONES)
                for (size_t k = 0; k < base.size() && !haySeccion; k++)
                    haySeccion = base[k].fin && base[k].seccion == l.seccion;
            if (tipo == SECCIONES && !haySeccion) {
                // una seccion que el original no tiene: al final, con su cabecera y su cierre
                Linea cabecera = {l.seccion, l.seccion, "", false};
                Linea cierre = {"end", l.seccion, "", true};
                base.push_back(cabecera);
                base.push_back(cierre);
            }
            base.insert(base.begin() + (long)Hueco(base, l, tipo), l);
        }
    }
    FILE *f = fopen((destino + ".tmp").c_str(), "wb");
    if (!f)
        return false;
    for (size_t i = 0; i < base.size(); i++) {
        fputs(base[i].texto.c_str(), f);
        fputs("\r\n", f);
    }
    bool ok = ferror(f) == 0;
    ok = fclose(f) == 0 && ok;
    ok = ok && rename((destino + ".tmp").c_str(), destino.c_str()) == 0;
    if (resumen) {
        char t[200];
        snprintf(t, sizeof(t), "%s%d lineas cambiadas y %d nuevas de %d mods", existe ? "" : "(nuevo) ", cambiadas,
                 nuevas, (int)mods.size());
        *resumen = t;
    }
    return ok;
}
