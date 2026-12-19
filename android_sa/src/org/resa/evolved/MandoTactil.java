package org.resa.evolved;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LightingColorFilter;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PorterDuff;
import android.graphics.PorterDuffColorFilter;
import android.graphics.RectF;
import android.util.Log;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/**
 * El mando tactil del juego: dibuja las disposiciones de assets/controls (las del Touch Lab) sobre la superficie de
 * SDL y manda su estado al mando virtual de SDL que crea libmain.so (mando_tactil.cpp). La disposicion sigue al juego
 * (a pie, armado, en coche, en moto...: estado_juego.cpp).
 *
 * Como en los GTA de movil: un dedo en cualquier sitio libre de la mitad izquierda hace aparecer ahi el stick de
 * movimiento; uno en la mitad derecha mueve la camara deslizando. Los botones vibran al pulsarlos. El boton de editar
 * (arriba, en el centro) deja mover y cambiar de tamano cada boton, y ajustar la opacidad, el tamano de todos, la
 * sensibilidad de la camara y la vibracion; se guarda por disposicion. En los menus no hay botones: los toques pasan a
 * SDL, que los da al juego como raton.
 */
final class MandoTactil extends View {
    static native void nativeEstado(float[] ejes, int botones);
    static native int nativeContexto();
    static native int nativeIdioma();
    static native int nativeArma();  // estado_juego.cpp: CLASE_*
    // la camara tactil: unidades de raton deslizadas; raton: giro 1:1 (si no, el stick derecho, para fijar objetivos)
    static native void nativeCamara(int dx, int dy, boolean raton);

    /** Acciones que se quedan pulsadas con un toque y se sueltan con otro (apuntar, como en los GTA de movil). */
    private static boolean alternable(String accion) {
        return "aim".equals(accion) || "target_lock".equals(accion);
    }

    /** Apuntar se queda pulsado solo con armas de distancia (fuego, arrojadizas, la camara): sin arma o cuerpo a cuerpo
     *  se apunta mientras se sostiene, porque apuntar ahi es la guardia de pelea, en la que los botones golpean y no se
     *  sube a vehiculos (un roce lo dejaba puesto hasta la pausa). */
    private boolean conmuta(Control c) {
        // (reSA 60: tambien con armas cuerpo a cuerpo, para golpear con el mismo pulgar mientras se apunta; se suelta al
        // cambiar de arma o de disposicion, y al subir o bajar de un vehiculo)
        return alternable(c.accion) && disposicion != null && (disposicion.equals("combat#" + CLASE_FUEGO)
            || disposicion.equals("combat#" + CLASE_LANZAR) || disposicion.equals("combat#" + CLASE_CAMARA)
            || disposicion.equals("combat#" + CLASE_CUERPO_A_CUERPO));
    }

    /** Botones desde los que, arrastrando el dedo, tambien se mueve la camara (disparar y apuntar con un pulgar). */
    private static boolean conCamara(String accion) {
        switch (accion) {
            case "fire": case "melee": case "aim": case "target_lock": case "throw": case "photo": return true;
            default: return false;
        }
    }
    static native float nativeFps();
    static native void nativeTecla(int vk, boolean abajo);  // las teclas de PC que leen los CLEO (0AB0)

    // estado_juego.cpp: CONTEXTO_*
    private static final String[] DISPOSICIONES = {
        null, "on_foot", "combat", "car", "motorcycle", "bicycle", "boat", "helicopter", "plane", "train", "cutscenes",
        "tank", "fire_engine", "lowrider", "map",
    };

    // SDL_GameControllerButton; el juego los lee como un mando de PS2 por USB (window_sdl2.cpp, controllerButtons)
    private static final int A = 0, B = 1, X = 2, Y = 3, BACK = 4, START = 6, L3 = 7, R3 = 8, L1 = 9, R1 = 10,
        ARRIBA = 11, ABAJO = 12, IZQUIERDA = 13, DERECHA = 14;
    // SDL_GameControllerAxis
    private static final int EJE_LX = 0, EJE_LY = 1, EJE_RX = 2, EJE_RY = 3, GATILLO_L = 4, GATILLO_R = 5;
    // acciones que son un gatillo (L2, R2) o empujan el stick izquierdo, no un boton
    private static final int SIN_BOTON = -1, ES_L2 = -2, ES_R2 = -3, STICK_ADELANTE = -4, STICK_ATRAS = -5,
        TECLA_ESC = -6, STICKS_ARRIBA = -7, STICKS_ABAJO = -8, STICKS_IZQUIERDA = -9, STICKS_DERECHA = -10,
        DERECHO_ARRIBA = -11, DERECHO_ABAJO = -12, DERECHO_IZQUIERDA = -13, DERECHO_DERECHA = -14, MAPA_ACERCAR = -15,
        MAPA_ALEJAR = -16, AMBOS_GATILLOS = -17, STICK_IZQUIERDA = -18, STICK_DERECHA = -19;
    // los gatillos en la mascara de un boton extra
    private static final int BIT_L2 = 1 << 20, BIT_R2 = 1 << 21;

    /** La accion de los controles de PC con mando (ControllerConfig.cpp, InitDefaultControlConfigJoyPad). */
    private static int boton(String accion) {
        switch (accion) {
            // el menu de PC solo se abre con Esc del teclado (CPad::GetEscapeJustDown), no con Start
            case "pause": case "map": case "resume": return TECLA_ESC;
            // en el aire, acelerar sube (helicoptero) o da potencia (avion) y frenar baja o la quita (CHeli, CPlane)
            case "sprint": case "accelerate": case "pedal": case "pedal_fast": case "confirm": case "skip_cutscene":
            case "ascend": case "throttle_up":
                return A;
            case "jump": case "climb": case "brake": case "reverse": case "descend": case "throttle_down": return X;
            // el arma del vehiculo (CPad::GetCarGunFired): el canon del tanque, el agua de los bomberos, las del aire
            case "fire": case "melee": case "throw": case "photo": case "nitro": case "driveby": case "action":
            case "aircraft_fire": case "water_spray":
                return B;
            case "aircraft_alt_fire": return L1;
            // el tren de aterrizaje: R3, el clic del stick derecho (CPlane: ShockButtonRJustDown)
            case "landing_gear": return R3;
            // girar en el aire: mirar a la izquierda y a la derecha (CHeli: GetLookLeft, GetLookRight)
            case "yaw_left": return ES_L2;
            case "yaw_right": return ES_R2;
            case "enter_vehicle": case "exit_vehicle": case "back": case "cancel": return Y;
            case "crouch": case "horn": case "hydraulics": return L3;
            case "submission": return R3;
            // la bici: L1 sostenido carga el salto y al soltarlo salta (CBmx, LeftShoulder1)
            case "interact": case "attack_alt": case "bmx_jump": return L1;
            case "aim": case "block": case "target_lock": case "handbrake": return R1;
            case "camera": return BACK;
            case "recruit": case "follow": case "radio_next": case "menu_up": return ARRIBA;
            case "stay": case "dismiss": case "radio_previous": case "menu_down": return ABAJO;
            case "positive_response": case "menu_right": return DERECHA;
            case "negative_response": case "menu_left": return IZQUIERDA;
            case "weapon_previous": case "target_previous": return ES_L2;
            case "weapon_next": case "target_next": return ES_R2;
            // la sirena: el claxon la enciende y la apaga en los vehiculos que la tienen
            case "siren": return L3;
            // en un vehiculo, L2 y R2 a la vez miran atras (CPad::GetLookBehindForCar)
            case "look_back": return AMBOS_GATILLOS;
            // las flechas de la direccion (opcion "Direccion: flechas"): el stick izquierdo a un lado
            case "steer_left": return STICK_IZQUIERDA;
            case "steer_right": return STICK_DERECHA;
            // el brazo de la grua, el tractor o la carretilla, y la rampa del Packer: el stick derecho
            case "fork_up": case "mechanism_up": return DERECHO_ARRIBA;
            case "fork_down": case "mechanism_down": return DERECHO_ABAJO;
            case "lean_forward": case "stoppie": return STICK_ADELANTE;
            case "lean_back": case "wheelie": return STICK_ATRAS;
            // la suspension hidraulica al conducir: el stick derecho (CAutomobile::HydraulicControl)
            case "hydraulics_up": return DERECHO_ARRIBA;
            case "hydraulics_down": return DERECHO_ABAJO;
            case "hydraulics_left": return DERECHO_IZQUIERDA;
            case "hydraulics_right": return DERECHO_DERECHA;
            // el mapa de la pausa: la marca es el circulo (CMenuManager::AdditionalOptionInput)
            case "map_marker": return B;
            case "map_zoom_in": return MAPA_ACERCAR;
            case "map_zoom_out": return MAPA_ALEJAR;
            // las flechas del baile de los lowriders: los dos sticks a fondo (el script los lee con
            // get_position_of_analogue_sticks)
            case "rhythm_up": return STICKS_ARRIBA;
            case "rhythm_down": return STICKS_ABAJO;
            case "rhythm_left": return STICKS_IZQUIERDA;
            case "rhythm_right": return STICKS_DERECHA;
            default: return SIN_BOTON;
        }
    }

    /** Los controles con capacidad que se ven en cada disposicion (el resto dependen de cosas que aun no se leen). */
    private static Set<String> capacidades(String disposicion, int claseArma) {
        switch (disposicion) {
            case "on_foot": return conjunto("near_vehicle", "interaction");
            // el ataque de la esquina segun el arma: disparar, golpear (bate, cuchillo...), lanzar o la camara
            case "combat":
                return conjunto("near_vehicle", claseArma == CLASE_CUERPO_A_CUERPO ? "melee_weapon"
                    : claseArma == CLASE_LANZAR ? "throwable" : claseArma == CLASE_CAMARA ? "camera_tool" : "ranged");
            default: break;
        }
        // en un vehiculo, nativeArma son bits (estado_juego.cpp, resa_clase_arma): lo que tiene este vehiculo
        Set<String> v = conjunto();
        if ((claseArma & V_ARMAS) != 0) { v.add("primary_tool"); v.add("secondary_tool"); }
        if ((claseArma & V_HIDRAULICA) != 0) v.add("suspension");
        if ((claseArma & V_MISION) != 0) v.add("activity");
        if ((claseArma & V_SIRENA) != 0) v.add("siren"); else v.add("horn_plain");
        if ((claseArma & V_NITRO) != 0) v.add("boost");
        if ((claseArma & V_BRAZO) != 0) v.add("mechanism");
        if ((claseArma & V_PASAJERO) != 0) v.add("passenger_action");
        switch (disposicion) {
            case "car": case "car_buttons": case "motorcycle": v.add("radio"); return v;
            case "plane": v.add("retractable_gear"); return v;
            case "train": v.add("horn"); return v;
            case "cutscenes": return conjunto("skippable");
            case "bicycle": case "boat": case "helicopter": case "tank": case "fire_engine": return v;
            default: return conjunto();
        }
    }

    // los bits de nativeArma en un vehiculo (estado_juego.cpp)
    private static final int V_ARMAS = 1, V_HIDRAULICA = 2, V_MISION = 4, V_SIRENA = 8, V_NITRO = 16, V_BRAZO = 32,
        V_PASAJERO = 64;

    private static final int CLASE_SIN_ARMA = 0, CLASE_CUERPO_A_CUERPO = 1, CLASE_FUEGO = 2, CLASE_LANZAR = 3,
        CLASE_CAMARA = 4;

    /** "combat#2" (la disposicion con la clase de arma, para la cache) es la disposicion "combat". */
    private static String base(String clave) {
        int i = clave.indexOf('#');
        return i < 0 ? clave : clave.substring(0, i);
    }

    private static Set<String> conjunto(String... valores) { return new HashSet<>(Arrays.asList(valores)); }

    private static final int BOTON = 0, STICK = 1, STICK_DINAMICO = 2, CAMARA = 3;
    private static final long PULSACION_MS = 90;  // lo que dura una pulsacion corta: el juego lee el mando cada fotograma
    // tocar de nuevo antes de que acabe esa pulsacion: el boton se suelta este rato, para que el juego vea otro toque (la
    // bici y correr suben con toques seguidos: CPad::SprintJustDown); mas que un fotograma del juego a 20-30 fps
    private static final long HUECO_MS = 50;
    // un boton "repeat" (pedalear rapido) sostenido: toca solo, a este ritmo (pulsado y suelto)
    private static final long REPETIR_MS = 70;
    private static final float ZONA_MUERTA = 0.12f;  // la zona muerta del stick por defecto (ajustable: zonaMuerta)

