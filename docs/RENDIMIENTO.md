# Versión de rendimiento: 60 FPS estables (gama media: Helio G99 / Mali-G57)

Rama de rendimiento sobre reSA Android Evolved 0.4.7, pensada para teléfonos como el Redmi Note 13 Pro 4G.

## Qué cambia

| Cambio | Dónde | Para qué |
| --- | --- | --- |
| Límite por defecto de 60 FPS y nuevas opciones 40 y 45 (ciclo 30 → 40 → 45 → 60) | `SaActivity`, `MandoTactil` | 60 por defecto; 45 o 40 si el teléfono no lo sostiene. |
| Resolución de render por defecto al 67 % | `SaActivity`, `MandoTactil` | Menos de la mitad de píxeles para la Mali-G57 MC2 (unos 1600×720 en lugar de 2400×1080). |
| Frecuencia de pantalla según el límite | `SaActivity.elegirFrecuencia` | Pide 60 Hz para 60 FPS (en lugar de 120: cada fotograma dura un refresco y gasta menos batería), 90 Hz para 45 y 120 Hz para 40. Sin modo exacto, la frecuencia más alta. |
| Pistas de rendimiento (ADPF, Android 13+) | `native/sa/android/rendimiento.cpp`, `patches/sa_modern/0002-rendimiento.patch` | El hilo del juego y el de render informan cuánto tarda cada fotograma, y el sistema ajusta frecuencias y núcleos (los A76 del G99). Se desactiva con `RESA_SIN_ADPF`. |
| `android:appCategory="game"` | `AndroidManifest.xml` | Que el sistema (Game Turbo, modo juego) lo trate como juego. |
| APK no depurable, `-O2 -mtune=cortex-a76`, D8 en modo release | `.github/workflows/apk.yml`, `tools/ci_sa_apk.py` | Algo menos de trabajo en ART y en la CPU. |
| Texturas nítidas en el HUD, el radar, las fuentes y los menús | `patches/sa_modern/0003-texturas-nitidas.patch` | Sin DXT (Mali) las texturas con transparencia se descomprimían a RGBA4444: los iconos pequeños, como las letras de las misiones del radar, salían con bandas y bordes dentados. Las de `HUD.TXD`, `FONTS.TXD`, `PCBTNS.TXD`, `FRONTEN*`, `LOADSCS` y `models/txd` se descomprimen ahora a 32 bits; las del mundo siguen a 16 por el ancho de banda. Se desactiva con `RESA_TEXTURAS_16`. |
| Página de cámara en el editor | `MandoTactil`, `Textos` | Sensibilidad (20–400 %), sensibilidad al apuntar, vertical, suavizado, zona muerta del stick y valores por defecto. |
| Opción "Botones: como en el móvil" | `assets/controls/layouts_movil/`, `tools/generar_disposicion_movil.py`, `MandoTactil` | La distribución del GTA SA de móvil (posiciones de `TouchDefaultPhoneWidescreen.cfg`, convertidas a 20:9). Un botón por acción: lo que el móvil hace con gestos (saltar, agacharse, cambiar de objetivo) tiene su botón. Los ajustes del editor se guardan aparte para cada distribución. |
| Opción "Dirección: flechas" | `layouts_movil/*_flechas.json`, `car_buttons.json` | Coche, moto, bici y barco con las flechas del móvil en lugar del joystick. |
| Botones de cada vehículo | `estado_juego.cpp` (`resa_clase_arma`), `MandoTactil.capacidades` | El juego dice qué tiene el vehículo: sirena (patrullas, ambulancia, bomberos), misión secundaria (taxi, policía, ambulancia, bomberos, pizzero, Hunter, Rhino, Predator, tren de carga), nitro, hidráulica, brazo (grúa, tractor, carretilla, Packer, Dozer) y si vas de pasajero. Solo aparecen los botones que sirven. |
| Zona de cámara | `MandoTactil` (editor › Ajustes de cámara › Zona de cámara) | El recuadro donde un dedo libre gira la cámara, ajustable. Tocar un botón ya no gira la cámara; arrastrar desde disparar o apuntar es una opción (con un umbral para que un temblor no la mueva). |
| Apuntar con arma cuerpo a cuerpo | `MandoTactil.conmuta` | Apuntar se queda puesto con un toque también con bate, cuchillo, etc., para poder golpear con el mismo pulgar. |
| Informes de fallos y aviso de actualizaciones a este repo | `InformeFallos`, `Actualizaciones`, `apk.yml` | Los fallos llegan aquí, y la app avisa de las versiones de este repo (releases `v<version>-60fps.<n>`), no de las del original. |

El APK usa el paquete `org.resa.evolved.opt` y se llama **reSA 60**: se instala junto al original y comparte la carpeta
`reSA` (datos del juego, partidas y mods). Los ajustes del mando son propios de cada app.

## Si no llega a 60 FPS estables

Primero, en el editor del mando, bajar la resolución al 50 %; en el menú del juego, bajar la distancia de dibujado.
Si aun así cae, 40 FPS en una pantalla de 120 Hz duran exactamente 3 refrescos por fotograma y se ven perfectamente
fluidos. 45 FPS solo encaja exacto en 90 Hz; sin ese modo alterna fotogramas de 25 y 16,7 ms.

## Compilar

GitHub Actions (`.github/workflows/apk.yml`) compila en Linux en cada push a `main` y publica el APK en la release
`ultima`. Localmente, en Linux con el SDK y el NDK 28.2:

```bash
bash tools/ci_fuentes.sh   # sa_modern en el commit de los parches, con los parches; SDL2; OpenAL Soft
# después, los mismos pasos de cmake y tools/ci_sa_apk.py que el workflow
```
