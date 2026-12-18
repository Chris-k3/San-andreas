package org.resa.evolved;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.AlertDialog;
import android.app.ApplicationExitInfo;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.util.Log;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.PrintWriter;
import java.io.RandomAccessFile;
import java.io.StringWriter;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.util.List;

/**
 * Los informes de fallos. El motor escribe su salida en <datos>/logs/ultimo.log y, si se cae, la senal y la pila, mas
 * la marca logs/fallo (sdl_main.cpp). Java marca logs/en_marcha mientras el juego esta delante (si sigue al volver a
 * abrir, se cerro a la fuerza) y apunta sus excepciones. Al abrir de nuevo se ofrece abrir un issue de GitHub ya
 * rellenado con el dispositivo y el final del registro (el jugador lo revisa y lo envia el), o compartir el registro.
 */
final class InformeFallos {
    private InformeFallos() {}

    private static final String ISSUES = "https://github.com/codepdbh/resa-android-evolved/issues/new";
    private static final int COLA_URL = 3500;      // lo que cabe del registro en el enlace del issue
    private static final int COLA_COMPARTIR = 200_000;

    static File carpeta() {
        return new File(new File(Environment.getExternalStorageDirectory(), InicioActivity.CARPETA), "logs");
    }

    private static File marca(String nombre) { return new File(carpeta(), nombre); }

    /** Mientras el juego esta delante; onPause la quita (salir o pasar a segundo plano no es un fallo). */
    static void enMarcha(boolean si) {
        File f = marca("en_marcha");
        try {
            if (si) {
                carpeta().mkdirs();
                new FileOutputStream(f).close();
            } else {
                f.delete();
            }
        } catch (Exception e) {
            Log.w("reSA", "informe: marca", e);
        }
    }

    /** Las excepciones de Java que cierran el juego, al registro. */
    static void vigilarExcepciones() {
        Thread.UncaughtExceptionHandler antes = Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler((hilo, error) -> {
            try {
                carpeta().mkdirs();
                StringWriter pila = new StringWriter();
                error.printStackTrace(new PrintWriter(pila));
                try (FileOutputStream f = new FileOutputStream(new File(carpeta(), "ultimo.log"), true)) {
                    f.write(("\n*** FALLO (Java, hilo " + hilo.getName() + ") ***\n" + pila).getBytes(StandardCharsets.UTF_8));
                }
                try (FileOutputStream f = new FileOutputStream(marca("fallo"))) {
                    f.write("java".getBytes(StandardCharsets.UTF_8));
                }
            } catch (Exception e) {
                Log.w("reSA", "informe: excepcion", e);
            }
            if (antes != null) antes.uncaughtException(hilo, error);
        });
    }

    /** Si la ultima partida acabo mal: la marca del fallo nativo o de Java, o la de "en marcha" sin quitar. */
    static boolean huboFallo(Context contexto) {
        if (marca("fallo").exists()) return true;
        if (!marca("en_marcha").exists()) return false;
        // lo cerro el jugador (forzar la detencion) o se actualizo la app: no es un fallo
        if (Build.VERSION.SDK_INT >= 30) {
            ApplicationExitInfo info = ultimoCierre(contexto);
            if (info != null && (info.getReason() == ApplicationExitInfo.REASON_USER_REQUESTED
                    || info.getReason() == ApplicationExitInfo.REASON_USER_STOPPED
                    || info.getReason() == 16 /* REASON_PACKAGE_UPDATED, API 34 */)) {
                olvidarFallo();
                return false;
            }
        }
        return true;
    }

    /** Como acabo el proceso anterior segun Android (API 30), o null. */
    @android.annotation.TargetApi(30)
    private static ApplicationExitInfo ultimoCierre(Context contexto) {
        try {
            ActivityManager gestor = (ActivityManager) contexto.getSystemService(Context.ACTIVITY_SERVICE);
            List<ApplicationExitInfo> cierres = gestor.getHistoricalProcessExitReasons(contexto.getPackageName(), 0, 1);
            return cierres.isEmpty() ? null : cierres.get(0);
        } catch (Exception e) {
            Log.w("reSA", "informe: cierre", e);
            return null;
        }
    }

