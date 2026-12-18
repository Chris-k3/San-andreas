package org.resa.evolved;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.widget.TextView;

import java.io.File;

/**
 * Arranque: comprueba el acceso a la memoria interna (los datos del juego estan en la carpeta reSA) y lanza el juego
 * (SaActivity). Sin acceso abre el ajuste del sistema; al volver lo comprueba otra vez.
 */
public final class InicioActivity extends Activity {
    static final String CARPETA = "reSA";

    private boolean pedido;

    @Override
    protected void onResume() {
        super.onResume();
        if (hayAcceso()) {
            File datos = new File(Environment.getExternalStorageDirectory(), CARPETA);
            if (!new File(datos, "models").isDirectory() && !new File(datos, "MODELS").isDirectory()) {
                mensaje("No se encuentran los datos del juego.\n\nCopia la carpeta del GTA San Andreas 1.0 de PC "
                        + "(models, data, audio, anim...) en:\n" + datos.getAbsolutePath());
                return;
            }
            Runnable jugar = () -> {
                startActivity(new Intent(this, SaActivity.class));
                finish();
            };
            // antes de jugar, si hay version nueva en GitHub, avisar
            Runnable comprobar = () -> Actualizaciones.comprobar(this, jugar);
            // la ultima partida acabo mal: ofrecer el informe antes de jugar
            if (InformeFallos.huboFallo(this)) InformeFallos.ofrecer(this, comprobar);
            else comprobar.run();
        } else if (!pedido) {
            pedido = true;
            pedirAcceso();
        } else {
            mensaje("reSA necesita acceso a los archivos para leer los datos del juego de la carpeta " + CARPETA + ".");
        }
    }

    private boolean hayAcceso() {
        if (Build.VERSION.SDK_INT >= 30) {
            return Environment.isExternalStorageManager();
        }
        return checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE)
            == android.content.pm.PackageManager.PERMISSION_GRANTED;
    }

    private void pedirAcceso() {
        if (Build.VERSION.SDK_INT >= 30) {
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                                         Uri.parse("package:" + getPackageName())));
            } catch (Exception e) {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
            }
        } else {
            requestPermissions(new String[] { android.Manifest.permission.READ_EXTERNAL_STORAGE,
                                              android.Manifest.permission.WRITE_EXTERNAL_STORAGE }, 1);
        }
    }

    private void mensaje(String texto) {
        TextView t = new TextView(this);
        t.setText(texto);
        t.setTextSize(18);
        t.setPadding(48, 48, 48, 48);
        setContentView(t);
    }
}
