# Código de terceros

Código ajeno que usa el port de Android, con su licencia. El motor (`engine/`) no se publica en este repositorio; aquí solo se registra qué contiene.

| Componente | Dónde | Licencia | Uso |
|---|---|---|---|
| [sse2neon](https://github.com/DLTcollab/sse2neon) | `engine/resa/source/port/terceros/sse2neon.h` | MIT (aviso dentro de la cabecera) | Traduce los intrínsecos SSE (`_mm_*`) a NEON, para que las variantes SSE de RenderWare y D3DX9 compilen en ARM64. |
| [pl_mpeg](https://github.com/phoboslab/pl_mpeg) | `native/sa/android/terceros/pl_mpeg/pl_mpeg.h` | MIT (`LICENSE` en la misma carpeta) | Decodifica los vídeos de la intro (`Logo.mpg` y `GTAtitles.mpg`). |
| [librw](https://github.com/aap/librw) | `upstream/librw` (solo consulta) | MIT | Referencia para la función fija en GLSL y los formatos de textura de la emulación de D3D9 sobre GLES3. Si se copia código, su aviso irá aquí y en el archivo copiado. |
| zlib 1.1.3 | `engine/resa/libs/zlib-1.1.3` | Licencia zlib | Compresión de RenderWare y libpng (la misma versión que lleva el exe). Va dentro de `libresa.so`. |
| libpng 1.0.12 | `engine/resa/libs/libpng-1.0.12` | Licencia libpng | PNG de RenderWare (`rtpng`). Va dentro de `libresa.so`. |
| libjpeg 6b (IJG) | `engine/resa/libs/libjpeg-6b` | Licencia IJG | Callbacks de libjpeg que el exe instala por dirección. Va dentro de `libresa.so`; la documentación del APK debe decir que usa software del Independent JPEG Group. |
| [libjpeg-turbo](https://libjpeg-turbo.org/) 3.2 | caché de Conan (no se copia al repositorio) | IJG + BSD-3-Clause (+ zlib en SIMD) | Capturas y fotos del juego (`JPegCompress`). Va dentro de `libresa.so`. |
| [libogg](https://xiph.org/ogg/) y [libvorbis](https://xiph.org/vorbis/) | caché de Conan | BSD-3-Clause | Decodificación de Ogg Vorbis (audio y user tracks). Va dentro de `libresa.so`. |
| [spdlog](https://github.com/gabime/spdlog) | caché de Conan | MIT | Registro del motor. Va dentro de `libresa.so`. |

Las licencias de las bibliotecas que van dentro de `libresa.so` deben acompañar a cualquier APK que se distribuya.
