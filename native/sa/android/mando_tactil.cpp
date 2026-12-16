// reSA Android Evolved: el mando tactil. La capa de botones (MandoTactil.java) dibuja las disposiciones de
// assets/controls y manda aqui su estado; aqui se vuelca en un mando virtual de SDL (SDL_JoystickAttachVirtualEx, del
// tipo game controller), que el juego toma como un mando mas (window_sdl2.cpp: PortPadEnumerate, sus botones en el
// orden de un mando de PS2 por USB, el que espera InitDefaultControlConfigJoyPad).
#include <SDL.h>
#include <android/log.h>
#include <jni.h>

#include <atomic>
#include <mutex>

extern "C" int resa_contexto_juego();

namespace {
SDL_Joystick* mando = NULL;
// la camara tactil: lo que se deslizo el dedo (en unidades de raton) desde que el juego leyo el raton
std::atomic<int> camaraX(0), camaraY(0);
std::atomic<int> camaraRaton(1);
}

// window_sdl2.cpp (PortWindowGetMouseState), cada vez que el juego lee el raton
extern "C" void resa_camara_tomar(int* dx, int* dy)
{
    *dx = camaraX.exchange(0);
    *dy = camaraY.exchange(0);
}

// los gestos del mapa de la pausa desde que el juego los leyo (estado_juego.cpp, ResaMapaTactil), en fracciones de la
// pantalla: 1 si se movio o se amplio, 2 si se toco
namespace {
std::mutex mapaCerrojo;
int mapaHecho = 0;
float mapaDX = 0, mapaDY = 0, mapaZoom = 1, mapaCX = 0, mapaCY = 0, mapaToqueX = 0, mapaToqueY = 0;
}

extern "C" int resa_mapa_tomar(float* dx, float* dy, float* zoom, float* cx, float* cy, float* toqueX, float* toqueY)
{
    std::lock_guard<std::mutex> cierre(mapaCerrojo);
    int hecho = mapaHecho;
    *dx = mapaDX;
    *dy = mapaDY;
    *zoom = mapaZoom;
    *cx = mapaCX;
    *cy = mapaCY;
    *toqueX = mapaToqueX;
    *toqueY = mapaToqueY;
    mapaHecho = 0;
    mapaDX = mapaDY = 0;
    mapaZoom = 1;
    return hecho;
}

extern "C" JNIEXPORT void JNICALL Java_org_resa_evolved_MandoTactil_nativeMapa(JNIEnv*, jclass, jfloat dx, jfloat dy,
                                                                              jfloat zoom, jfloat cx, jfloat cy)
{
    std::lock_guard<std::mutex> cierre(mapaCerrojo);
    mapaDX += dx;
    mapaDY += dy;
    mapaZoom *= zoom;
    mapaCX = cx;
    mapaCY = cy;
    mapaHecho |= 1;
}

extern "C" JNIEXPORT void JNICALL Java_org_resa_evolved_MandoTactil_nativeMapaToque(JNIEnv*, jclass, jfloat x, jfloat y)
{
    std::lock_guard<std::mutex> cierre(mapaCerrojo);
    mapaToqueX = x;
    mapaToqueY = y;
    mapaHecho |= 2;
}

// estado_juego.cpp (cada fotograma): camara como raton (giro 1:1, apuntado libre) o como stick derecho (fijar objetivo)
extern "C" int resa_camara_raton()
{
    return camaraRaton.load();
}

extern "C" JNIEXPORT void JNICALL Java_org_resa_evolved_MandoTactil_nativeCamara(JNIEnv*, jclass, jint dx, jint dy,
                                                                                jboolean raton)
{
    camaraX += dx;
    camaraY += dy;
    camaraRaton = raton ? 1 : 0;
}