    /** Una linea para el informe: muchos cierres no dejan nada en el registro (Android mata el juego por memoria). */
    private static String cierre(Context contexto) {
        if (Build.VERSION.SDK_INT < 30) return "";
        ApplicationExitInfo info = ultimoCierre(contexto);
        if (info == null) return "";
        String motivo;
        switch (info.getReason()) {
            case ApplicationExitInfo.REASON_LOW_MEMORY: motivo = "falta de memoria"; break;
            case ApplicationExitInfo.REASON_CRASH: motivo = "excepcion de Java"; break;
            case ApplicationExitInfo.REASON_CRASH_NATIVE: motivo = "fallo nativo"; break;
            case ApplicationExitInfo.REASON_ANR: motivo = "no respondia (ANR)"; break;
            case ApplicationExitInfo.REASON_SIGNALED: motivo = "senal " + info.getStatus(); break;
            case ApplicationExitInfo.REASON_EXIT_SELF: motivo = "salio solo, codigo " + info.getStatus(); break;
            case ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE: motivo = "exceso de recursos"; break;
            default: motivo = "motivo " + info.getReason();
        }
        String texto = "- Cierre segun Android: " + motivo + ", memoria " + info.getPss() / 1024 + " MB\n";
        String aborto = mensajeDeAborto(info);
        return aborto.isEmpty() ? texto : texto + "- Mensaje del fallo: `" + aborto.replace('`', '\'') + "`\n";
    }

    /** El mensaje con que aborto el codigo nativo ("Scudo ERROR: ...", "FORTIFY: ..."): el campo 14 del volcado del
     * sistema (tombstone.proto), que Android 12 guarda con el cierre. */
    private static String mensajeDeAborto(ApplicationExitInfo info) {
        if (Build.VERSION.SDK_INT < 31 || info.getReason() != ApplicationExitInfo.REASON_CRASH_NATIVE) return "";
        try (InputStream entrada = info.getTraceInputStream()) {
            if (entrada == null) return "";
            java.io.DataInputStream d = new java.io.DataInputStream(new java.io.BufferedInputStream(entrada));
            while (true) {
                long clave = varint(d);
                int campo = (int) (clave >>> 3), tipo = (int) (clave & 7);
                if (tipo == 0) {
                    varint(d);
                } else if (tipo == 1 || tipo == 5) {
                    d.readFully(new byte[tipo == 1 ? 8 : 4]);
                } else if (tipo == 2) {
                    long tam = varint(d);
                    if (tam < 0 || tam > 16 << 20) return "";
                    byte[] b = new byte[(int) tam];
                    d.readFully(b);
                    if (campo == 14) {
                        String t = new String(b, StandardCharsets.UTF_8).replace('\n', ' ').trim();
                        return t.length() > 300 ? t.substring(0, 300) : t;
                    }
                } else {
                    return "";
                }
            }
        } catch (Exception e) {
            return "";  // tambien el final del volcado, si no hay mensaje
        }
    }

    private static long varint(java.io.DataInputStream d) throws java.io.IOException {
        long v = 0;
        for (int i = 0; i < 64; i += 7) {
            int b = d.readUnsignedByte();
            v |= (long) (b & 0x7f) << i;
            if ((b & 0x80) == 0) break;
        }
        return v;
    }

    private static void olvidarFallo() {
        marca("fallo").delete();
        marca("en_marcha").delete();
    }

    /** El dialogo al abrir tras un fallo. "Ahora no" sigue con "luego" (arrancar el juego); enviar o compartir abren
     * otra app, y el juego arranca al volver (la marca ya no esta). */
    static void ofrecer(Activity actividad, Runnable luego) {
        String tipo = leer(marca("fallo"), 64).trim();
        olvidarFallo();
        // el juego se cerro al leer un archivo que falta (FORTIFY: fread/fgets sobre NULL): decir cual
        String mensaje = Textos.t(Textos.FALLO_TEXTO) + (tipo.isEmpty() ? "" : "\n\n(" + tipo + ")");
        String cola = leerCola(registro(), 4000);
        int i = cola.lastIndexOf("ultimo archivo que no se encontro: ");
        if ("SIGABRT".equals(tipo) && i >= 0 && cola.contains("null FILE*")) {
            String archivo = cola.substring(i + 35).split("\n")[0].trim();
            mensaje = String.format(Textos.t(Textos.FALTA_ARCHIVO), archivo) + "\n\n" + mensaje;
        }
        new AlertDialog.Builder(actividad)
            .setTitle(Textos.t(Textos.FALLO_TITULO))
            .setMessage(mensaje)
            .setPositiveButton(Textos.t(Textos.ENVIAR_GITHUB), (d, w) -> abrirIssue(actividad, tipo))
            .setNeutralButton(Textos.t(Textos.COMPARTIR), (d, w) -> compartir(actividad))
            .setNegativeButton(Textos.t(Textos.AHORA_NO), (d, w) -> luego.run())
            .setCancelable(false)
            .show();
    }

