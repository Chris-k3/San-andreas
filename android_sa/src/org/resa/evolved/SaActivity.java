package org.resa.evolved;

import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.view.ViewGroup;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

/**
 * El juego: SDLActivity de SDL2 (ventana, GL ES, entrada, audio y ciclo de vida) sobre libmain.so, el motor de
 * sa_modern. Los argumentos le dicen donde estan los datos del juego.
 */
public final class SaActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle estado) {
        super.onCreate(estado);
        InformeFallos.vigilarExcepciones();
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        // la frecuencia de la pantalla que encaja con el limite de fps (45 -> 90 Hz, 40 -> 120 Hz)
        elegirFrecuencia(getSharedPreferences("mando_tactil", MODE_PRIVATE).getInt("limite", LIMITE_INICIAL));
        if (Build.VERSION.SDK_INT >= 28) {
            // pantalla completa tambien bajo el notch: el juego usa todo el ancho (panoramica)
            getWindow().getAttributes().layoutInDisplayCutoutMode =
                WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        }
        // el mando tactil, encima de la superficie del juego
        if (mLayout != null) {
            mando = new MandoTactil(this);
            mLayout.addView(mando, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        }
    }

    // el informe de fallos: mientras el juego esta delante, la marca de "en marcha" (si sigue al abrir, se cerro mal)
    @Override
    protected void onResume() {
        super.onResume();
        InformeFallos.enMarcha(true);
    }

    @Override
    protected void onPause() {
        InformeFallos.enMarcha(false);
        super.onPause();
    }

    // El motor no puede arrancar dos veces en el mismo proceso: su estado (y la ventana de SDL, "Android only
    // supports one window") sigue vivo. Si Android destruye la actividad, el proceso se va con ella
    @Override
    protected void onDestroy() {
        super.onDestroy();
        android.os.Process.killProcess(android.os.Process.myPid());
    }

    /** Calidad por defecto: pensada para gama media (Helio G99, Mali-G57): 60 fps estables al 67 % de resolucion. */
    static final int LIMITE_INICIAL = 60;
    static final int RESOLUCION_INICIAL = 67;
    /** Los limites que ofrece el editor del mando. */
    static final int[] LIMITES = {30, 40, 45, 60};

    /**
     * Pide a la pantalla la frecuencia mas baja (de 60 Hz para arriba) que sea multiplo exacto del limite de fps, para
     * que cada fotograma dure lo mismo en pantalla: 45 fps en 90 Hz, 40 en 120, 30 y 60 en 60. Si no hay ninguna
     * exacta (45 fps en una pantalla de 60/120 Hz), la mas alta, que es donde menos se nota el desfase.
     */
    private void elegirFrecuencia(int limite) {
        if (Build.VERSION.SDK_INT < 23 || limite <= 0) return;
        try {
            android.view.Display pantalla = getWindowManager().getDefaultDisplay();
            android.view.Display.Mode actual = pantalla.getMode();
            android.view.Display.Mode exacta = null, alta = null;
            for (android.view.Display.Mode m : pantalla.getSupportedModes()) {
                if (m.getPhysicalWidth() != actual.getPhysicalWidth()
                        || m.getPhysicalHeight() != actual.getPhysicalHeight()) continue;
                float hz = m.getRefreshRate();
                if (alta == null || hz > alta.getRefreshRate()) alta = m;
                float veces = hz / limite;
                if (hz >= 59f && Math.abs(veces - Math.round(veces)) < 0.03f
                        && (exacta == null || hz < exacta.getRefreshRate())) exacta = m;
            }
            android.view.Display.Mode elegido = exacta != null ? exacta : alta;
            if (elegido == null) return;
            WindowManager.LayoutParams atributos = getWindow().getAttributes();
            atributos.preferredDisplayModeId = elegido.getModeId();
            getWindow().setAttributes(atributos);
            android.util.Log.i("reSA", "pantalla: " + elegido.getRefreshRate() + " Hz para " + limite + " fps"
                + (exacta == null ? " (sin frecuencia exacta)" : ""));
        } catch (RuntimeException e) {
            android.util.Log.w("reSA", "pantalla", e);
        }
    }

    private static final int PEDIR_CONTROLES = 4701;
    private MandoTactil mando;

    // ---- teclado y raton de verdad (issue #48): MandoTactil esconde los botones mientras se usan ----

