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
            android.system.Os.setenv("RESA_RESOLUCION", String.valueOf(ajustes.getInt("resolucion", 100)), true);
            // 60 fps por defecto; el jugador lo cambia a 30 en el editor del mando
            int limite = ajustes.getInt("limite", 60);
            android.system.Os.setenv("GTASA_PORT_FRAMELIMITER", limite == 30 ? "1" : "0", true);
            android.system.Os.setenv("RESA_FRAMELIMIT", String.valueOf(limite), true);
        } catch (android.system.ErrnoException e) {
            android.util.Log.e("reSA", "calidad", e);
        }
        File datos = new File(Environment.getExternalStorageDirectory(), InicioActivity.CARPETA);
        return new String[] { "--data", datos.getAbsolutePath() };
    }
}