    private static File registro() {
        File ultimo = new File(carpeta(), "ultimo.log");
        return ultimo.length() > 0 ? ultimo : new File(carpeta(), "anterior.log");
    }

    private static String dispositivo(Activity actividad) {
        String version = "?";
        try {
            android.content.pm.PackageInfo p =
                actividad.getPackageManager().getPackageInfo(actividad.getPackageName(), 0);
            version = p.versionName + " (" + p.getLongVersionCode() + ")";
        } catch (Exception ignorado) { /* sin version */ }
        return "- Dispositivo: " + Build.MANUFACTURER + " " + Build.MODEL + " (" + Build.DEVICE + ")\n"
            + "- Android: " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")\n"
            + "- SoC: " + (Build.VERSION.SDK_INT >= 31 ? Build.SOC_MANUFACTURER + " " + Build.SOC_MODEL : Build.HARDWARE)
            + "\n- reSA: " + version + "\n" + cierre(actividad);
    }

    /** El issue de GitHub, ya rellenado, en el navegador: el jugador lo revisa y lo envia. */
    static void abrirIssue(Activity actividad, String tipo) {
        String cola = leerCola(registro(), COLA_URL);
        String titulo = "Fallo: " + (tipo.isEmpty() ? "el juego se cerró" : tipo) + " en " + Build.MODEL;
        String cuerpo = "### Qué pasó\n<!-- Qué estabas haciendo cuando falló -->\n\n"
            + "### Dispositivo\n" + dispositivo(actividad) + "\n"
            + "### Registro (final)\n```\n" + cola + "\n```\n\n"
            + "El registro completo está en el teléfono: `" + registro().getAbsolutePath()
            + "` (puedes arrastrarlo aquí).\n";
        try {
            Uri url = Uri.parse(ISSUES + "?labels=bug&title=" + URLEncoder.encode(titulo, "UTF-8")
                + "&body=" + URLEncoder.encode(cuerpo, "UTF-8"));
            actividad.startActivity(new Intent(Intent.ACTION_VIEW, url));
        } catch (Exception e) {
            Log.w("reSA", "informe: issue", e);
            compartir(actividad);
        }
    }

    /** El registro como texto, a la app que elija el jugador (correo, Telegram, Drive...). */
    static void compartir(Activity actividad) {
        Intent enviar = new Intent(Intent.ACTION_SEND);
        enviar.setType("text/plain");
        enviar.putExtra(Intent.EXTRA_SUBJECT, "reSA Android Evolved: registro");
        enviar.putExtra(Intent.EXTRA_TEXT, dispositivo(actividad) + "\n" + leerCola(registro(), COLA_COMPARTIR));
        try {
            actividad.startActivity(Intent.createChooser(enviar, Textos.t(Textos.COMPARTIR)));
        } catch (Exception e) {
            Log.w("reSA", "informe: compartir", e);
        }
    }

    private static String leer(File f, int max) {
        return f.exists() ? leerCola(f, max) : "";
    }

    /** Lo ultimo de un archivo, hasta max caracteres, empezando en una linea entera. */
    private static String leerCola(File f, int max) {
        try (RandomAccessFile r = new RandomAccessFile(f, "r")) {
            long tam = r.length(), desde = Math.max(0, tam - max);
            byte[] b = new byte[(int) (tam - desde)];
            r.seek(desde);
            r.readFully(b);
            String t = new String(b, StandardCharsets.UTF_8);
            int salto = desde > 0 ? t.indexOf('\n') : -1;
            return salto >= 0 ? t.substring(salto + 1) : t;
        } catch (Exception e) {
            return "(sin registro: " + e.getMessage() + ")";
        }
    }
}
