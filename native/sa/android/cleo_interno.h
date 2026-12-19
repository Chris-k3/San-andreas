// reSA Android Evolved: lo que comparten las partes de CLEO (cleo.cpp, cleo_audio.cpp, cleo_plus.cpp).
// Los parametros de las ordenes se leen y escriben con los ayudantes de cleo.cpp; cada parte atiende sus ordenes y
// devuelve true si la orden era suya.
#pragma once

#include "Control/script.h"

#include <string>

namespace cleo {

const int MAX_TEXTO = 256;

// una linea al log (logcat y <datos>/logs/ultimo.log), como printf
void Log(const char *formato, ...) __attribute__((format(printf, 1, 2)));

bool EsTexto(Int8 tipo);
Int8 Tipo(CRunningScript *s);
Int32 Entero(CRunningScript *s);
float Real(CRunningScript *s);
void Texto(CRunningScript *s, char *destino, int max);
void GuardarEntero(CRunningScript *s, Int32 v);
void GuardarReal(CRunningScript *s, float f);
void GuardarTexto(CRunningScript *s, const char *valor);
void SaltarEnteros(CRunningScript *s, int n);

// una ruta de un script ("cleo\x.ini", con barras de Windows) en la carpeta del juego o la de 0A99
std::string Ruta(const char *nombre);

// las teclas de PC de los botones extra del mando tactil (cuantas veces esta abajo cada codigo virtual)
bool TeclaAbajo(int vk);

// cuantas partidas han arrancado los scripts de la carpeta desde que se abrio el juego (1 en la primera)
int Partidas();

}  // namespace cleo

// las partes: true si la orden era suya (el resultado de ProcessOneCommand en *r)
bool CleoAudio(CRunningScript *s, Int32 orden, Int8 *r);
bool CleoPlus(CRunningScript *s, Int32 orden, Int8 *r);
bool CleoPlusMas(CRunningScript *s, Int32 orden, Int8 *r);

// cada fotograma (tambien en el menu): el audio sigue a su objeto y se pausa con el juego
void CleoAudioFotograma();
// una partida nueva o cargada: fuera los sonidos y los objetos de render de antes
void CleoAudioReiniciar();
void CleoPlusReiniciar();
void CleoPlusMasReiniciar();
// cada fotograma, al procesar los scripts: para "tecla recien pulsada"
void CleoPlusFotograma();