// Desde SDL_main, antes del juego: el mando existe ya cuando el juego enumera los suyos, asi es el primero
extern "C" void resa_mando_tactil_crear()
{
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
        __android_log_print(ANDROID_LOG_ERROR, "reSA", "mando tactil: SDL_InitSubSystem: %s", SDL_GetError());
        return;
    }
    SDL_VirtualJoystickDesc desc;
    SDL_zero(desc);
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    desc.naxes = SDL_CONTROLLER_AXIS_MAX;
    desc.nbuttons = SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1;
    desc.vendor_id = 0x5245;  // "RE"
    desc.product_id = 0x5341;  // "SA"
    desc.name = "reSA mando tactil";
    int dispositivo = SDL_JoystickAttachVirtualEx(&desc);
    if (dispositivo < 0 || !(mando = SDL_JoystickOpen(dispositivo))) {
        __android_log_print(ANDROID_LOG_ERROR, "reSA", "mando tactil: %s", SDL_GetError());
        mando = NULL;
        return;
    }
    SDL_JoystickSetVirtualAxis(mando, SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
    SDL_JoystickSetVirtualAxis(mando, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, -32768);
    __android_log_print(ANDROID_LOG_INFO, "reSA", "mando tactil: mando virtual %d listo", dispositivo);
}

// ejes: izquierdo x, y, derecho x, y (-1..1) y gatillos izquierdo, derecho (0..1); botones: bit i = SDL_CONTROLLER_BUTTON i
extern "C" JNIEXPORT void JNICALL Java_org_resa_evolved_MandoTactil_nativeEstado(JNIEnv* env, jclass, jfloatArray ejes,
                                                                                jint botones)
{
    if (!mando)
        return;
    float valores[6] = {0, 0, 0, 0, 0, 0};
    env->GetFloatArrayRegion(ejes, 0, 6, valores);
    for (int i = 0; i < 6; i++) {
        float v = valores[i] < -1 ? -1 : valores[i] > 1 ? 1 : valores[i];
        // los gatillos de un mando virtual van de -32768 (suelto) a 32767 (a fondo): SDL los pasa a 0..32767
        if (i >= SDL_CONTROLLER_AXIS_TRIGGERLEFT)
            SDL_JoystickSetVirtualAxis(mando, i, (Sint16)(-32768 + (v < 0 ? 0 : v) * 65535));
        else
            SDL_JoystickSetVirtualAxis(mando, i, (Sint16)(v * 32767));
    }
    for (int i = 0; i <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT; i++)
        SDL_JoystickSetVirtualButton(mando, i, (botones >> i) & 1);
}

extern "C" JNIEXPORT jint JNICALL Java_org_resa_evolved_MandoTactil_nativeContexto(JNIEnv*, jclass)
{
    return mando ? resa_contexto_juego() : 0;
}

extern "C" int resa_idioma_juego();

extern "C" JNIEXPORT jint JNICALL Java_org_resa_evolved_MandoTactil_nativeIdioma(JNIEnv*, jclass)
{
    return mando ? resa_idioma_juego() : -1;
}

extern "C" float resa_fps();
extern "C" int resa_clase_arma();

extern "C" JNIEXPORT jint JNICALL Java_org_resa_evolved_MandoTactil_nativeArma(JNIEnv*, jclass)
{
    return mando ? resa_clase_arma() : 0;
}
extern "C" void resa_cleo_tecla(int vk, int abajo);

// las teclas de PC de los botones extra del jugador, para los CLEO (0AB0)
extern "C" JNIEXPORT void JNICALL Java_org_resa_evolved_MandoTactil_nativeTecla(JNIEnv*, jclass, jint vk, jboolean abajo)
{
    resa_cleo_tecla(vk, abajo ? 1 : 0);
}

extern "C" JNIEXPORT jfloat JNICALL Java_org_resa_evolved_MandoTactil_nativeFps(JNIEnv*, jclass)
{
    return resa_fps();
}

extern "C" unsigned int resa_pad_fisico_ultimo();

// ms desde lo ultimo que hizo un mando fisico (MandoTactil.java esconde los botones mientras se juega con el); -1 si nunca
extern "C" JNIEXPORT jint JNICALL Java_org_resa_evolved_MandoTactil_nativePadHace(JNIEnv*, jclass)
{
    unsigned int ultimo = resa_pad_fisico_ultimo();
    if (!mando || ultimo == 0)
        return -1;
    return (jint)(SDL_GetTicks() - ultimo);
}

extern "C" void resa_hud_derecha(float f);

// el bloque del HUD de arriba a la derecha hacia el borde (hud.cpp), 0..1
extern "C" JNIEXPORT void JNICALL Java_org_resa_evolved_MandoTactil_nativeHud(JNIEnv*, jclass, jfloat derecha)
{
    resa_hud_derecha(derecha);
}