    private static void mirarRaton(android.view.MotionEvent ev) {
        if (ev.isFromSource(android.view.InputDevice.SOURCE_MOUSE)
                || ev.isFromSource(android.view.InputDevice.SOURCE_MOUSE_RELATIVE)
                || ev.getToolType(0) == android.view.MotionEvent.TOOL_TYPE_MOUSE)
            MandoTactil.usaTecladoORaton();
    }

    @Override public boolean dispatchKeyEvent(android.view.KeyEvent ev) {
        android.view.InputDevice d = ev.getDevice();
        // los botones de volumen y encendido, y los mandos, tambien son "teclados", pero sin letras
        if (d != null && !d.isVirtual() && d.getKeyboardType() == android.view.InputDevice.KEYBOARD_TYPE_ALPHABETIC)
            MandoTactil.usaTecladoORaton();
        return super.dispatchKeyEvent(ev);
    }

    @Override public boolean dispatchTouchEvent(android.view.MotionEvent ev) {
        mirarRaton(ev);
        return super.dispatchTouchEvent(ev);
    }

    @Override public boolean dispatchGenericMotionEvent(android.view.MotionEvent ev) {
        mirarRaton(ev);
        return super.dispatchGenericMotionEvent(ev);
    }

    // en juego SDL captura el raton, y sus eventos van directos a la vista del juego
    @Override protected org.libsdl.app.SDLSurface createSDLSurface(android.content.Context c) {
        return new org.libsdl.app.SDLSurface(c) {
            @Override public boolean dispatchCapturedPointerEvent(android.view.MotionEvent ev) {
                MandoTactil.usaTecladoORaton();
                return super.dispatchCapturedPointerEvent(ev);
            }
        };
    }

    /** El editor de controles: elegir un .zip, PNG o JSON para importar (PersonalizacionControles). */
    void importarControles() {
        Intent pedir = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        pedir.addCategory(Intent.CATEGORY_OPENABLE);
        pedir.setType("*/*");
        pedir.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {
            "application/zip", "application/x-zip-compressed", "image/png", "application/json", "text/plain",
            "application/octet-stream",
        });
        pedir.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        try {
            startActivityForResult(pedir, PEDIR_CONTROLES);
        } catch (Exception e) {
            if (mando != null) mando.recargar(Textos.t(Textos.SIN_SELECTOR));
        }
    }

    @Override
    protected void onActivityResult(int peticion, int resultado, Intent datos) {
        super.onActivityResult(peticion, resultado, datos);
        if (peticion != PEDIR_CONTROLES || mando == null) return;
        List<Uri> uris = new ArrayList<>();
        if (resultado == RESULT_OK && datos != null) {
            if (datos.getClipData() != null) {
                for (int i = 0; i < datos.getClipData().getItemCount(); i++) uris.add(datos.getClipData().getItemAt(i).getUri());
            } else if (datos.getData() != null) {
                uris.add(datos.getData());
            }
        }
        mando.recargar(uris.isEmpty() ? Textos.t(Textos.NADA_IMPORTADO) : PersonalizacionControles.importar(this, uris));
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "c++_shared", "SDL2", "main" };
    }

    @Override
    protected String[] getArguments() {
        // la calidad del mando tactil (editor): resolucion de render y limite de fps, para el motor al arrancar
        android.content.SharedPreferences ajustes = getSharedPreferences("mando_tactil", MODE_PRIVATE);
        try {
            android.system.Os.setenv("RESA_RESOLUCION",
                String.valueOf(ajustes.getInt("resolucion", RESOLUCION_INICIAL)), true);
            // 60 fps por defecto; el jugador elige 30, 40, 45 o 60 en el editor del mando
            int limite = ajustes.getInt("limite", LIMITE_INICIAL);
            android.system.Os.setenv("GTASA_PORT_FRAMELIMITER", limite == 30 ? "1" : "0", true);
            android.system.Os.setenv("RESA_FRAMELIMIT", String.valueOf(limite), true);
        } catch (android.system.ErrnoException e) {
            android.util.Log.e("reSA", "calidad", e);
        }
        File datos = new File(Environment.getExternalStorageDirectory(), InicioActivity.CARPETA);
        return new String[] { "--data", datos.getAbsolutePath() };
    }
}