    private static final class Control {
        String accion;
        // donde se guarda su ajuste del editor: "<disposicion>.<key o accion>", con "movil:" delante en la distribucion
        // del movil (cada distribucion guarda los suyos); key permite dos controles con la misma accion
        String clave;
        // el doble toque (distribucion del movil): correr dos veces seguidas salta, el stick dos veces se agacha
        int dobleBoton = SIN_BOTON;
        long ultimoToque, dobleHasta;
        float bajadaX, bajadaY;  // donde bajo el dedo
        boolean arrastrando;     // un boton de conCamara que ya mueve la camara
        int tipo, boton;
        boolean derecha, soltar;  // soltar: actua al levantar el dedo (behavior "release")
        float x, y, tam, anchoHit, altoHit;
        Bitmap icono;
        boolean completo;  // un boton entero del diseno (placa, aro y glifo): se dibuja tal cual
        boolean octogonal;
        // el ajuste del jugador (editor), en unidades de la disposicion (alto 540)
        float ajusteX, ajusteY, ajusteEscala = 1;
        // en pantalla
        float cx, cy, radio;
        final RectF hit = new RectF();
        // estado
        int puntero = -1;
        float origenX, origenY, dedoX, dedoY;
        long hastaMs;
        boolean repetir;              // behavior "repeat": sostenido, son toques seguidos
        long pausaHastaMs, desdeMs;   // el hueco entre dos toques rapidos; cuando bajo el dedo
        // un boton extra del jugador (teclas de PC o una combinacion del mando)
        Extra extra;
        boolean extraActivo, teclasAbajo;
    }

    /** Un boton que pone el jugador: pulsa a la vez unas teclas de PC (para los CLEO) y unos botones del mando. */
    private static final class Extra {
        String id, disposicion;  // disposicion null: en todas
        int[] teclas = new int[0];
        int mascara;             // bits de SDL_GameControllerButton; BIT_L2 y BIT_R2 son los gatillos
        boolean alternar;
        float x, y, escala = 1;
        String etiqueta;
    }

    private final Paint pintura = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint texto = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Map<String, JSONObject> acciones = new HashMap<>();
    private final Map<String, Bitmap> iconos = new HashMap<>();
    private final Map<String, Bitmap> completos = new HashMap<>();
    private String prefijoCompletos;  // la carpeta de botones completos del tema ("complete_icons"), o null
    private Bitmap pomo;              // el pomo del stick en ese diseno
    private final LightingColorFilter iluminar = new LightingColorFilter(0xFFFFFFFF, 0x00383838);
    private final Map<String, List<Control>> cache = new HashMap<>();
    private final SharedPreferences ajustes;
    private JSONObject manifiesto;
    private List<Control> controles = new ArrayList<>();
    private String disposicion;
    private int glifo = Color.WHITE, carcasa = Color.BLACK, borde = Color.GRAY, acento = Color.GREEN;
    private final Path octogono = new Path();
    private final RectF destino = new RectF();
    // preferencias globales
    private float opacidad, tamano, sensibilidad;
    // la pagina de la camara del editor: al apuntar (parte de la sensibilidad), vertical (parte de la horizontal),
    // suavizado (0 nada, 0.8 mucho) y la zona muerta del stick de movimiento
    private float sensApuntar, sensVertical, suavizado, zonaMuerta;
    private boolean paginaCamara, paginaZona;
    // la zona de la camara: donde un dedo libre (fuera de los botones) gira la camara, en partes de la pantalla
    private float zonaIzq, zonaArriba, zonaAbajo;
    // arrastrar desde disparar, golpear o apuntar tambien mueve la camara (si no, tocar un boton nunca la mueve)
    private boolean camaraDesdeBotones;
    // la direccion de coche, moto, bici y barco con flechas en lugar de joystick
    private boolean direccionFlechas;
    private final Paint marcoZona = new Paint(Paint.ANTI_ALIAS_FLAG);
    // la distribucion de los botones del GTA SA de movil (layouts_movil/) en lugar de la de reSA
    private boolean distribucionMovil;
    private float suaveX, suaveY;
    private boolean vibrar;
    // la camara libre: un dedo en la mitad derecha fuera de los botones
    private int punteroCamara = -1;
    private float camaraX, camaraY, camaraDX, camaraDY;
    private final float[] ejes = new float[6];
    private long ultimoContexto;
    private float escala = 1;

    // ---- el editor ----
    private Bitmap iconoEditar;
    private final RectF botonEditar = new RectF();
    private boolean editando;
    private Control elegido;
    private int punteroEdicion = -1;
    private float edicionX, edicionY;
    // las zonas tocables del editor, de lo ultimo que se dibujo
    private interface Deslizador { void valor(float f); }
    private static final class Zona {
        final RectF r = new RectF();
        Runnable toque;
        Deslizador deslizador;
    }
    private final List<Zona> zonas = new ArrayList<>();
    private Zona zonaArrastre;
    private int punteroZona = -1;
    private final RectF tarjeta = new RectF();
    // el selector de un boton nuevo
    private boolean eligiendo;
    private int pestana;  // 0 teclas de PC, 1 mando
    private final List<Integer> teclasElegidas = new ArrayList<>(), botonesElegidos = new ArrayList<>();
    // los botones extra y los fps
    private final List<Extra> extras = new ArrayList<>();
    private boolean mostrarFps;
    // la camara: tactil (como raton) o como stick; apuntar fijando objetivo (stick) o libre (mira, raton)
    private boolean camaraTactil, apuntadoFijo, invertirY;
    // con un mando fisico (Bluetooth o USB) en las manos, los botones no se pintan hasta que se toque la pantalla
    private boolean ocultarConMando, ocultos;
    private long ultimoToqueMs;
    private static long ultimoTecladoMs;

    /** Un teclado o un raton de verdad (SaActivity): tambien esconden los botones (issue #48). Se mira en los eventos de
     *  Android porque los de SDL incluyen los que generan el propio juego y esta capa. */
    static void usaTecladoORaton() { ultimoTecladoMs = System.currentTimeMillis(); }
    static native int nativePadHace();
    // el bloque del HUD de arriba a la derecha (reloj, arma, dinero, vida) hacia el borde, 0..1 (issue #41)
    private float hudDerecha;
    static native void nativeHud(float derecha);  // ms desde lo ultimo que hizo un mando fisico; -1 si nunca
    private float restoX, restoY;
    private float fps;
    private long ultimoFps;
    private final Paint fondo = new Paint(Paint.ANTI_ALIAS_FLAG);

    MandoTactil(Context contexto) {
        super(contexto);
        ajustes = contexto.getSharedPreferences("mando_tactil", Context.MODE_PRIVATE);
        PersonalizacionControles.preparar();
        tema = ajustes.getString("tema", "gta");
        float opacidadTema = cargarRecursos();
        opacidad = ajustes.getFloat("opacidad", opacidadTema);
        tamano = ajustes.getFloat("tamano", 1f);
        sensibilidad = ajustes.getFloat("sensibilidad", 1f);
        sensApuntar = ajustes.getFloat("sens_apuntar", 0.7f);
        sensVertical = ajustes.getFloat("sens_vertical", 1f);
        suavizado = ajustes.getFloat("suavizado", 0f);
        zonaMuerta = ajustes.getFloat("zona_muerta", ZONA_MUERTA);
        distribucionMovil = ajustes.getBoolean("distribucion_movil", false);
        zonaIzq = ajustes.getFloat("zona_camara_izq", 0.5f);
        zonaArriba = ajustes.getFloat("zona_camara_arriba", 0f);
        zonaAbajo = ajustes.getFloat("zona_camara_abajo", 1f);
        camaraDesdeBotones = ajustes.getBoolean("camara_desde_botones", false);
        direccionFlechas = ajustes.getBoolean("direccion_flechas", false);
        vibrar = ajustes.getBoolean("vibrar", true);
        mostrarFps = ajustes.getBoolean("fps", false);
        camaraTactil = ajustes.getBoolean("camara_tactil", true);
        apuntadoFijo = ajustes.getBoolean("apuntado_fijo", true);
        // la camara en vertical al reves; la opcion "Invertir vista" del juego va en cada partida guardada, esta la suma
        invertirY = ajustes.getBoolean("invertir_y", false);
        ocultarConMando = ajustes.getBoolean("ocultar_con_mando", true);
        hudDerecha = ajustes.getFloat("hud_derecha", 0f);
        cargarExtras();
        texto.setColor(Color.WHITE);
        texto.setTextAlign(Paint.Align.CENTER);
        setHapticFeedbackEnabled(true);
        postOnAnimation(this::fotograma);
    }

    // ---- recursos: los de la app o los que el jugador puso en /sdcard/reSA/Controles ----

    private String tema;

    /** Lee el manifiesto, el tema y los iconos de nuevo; la opacidad "normal" del tema. */
    private float cargarRecursos() {
        acciones.clear();
        iconos.clear();
        completos.clear();
        cache.clear();
        prefijoCompletos = null;
        pomo = null;
        float opacidadTema = 0.82f;
        try {
            manifiesto = json("controls/controls_manifest.json");
            JSONArray lista = manifiesto.getJSONArray("controls");
            for (int i = 0; i < lista.length(); i++) {
                JSONObject a = lista.getJSONObject(i);
                acciones.put(a.getString("id"), a);
            }
            JSONObject datos;
            try {
                datos = json("controls/themes/" + tema + ".json");
            } catch (Exception e) {
                tema = "olive";
                datos = json("controls/themes/olive.json");
            }
            opacidadTema = (float) datos.optDouble("normal", 0.82);
            glifo = Color.parseColor(datos.getString("glyph"));
            carcasa = Color.parseColor(datos.getString("shell"));
            borde = Color.parseColor(datos.getString("edge"));
            acento = Color.parseColor(datos.getString("accent"));
            String prefijo = datos.optString("complete_icons", "");
            prefijoCompletos = prefijo.isEmpty() ? null : prefijo;
            pomo = completo("stick_thumb");
            iconoEditar = icono("edit_controls");
        } catch (Exception e) {
            Log.e("reSA", "mando tactil: no se pudieron leer los controles", e);
            manifiesto = null;
        }
        return opacidadTema;
    }

    /** Tras importar: todo de nuevo, con la disposicion de ahora. */
    void recargar(String mensaje) {
        cargarRecursos();
        String actual = disposicion;
        disposicion = "\u0000";
        cambiar(actual);
        aviso = mensaje;
        avisoHasta = System.currentTimeMillis() + 4000;
        invalidate();
    }

    private String aviso;
    private long avisoHasta;

    // ---- disposiciones ----

    private List<Control> cargar(String clave) throws Exception {
        List<Control> lista = cache.get(clave);
        if (lista != null) return lista;
        lista = new ArrayList<>();
        String nombre = base(clave);
        int clase = clave.length() > nombre.length() ? Integer.parseInt(clave.substring(nombre.length() + 1)) : 0;
        // la distribucion del GTA SA de movil (layouts_movil/, sacada de TouchDefaultPhoneWidescreen.cfg); las
        // disposiciones que no tiene usan la normal
        JSONObject doc = null;
        boolean deMovil = false;
        String archivo = nombre;  // el nombre del archivo: con flechas, su variante "_flechas" (o car_buttons en reSA)
        if (distribucionMovil) {
            if (direccionFlechas) {
                try { doc = json("controls/layouts_movil/" + nombre + "_flechas.json"); archivo = nombre + "_flechas"; }
                catch (Exception e) { /* sin variante con flechas */ }
            }
            if (doc == null) {
                try { doc = json("controls/layouts_movil/" + nombre + ".json"); }
                catch (Exception e) { /* no hay version movil de esta disposicion */ }
            }
            deMovil = doc != null;
        }
        if (doc == null && direccionFlechas && "car".equals(nombre)) {
            doc = json("controls/layouts/car_buttons.json");
            archivo = "car_buttons";
        }
        if (doc == null) doc = json("controls/layouts/" + nombre + ".json");
        Set<String> visibles = capacidades(nombre, clase);
        JSONArray entradas = doc.getJSONArray("controls");
        for (int i = 0; i < entradas.length(); i++) {
            JSONObject e = entradas.getJSONObject(i);
            String capacidad = e.optString("capability", "");
            if (!capacidad.isEmpty() && !visibles.contains(capacidad)) continue;
            JSONObject accion = acciones.get(e.getString("action"));
            if (accion == null) continue;
            Control c = new Control();
            c.accion = accion.getString("id");
            c.clave = (deMovil ? "movil:" : "") + archivo + "." + e.optString("key", c.accion);
            String doble = e.optString("double_tap", "");
            if (!doble.isEmpty()) c.dobleBoton = boton(doble);
            switch (e.getString("widget")) {
                case "stick": c.tipo = STICK; break;
                case "dynamic_stick": c.tipo = STICK_DINAMICO; break;
                case "camera": c.tipo = CAMARA; break;
                default: c.tipo = BOTON;
            }
            // la torreta del tanque y el canon de agua siguen a la camara: la camara tactil ya los mueve
            if ("turret".equals(c.accion)) continue;
            c.boton = boton(c.accion);
            if (c.tipo == BOTON && c.boton == SIN_BOTON) continue;  // sin equivalente en el mando de PC (aun)
            // "release" pulsa al soltar el dedo; el salto de la bici no: el juego carga mientras se sostiene
            c.soltar = "release".equals(accion.optString("behavior")) && c.boton != L1;
            c.repetir = "repeat".equals(accion.optString("behavior"));
            c.derecha = e.getString("anchor").equals("right");
            c.x = (float) e.getDouble("x");
            c.y = (float) e.getDouble("y");
            c.tam = (float) e.getDouble("size");
            float hit = (float) e.getDouble("hit");
            c.anchoHit = (float) e.optDouble("width", hit);
            c.altoHit = (float) e.optDouble("height", hit);
            // todos los sticks (el volante del coche, la moto, la bici, el barco...) son un joystick, como en los GTA de
            // movil: base y pomo
            String idIcono = c.tipo == STICK || c.tipo == STICK_DINAMICO ? "move_stick" : accion.getString("icon");
            // el PNG propio del jugador manda; si no, el boton completo del tema; si no, el icono con la placa
            Bitmap entero = PersonalizacionControles.iconoPropio(idIcono) == null ? completo(idIcono) : null;
            c.completo = entero != null;
            c.icono = entero != null ? entero : icono(idIcono);
            JSONObject spec = manifiesto.getJSONObject("icons").optJSONObject(accion.getString("icon"));
            c.octogonal = spec != null && "octagon".equals(spec.optString("shape"));
            leerAjuste(nombre, c);
            lista.add(c);
        }
        cache.put(clave, lista);
        return lista;
    }

