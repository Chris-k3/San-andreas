<p align="center"><img src="docs/icono.png" width="180" alt="Icono de reSA Android Evolved"></p>

# reSA — Android Evolved

Adaptación nativa en desarrollo de **Grand Theft Auto: San Andreas** (PC, 2005) a Android ARM64, basada en el trabajo de reconstrucción de la comunidad ([ReSA](https://github.com/pedrokilo/ReSA) y [GTA Reversed](https://github.com/gta-reversed/gta-reversed)). Sigue la línea de [re3 Android Evolved](https://github.com/codepdbh/re3-android-port-evolved) y [reVC Android Evolved](https://github.com/codepdbh/revc-android-port-evolved).

> [!IMPORTANT]
> Proyecto no oficial, sin relación con Rockstar Games ni Take-Two Interactive. **No incluye ningún archivo del juego.** Para usarlo hace falta una copia legítima de GTA San Andreas para PC; los datos se importan desde la copia del propio usuario.

## Estado

| Nivel | Estado |
| --- | --- |
| Auditoría de controles y assets táctiles | ✅ Hecho: 126 SVG, 378 PNG, 131 acciones semánticas y 29 perfiles contextuales |
| Laboratorio táctil Android (Touch Lab) | ✅ APK ARM64 de pruebas, con editor de controles |
| Auditoría del ejecutable y comparación de motores | ✅ Base actual: [sa_modern](https://github.com/gtasa-pc-matching/sa_modern) (GPL-3.0), antes ReSA ([docs](docs/ENGINE_COMPARISON.md)) |
| Ejecución independiente en Windows x86 (referencia) | ✅ Partida nueva, cinemática de introducción y CJ en Ganton, sin el exe original ([docs](docs/STANDALONE_STATUS.md)) |
| Motor compilando para ARM64 | ✅ sa_modern con SDL2 y GLES2 ([docs](docs/ARM64_PORT.md)) |
| APK con el juego | 🚧 Arranca y se juega en un Redmi Note 8: menús, partida nueva, cinemáticas, a pie y en bici |
| Controles táctiles en el juego | 🚧 Mando virtual por contexto (a pie, combate, coche, moto, bici, barco, helicóptero, avión, tanque, camión de bomberos, tren, minijuego de lowrider), editor de posiciones, temas e importación de diseños propios. En el aire: subir y bajar o potencia, girar, tren de aterrizaje y las armas de los vehículos que las llevan; el cañón del tanque y el agua de los bomberos apuntan con la cámara. En los coches con suspensión hidráulica, flechas para moverla. El mapa de la pausa se arrastra, se amplía con dos dedos y se marca con un toque |
| Mando físico (Bluetooth o USB) | 🚧 Juega a la vez que la pantalla: Start abre y cierra la pausa, B vuelve atrás en los menús, el stick derecho mueve la cámara y los botones táctiles se ocultan mientras se usa el mando (opción **Ocultar con mando**) |
| HUD para móvil | 🚧 Radar arriba a la izquierda, HUD 1,3× y ayudas centradas; el bloque de reloj, arma, dinero y vida se puede acercar al borde derecho (**HUD →** en el editor) |
| Scripts CLEO | 🚧 `.cs` de `<datos>/cleo`: textos, formato, hilos, `cleo_call`, archivos, `.ini`, audio (mp3, ogg, wav, también en 3D), GXT y FXT propios, IntOperations, FileSystemOperations, buena parte de CLEO+ (listas, variables extendidas, ruido Perlin, easing, armas, modelos, tareas, coches, modelos especiales, objetos de render, pools, tiempo) y teclas de PC con los botones extra del editor (sin acceso a la memoria del exe de PC) |
| Mods | 🚧 Carpeta `<datos>/modloader` con la organización del ModLoader de PC: modelos, texturas, `.img`, archivos de datos fusionados, ropa de CJ, sonidos, `main.scm` y scripts `.cs`; lista de mods cargados en el botón **Mods** del editor de controles ([ver abajo](#mods)) |
| Límites ampliados | 🚧 Un limit adjuster integrado en el motor: más edificios, objetos, modelos y vehículos, y coches nuevos con su propio ID (por encima de 611) y su propio handling ([ver abajo](#límites)) |
| Actualizaciones | 🚧 Al abrir el juego avisa si hay una versión nueva en Releases (como mucho una vez por hora; se puede omitir una versión) |
| Calidad e informes | 🚧 Resolución de render (100–50 %) y límite de 30 o 60 FPS en el editor; tras un fallo, informe en GitHub Issues ya rellenado con el registro |

Es una versión **en pruebas**; el APK de prueba está en [Releases](https://github.com/codepdbh/resa-android-evolved/releases). El detalle de cada hito, con sus límites, está en [docs/DEVELOPMENT_STATUS.md](docs/DEVELOPMENT_STATUS.md).

## Mods

Solo funcionan los mods de **archivos** y los **scripts CLEO**. Los plugins de Windows (`.asi`, `.dll`, `.cleo`) **no funcionan**: son código para procesadores de PC que modifica la memoria del `gta_sa.exe` original, y en Android ni ese procesador ni ese ejecutable existen. Algunos ejemplos que no funcionan: HelmetMod, SilentPatch, SkyGfx y Widescreen Fix.

| Tipo | Dónde | Qué funciona |
| --- | --- | --- |
| Scripts CLEO | `<datos>/cleo/` | `.cs` y los `.cs`/`.csa` de los mods de ModLoader, con las órdenes de CLEO 4, IniFiles, AudioStreams y la parte común de CLEO+ y newOpcodes. Un script con una orden que falta se detiene y el botón **Mods** dice cuál |
| Modelos y texturas | `<datos>/modloader/<mod>/` | `.dff`, `.txd`, `.col`, `.ifp`, `.rrr` y `.scm` sueltos, y los `.img` de los mods: reemplazan a los del juego |
| Datos que se fusionan | `<datos>/modloader/<mod>/` | `handling.cfg`, `.ide`, `carcols.dat`, `carmods.dat`, `weapon.dat`, `object.dat`, `pedstats.dat`, `melee.dat`, `surfinfo.dat`, `gta.dat`, `default.dat`...: sus líneas se suman a las del original, como en el ModLoader de PC, así que basta un mod que solo trae la línea de su coche |
| Otros datos | `<datos>/modloader/<mod>/` | `.ipl`, `.gxt`, `.zon`, `.grp`, `.fxp`, `.ped`, `hud.txd`, `fonts.txd`...: reemplazan al archivo del juego con el mismo nombre |
| Ropa de CJ | `<datos>/modloader/<mod>/` | las entradas de `player.img` |
| Sonidos y radios | `<datos>/modloader/<mod>/` | un archivo con el nombre de uno de `audio/SFX` o `audio/streams` lo sustituye |
| Script principal | `<datos>/modloader/<mod>/` | `main.scm` (por ejemplo, mods que corrigen misiones). Una partida guardada con otro `main.scm` puede cerrar el juego al cargarla: con estos mods conviene empezar partida nueva |
| Gráficos | `<datos>/modloader/<mod>/` | `resa_graficos.ini` con sombreadores GLSL propios que retocan la imagen (filtro de color o pase final). En [`mods-resa/Graficos PS2`](mods-resa/Graficos%20PS2) hay uno con el aspecto de PS2 y la explicación del formato |

Cada mod va en su propia carpeta dentro de `modloader`, y se puede copiar tal cual la carpeta de un mod de PC. Si un mod trae también un `.asi`, lo demás del mod se carga igual y el `.asi` aparece en la lista como no compatible. Un script CLEO de un mod que busca su `.ini` (u otro archivo) en la carpeta `cleo` lo encuentra también dentro de su propio mod. Si dos mods traen el mismo archivo, gana el de la carpeta que va antes por orden alfabético. Una carpeta que empieza por `_` queda desactivada. Tras añadir o quitar un mod hay que reiniciar el juego. El botón **Mods** de los ajustes del editor de controles lista lo que se cargó, y los scripts que se detuvieron con su motivo.

### Límites

El motor trae ampliados los límites que en PC necesitaban un limit adjuster (los `.asi` de PC como Open Limit Adjuster no hacen falta ni funcionan): edificios 25 000, objetos 1 000, modelos atómicos 20 000, modelos de colisión 20 000, efectos 2D 1 000, modelos de vehículo 500, y más memoria de streaming. Un mod puede añadir **coches nuevos** con un ID propio en su `vehicles.ide` (no solo reemplazar uno del juego): el coche usa su línea de `handling.cfg`, y el sonido y lo que no traiga lo toma de un vehículo del juego de su mismo tipo.

## Capturas

| | |
| --- | --- |
| ![Menú principal](docs/screenshots/menu.jpg) | ![Cinemática con botón para saltarla](docs/screenshots/cinematica.jpg) |
| ![A pie, con el HUD y los controles táctiles](docs/screenshots/a_pie.jpg) | ![En bici, con un script CLEO de prueba en pantalla](docs/screenshots/bici_cleo.jpg) |

## Contenido del repositorio

- `assets/`: controles táctiles propios (SVG editables, PNG, atlas, temas, layouts y previews) y la tipografía Inter ([OFL](assets/fonts/OFL.txt)).
- `android_sa/` y `native/sa/`: el APK del juego (actividad SDL2, mando táctil, estado del juego para los controles y CLEO).
- `patches/sa_modern/`: los cambios de este port sobre sa_modern (GPL-3.0).
- `native/input/`: sistema de entrada táctil en C++20 (punteros independientes, ejes, cámara, repetición y cancelación).
- `android/`: Touch Lab, el laboratorio Android para probar los perfiles táctiles.
- `tools/` y `scripts/`: generación y validación de assets, compilación Android, auditoría del ejecutable, inventario de direcciones fijas, censo de errores ARM64 y lanzador de pruebas de escritorio sin foco.
- `docs/`: auditorías, decisiones técnicas y resultados.

El motor es sa_modern (GPL-3.0): no se copia aquí, se descarga aparte en `upstream/sa_modern` y se le aplican los parches de `patches/sa_modern/`. El trabajo anterior sobre ReSA no se publica: ReSA y GTA Reversed no tienen licencia explícita. Véase [docs/ENGINE_COMPARISON.md](docs/ENGINE_COMPARISON.md#6-licencias-y-redistribución).

## Compilar el laboratorio táctil

Requisitos: PowerShell, Python 3 y Android SDK (Platform 36, Build Tools 36.0.0, NDK 29.0.14206865), con JDK 21 o posterior.

```powershell
.\scripts\generate_assets.ps1
.\scripts\validate_assets.ps1
python .\tools\audit_controls.py
python .\tools\test_profile_documents.py
.\scripts\build_android.ps1
.\scripts\test_android.ps1   # instala y prueba en un dispositivo ARM64 autorizado por ADB
```

El motor de entrada también se compila y se prueba en escritorio:

```sh
cmake -S . -B .build/desktop -DCMAKE_BUILD_TYPE=Debug
cmake --build .build/desktop --config Debug
ctest --test-dir .build/desktop -C Debug --output-on-failure
```

## Créditos

- [ReSA](https://github.com/pedrokilo/ReSA) (Pedro De Jesús Limón) y [GTA Reversed](https://github.com/gta-reversed/gta-reversed), con sus colaboradores y el proyecto [plugin-sdk](https://github.com/DK22Pac/plugin-sdk).
- [re3](https://github.com/GTAmodding/re3), [librw](https://github.com/aap/librw) y [openSA](https://github.com/LakoMoor/openSA), como referencias.
- [SilentPatch](https://github.com/CookiePLMonster/SilentPatch) (MIT), integrado en ReSA.
- Tipografía [Inter](https://rsms.me/inter/) (SIL Open Font License).
- [minimp3](https://github.com/lieff/minimp3) (CC0), para el audio de los scripts CLEO.
- [pl_mpeg](https://github.com/phoboslab/pl_mpeg) (MIT), para los vídeos de la intro.

Grand Theft Auto y San Andreas son marcas de Take-Two Interactive Software. Este proyecto no está respaldado ni aprobado por ellos.
