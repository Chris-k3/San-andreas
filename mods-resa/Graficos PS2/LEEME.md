# Gráficos PS2 para reSA Android Evolved

Le da al juego el aspecto de la versión de PS2:

- **El filtro de color de PS2:** los colores del ciclo del día más vivos, con el ligero desenfoque de la consola.
- **La radiosidad:** el brillo suave de las zonas claras.

Es lo que hace skygfx en PC. Este mod está escrito desde cero para Android y no usa archivos de skygfx.

## Instalación

Copia la carpeta `Graficos PS2` dentro de `modloader` en la carpeta del juego, por ejemplo `/sdcard/reSA/modloader/Graficos PS2/`.

Para quitarlo, borra la carpeta o desactívala en la lista de mods.

Necesita reSA Android Evolved 0.4.4 o posterior.

## Ajustes

Están en `resa_graficos.ini`:

- `radiosidad=0` apaga el brillo.
- `param` del pase del filtro tiene cuatro valores:
  1. Desenfoque en x.
  2. Desenfoque en y.
  3. Fuerza del primer color.
  4. Fuerza del segundo color.

  Con `0, 0` en los dos primeros no hay desenfoque.

---

## Cómo hacer un mod de gráficos

Un mod de gráficos es una carpeta de modloader con un archivo `resa_graficos.ini` y sus shaders de fragmentos GLSL (OpenGL ES 2.0).

### Formato del .ini

```ini
[general]
radiosidad=1                ; enciende la radiosidad del juego

[pase_lo_que_sea]           ; cada sección que empieza por "pase" es un pase, en este orden
etapa=final                 ; filtro_color o final
shader=shaders/mi_efecto.frag
param=1.0, 0.5, 0.0, 0.0    ; u_param
param2=0.0, 0.0, 0.0, 0.0   ; u_param2
```

Hay dos etapas:

| Etapa | Cuándo se dibuja |
|---|---|
| `filtro_color` | En lugar del filtro de color del juego. Si algún mod tiene un pase en esta etapa, el filtro del juego no se dibuja. |
| `final` | Después de los demás efectos del juego (lluvia, agua, visión nocturna…) y antes del HUD. |

Cada pase se dibuja a pantalla completa sobre una copia de la imagen. Si hay varios pases o varios mods, se encadenan en orden: cada pase ve el resultado del anterior.

### Lo que recibe el shader

No hace falta declarar nada de esto: el juego lo pone delante del shader.

| Nombre | Tipo | Qué es |
|---|---|---|
| `v_uv` | `vec2` | Coordenada en la pantalla, de 0 a 1 (0,0 abajo a la izquierda). |
| `u_escena` | `sampler2D` | La imagen del juego. |
| `u_texel` | `vec2` | El tamaño de un píxel: 1/ancho, 1/alto. |
| `u_resolucion` | `vec2` | Ancho y alto en píxeles. |
| `u_color1`, `u_color2` | `vec4` | Los dos colores del filtro de color del ciclo del día (timecyc), de 0 a 1. |
| `u_clima` | `vec4` | x: lluvia; y: bajo el agua; z: noche (0 de día, 1 de noche); w: niebla. |
| `u_tiempo` | `float` | Segundos de juego (vuelve a 0 cada hora). |
| `u_param`, `u_param2` | `vec4` | Los valores `param` y `param2` del .ini. |

El shader escribe el color final en `gl_FragColor`. Por ejemplo, este pase deja la imagen en blanco y negro:

```glsl
void main()
{
    vec3 c = texture2D(u_escena, v_uv).rgb;
    gl_FragColor = vec4(vec3(dot(c, vec3(0.299, 0.587, 0.114))), 1.0);
}
```

Si un shader no compila, el error se escribe en `logs/ultimo.log` y ese pase no se dibuja. El juego sigue funcionando.

Cada pase cuesta una copia de la imagen y un dibujo a pantalla completa. En móviles poco potentes conviene usar pocos pases y pocas lecturas de `u_escena`.