    private void leerAjuste(String nombre, Control c) {
        String valor = ajustes.getString(c.clave, null);
        if (valor == null) return;
        String[] p = valor.split(",");
        try {
            c.ajusteX = Float.parseFloat(p[0]);
            c.ajusteY = Float.parseFloat(p[1]);
            c.ajusteEscala = Float.parseFloat(p[2]);
        } catch (RuntimeException e) {
            c.ajusteX = c.ajusteY = 0;
            c.ajusteEscala = 1;
        }
    }

    private void guardarAjustes() {
        SharedPreferences.Editor e = ajustes.edit();
        e.putFloat("opacidad", opacidad).putFloat("tamano", tamano).putFloat("sensibilidad", sensibilidad)
            .putFloat("sens_apuntar", sensApuntar).putFloat("sens_vertical", sensVertical)
            .putFloat("suavizado", suavizado).putFloat("zona_muerta", zonaMuerta)
            .putFloat("zona_camara_izq", zonaIzq).putFloat("zona_camara_arriba", zonaArriba)
            .putFloat("zona_camara_abajo", zonaAbajo)
            .putBoolean("vibrar", vibrar);
        // la disposicion editada (las otras se guardaron al salir de su editor)
        if (disposicion != null && cache.containsKey(disposicion)) {
            String nombre = base(disposicion);
            for (Control c : cache.get(disposicion)) {
                String clave = c.clave;
                if (clave == null) continue;
                if (c.ajusteX == 0 && c.ajusteY == 0 && c.ajusteEscala == 1) e.remove(clave);
                else e.putString(clave, String.format(Locale.ROOT, "%.1f,%.1f,%.3f", c.ajusteX, c.ajusteY, c.ajusteEscala));
            }
            // sus variantes por arma (combat#1, combat#2...) se leen de nuevo con lo guardado
            cache.keySet().removeIf(k -> !k.equals(disposicion) && base(k).equals(nombre));
        }
        e.apply();
    }

    private void colocar() {
        escala = getHeight() / 540f;
        for (Control c : controles) {
            c.cx = (c.derecha ? getWidth() - c.x * escala : c.x * escala) + c.ajusteX * escala;
            c.cy = (c.y + c.ajusteY) * escala;
            float t = escala * c.ajusteEscala * (c.tipo == CAMARA ? 1 : tamano);
            c.radio = c.tam * t / 2;
            float mw = c.anchoHit * t / 2, mh = c.altoHit * t / 2;
            c.hit.set(c.cx - mw, c.cy - mh, c.cx + mw, c.cy + mh);
        }
        float r = 22 * escala;
        botonEditar.set(getWidth() / 2f - r, 14 * escala, getWidth() / 2f + r, 14 * escala + 2 * r);
        texto.setTextSize(13 * escala);
    }

    private void cambiar(String nombre) {
        if (nombre == null ? disposicion == null : nombre.equals(disposicion)) return;
        // el dedo que mueve a CJ (y el de la camara) sigue al cambiar de disposicion por el arma: antes CJ se paraba al
        // cambiar de arma hasta volver a tocar el stick (issue #38)
        Control stickViejo = null;
        if (nombre != null && disposicion != null && !editando)
            for (Control c : controles)
                if ((c.tipo == STICK || c.tipo == STICK_DINAMICO) && c.puntero >= 0) { stickViejo = c; break; }
        int camaraVieja = nombre != null && !editando ? punteroCamara : -1;
        soltarTodo();
        // un arrastre del menu a medias al pasar al mapa (o al juego): el boton del raton no se queda pulsado
        if (ratonArrastrando) {
            ratonArrastrando = false;
            try { org.libsdl.app.SDLActivity.onNativeMouse(0, RATON_SOLTAR, ratonX, ratonY, false); }
            catch (UnsatisfiedLinkError e) { /* SDL aun no */ }
        }
        mapaGesto = MAPA_NADA;
        if (nombre == null && editando) salirEditor();
        disposicion = nombre;
        try {
            controles = new ArrayList<>();
            if (nombre != null) {
                controles.addAll(cargar(nombre));
                if (!"cutscenes".equals(nombre) && !"map".equals(nombre)) controles.addAll(controlesExtra(base(nombre)));
            }
        } catch (Exception e) {
            Log.e("reSA", "mando tactil: disposicion " + nombre, e);
            controles = new ArrayList<>();
        }
        colocar();
        if (stickViejo != null)
            for (Control c : controles)
                if (c.tipo == STICK || c.tipo == STICK_DINAMICO) {
                    c.puntero = stickViejo.puntero;
                    c.origenX = stickViejo.origenX;
                    c.origenY = stickViejo.origenY;
                    c.dedoX = stickViejo.dedoX;
                    c.dedoY = stickViejo.dedoY;
                    break;
                }
        punteroCamara = camaraVieja;
        invalidate();
    }

    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { colocar(); }

