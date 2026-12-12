# Versión 45 FPS (gama media: Helio G99 / Mali-G57)

Rama de rendimiento sobre reSA Android Evolved 0.4.1, pensada para teléfonos como el Redmi Note 13 Pro 4G.

## Qué cambia

| Cambio | Dónde | Para qué |
| --- | --- | --- |
| Límite por defecto de 45 FPS y nuevas opciones 40 y 45 (ciclo 30 → 40 → 45 → 60) | `SaActivity`, `MandoTactil` | 45 FPS estables se sienten mejor que 60 con caídas. |
| Resolución de render por defecto al 75 % | `SaActivity`, `MandoTactil` | Menos píxeles para la Mali-G57 MC2 (1800×810 en lugar de 2400×1080). |
| Frecuencia de pantalla según el límite | `SaActivity.elegirFrecuencia` | Pide 90 Hz para 45 FPS y 120 Hz para 40 FPS, para que cada fotograma dure lo mismo. Sin modo exacto, la frecuencia más alta. |
| Pistas de rendimiento (ADPF, Android 13+) | `native/sa/android/rendimiento.cpp`, `patches/sa_modern/0002-rendimiento.patch` | El hilo del juego y el de render informan cuánto tarda cada fotograma, y el sistema ajusta frecuencias y núcleos (los A76 del G99). Se desactiva con `RESA_SIN_ADPF`. |
| `android:appCategory="game"` | `AndroidManifest.xml` | Que el sistema (Game Turbo, modo juego) lo trate como juego. |
| APK no depurable, `-O2 -mtune=cortex-a76`, D8 en modo release | `.github/workflows/apk.yml`, `tools/ci_sa_apk.py` | Algo menos de trabajo en ART y en la CPU. |
| Informes de fallos a este repo | `InformeFallos` | Que los fallos de esta versión no lleguen al repo original. |

El APK usa el paquete `org.resa.evolved.opt` y se llama **reSA 45**: se instala junto al original y comparte la carpeta
`reSA` (datos del juego, partidas y mods). Los ajustes del mando son propios de cada app.

## 40 o 45 FPS

En una pantalla de 120 Hz, 40 FPS dura exactamente 3 refrescos por fotograma y se ve perfectamente fluido. 45 FPS solo
encaja exacto en 90 Hz. Si la pantalla no tiene modo de 90 Hz, 45 FPS alterna fotogramas de 25 y 16,7 ms. Si se nota
ese pequeño tirón, conviene probar 40.

## Compilar

GitHub Actions (`.github/workflows/apk.yml`) compila en Linux en cada push a `main` y publica el APK en la release
`ultima`. Localmente, en Linux con el SDK y el NDK 28.2:

```bash
bash tools/ci_fuentes.sh   # sa_modern en el commit de los parches, con los parches; SDL2; OpenAL Soft
# después, los mismos pasos de cmake y tools/ci_sa_apk.py que el workflow
```
