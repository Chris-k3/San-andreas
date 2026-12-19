# reSA Android Evolved: el motor sobre sa_modern (GPL-3.0, upstream/sa_modern) para Android ARM64.
#
# Envuelve port/linux/CMakeLists.txt de sa_modern sin modificarlo: ese CMake solo busca sus dependencias con pkg-config
# cuando lo hay, asi que aqui no hay pkg-config y se le dan ya resueltas, con los mismos nombres de destino
# (PkgConfig::SDL2, ::GLESV2, ::OPENAL, ::VORBISFILE) y sus variables *_FOUND, compiladas para Android:
#   - SDL2 (upstream/SDL2, rama SDL2) como libSDL2.so: ventana, EGL/GL ES, entrada y el ciclo de vida de Android;
#   - OpenAL Soft (upstream/openal-soft) estatica, con su salida AAudio/OpenSL;
#   - ogg y vorbis de las fuentes que Conan ya tiene en cache;
#   - GLESv2 del NDK.
# El ejecutable gta_sa de sa_modern se enlaza aqui como biblioteca compartida (libmain.so), la que carga SDLActivity.
#   python -I tools/sa_android.py
cmake_minimum_required(VERSION 3.22)
project(resa_sa_android C CXX)

get_filename_component(RAIZ ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
set(SA_MODERN "${RAIZ}/upstream/sa_modern" CACHE PATH "Fuentes de sa_modern")
set(SDL2_SRC "${RAIZ}/upstream/SDL2" CACHE PATH "Fuentes de SDL2 (rama SDL2)")
set(OPENAL_SRC "${RAIZ}/upstream/openal-soft" CACHE PATH "Fuentes de OpenAL Soft")
set(RESA_CONAN "$ENV{USERPROFILE}/.conan2/p" CACHE PATH "Cache de paquetes de Conan 2 (ogg, vorbis)")

if(NOT ANDROID OR NOT ANDROID_ABI MATCHES "^(arm64-v8a|armeabi-v7a)$")
  message(FATAL_ERROR "Este CMake es solo para Android arm64-v8a o armeabi-v7a (experimental), con el toolchain del NDK")
endif()

# Todo lo que acaba en libmain.so es codigo independiente de posicion
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# --- SDL2 ---------------------------------------------------------------------------------------------------------------
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDL2_SRC} sdl2 EXCLUDE_FROM_ALL)
add_library(PkgConfig::SDL2 INTERFACE IMPORTED)
target_link_libraries(PkgConfig::SDL2 INTERFACE SDL2::SDL2)
set(SDL2_FOUND ON)

# --- GL ES 2 (NDK) ------------------------------------------------------------------------------------------------------
add_library(PkgConfig::GLESV2 INTERFACE IMPORTED)
target_link_libraries(PkgConfig::GLESV2 INTERFACE GLESv2 EGL)
set(GLESV2_FOUND ON)

# --- OpenAL Soft --------------------------------------------------------------------------------------------------------
set(LIBTYPE STATIC)
set(ALSOFT_UTILS OFF CACHE BOOL "" FORCE)
set(ALSOFT_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ALSOFT_TESTS OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_CONFIG OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_HRTF_DATA OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_AMBDEC_PRESETS OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_UTILS OFF CACHE BOOL "" FORCE)
set(ALSOFT_NO_CONFIG_UTIL ON CACHE BOOL "" FORCE)
add_subdirectory(${OPENAL_SRC} openal EXCLUDE_FROM_ALL)
add_library(PkgConfig::OPENAL INTERFACE IMPORTED)
target_link_libraries(PkgConfig::OPENAL INTERFACE OpenAL::OpenAL)
target_compile_definitions(PkgConfig::OPENAL INTERFACE AL_LIBTYPE_STATIC)
set(OPENAL_FOUND ON)

# --- ogg y vorbis (fuentes de la cache de Conan) ------------------------------------------------------------------------
# sin Conan (Linux, GitHub Actions): -DRESA_OGG_DIR, -DRESA_VORBIS_DIR y -DRESA_OGG_INC con las fuentes de xiph
if(RESA_OGG_DIR)
  set(OGG_DIR "${RESA_OGG_DIR}")
  set(VORBIS_DIR "${RESA_VORBIS_DIR}")
  set(OGG_INC "${RESA_OGG_INC}")
else()
  file(GLOB OGG_DIR LIST_DIRECTORIES true "${RESA_CONAN}/ogg*/s/src")
  file(GLOB VORBIS_DIR LIST_DIRECTORIES true "${RESA_CONAN}/vorbi*/s/src")
  file(GLOB OGG_INC LIST_DIRECTORIES true "${RESA_CONAN}/b/ogg*/p/include")