    private void vibrar() {
        if (vibrar) performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY,
            HapticFeedbackConstants.FLAG_IGNORE_GLOBAL_SETTING);
    }

    private boolean conEditor() { return disposicion != null && !"cutscenes".equals(disposicion); }

    // ---- toques ----

    @Override public boolean onTouchEvent(MotionEvent ev) {
        if (manifiesto == null) return false;
        // un raton de verdad no es un dedo (issue #48): en juego sigue hacia SDL, que lo lleva al juego
        if (!editando && disposicion != null && ev.getToolType(0) == MotionEvent.TOOL_TYPE_MOUSE) return false;
        int accion = ev.getActionMasked();
        ultimoToqueMs = System.currentTimeMillis();
        if (ocultos) { ocultos = false; invalidate(); }
        if (editando) {
            editar(ev, accion);
            invalidate();
            return true;
        }
        if (disposicion == null) {
            raton(ev, accion);
            return true;
        }
        if ("map".equals(disposicion)) {
            mapa(ev, accion);
            invalidate();
            return true;
        }
        switch (accion) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                // en juego todos los toques son de la capa, tambien los que no caen en nada: uno que siguiera hacia SDL
                // se llevaria el gesto entero, y SDL hace de cada dedo un clic del raton, que en juego es atacar (un
                // dedo apoyado fuera de los botones convertia "subir al vehiculo" en un punetazo). Los menus van aparte
                // (raton, arriba)
                int i = ev.getActionIndex();
                bajar(ev.getPointerId(i), ev.getX(i), ev.getY(i));
                break;
            }
            case MotionEvent.ACTION_MOVE:
                for (int i = 0; i < ev.getPointerCount(); i++) mover(ev.getPointerId(i), ev.getX(i), ev.getY(i));
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                subir(ev.getPointerId(ev.getActionIndex()));
                break;
            case MotionEvent.ACTION_CANCEL:
                soltarTodo();
                break;
        }
        invalidate();
        return true;
    }

    @Override public boolean performClick() { return super.performClick(); }

    // ---- los menus de PC con el dedo: el dedo lleva el cursor y el clic va al levantarlo, sostenido lo bastante para
    // que el juego lo lea (un toque rapido baja y sube el boton dentro de un mismo fotograma y el menu no lo ve);
    // arrastrar mantiene el boton pulsado (el mapa) ----

    private static final int RATON_PULSAR = 0, RATON_SOLTAR = 1, RATON_MOVER = 2, BOTON_PRINCIPAL = 1;
    private float ratonX, ratonY;
    private boolean ratonArrastrando;

    private float clicX, clicY;
    private final Runnable pulsarClic = () -> {
        try { org.libsdl.app.SDLActivity.onNativeMouse(BOTON_PRINCIPAL, RATON_PULSAR, clicX, clicY, false); }
        catch (UnsatisfiedLinkError e) { /* SDL aun no */ }
    };
    private final Runnable soltarClic = () -> {
        try { org.libsdl.app.SDLActivity.onNativeMouse(0, RATON_SOLTAR, clicX, clicY, false); }
        catch (UnsatisfiedLinkError e) { /* SDL aun no */ }
    };

    private void raton(MotionEvent ev, int accion) {
        float x = ev.getX(), y = ev.getY();
        try {
            switch (accion) {
                case MotionEvent.ACTION_DOWN:
                    // un clic anterior aun en curso se termina ya: dos toques rapidos no se pisan
                    if (removeCallbacks(pulsarClic)) pulsarClic.run();
                    if (removeCallbacks(soltarClic)) soltarClic.run();
                    ratonX = x;
                    ratonY = y;
                    ratonArrastrando = false;
                    org.libsdl.app.SDLActivity.onNativeMouse(0, RATON_MOVER, x, y, false);
                    break;
                case MotionEvent.ACTION_MOVE:
                    // un toque algo movido sigue siendo un toque; arrastrar de verdad (el mapa) pulsa y arrastra
                    if (!ratonArrastrando && Math.hypot(x - ratonX, y - ratonY) > 26 * escala) {
                        ratonArrastrando = true;
                        org.libsdl.app.SDLActivity.onNativeMouse(BOTON_PRINCIPAL, RATON_PULSAR, ratonX, ratonY, false);
                    }
                    org.libsdl.app.SDLActivity.onNativeMouse(ratonArrastrando ? BOTON_PRINCIPAL : 0, RATON_MOVER, x, y, false);
                    break;
                case MotionEvent.ACTION_UP:
                    if (ratonArrastrando) {
                        org.libsdl.app.SDLActivity.onNativeMouse(0, RATON_SOLTAR, x, y, false);
                    } else {
                        // el clic donde se levanto el dedo (el cursor ya esta encima desde que se apoyo: el menu marca la
                        // opcion), pulsado unos fotogramas: un menu lento (pausa, inicio) no lo pierde
                        float cx = x, cy = y;
                        org.libsdl.app.SDLActivity.onNativeMouse(0, RATON_MOVER, cx, cy, false);
                        clicX = cx;
                        clicY = cy;
                        postDelayed(pulsarClic, 90);
                        postDelayed(soltarClic, 260);
                    }
                    ratonArrastrando = false;
                    break;
                case MotionEvent.ACTION_CANCEL:
                    if (ratonArrastrando) org.libsdl.app.SDLActivity.onNativeMouse(0, RATON_SOLTAR, x, y, false);
                    ratonArrastrando = false;
                    break;
            }
        } catch (UnsatisfiedLinkError e) { /* SDL aun no */ }
    }

    // ---- el mapa de la pausa: un dedo lo arrastra, dos hacen zoom y un toque pone la marca ahi (tocar la marca la
    // quita); fuera del mapa el dedo sigue siendo el raton del menu (Atras). Las posiciones van en fracciones de la
    // pantalla: el juego puede ir a otra resolucion (estado_juego.cpp, ResaMapaTactil) ----

    static native void nativeMapa(float dx, float dy, float zoom, float cx, float cy);
    static native void nativeMapaToque(float x, float y);

    private static final int MAPA_NADA = 0, MAPA_ARRASTRAR = 1, MAPA_RATON = 2;
    // la ventana del mapa en la pantalla de 640 x 448 del menu (Frontend.h, MAP_WINDOW_*)
    private static final float MAPA_IZQ = 60 / 640f, MAPA_DER = 580 / 640f, MAPA_ARR = 60 / 448f, MAPA_ABA = 388 / 448f;
    private int mapaGesto, mapaDedo1 = -1, mapaDedo2 = -1;
    private float mapaX1, mapaY1, mapaX2, mapaY2, mapaInicioX, mapaInicioY;
    private boolean mapaMovido;
    private long mapaZoomMs;

    private void mapa(MotionEvent ev, int accion) {
        int i = ev.getActionIndex(), id = ev.getPointerId(i);
        float x = ev.getX(i), y = ev.getY(i);
        if (mapaGesto == MAPA_RATON) {
            // un segundo dedo no cuenta: el raton es el primero
            if (accion != MotionEvent.ACTION_POINTER_DOWN && accion != MotionEvent.ACTION_POINTER_UP) raton(ev, accion);
            if (accion == MotionEvent.ACTION_UP || accion == MotionEvent.ACTION_CANCEL) mapaGesto = MAPA_NADA;
            return;
        }
        switch (accion) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN: {
                boolean enBoton = botonEditar.contains(x, y);
                for (Control c : controles) if (c.puntero < 0 && c.hit.contains(x, y)) enBoton = true;
                if (enBoton) { bajar(id, x, y); break; }
                if (mapaGesto == MAPA_ARRASTRAR) {
                    if (mapaDedo2 < 0) {
                        mapaDedo2 = id;
                        mapaX2 = x;
                        mapaY2 = y;
                        mapaMovido = true;  // con dos dedos ya no es un toque
                    }
                    break;
                }
                float fx = x / getWidth(), fy = y / getHeight();
                if (fx > MAPA_IZQ && fx < MAPA_DER && fy > MAPA_ARR && fy < MAPA_ABA) {
                    mapaGesto = MAPA_ARRASTRAR;
                    mapaDedo1 = id;
                    mapaDedo2 = -1;
                    mapaX1 = mapaInicioX = x;
                    mapaY1 = mapaInicioY = y;
                    mapaMovido = false;
                } else if (accion == MotionEvent.ACTION_DOWN) {
                    mapaGesto = MAPA_RATON;
                    raton(ev, accion);
                }
                break;
            }
            case MotionEvent.ACTION_MOVE: {
                if (mapaGesto != MAPA_ARRASTRAR) break;
                int p1 = ev.findPointerIndex(mapaDedo1), p2 = mapaDedo2 < 0 ? -1 : ev.findPointerIndex(mapaDedo2);
                if (p1 < 0) break;
                float nx1 = ev.getX(p1), ny1 = ev.getY(p1);
                if (p2 >= 0) {
                    float nx2 = ev.getX(p2), ny2 = ev.getY(p2);
                    float antes = (float) Math.hypot(mapaX2 - mapaX1, mapaY2 - mapaY1);
                    float ahora = (float) Math.hypot(nx2 - nx1, ny2 - ny1);
                    float minimo = 20 * escala;
                    moverMapa((nx1 + nx2 - mapaX1 - mapaX2) / 2, (ny1 + ny2 - mapaY1 - mapaY2) / 2,
                        antes > minimo && ahora > minimo ? ahora / antes : 1, (nx1 + nx2) / 2, (ny1 + ny2) / 2);
                    mapaX2 = nx2;
                    mapaY2 = ny2;
                } else {
                    if (!mapaMovido && Math.hypot(nx1 - mapaInicioX, ny1 - mapaInicioY) < 12 * escala) break;
                    mapaMovido = true;
                    moverMapa(nx1 - mapaX1, ny1 - mapaY1, 1, nx1, ny1);
                }
                mapaX1 = nx1;
                mapaY1 = ny1;
                break;
            }
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                subir(id);
                if (mapaGesto != MAPA_ARRASTRAR) break;
                if (id == mapaDedo2) {
                    mapaDedo2 = -1;
                } else if (id == mapaDedo1) {
                    if (mapaDedo2 >= 0) {
                        // sigue el otro dedo
                        mapaDedo1 = mapaDedo2;
                        mapaX1 = mapaX2;
                        mapaY1 = mapaY2;
                        mapaDedo2 = -1;
                    } else {
                        if (!mapaMovido) {
                            vibrar();
                            try { nativeMapaToque(x / getWidth(), y / getHeight()); }
                            catch (UnsatisfiedLinkError e) { /* libmain.so aun no */ }
                        }
                        mapaGesto = MAPA_NADA;
                    }
                }
                break;
            case MotionEvent.ACTION_CANCEL:
                soltarTodo();
                mapaGesto = MAPA_NADA;
                break;
        }
    }

    private void moverMapa(float dx, float dy, float zoom, float cx, float cy) {
        float w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
        try { nativeMapa(dx / w, dy / h, zoom, cx / w, cy / h); }
        catch (UnsatisfiedLinkError e) { /* libmain.so aun no */ }
    }

    /** Los botones + y - del mapa, mientras se sostienen: 2,5 veces por segundo, sobre el centro. */
    private void zoomMapa(boolean acercar, long ahora) {
        float s = Math.min(50, Math.max(0, ahora - mapaZoomMs)) / 1000f;
        mapaZoomMs = ahora;
        float k = (float) Math.pow(2.5, s);
        moverMapa(0, 0, acercar ? k : 1 / k, getWidth() / 2f, getHeight() / 2f);
    }

    private Control stickMovimiento() {
        for (Control c : controles) if (c.tipo == STICK || c.tipo == STICK_DINAMICO) return c;
        return null;
    }

    private boolean bajar(int id, float x, float y) {
        if (conEditor() && botonEditar.contains(x, y)) {
            entrarEditor();
            return true;
        }
        for (Control c : controles) {
            if (c.puntero >= 0 || !c.hit.contains(x, y)) continue;
            c.puntero = id;
            c.origenX = c.tipo == STICK_DINAMICO ? x : c.cx;
            c.origenY = c.tipo == STICK_DINAMICO ? y : c.cy;
            c.dedoX = x;
            c.dedoY = y;
            c.bajadaX = x;
            c.bajadaY = y;
            c.arrastrando = false;
            dobleToque(c);
            if (c.tipo == CAMARA) { punteroCamara = id; camaraX = x; camaraY = y; }
            if (c.tipo == BOTON) {
                long ahora = System.currentTimeMillis();
                if (!c.soltar && c.hastaMs > ahora) c.pausaHastaMs = ahora + HUECO_MS;
                if (!c.soltar) c.hastaMs = 0;
                c.desdeMs = ahora;
                vibrar();
                if (conmuta(c)) c.extraActivo = !c.extraActivo;
                // subir o bajar de un vehiculo suelta el apuntado que se quedo puesto
                if ("enter_vehicle".equals(c.accion) || "exit_vehicle".equals(c.accion))
                    for (Control o : controles) if (alternable(o.accion)) o.extraActivo = false;
                if (c.boton == TECLA_ESC) tecla(111 /* KeyEvent.KEYCODE_ESCAPE */);
                // saltar la escena: ademas de A, Intro (el juego acepta las dos, CCutsceneMgr::IsCutsceneSkipButtonBeingPressed)
                if ("skip_cutscene".equals(c.accion)) tecla(66 /* KeyEvent.KEYCODE_ENTER */);
                if (c.extra != null && c.extra.alternar) c.extraActivo = !c.extraActivo;
            }
            return true;
        }
        if (disposicion == null) return false;
        // la mitad izquierda libre: el stick aparece bajo el dedo (como en los GTA de movil)
        Control stick = stickMovimiento();
        if (stick != null && stick.puntero < 0 && x < getWidth() / 2f && y > getHeight() * 0.3f) {
            stick.puntero = id;
            stick.origenX = stick.dedoX = x;
            stick.origenY = stick.dedoY = y;
            dobleToque(stick);
            return true;
        }
        // la zona de la camara (ajustable en el editor, por defecto la mitad derecha): un dedo libre gira la camara
        if (punteroCamara < 0 && enZonaCamara(x, y)) {
            punteroCamara = id;
            camaraX = x;
            camaraY = y;
            return true;
        }
        return false;
    }

    /** Dos toques seguidos en un control con double_tap: su segunda accion, un momento (como en el GTA de movil). */
    private void dobleToque(Control c) {
        if (c.dobleBoton < 0) return;
        long ahora = System.currentTimeMillis();
        if (ahora - c.ultimoToque < DOBLE_TOQUE_MS) {
            c.dobleHasta = ahora + 150;
            c.ultimoToque = 0;
        } else {
            c.ultimoToque = ahora;
        }
    }

    private static final long DOBLE_TOQUE_MS = 300;
    private static final float UMBRAL_ARRASTRE = 14;  // unidades de la disposicion

    private boolean enZonaCamara(float x, float y) {
        return x >= zonaIzq * getWidth() && y >= zonaArriba * getHeight() && y <= zonaAbajo * getHeight();
    }

    private void mover(int id, float x, float y) {
        if (id == punteroCamara) {
            camaraDX += x - camaraX;
            camaraDY += y - camaraY;
            camaraX = x;
            camaraY = y;
        }
        for (Control c : controles) {
            if (c.puntero != id) continue;
            // disparar o apuntar y, sin levantar el dedo, mover la camara
            if (c.tipo == BOTON && conCamara(c.accion) && camaraDesdeBotones) {
                // un temblor del dedo al pulsar no gira la camara: primero tiene que salir del umbral
                if (!c.arrastrando && Math.hypot(x - c.bajadaX, y - c.bajadaY) < UMBRAL_ARRASTRE * escala) continue;
                if (!c.arrastrando) { c.arrastrando = true; c.dedoX = x; c.dedoY = y; continue; }
                camaraDX += x - c.dedoX;
                camaraDY += y - c.dedoY;
            }
            c.dedoX = x;
            c.dedoY = y;
            // el stick flotante sigue al dedo si se pasa de su borde, como en los GTA de movil
            if (c.tipo == STICK_DINAMICO || (c.tipo == STICK && (c.origenX != c.cx || c.origenY != c.cy))) {
                float dx = x - c.origenX, dy = y - c.origenY, m = (float) Math.hypot(dx, dy), max = c.radio * 1.6f;
                if (m > max) { c.origenX = x - dx * max / m; c.origenY = y - dy * max / m; }
            }
        }
    }

    /** Una tecla del teclado para SDL, sostenida lo bastante para que el juego la lea en un fotograma. */
    private void tecla(int codigo) {
        try {
            org.libsdl.app.SDLActivity.onNativeKeyDown(codigo);
            postDelayed(() -> org.libsdl.app.SDLActivity.onNativeKeyUp(codigo), 120);
        } catch (UnsatisfiedLinkError e) { /* SDL aun no */ }
    }

    private void subir(int id) {
        if (id == punteroCamara) punteroCamara = -1;
        for (Control c : controles) {
            if (c.puntero != id) continue;
            c.puntero = -1;
            if (c.tipo == BOTON) c.hastaMs = System.currentTimeMillis() + PULSACION_MS;
        }
    }

    private void soltarTodo() {
        for (Control c : controles) {
            c.puntero = -1;
            c.hastaMs = 0;
            c.extraActivo = false;
            if (c.teclasAbajo) {
                c.teclasAbajo = false;
                for (int k : c.extra.teclas) teclaCleo(k, false);
            }
        }
        punteroCamara = -1;
        camaraDX = camaraDY = 0;
    }

    // ---- el editor: arrastrar para mover, tocar para ajustar; la barra de arriba, la tarjeta de ajustes y el selector
    // de botones nuevos son zonas (dibujarEditor las rehace en cada dibujo) ----

    private void editar(MotionEvent ev, int accion) {
        int i = ev.getActionIndex();
        switch (accion) {
            case MotionEvent.ACTION_DOWN: {
                float x = ev.getX(i), y = ev.getY(i);
                for (int k = zonas.size() - 1; k >= 0; k--) {
                    Zona z = zonas.get(k);
                    if (!z.r.contains(x, y)) continue;
                    vibrar();
                    if (z.deslizador != null) {
                        zonaArrastre = z;
                        punteroZona = ev.getPointerId(i);
                        deslizar(x);
                    } else if (z.toque != null) {
                        z.toque.run();
                    }
                    return;
                }
                // el selector es modal; la tarjeta no deja pasar el toque
                if (eligiendo || tarjeta.contains(x, y)) return;
                elegido = null;
                for (int k = controles.size() - 1; k >= 0; k--) {
                    Control c = controles.get(k);
                    if (c.hit.contains(x, y)) { elegido = c; break; }
                }
                if (elegido != null) {
                    vibrar();
                    punteroEdicion = ev.getPointerId(i);
                    edicionX = x;
                    edicionY = y;
                }
                break;
            }
            case MotionEvent.ACTION_MOVE: {
                if (zonaArrastre != null) {
                    int p = ev.findPointerIndex(punteroZona);
                    if (p >= 0) deslizar(ev.getX(p));
                    break;
                }
                if (elegido == null || punteroEdicion < 0) break;
                int p = ev.findPointerIndex(punteroEdicion);
                if (p < 0) break;
                elegido.ajusteX += (ev.getX(p) - edicionX) / escala;
                elegido.ajusteY += (ev.getY(p) - edicionY) / escala;
                edicionX = ev.getX(p);
                edicionY = ev.getY(p);
                colocar();
                break;
            }
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                punteroEdicion = -1;
                zonaArrastre = null;
                punteroZona = -1;
                break;
        }
    }

    private void deslizar(float x) {
        RectF r = zonaArrastre.r;
        zonaArrastre.deslizador.valor(limitar((x - r.left) / r.width(), 0, 1));
        colocar();
    }

    private void entrarEditor() {
        vibrar();
        soltarTodo();
        editando = true;
        elegido = null;
        eligiendo = false;
    }

    private void salirEditor() {
        paginaCamara = false;
        paginaZona = false;
        editando = false;
        eligiendo = false;
        elegido = null;
        punteroEdicion = -1;
        zonaArrastre = null;
        guardarAjustes();
        guardarExtras();
    }

    private void cambiarDiseno() {
        List<String> temas = PersonalizacionControles.temas(getContext());
        int i = temas.indexOf(tema);
        tema = temas.get((i + 1) % temas.size());
        ajustes.edit().putString("tema", tema).apply();
        plegarExtras();
        recargar(String.format(Textos.t(Textos.DISENO), tema));
        elegido = null;
    }

    private void restablecer() {
        if (elegido != null) {
            elegido.ajusteX = elegido.ajusteY = 0;
            elegido.ajusteEscala = 1;
        } else {
            for (Control c : controles) {
                if (c.extra != null) continue;
                c.ajusteX = c.ajusteY = 0;
                c.ajusteEscala = 1;
            }
            tamano = 1;
        }
        colocar();
    }

    // ---- los botones extra: se guardan aparte ("extras", JSON), con su sitio en unidades de la disposicion ----

    private void cargarExtras() {
        extras.clear();
        try {
            JSONArray lista = new JSONArray(ajustes.getString("extras", "[]"));
            for (int i = 0; i < lista.length(); i++) {
                JSONObject o = lista.getJSONObject(i);
                Extra e = new Extra();
                e.id = o.getString("id");
                e.disposicion = o.isNull("disposicion") ? null : o.optString("disposicion", null);
                JSONArray t = o.optJSONArray("teclas");
                e.teclas = new int[t == null ? 0 : t.length()];
                for (int k = 0; k < e.teclas.length; k++) e.teclas[k] = t.getInt(k);
                e.mascara = o.optInt("mascara");
                e.alternar = o.optBoolean("alternar");
                e.x = (float) o.optDouble("x", 480);
                e.y = (float) o.optDouble("y", 270);
                e.escala = (float) o.optDouble("escala", 1);
                e.etiqueta = o.optString("etiqueta", "?");
                extras.add(e);
            }
        } catch (Exception e) {
            Log.e("reSA", "mando tactil: botones extra", e);
        }
    }

    private void guardarExtras() {
        plegarExtras();
        JSONArray lista = new JSONArray();
        try {
            for (Extra e : extras) {
                JSONObject o = new JSONObject();
                o.put("id", e.id);
                o.put("disposicion", e.disposicion == null ? JSONObject.NULL : e.disposicion);
                JSONArray t = new JSONArray();
                for (int k : e.teclas) t.put(k);
                o.put("teclas", t);
                o.put("mascara", e.mascara);
                o.put("alternar", e.alternar);
                o.put("x", e.x);
                o.put("y", e.y);
                o.put("escala", e.escala);
                o.put("etiqueta", e.etiqueta);
                lista.put(o);
            }
        } catch (Exception e) {
            Log.e("reSA", "mando tactil: guardar botones extra", e);
        }
        ajustes.edit().putString("extras", lista.toString()).putBoolean("fps", mostrarFps).apply();
    }

    /** Lo que el editor movio en los controles de los extras pasa a los extras. */
    private void plegarExtras() {
        for (Control c : controles) {
            if (c.extra == null) continue;
            c.extra.x = c.x + c.ajusteX;
            c.extra.y = c.y + c.ajusteY;
            c.extra.escala = c.ajusteEscala;
            c.x = c.extra.x;
            c.y = c.extra.y;
            c.ajusteX = c.ajusteY = 0;
        }
    }

    private List<Control> controlesExtra(String nombre) {
        List<Control> lista = new ArrayList<>();
        for (Extra e : extras) {
            if (e.disposicion != null && !e.disposicion.equals(nombre)) continue;
            Control c = new Control();
            c.extra = e;
            c.accion = e.id;
            c.tipo = BOTON;
            c.boton = SIN_BOTON;
            c.x = e.x;
            c.y = e.y;
            c.tam = 62;
            c.anchoHit = c.altoHit = 72;
            c.ajusteEscala = e.escala;
            lista.add(c);
        }
        return lista;
    }

    /** La disposicion de nuevo, con los extras de ahora; el elegido sigue elegido si era un extra. */
    private void rehacer() {
        Extra antes = elegido != null ? elegido.extra : null;
        String actual = disposicion;
        disposicion = "\u0000";
        boolean seguia = editando;
        cambiar(actual);
        editando = seguia;
        elegido = null;
        if (antes != null) for (Control c : controles) if (c.extra == antes) elegido = c;
        invalidate();
    }

    private void crearExtra() {
        if (teclasElegidas.isEmpty() && botonesElegidos.isEmpty()) return;
        plegarExtras();
        Extra e = new Extra();
        e.id = "extra" + System.currentTimeMillis();
        e.disposicion = base(disposicion);
        e.teclas = new int[teclasElegidas.size()];
        for (int k = 0; k < e.teclas.length; k++) e.teclas[k] = teclasElegidas.get(k);
        for (int b : botonesElegidos) e.mascara |= BOTONES_MANDO[b][1] == ES_L2 ? BIT_L2
            : BOTONES_MANDO[b][1] == ES_R2 ? BIT_R2 : 1 << BOTONES_MANDO[b][1];
        e.etiqueta = etiquetaSeleccion();
        e.x = getWidth() / 2f / escala;
        e.y = 330;
        extras.add(e);
        eligiendo = false;
        guardarExtras();
        Control nuevo = null;
        rehacer();
        for (Control c : controles) if (c.extra == e) nuevo = c;
        elegido = nuevo;
    }

    private void borrarExtra(Extra e) {
        plegarExtras();
        extras.remove(e);
        elegido = null;
        guardarExtras();
        rehacer();
        elegido = null;
    }

    // ---- lo que se puede pulsar con un boton extra ----

    /** Teclas de PC: nombre y codigo virtual de Windows (el que preguntan los CLEO con 0AB0). */
    private static final Object[][] TECLAS_PC;
    static {
        List<Object[]> t = new ArrayList<>();
        for (char c = 'A'; c <= 'Z'; c++) t.add(new Object[] {String.valueOf(c), (int) c});
        for (char c = '0'; c <= '9'; c++) t.add(new Object[] {String.valueOf(c), (int) c});
        for (int f = 1; f <= 12; f++) t.add(new Object[] {"F" + f, 0x6F + f});
        Object[][] otras = {
            {"Enter", 0x0D}, {"Space", 0x20}, {"Tab", 0x09}, {"Shift", 0x10}, {"Ctrl", 0x11}, {"Alt", 0x12},
            {"Backspace", 0x08}, {"Esc", 0x1B}, {"Insert", 0x2D}, {"Delete", 0x2E}, {"Home", 0x24}, {"End", 0x23},
            {"PgUp", 0x21}, {"PgDn", 0x22}, {"←", 0x25}, {"↑", 0x26}, {"→", 0x27}, {"↓", 0x28},
            {"Num+", 0x6B}, {"Num-", 0x6D}, {"Num*", 0x6A}, {"Num/", 0x6F},
            {"Num0", 0x60}, {"Num1", 0x61}, {"Num2", 0x62}, {"Num3", 0x63}, {"Num4", 0x64}, {"Num5", 0x65},
            {"Num6", 0x66}, {"Num7", 0x67}, {"Num8", 0x68}, {"Num9", 0x69},
        };
        t.addAll(Arrays.asList(otras));
        TECLAS_PC = t.toArray(new Object[0][]);
    }

    /** Botones del mando: nombre y SDL_GameControllerButton (o ES_L2, ES_R2). */
    private static final int[][] BOTONES_MANDO = {
        {0, A}, {1, B}, {2, X}, {3, Y}, {4, L1}, {5, R1}, {6, ES_L2}, {7, ES_R2}, {8, L3}, {9, R3}, {10, BACK},
        {11, START}, {12, ARRIBA}, {13, ABAJO}, {14, IZQUIERDA}, {15, DERECHA},
    };
    private static final String[] NOMBRES_MANDO = {
        "A", "B", "X", "Y", "L1", "R1", "L2", "R2", "L3", "R3", "Select", "Start", "D↑", "D↓", "D←", "D→",
    };

    private String etiquetaSeleccion() {
        StringBuilder b = new StringBuilder();
        for (int k : teclasElegidas) {
            if (b.length() > 0) b.append('+');
            b.append(nombreTecla(k));
        }
        for (int m : botonesElegidos) {
            if (b.length() > 0) b.append('+');
            b.append(NOMBRES_MANDO[m]);
        }
        return b.toString();
    }

    private static String nombreTecla(int vk) {
        for (Object[] t : TECLAS_PC) if ((int) t[1] == vk) return (String) t[0];
        return String.format(Locale.ROOT, "%02X", vk);
    }

    /** Una tecla de PC para los CLEO (0AB0 en cleo.cpp). */
    private void teclaCleo(int vk, boolean abajo) {
        try { nativeTecla(vk, abajo); } catch (UnsatisfiedLinkError e) { /* libmain.so aun no */ }
    }

    private static float limitar(float v, float min, float max) { return Math.max(min, Math.min(max, v)); }

    // ---- cada fotograma: el contexto del juego y el estado al mando ----

    private void fotograma() {
        long ahora = System.currentTimeMillis();
        if (mostrarFps && ahora - ultimoFps > 500) {
            ultimoFps = ahora;
            try { fps = nativeFps(); } catch (UnsatisfiedLinkError e) { fps = 0; }
            invalidate();
        }
        if (ahora - ultimoContexto > 150) {
            ultimoContexto = ahora;
            int contexto = 0, clase = 0;
            try {
                contexto = nativeContexto();
                clase = nativeArma();
                int idioma = nativeIdioma();
                if (idioma >= 0 && idioma != Textos.idioma) { Textos.idioma = idioma; invalidate(); }
            } catch (UnsatisfiedLinkError e) { /* libmain.so aun no */ }
            String nombre = contexto > 0 && contexto < DISPOSICIONES.length ? DISPOSICIONES[contexto] : null;
            // con arma, la disposicion depende de su clase (el boton de ataque); el coche, de si lleva suspension hidraulica
            // y los vehiculos, de lo que tienen (sirena, mision, nitro...)
            cambiar(nombre != null && !"on_foot".equals(nombre) && !"cutscenes".equals(nombre) && !"map".equals(nombre)
                && !"lowrider".equals(nombre) ? nombre + "#" + clase : nombre);
            int hace = -1;
            try { nativeHud(hudDerecha); hace = nativePadHace(); } catch (UnsatisfiedLinkError e) { /* libmain.so aun no */ }
            boolean ocultar = ocultarConMando && !editando
                && Math.max(hace >= 0 ? ahora - hace : 0, ultimoTecladoMs) > ultimoToqueMs;
            if (ocultar != ocultos) { ocultos = ocultar; invalidate(); }
        }
        Arrays.fill(ejes, 0);
        int botones = 0, apagar = 0, dx = 0, dy = 0;
        boolean apuntando = false, raton = camaraTactil, flechas = false;  // flechas: unas mueven el stick derecho
        if (!editando) {
            for (Control c : controles) {
                if (c.tipo == STICK || c.tipo == STICK_DINAMICO) {
                    if (c.puntero >= 0) stick(c);
                    continue;
                }
                if (c.tipo == CAMARA) continue;
                if (c.extra != null) {
                    boolean p = c.extra.alternar ? c.extraActivo : c.puntero >= 0 || c.hastaMs > ahora;
                    if (p != c.teclasAbajo) {
                        c.teclasAbajo = p;
                        for (int k : c.extra.teclas) teclaCleo(k, p);
                    }
                    if (p) {
                        botones |= c.extra.mascara & ~(BIT_L2 | BIT_R2);
                        if ((c.extra.mascara & BIT_L2) != 0) ejes[GATILLO_L] = 1;
                        if ((c.extra.mascara & BIT_R2) != 0) ejes[GATILLO_R] = 1;
                    }
                    continue;
                }
                // "release": solo al levantar el dedo; el resto mientras esta abajo, y una pulsacion corta minima
                boolean pulsado = conmuta(c) ? c.extraActivo
                    : c.soltar ? c.puntero < 0 && c.hastaMs > ahora : c.puntero >= 0 || c.hastaMs > ahora;
                if (pulsado && alternable(c.accion)) apuntando = true;
                if (!pulsado) continue;
                // el hueco entre dos toques rapidos, y la mitad suelta de cada toque de un boton "repeat": el bit sale
                // apagado aunque otro boton lo pulse (pedalear sostenido y pedalear rapido son el mismo boton A)
                boolean hueco = c.pausaHastaMs > ahora
                    || (c.repetir && c.puntero >= 0 && ((ahora - c.desdeMs) / REPETIR_MS) % 2 == 1);
                if (hueco) {
                    if (c.boton >= 0) apagar |= 1 << c.boton;
                    continue;
                }
                switch (c.boton) {
                    case TECLA_ESC: break;  // ya se mando como tecla al pulsar
                    case ES_L2: ejes[GATILLO_L] = 1; break;
                    case ES_R2: ejes[GATILLO_R] = 1; break;
                    case STICK_ADELANTE: ejes[EJE_LY] = -1; break;
                    case STICK_ATRAS: ejes[EJE_LY] = 1; break;
                    case AMBOS_GATILLOS: ejes[GATILLO_L] = 1; ejes[GATILLO_R] = 1; break;
                    case STICK_IZQUIERDA: ejes[EJE_LX] = -1; break;
                    case STICK_DERECHA: ejes[EJE_LX] = 1; break;
                    case STICKS_ARRIBA: ejes[EJE_LY] = ejes[EJE_RY] = -1; flechas = true; break;
                    case STICKS_ABAJO: ejes[EJE_LY] = ejes[EJE_RY] = 1; flechas = true; break;
                    case STICKS_IZQUIERDA: ejes[EJE_LX] = ejes[EJE_RX] = -1; flechas = true; break;
                    case STICKS_DERECHA: ejes[EJE_LX] = ejes[EJE_RX] = 1; flechas = true; break;
                    case DERECHO_ARRIBA: ejes[EJE_RY] = -1; flechas = true; break;
                    case DERECHO_ABAJO: ejes[EJE_RY] = 1; flechas = true; break;
                    case DERECHO_IZQUIERDA: ejes[EJE_RX] = -1; flechas = true; break;
                    case DERECHO_DERECHA: ejes[EJE_RX] = 1; flechas = true; break;
                    case MAPA_ACERCAR: zoomMapa(true, ahora); break;
                    case MAPA_ALEJAR: zoomMapa(false, ahora); break;
                    default: botones |= 1 << c.boton;
                }
            }
            // apuntando con "fijar objetivo", el deslizamiento es el stick derecho (cambia de objetivo); si no, la camara
            // gira como con un raton: lo deslizado, sin aceleracion ni saltos entre fotogramas
            raton = camaraTactil && !(apuntando && apuntadoFijo);
            if (invertirY) camaraDY = -camaraDY;
            // suavizado: media movil de lo deslizado (lo que se retrasa sale en los fotogramas siguientes, nada se pierde)
            suaveX = suaveX * suavizado + camaraDX * (1 - suavizado);
            suaveY = suaveY * suavizado + camaraDY * (1 - suavizado);
            camaraDX = suaveX;
            camaraDY = suaveY * sensVertical;
            // apuntando con un arma, la sensibilidad de apuntar (mas fina para afinar el tiro)
            float sens = sensibilidad * (apuntando ? sensApuntar : 1);
            if (raton) {
                float u = 2.4f * sens / Math.max(1, escala);
                restoX += camaraDX * u;
                restoY += camaraDY * u;
                dx = (int) restoX;
                dy = (int) restoY;
                restoX -= dx;
                restoY -= dy;
            } else if (!flechas) {
                // (con unas flechas pulsadas el stick derecho es suyo: la camara no se lo quita)
                float k = 0.09f * sens / Math.max(1, escala);
                ejes[EJE_RX] = limitar(camaraDX * k, -1, 1);
                ejes[EJE_RY] = limitar(camaraDY * k, -1, 1);
            }
        }
        camaraDX = camaraDY = 0;
        for (Control c : controles) if (!editando && c.dobleBoton >= 0 && c.dobleHasta > ahora) botones |= 1 << c.dobleBoton;
        botones &= ~apagar;
        try {
            nativeEstado(ejes, botones);
            nativeCamara(dx, dy, raton);
        } catch (UnsatisfiedLinkError e) { /* libmain.so aun no */ }
        postOnAnimation(this::fotograma);
    }

    /** El stick: zona muerta y respuesta suave cerca del centro; a fondo, correr. */
    private void stick(Control c) {
        float alcance = c.radio * 1.1f;
        float x = (c.dedoX - c.origenX) / alcance, y = (c.dedoY - c.origenY) / alcance;
        float m = (float) Math.hypot(x, y);
        if (m < zonaMuerta) return;
        float util = Math.min(1, (m - zonaMuerta) / (1 - zonaMuerta));
        float f = util / m;
        ejes[EJE_LX] = x * f;
        ejes[EJE_LY] = y * f;
    }

    // ---- dibujo ----

    @Override protected void onDraw(Canvas lienzo) {
        long ahora = System.currentTimeMillis();
        if (editando) lienzo.drawColor(0x99000000);
        for (Control c : ocultos ? java.util.Collections.<Control>emptyList() : controles) {
            boolean activo = c.puntero >= 0 || c.hastaMs > ahora || (c.extra == null && c.extraActivo);
            if (c.tipo == CAMARA) {
                // zona invisible; en el editor se ve su marco
                if (!editando) continue;
                pintura.setColorFilter(null);
                pintura.setStyle(Paint.Style.STROKE);
                pintura.setStrokeWidth(Math.max(1, 1.5f * escala));
                pintura.setColor(c == elegido ? acento : borde);
                lienzo.drawRoundRect(c.hit, 14 * escala, 14 * escala, pintura);
                pintura.setStyle(Paint.Style.FILL);
                continue;
            }
            float x = c.cx, y = c.cy;
            if ((c.tipo == STICK || c.tipo == STICK_DINAMICO) && c.puntero >= 0) { x = c.origenX; y = c.origenY; }
            boolean marcado = activo || (editando && c == elegido);
            if (c.extra != null) {
                dibujarExtra(lienzo, c, x, y, activo || c.extraActivo);
                continue;
            }
            if (c.completo) {
                dibujarCompleto(lienzo, c, x, y, activo);
                continue;
            }
            // como el Touch Lab: carcasa, borde y glifo del tema; en acento mientras se pulsa
            pintura.setColorFilter(null);
            pintura.setStyle(Paint.Style.FILL);
            pintura.setColor(marcado ? acento : carcasa);
            pintura.setAlpha(Math.round(marcado ? 235 : opacidad * 255));
            forma(lienzo, c, x, y, c.radio);
            pintura.setStyle(Paint.Style.STROKE);
            pintura.setStrokeWidth(Math.max(1, (editando && c == elegido ? 2.4f : 1.2f) * escala));
            pintura.setColor(marcado ? acento : borde);
            pintura.setAlpha(marcado ? 255 : Math.round(170 * Math.max(opacidad, 0.5f)));
            forma(lienzo, c, x, y, c.radio);
            pintura.setStyle(Paint.Style.FILL);
            int colorGlifo = marcado ? (Color.luminance(acento) >= .18f ? Color.BLACK : Color.WHITE) : glifo;
            if (c.icono != null) {
                pintura.setColor(Color.WHITE);
                pintura.setAlpha(Math.round(255 * Math.max(opacidad, marcado ? 1 : 0.4f)));
                pintura.setColorFilter(new PorterDuffColorFilter(colorGlifo, PorterDuff.Mode.SRC_IN));
                destino.set(x - c.radio, y - c.radio, x + c.radio, y + c.radio);
                lienzo.drawBitmap(c.icono, null, destino, pintura);
                pintura.setColorFilter(null);
            }
            if (c.tipo == STICK || c.tipo == STICK_DINAMICO) {
                float dx = c.puntero >= 0 ? c.dedoX - x : 0, dy = c.puntero >= 0 ? c.dedoY - y : 0;
                float m = (float) Math.hypot(dx, dy);
                if (m > c.radio) { dx *= c.radio / m; dy *= c.radio / m; }
                pintura.setColor(colorGlifo);
                lienzo.drawCircle(x + dx * .62f, y + dy * .62f, c.radio * .26f, pintura);
            }
        }
        dibujarFps(lienzo);
        if (conEditor()) dibujarEditor(lienzo);
        if (aviso != null && ahora < avisoHasta) {
            lienzo.drawText(aviso, getWidth() / 2f, getHeight() - 30 * escala, texto);
            postInvalidateOnAnimation();
        }
        if (ahora < ultimoPulso()) postInvalidateOnAnimation();
    }

    /** Un boton del diseno nuevo: la imagen tal cual; pulsado, mas claro y un poco hundido. */
    private void dibujarCompleto(Canvas lienzo, Control c, float x, float y, boolean activo) {
        boolean stick = c.tipo == STICK || c.tipo == STICK_DINAMICO;
        float r = c.radio * (activo && !stick ? 0.93f : 1f);
        pintura.setStyle(Paint.Style.FILL);
        pintura.setColor(Color.WHITE);
        pintura.setAlpha(Math.round(255 * (activo ? 1 : opacidad)));
        pintura.setColorFilter(activo && !stick ? iluminar : null);
        // sin deformar: la imagen entra en el cuadrado del boton
        float w = c.icono.getWidth(), h = c.icono.getHeight(), k = Math.min(2 * r / w, 2 * r / h);
        destino.set(x - w * k / 2, y - h * k / 2, x + w * k / 2, y + h * k / 2);
        lienzo.drawBitmap(c.icono, null, destino, pintura);
        pintura.setColorFilter(null);
        if (editando && c == elegido) {
            pintura.setStyle(Paint.Style.STROKE);
            pintura.setStrokeWidth(Math.max(1, 2.4f * escala));
            pintura.setColor(acento);
            lienzo.drawCircle(x, y, c.radio * 1.04f, pintura);
            pintura.setStyle(Paint.Style.FILL);
        }
        if (stick) {
            float dx = c.puntero >= 0 ? c.dedoX - x : 0, dy = c.puntero >= 0 ? c.dedoY - y : 0;
            float m = (float) Math.hypot(dx, dy);
            if (m > c.radio) { dx *= c.radio / m; dy *= c.radio / m; }
            float px = x + dx * .62f, py = y + dy * .62f, pr = c.radio * .42f;
            pintura.setAlpha(255);
            if (pomo != null) {
                destino.set(px - pr, py - pr, px + pr, py + pr);
                lienzo.drawBitmap(pomo, null, destino, pintura);
            } else {
                lienzo.drawCircle(px, py, c.radio * .26f, pintura);
            }
        }
    }

    /** Un boton extra: placa redonda del tema con su nombre (las teclas o botones que pulsa). */
    private void dibujarExtra(Canvas lienzo, Control c, float x, float y, boolean marcado) {
        float r = c.radio;
        pintura.setColorFilter(null);
        pintura.setStyle(Paint.Style.FILL);
        pintura.setColor(marcado ? acento : carcasa);
        pintura.setAlpha(Math.round(marcado ? 240 : opacidad * 255));
        lienzo.drawCircle(x, y, r, pintura);
        pintura.setStyle(Paint.Style.STROKE);
        pintura.setStrokeWidth(Math.max(1, (editando && c == elegido ? 3f : 2.2f) * escala));
        pintura.setColor(editando && c == elegido ? acento : borde);
        pintura.setAlpha(255);
        lienzo.drawCircle(x, y, r, pintura);
        pintura.setStyle(Paint.Style.FILL);
        // el nombre, que quepa
        String etiqueta = c.extra.etiqueta;
        float tam = 15 * escala;
        texto.setTextSize(tam);
        texto.setFakeBoldText(true);
        float ancho = texto.measureText(etiqueta);
        if (ancho > r * 1.6f) {
            tam *= r * 1.6f / ancho;
            texto.setTextSize(tam);
        }
        texto.setColor(marcado ? (Color.luminance(acento) >= .18f ? Color.BLACK : Color.WHITE) : Color.WHITE);
        texto.setAlpha(Math.round(255 * Math.max(opacidad, marcado ? 1 : 0.5f)));
        lienzo.drawText(etiqueta, x, y + tam * 0.36f, texto);
        if (c.extra.alternar && c.extraActivo) lienzo.drawCircle(x, y - r * 0.62f, 3.5f * escala, texto);
        restaurarTexto();
    }

    private void restaurarTexto() {
        texto.setTextSize(13 * escala);
        texto.setFakeBoldText(false);
        texto.setColor(Color.WHITE);
        texto.setTextAlign(Paint.Align.CENTER);
    }

    // ---- el editor ----

    private static final int FONDO_BARRA = 0xEB101310, FONDO_TARJETA = 0xEB161A16, FONDO_PILDORA = 0xFF283028,
        GRIS = 0xFFB4BDB0;

    /** Un boton del editor: se coloca en la fila (flujo) y se dibuja despues. */
    private static final class Pildora {
        final String texto;
        final boolean destacada;
        final Runnable accion;
        final RectF r = new RectF();

        Pildora(String texto, boolean destacada, Runnable accion) {
            this.texto = texto;
            this.destacada = destacada;
            this.accion = accion;
        }
    }

    private float anchoPildora(String t, float relleno) {
        texto.setTextSize(13 * escala);
        return texto.measureText(t) + 2 * relleno;
    }

    /** Coloca las pildoras de izquierda a derecha desde (x, y), con salto de fila; devuelve el fondo de la ultima. */
    private float fluir(List<Pildora> lista, float x, float y, float ancho, float alto, float relleno) {
        float cx = x, cy = y, hueco = 6 * escala;
        for (Pildora p : lista) {
            float w = anchoPildora(p.texto, relleno);
            if (cx > x && cx + w > x + ancho) {
                cx = x;
                cy += alto + hueco;
            }
            p.r.set(cx, cy, cx + w, cy + alto);
            cx += w + hueco;
        }
        return lista.isEmpty() ? y : cy + alto;
    }

    private void pintarPildoras(Canvas lienzo, List<Pildora> lista) {
        for (Pildora p : lista) {
            float radio = p.r.height() / 2;
            fondo.setStyle(Paint.Style.FILL);
            fondo.setColor(p.destacada ? acento : FONDO_PILDORA);
            lienzo.drawRoundRect(p.r, radio, radio, fondo);
            fondo.setStyle(Paint.Style.STROKE);
            fondo.setStrokeWidth(Math.max(1, escala));
            fondo.setColor(p.destacada ? acento : borde);
            fondo.setAlpha(p.destacada ? 255 : 150);
            lienzo.drawRoundRect(p.r, radio, radio, fondo);
            fondo.setAlpha(255);
            texto.setTextSize(13 * escala);
            texto.setColor(p.destacada && Color.luminance(acento) >= .18f ? Color.BLACK : Color.WHITE);
            lienzo.drawText(p.texto, p.r.centerX(), p.r.centerY() + 4.6f * escala, texto);
            Zona z = new Zona();
            z.r.set(p.r);
            z.toque = () -> { p.accion.run(); invalidate(); };
            zonas.add(z);
        }
        restaurarTexto();
    }

    /** Una fila con nombre, barra deslizante y valor; frac de 0 a 1. */
    private void filaDeslizador(Canvas lienzo, float l, float y, float ancho, String nombre, float frac, String valor,
                                Deslizador d) {
        float e = escala, cy = y + 17 * e;
        texto.setTextAlign(Paint.Align.LEFT);
        texto.setColor(Color.WHITE);
        lienzo.drawText(nombre, l, cy + 4.6f * e, texto);
        texto.setTextAlign(Paint.Align.RIGHT);
        texto.setColor(GRIS);
        lienzo.drawText(valor, l + ancho, cy + 4.6f * e, texto);
        float x0 = l + 118 * e, x1 = l + ancho - 56 * e, xf = x0 + (x1 - x0) * limitar(frac, 0, 1);
        fondo.setStyle(Paint.Style.FILL);
        fondo.setColor(0xFF3A423A);
        lienzo.drawRoundRect(x0, cy - 2.5f * e, x1, cy + 2.5f * e, 2.5f * e, 2.5f * e, fondo);
        fondo.setColor(acento);
        lienzo.drawRoundRect(x0, cy - 2.5f * e, xf, cy + 2.5f * e, 2.5f * e, 2.5f * e, fondo);
        fondo.setColor(Color.WHITE);
        lienzo.drawCircle(xf, cy, 9 * e, fondo);
        Zona z = new Zona();
        z.r.set(x0, y, x1, y + 34 * e);
        z.deslizador = f -> { d.valor(f); invalidate(); };
        zonas.add(z);
        restaurarTexto();
    }

    private void avisarReinicio() {
        aviso = Textos.t(Textos.AL_REINICIAR);
        avisoHasta = System.currentTimeMillis() + 4000;
    }

    private static String porcentaje(float v) { return Math.round(v * 100) + "%"; }

    private String nombreControl(Control c) {
        if (c.extra != null) return Textos.t(Textos.BOTON_EXTRA) + ": " + c.extra.etiqueta;
        JSONObject a = acciones.get(c.accion);
        return a != null ? a.optString("label", c.accion) : c.accion;
    }

    private void dibujarEditor(Canvas lienzo) {
        if (!editando) {
            // el boton de editar, discreto arriba en el centro
            pintura.setColorFilter(null);
            pintura.setColor(carcasa);
            pintura.setAlpha(Math.round(opacidad * 200));
            lienzo.drawCircle(botonEditar.centerX(), botonEditar.centerY(), botonEditar.width() / 2, pintura);
            if (iconoEditar != null) {
                pintura.setColor(Color.WHITE);
                pintura.setAlpha(Math.round(255 * Math.max(opacidad, 0.5f)));
                pintura.setColorFilter(new PorterDuffColorFilter(glifo, PorterDuff.Mode.SRC_IN));
                lienzo.drawBitmap(iconoEditar, null, botonEditar, pintura);
                pintura.setColorFilter(null);
            }
            return;
        }
        zonas.clear();
        float e = escala, ancho = getWidth();
        // la barra de arriba: titulo y ayuda a la izquierda, acciones a la derecha
        fondo.setStyle(Paint.Style.FILL);
        fondo.setColor(FONDO_BARRA);
        lienzo.drawRect(0, 0, ancho, 56 * e, fondo);
        fondo.setColor(acento);
        lienzo.drawRect(0, 56 * e - Math.max(1, 1.5f * e), ancho, 56 * e, fondo);
        texto.setTextAlign(Paint.Align.LEFT);
        texto.setTextSize(15 * e);
        texto.setFakeBoldText(true);
        lienzo.drawText(String.format(Textos.t(Textos.TITULO), base(disposicion).replace('_', ' ')), 16 * e, 25 * e, texto);
        texto.setFakeBoldText(false);
        texto.setTextSize(12 * e);
        texto.setColor(GRIS);
        lienzo.drawText(Textos.t(Textos.AYUDA), 16 * e, 44 * e, texto);
        restaurarTexto();
        List<Pildora> barra = new ArrayList<>();
        barra.add(new Pildora(Textos.t(Textos.ANADIR), false, () -> {
            eligiendo = true;
            pestana = 0;
            teclasElegidas.clear();
            botonesElegidos.clear();
            elegido = null;
        }));
        barra.add(new Pildora(String.format(Textos.t(Textos.DISENO), tema), false, this::cambiarDiseno));
        barra.add(new Pildora(Textos.t(Textos.IMPORTAR), false, () -> {
            aviso = Textos.t(Textos.AYUDA_IMPORTAR);
            avisoHasta = System.currentTimeMillis() + 5000;
            if (getContext() instanceof SaActivity) ((SaActivity) getContext()).importarControles();
        }));
        barra.add(new Pildora(Textos.t(Textos.LISTO), true, this::salirEditor));
        float relleno = 14 * e, total = -6 * e;
        for (Pildora p : barra) total += anchoPildora(p.texto, relleno) + 6 * e;
        fluir(barra, ancho - 12 * e - total, 12 * e, total + 1, 32 * e, relleno);
        pintarPildoras(lienzo, barra);
        if (eligiendo) {
            tarjeta.setEmpty();
            dibujarSelector(lienzo);
        } else {
            dibujarTarjeta(lienzo);
        }
    }

    /** Los ajustes: de todos los controles, o del elegido. */
    private void dibujarTarjeta(Canvas lienzo) {
        float e = escala, w = Math.min(470 * e, getWidth() * 0.46f), l = (getWidth() - w) / 2, t = 66 * e;
        float dentro = w - 32 * e;
        List<Pildora> botones = new ArrayList<>();
        int filas;
        if (elegido == null && paginaCamara) {
            // la pagina de la camara: cinco deslizadores (dibujarTarjeta) y sus opciones
            filas = 5;
            botones.add(new Pildora(Textos.t(camaraTactil ? Textos.CAMARA_TACTIL : Textos.CAMARA_STICK), camaraTactil,
                () -> { camaraTactil = !camaraTactil; ajustes.edit().putBoolean("camara_tactil", camaraTactil).apply(); }));
            botones.add(new Pildora(Textos.t(apuntadoFijo ? Textos.APUNTADO_FIJO : Textos.APUNTADO_LIBRE), apuntadoFijo,
                () -> { apuntadoFijo = !apuntadoFijo; ajustes.edit().putBoolean("apuntado_fijo", apuntadoFijo).apply(); }));
            botones.add(new Pildora(String.format(Textos.t(Textos.INVERTIR_Y), Textos.t(invertirY ? Textos.SI : Textos.NO)),
                invertirY, () -> { invertirY = !invertirY; ajustes.edit().putBoolean("invertir_y", invertirY).apply(); }));
            botones.add(new Pildora(Textos.t(Textos.CAMARA_POR_DEFECTO), false, () -> {
                sensibilidad = 1f;
                sensApuntar = 0.7f;
                sensVertical = 1f;
                suavizado = 0f;
                zonaMuerta = ZONA_MUERTA;
            }));
            botones.add(new Pildora(Textos.t(Textos.ZONA_CAMARA), true, () -> paginaZona = true));
            botones.add(new Pildora(Textos.t(Textos.VOLVER), true, () -> paginaCamara = false));
        } else if (elegido == null && paginaZona) {
            // la zona de la camara: tres deslizadores y el recuadro dibujado en la pantalla
            filas = 3;
            botones.add(new Pildora(String.format(Textos.t(Textos.CAMARA_DESDE_BOTONES),
                Textos.t(camaraDesdeBotones ? Textos.SI : Textos.NO)), camaraDesdeBotones, () -> {
                camaraDesdeBotones = !camaraDesdeBotones;
                ajustes.edit().putBoolean("camara_desde_botones", camaraDesdeBotones).apply();
            }));
            botones.add(new Pildora(Textos.t(Textos.CAMARA_POR_DEFECTO), false, () -> {
                zonaIzq = 0.5f;
                zonaArriba = 0f;
                zonaAbajo = 1f;
            }));
            botones.add(new Pildora(Textos.t(Textos.VOLVER), true, () -> { paginaZona = false; paginaCamara = true; }));
        } else if (elegido == null) {
            filas = 3;
            botones.add(new Pildora(Textos.t(Textos.AJUSTES_CAMARA), true, () -> paginaCamara = true));
            botones.add(new Pildora(Textos.t(direccionFlechas ? Textos.DIRECCION_FLECHAS : Textos.DIRECCION_STICK),
                direccionFlechas, () -> {
                    guardarAjustes();
                    direccionFlechas = !direccionFlechas;
                    ajustes.edit().putBoolean("direccion_flechas", direccionFlechas).apply();
                    elegido = null;
                    recargar(Textos.t(direccionFlechas ? Textos.DIRECCION_FLECHAS : Textos.DIRECCION_STICK));
                }));
            botones.add(new Pildora(Textos.t(distribucionMovil ? Textos.DISTRIBUCION_MOVIL : Textos.DISTRIBUCION_RESA),
                distribucionMovil, () -> {
                    guardarAjustes();  // los ajustes de la distribucion de ahora, antes de cambiarla
                    distribucionMovil = !distribucionMovil;
                    ajustes.edit().putBoolean("distribucion_movil", distribucionMovil).apply();
                    elegido = null;
                    recargar(Textos.t(distribucionMovil ? Textos.DISTRIBUCION_MOVIL : Textos.DISTRIBUCION_RESA));
                }));
            botones.add(new Pildora(Textos.t(Textos.VIBRACION) + ": " + Textos.t(vibrar ? Textos.SI : Textos.NO),
                vibrar, () -> vibrar = !vibrar));
            botones.add(new Pildora(Textos.t(Textos.FPS) + ": " + Textos.t(mostrarFps ? Textos.SI : Textos.NO),
                mostrarFps, () -> { mostrarFps = !mostrarFps; fps = 0; }));
            botones.add(new Pildora(String.format(Textos.t(Textos.OCULTAR_CON_MANDO),
                Textos.t(ocultarConMando ? Textos.SI : Textos.NO)), ocultarConMando, () -> {
                ocultarConMando = !ocultarConMando;
                ajustes.edit().putBoolean("ocultar_con_mando", ocultarConMando).apply();
            }));
            int resolucion = ajustes.getInt("resolucion", SaActivity.RESOLUCION_INICIAL),
                limite = ajustes.getInt("limite", SaActivity.LIMITE_INICIAL);
            botones.add(new Pildora(String.format(Textos.t(Textos.RESOLUCION), resolucion), false, () -> {
                int[] pasos = {100, 85, 75, 67, 50};
                int i = 0;
                while (i < pasos.length && pasos[i] != resolucion) i++;
                ajustes.edit().putInt("resolucion", pasos[(i + 1) % pasos.length]).apply();
                avisarReinicio();
            }));
            botones.add(new Pildora(String.format(Textos.t(Textos.LIMITE), limite), limite > 30, () -> {
                // 40 cabe justo en una pantalla de 120 Hz (cada fotograma, 3 refrescos); 45, en una de 90 Hz
                int[] pasos = SaActivity.LIMITES;
                int i = 0;
                while (i < pasos.length && pasos[i] != limite) i++;
                ajustes.edit().putInt("limite", pasos[(i + 1) % pasos.length]).apply();
                avisarReinicio();
            }));
            botones.add(new Pildora(Textos.t(Textos.RESTABLECER_TODO), false, this::restablecer));
            botones.add(new Pildora(Textos.t(Textos.MODS), false, () -> {
                if (getContext() instanceof android.app.Activity)
                    MenuMods.mostrar((android.app.Activity) getContext());
            }));
            botones.add(new Pildora(Textos.t(Textos.ENVIAR_LOGS), false, () -> {
                if (getContext() instanceof android.app.Activity)
                    InformeFallos.abrirIssue((android.app.Activity) getContext(), "registro enviado desde el juego");
            }));
        } else {
            filas = 1;
            Control c = elegido;
            if (c.extra == null) {
                botones.add(new Pildora(Textos.t(Textos.RESTABLECER), false, this::restablecer));
            } else {
                botones.add(new Pildora(Textos.t(c.extra.alternar ? Textos.MODO_ALTERNAR : Textos.MODO_MANTENER),
                    c.extra.alternar, () -> { c.extra.alternar = !c.extra.alternar; c.extraActivo = false; }));
                botones.add(new Pildora(Textos.t(c.extra.disposicion == null ? Textos.EN_TODAS : Textos.SOLO_AQUI),
                    c.extra.disposicion == null, () -> {
                        plegarExtras();
                        c.extra.disposicion = c.extra.disposicion == null ? base(disposicion) : null;
                        guardarExtras();
                    }));
                botones.add(new Pildora(Textos.t(Textos.ELIMINAR), false, () -> borrarExtra(c.extra)));
            }
        }
        float yBotones = t + 40 * e + filas * 34 * e + 6 * e;
        float fin = fluir(botones, l + 16 * e, yBotones, dentro, 30 * e, 12 * e);
        tarjeta.set(l, t, l + w, fin + 14 * e);
        fondo.setStyle(Paint.Style.FILL);
        fondo.setColor(FONDO_TARJETA);
        lienzo.drawRoundRect(tarjeta, 14 * e, 14 * e, fondo);
        fondo.setStyle(Paint.Style.STROKE);
        fondo.setStrokeWidth(Math.max(1, e));
        fondo.setColor(borde);
        fondo.setAlpha(120);
        lienzo.drawRoundRect(tarjeta, 14 * e, 14 * e, fondo);
        fondo.setAlpha(255);
        texto.setTextAlign(Paint.Align.LEFT);
        texto.setTextSize(14 * e);
        texto.setFakeBoldText(true);
        lienzo.drawText(elegido == null ? Textos.t(paginaZona ? Textos.ZONA_CAMARA
            : paginaCamara ? Textos.AJUSTES_CAMARA : Textos.TODOS)
            : nombreControl(elegido), l + 16 * e, t + 26 * e, texto);
        restaurarTexto();
        float y = t + 40 * e;
        if (elegido == null && paginaZona) {
            // el recuadro de la zona, sobre toda la pantalla
            marcoZona.setStyle(Paint.Style.FILL);
            marcoZona.setColor(0x2233AAFF);
            float zl = zonaIzq * getWidth(), zt = zonaArriba * getHeight(), zb = zonaAbajo * getHeight();
            lienzo.drawRect(zl, zt, getWidth(), zb, marcoZona);
            marcoZona.setStyle(Paint.Style.STROKE);
            marcoZona.setStrokeWidth(3 * e);
            marcoZona.setColor(0xCC33AAFF);
            lienzo.drawRect(zl, zt, getWidth() - 1.5f * e, zb, marcoZona);
            float x = l + 16 * e, d = 34 * e;
            filaDeslizador(lienzo, x, y, dentro, Textos.t(Textos.ZONA_DESDE), (zonaIzq - 0.3f) / 0.55f,
                Math.round(zonaIzq * 100) + "%", f -> zonaIzq = 0.3f + f * 0.55f);
            filaDeslizador(lienzo, x, y + d, dentro, Textos.t(Textos.ZONA_ARRIBA), zonaArriba / 0.5f,
                Math.round(zonaArriba * 100) + "%", f -> zonaArriba = f * 0.5f);
            filaDeslizador(lienzo, x, y + 2 * d, dentro, Textos.t(Textos.ZONA_ABAJO), (zonaAbajo - 0.5f) / 0.5f,
                Math.round(zonaAbajo * 100) + "%", f -> zonaAbajo = 0.5f + f * 0.5f);
        } else if (elegido == null && paginaCamara) {
            float x = l + 16 * e, d = 34 * e;
            filaDeslizador(lienzo, x, y, dentro, Textos.t(Textos.CAMARA), (sensibilidad - 0.2f) / 3.8f,
                porcentaje(sensibilidad), f -> sensibilidad = 0.2f + f * 3.8f);
            filaDeslizador(lienzo, x, y + d, dentro, Textos.t(Textos.SENS_APUNTAR), (sensApuntar - 0.2f) / 1.3f,
                porcentaje(sensApuntar), f -> sensApuntar = 0.2f + f * 1.3f);
            filaDeslizador(lienzo, x, y + 2 * d, dentro, Textos.t(Textos.SENS_VERTICAL), (sensVertical - 0.4f) / 1.1f,
                porcentaje(sensVertical), f -> sensVertical = 0.4f + f * 1.1f);
            filaDeslizador(lienzo, x, y + 3 * d, dentro, Textos.t(Textos.SUAVIZADO), suavizado / 0.8f,
                porcentaje(suavizado / 0.8f), f -> suavizado = f * 0.8f);
            filaDeslizador(lienzo, x, y + 4 * d, dentro, Textos.t(Textos.ZONA_MUERTA), zonaMuerta / 0.35f,
                porcentaje(zonaMuerta), f -> zonaMuerta = f * 0.35f);
        } else if (elegido == null) {
            filaDeslizador(lienzo, l + 16 * e, y, dentro, Textos.t(Textos.TAMANO), (tamano - 0.6f) / 1.0f,
                porcentaje(tamano), f -> tamano = 0.6f + f);
            filaDeslizador(lienzo, l + 16 * e, y + 34 * e, dentro, Textos.t(Textos.OPACIDAD), (opacidad - 0.2f) / 0.8f,
                porcentaje(opacidad), f -> opacidad = 0.2f + f * 0.8f);
            filaDeslizador(lienzo, l + 16 * e, y + 68 * e, dentro, Textos.t(Textos.HUD_DERECHA), hudDerecha,
                Math.round(hudDerecha * 100) + "%", f -> {
                    hudDerecha = f;
                    ajustes.edit().putFloat("hud_derecha", f).apply();
                    try { nativeHud(f); } catch (UnsatisfiedLinkError err) { /* libmain.so aun no */ }
                });
        } else {
            Control c = elegido;
            filaDeslizador(lienzo, l + 16 * e, y, dentro, Textos.t(Textos.TAMANO), (c.ajusteEscala - 0.5f) / 1.5f,
                porcentaje(c.ajusteEscala), f -> c.ajusteEscala = 0.5f + f * 1.5f);
        }
        pintarPildoras(lienzo, botones);
    }

    /** El selector de un boton nuevo: teclas de PC (para los CLEO) y botones del mando, varios a la vez. */
    private void dibujarSelector(Canvas lienzo) {
        float e = escala, w = Math.min(getWidth() * 0.9f, 1000 * e), l = (getWidth() - w) / 2, t = 66 * e;
        float b = getHeight() - 10 * e;
        RectF caja = new RectF(l, t, l + w, b);
        fondo.setStyle(Paint.Style.FILL);
        fondo.setColor(FONDO_TARJETA);
        lienzo.drawRoundRect(caja, 14 * e, 14 * e, fondo);
        // lo de debajo no se toca mientras esta abierto
        Zona tapa = new Zona();
        tapa.r.set(caja);
        tapa.toque = () -> { };
        zonas.add(tapa);
        texto.setTextAlign(Paint.Align.LEFT);
        texto.setTextSize(16 * e);
        texto.setFakeBoldText(true);
        lienzo.drawText(Textos.t(Textos.NUEVO_BOTON), l + 18 * e, t + 28 * e, texto);
        texto.setFakeBoldText(false);
        texto.setTextSize(12 * e);
        texto.setColor(GRIS);
        lienzo.drawText(Textos.t(Textos.AYUDA_NUEVO), l + 18 * e, t + 47 * e, texto);
        restaurarTexto();
        List<Pildora> pestanas = new ArrayList<>();
        pestanas.add(new Pildora(Textos.t(Textos.TECLAS), pestana == 0, () -> pestana = 0));
        pestanas.add(new Pildora(Textos.t(Textos.MANDO), pestana == 1, () -> pestana = 1));
        float y = fluir(pestanas, l + 18 * e, t + 58 * e, w - 36 * e, 30 * e, 16 * e) + 12 * e;
        pintarPildoras(lienzo, pestanas);
        List<Pildora> fichas = new ArrayList<>();
        if (pestana == 0) {
            for (Object[] tecla : TECLAS_PC) {
                int vk = (int) tecla[1];
                fichas.add(new Pildora((String) tecla[0], teclasElegidas.contains(vk), () -> {
                    if (teclasElegidas.contains(vk)) teclasElegidas.remove(Integer.valueOf(vk));
                    else if (teclasElegidas.size() + botonesElegidos.size() < 4) teclasElegidas.add(vk);
                }));
            }
        } else {
            for (int i = 0; i < NOMBRES_MANDO.length; i++) {
                int m = i;
                fichas.add(new Pildora(NOMBRES_MANDO[i], botonesElegidos.contains(m), () -> {
                    if (botonesElegidos.contains(m)) botonesElegidos.remove(Integer.valueOf(m));
                    else if (teclasElegidas.size() + botonesElegidos.size() < 4) botonesElegidos.add(m);
                }));
            }
        }
        fluir(fichas, l + 18 * e, y, w - 36 * e, 28 * e, 11 * e);
        pintarPildoras(lienzo, fichas);
        // abajo: lo elegido y crear o cancelar
        boolean algo = !teclasElegidas.isEmpty() || !botonesElegidos.isEmpty();
        texto.setTextAlign(Paint.Align.LEFT);
        texto.setColor(algo ? Color.WHITE : GRIS);
        lienzo.drawText(algo ? String.format(Textos.t(Textos.SELECCION), etiquetaSeleccion())
            : Textos.t(Textos.NADA_ELEGIDO), l + 18 * e, b - 24 * e, texto);
        restaurarTexto();
        List<Pildora> fin = new ArrayList<>();
        fin.add(new Pildora(Textos.t(Textos.CANCELAR), false, () -> eligiendo = false));
        fin.add(new Pildora(Textos.t(Textos.CREAR), algo, this::crearExtra));
        float relleno = 18 * e, total = -6 * e;
        for (Pildora p : fin) total += anchoPildora(p.texto, relleno) + 6 * e;
        fluir(fin, l + w - 18 * e - total, b - 46 * e, total + 1, 32 * e, relleno);
        pintarPildoras(lienzo, fin);
    }

    private void dibujarFps(Canvas lienzo) {
        if (!mostrarFps || disposicion == null || editando) return;
        texto.setTextAlign(Paint.Align.LEFT);
        texto.setTextSize(14 * escala);
        texto.setFakeBoldText(true);
        texto.setColor(fps >= 50 ? 0xFF7CD36B : fps >= 27 ? 0xFFF2C230 : 0xFFF26B5B);
        texto.setShadowLayer(3 * escala, 0, 0, Color.BLACK);
        lienzo.drawText(String.format(Locale.ROOT, "%.0f FPS", fps), botonEditar.right + 12 * escala,
            botonEditar.centerY() + 5 * escala, texto);
        texto.clearShadowLayer();
        restaurarTexto();
    }

    private void forma(Canvas lienzo, Control c, float x, float y, float r) {
        if (!c.octogonal) {
            lienzo.drawCircle(x, y, r, pintura);
            return;
        }
        float corte = r * .49f;
        octogono.rewind();
        octogono.moveTo(x - corte, y - r);
        octogono.lineTo(x + corte, y - r);
        octogono.lineTo(x + r, y - corte);
        octogono.lineTo(x + r, y + corte);
        octogono.lineTo(x + corte, y + r);
        octogono.lineTo(x - corte, y + r);
        octogono.lineTo(x - r, y + corte);
        octogono.lineTo(x - r, y - corte);
        octogono.close();
        lienzo.drawPath(octogono, pintura);
    }

    private long ultimoPulso() {
        long m = 0;
        for (Control c : controles) m = Math.max(m, c.hastaMs);
        return m;
    }

    // ---- assets ----

    /** El boton completo del tema para un icono, o null si el diseno no lo tiene (entonces se usa el viejo). */
    private Bitmap completo(String id) {
        if (prefijoCompletos == null) return null;
        if (completos.containsKey(id)) return completos.get(id);
        Bitmap imagen = null;
        try (InputStream in = PersonalizacionControles.abrir(getContext(), prefijoCompletos + id + ".png")) {
            imagen = BitmapFactory.decodeStream(in);
        } catch (Exception e) {
            // no esta en este diseno
        }
        completos.put(id, imagen);
        return imagen;
    }

    private Bitmap icono(String id) throws Exception {
        if (iconos.containsKey(id)) return iconos.get(id);
        // un PNG del jugador con el nombre del icono (Controles/icons/<id>.png) manda sobre el de la app
        Bitmap imagen = PersonalizacionControles.iconoPropio(id);
        JSONObject spec = manifiesto.getJSONObject("icons").optJSONObject(id);
        if (imagen == null && spec != null) {
            try (InputStream in = PersonalizacionControles.abrir(getContext(), spec.getJSONObject("png").getString("256"))) {
                imagen = BitmapFactory.decodeStream(in);
            }
        }
        iconos.put(id, imagen);
        return imagen;
    }

    private JSONObject json(String ruta) throws Exception {
        try (InputStream in = PersonalizacionControles.abrir(getContext(), ruta);
             ByteArrayOutputStream out = new ByteArrayOutputStream()) {
            byte[] buf = new byte[8192];
            for (int n; (n = in.read(buf)) >= 0;) out.write(buf, 0, n);
            return new JSONObject(out.toString(StandardCharsets.UTF_8.name()));
        }
    }
}
