package org.resa.evolved;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;

/**
 * Avisa de una version nueva: la ultima release estable de GitHub (las de pruebas no cuentan) frente a la instalada.
 * Como mucho una consulta por hora y con un tiempo corto: sin red, o si GitHub tarda, el juego arranca sin esperar mas.
 */
final class Actualizaciones {
    private Actualizaciones() {}

    private static final String API = "https://api.github.com/repos/codepdbh/resa-android-evolved/releases/latest";
    private static final long CADA_MS = 60L * 60 * 1000;
    private static final int TIEMPO_MS = 3000;

    /** Comprueba y, si hay version nueva, pregunta; despues (o enseguida si no hay nada) llama a luego. */
    static void comprobar(Activity actividad, Runnable luego) {
        SharedPreferences ajustes = actividad.getSharedPreferences("actualizaciones", Activity.MODE_PRIVATE);
        long ahora = System.currentTimeMillis();
        if (ahora - ajustes.getLong("ultima_consulta", 0) < CADA_MS) {
            luego.run();
            return;
        }
        String instalada = versionInstalada(actividad);
        Handler principal = new Handler(Looper.getMainLooper());
        boolean[] hecho = {false};
        Runnable seguir = () -> {
            if (hecho[0]) return;
            hecho[0] = true;
            luego.run();
        };
        // por si la conexion se queda colgada mas alla de sus propios tiempos
        principal.postDelayed(seguir, TIEMPO_MS * 2 + 500);
        new Thread(() -> {
            String[] nueva = consultar();
            principal.post(() -> {
                if (hecho[0]) return;
                if (nueva == null) {
                    seguir.run();
                    return;
                }
                ajustes.edit().putLong("ultima_consulta", ahora).apply();
                String version = nueva[0];
                if (compara(version, instalada) <= 0 || version.equals(ajustes.getString("omitida", ""))
                        || actividad.isFinishing()) {
                    seguir.run();
                    return;
                }
                hecho[0] = true;
                principal.removeCallbacks(seguir);
                preguntar(actividad, ajustes, version, instalada, nueva[1], luego);
            });
        }, "reSA-actualizaciones").start();
    }

    private static void preguntar(Activity actividad, SharedPreferences ajustes, String version, String instalada,
                                  String enlace, Runnable luego) {
        new AlertDialog.Builder(actividad)
            .setTitle(Textos.t(Textos.ACTUALIZACION))
            .setMessage(String.format(Textos.t(Textos.ACTUALIZACION_TEXTO), version, instalada))
            .setCancelable(false)
            .setPositiveButton(Textos.t(Textos.DESCARGAR), (d, w) -> {
                try {
                    actividad.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(enlace)));
                } catch (Exception e) {
                    luego.run();
                }
            })
            .setNeutralButton(Textos.t(Textos.OMITIR_VERSION), (d, w) -> {
                ajustes.edit().putString("omitida", version).apply();
                luego.run();
            })
            .setNegativeButton(Textos.t(Textos.AHORA_NO), (d, w) -> luego.run())
            .show();
    }

    /** La ultima release: {version, enlace al APK de esta arquitectura o a la pagina}, o null si no se pudo. */
    private static String[] consultar() {
        HttpURLConnection conexion = null;
        try {
            conexion = (HttpURLConnection) new URL(API).openConnection();
            conexion.setConnectTimeout(TIEMPO_MS);
            conexion.setReadTimeout(TIEMPO_MS);
            conexion.setRequestProperty("Accept", "application/vnd.github+json");
            conexion.setRequestProperty("User-Agent", "reSA-Android-Evolved");
            if (conexion.getResponseCode() != 200) return null;
            ByteArrayOutputStream datos = new ByteArrayOutputStream();
            try (InputStream entrada = conexion.getInputStream()) {
                byte[] trozo = new byte[8192];
                for (int n; (n = entrada.read(trozo)) > 0; ) datos.write(trozo, 0, n);
            }
            JSONObject release = new JSONObject(datos.toString("UTF-8"));
            if (release.optBoolean("prerelease") || release.optBoolean("draft")) return null;
            String version = release.optString("tag_name", "");
            if (version.isEmpty()) return null;
            String enlace = release.optString("html_url", "https://github.com/codepdbh/resa-android-evolved/releases");
            boolean de64 = Build.SUPPORTED_64_BIT_ABIS.length > 0;
            JSONArray archivos = release.optJSONArray("assets");
            for (int i = 0; archivos != null && i < archivos.length(); i++) {
                JSONObject archivo = archivos.getJSONObject(i);
                String nombre = archivo.optString("name", "");
                if (nombre.endsWith(".apk") && nombre.contains(de64 ? "arm64" : "armv7")) {
                    enlace = archivo.optString("browser_download_url", enlace);
                    break;
                }
            }
            return new String[] { version, enlace };
        } catch (Exception e) {
            return null;
        } finally {
            if (conexion != null) conexion.disconnect();
        }
    }

    private static String versionInstalada(Activity actividad) {
        try {
            return actividad.getPackageManager().getPackageInfo(actividad.getPackageName(), 0).versionName;
        } catch (Exception e) {
            return "0";
        }
    }

    /** "v0.4.10" frente a "0.4.9", numero a numero. */
    static int compara(String a, String b) {
        String[] x = a.replaceAll("^[vV]", "").split("[^0-9]+");
        String[] y = b.replaceAll("^[vV]", "").split("[^0-9]+");
        for (int i = 0; i < Math.max(x.length, y.length); i++) {
            long p = numero(x, i), q = numero(y, i);
            if (p != q) return p < q ? -1 : 1;
        }
        return 0;
    }

    private static long numero(String[] partes, int i) {
        if (i >= partes.length || partes[i].isEmpty() || partes[i].length() > 9) return 0;
        return Long.parseLong(partes[i]);
    }
}