endif()
foreach(v OGG_DIR VORBIS_DIR OGG_INC)
  list(LENGTH ${v} n)
  if(NOT n EQUAL 1)
    message(FATAL_ERROR "No se encuentra ${v} en ${RESA_CONAN}: '${${v}}'")
  endif()
endforeach()
add_library(ogg_sa STATIC "${OGG_DIR}/src/bitwise.c" "${OGG_DIR}/src/framing.c")
target_include_directories(ogg_sa PUBLIC "${OGG_INC}")
file(GLOB VORBIS_FUENTES "${VORBIS_DIR}/lib/*.c")
list(FILTER VORBIS_FUENTES EXCLUDE REGEX "/(barkmel|psytune|tone|vorbisenc)\\.c$")
add_library(vorbis_sa STATIC ${VORBIS_FUENTES})
target_include_directories(vorbis_sa PUBLIC "${VORBIS_DIR}/include" PRIVATE "${VORBIS_DIR}/lib")
target_link_libraries(vorbis_sa PUBLIC ogg_sa)
target_compile_options(ogg_sa PRIVATE -w)
target_compile_options(vorbis_sa PRIVATE -w)
add_library(PkgConfig::VORBISFILE INTERFACE IMPORTED)
target_link_libraries(PkgConfig::VORBISFILE INTERFACE vorbis_sa ogg_sa)
set(VORBISFILE_FOUND ON)

# pthread va dentro de la libc de Android (no hay libpthread): un destino vacio con ese nombre evita -lpthread
add_library(pthread INTERFACE)

# --- sa_modern ----------------------------------------------------------------------------------------------------------
if(ANDROID_ABI STREQUAL "armeabi-v7a")
  set(GTASA_PORT_ARCH "armv7" CACHE STRING "" FORCE)
else()
  set(GTASA_PORT_ARCH "aarch64" CACHE STRING "" FORCE)
endif()
set(GTASA_PORT_VULKAN "off" CACHE STRING "" FORCE)
set(GTASA_PORT_MOVIES "null" CACHE STRING "" FORCE)
# los videos de inicio (Logo.mpg, GTAtitles.mpg) con pl_mpeg, sin FFmpeg
set(GTASA_PORT_MOVIE_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/android/videos.cpp)
set(GTASA_PORT_USERTRACKS "null" CACHE STRING "" FORCE)
# FindPkgConfig propio (cmake/): que pkg_check_modules no anule las dependencias ya resueltas arriba
list(PREPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
add_subdirectory(${SA_MODERN}/port/linux sa EXCLUDE_FROM_ALL)

set_property(SOURCE ${GTASA_PORT_MOVIE_SOURCE} DIRECTORY ${SA_MODERN}/port/linux APPEND PROPERTY INCLUDE_DIRECTORIES
             ${SA_MODERN}/port/linux)

# Pegamento de Android: SDL_main llama a la main() del port (compilada como gtasa_main), y las cabeceras que Bionic no
# tiene en la API 26 (execinfo.h) van delante de las del sistema
target_include_directories(gtasa_port_flags SYSTEM BEFORE INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/android/include)
target_compile_options(gtasa_port_flags INTERFACE "SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/android/include/resa_android_compat.h")
set_property(SOURCE ${SA_MODERN}/port/linux/platform/osw_linux.cpp DIRECTORY ${SA_MODERN}/port/linux APPEND PROPERTY
             COMPILE_DEFINITIONS main=gtasa_main)
target_sources(gta_sa PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/android/sdl_main.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/mando_tactil.cpp ${CMAKE_CURRENT_SOURCE_DIR}/android/estado_juego.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo.cpp ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo_audio.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo_plus.cpp ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo_plus_mas.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/modloader.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/modloader_fusion.cpp ${CMAKE_CURRENT_SOURCE_DIR}/android/graficos.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/graficos_gl.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/rendimiento.cpp)
# el estado del juego para el mando tactil se lee con las cabeceras del juego
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/android/estado_juego.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo.cpp ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo_audio.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo_plus.cpp ${CMAKE_CURRENT_SOURCE_DIR}/android/cleo_plus_mas.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/android/graficos.cpp TARGET_DIRECTORY gta_sa PROPERTIES INCLUDE_DIRECTORIES
                            ${SA_MODERN}/src/Game)

# El ejecutable gta_sa como libmain.so: SDLActivity la carga y llama a SDL_main (la main() del juego con SDL_main.h)
set_target_properties(gta_sa PROPERTIES OUTPUT_NAME main PREFIX lib SUFFIX .so)
target_link_options(gta_sa PRIVATE -shared -Wl,--no-undefined)
target_link_libraries(gta_sa PRIVATE android log dl)
add_custom_target(resa_sa ALL DEPENDS gta_sa SDL2)
