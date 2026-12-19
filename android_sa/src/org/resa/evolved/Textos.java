package org.resa.evolved;

/**
 * Los textos del mando tactil en el idioma del juego (FrontEndMenuManager.m_PrefsLanguage: 0 ingles, 1 frances,
 * 2 aleman, 3 italiano, 4 espanol).
 */
final class Textos {
    private Textos() {}

    static final int TITULO = 0, AYUDA = 1, ANADIR = 2, DISENO = 3, IMPORTAR = 4, LISTO = 5, TAMANO = 6,
        OPACIDAD = 7, CAMARA = 8, VIBRACION = 9, FPS = 10, SI = 11, NO = 12, RESTABLECER = 13, RESTABLECER_TODO = 14,
        ELIMINAR = 15, SOLO_AQUI = 16, EN_TODAS = 17, NUEVO_BOTON = 18, TECLAS = 19, MANDO = 20, SELECCION = 21,
        NADA_ELEGIDO = 22, CREAR = 23, CANCELAR = 24, TODOS = 25, MODO_MANTENER = 26, MODO_ALTERNAR = 27,
        AYUDA_NUEVO = 28, AYUDA_IMPORTAR = 29, NADA_IMPORTADO = 30, SIN_SELECTOR = 31, IMPORTADOS = 32,
        NO_SE_PUDO = 33, BOTON_EXTRA = 34, RESOLUCION = 35, LIMITE = 36, AL_REINICIAR = 37,
        ENVIAR_LOGS = 38, FALLO_TITULO = 39, FALLO_TEXTO = 40, ENVIAR_GITHUB = 41, COMPARTIR = 42, AHORA_NO = 43,
        CAMARA_TACTIL = 44, CAMARA_STICK = 45, APUNTADO_FIJO = 46, APUNTADO_LIBRE = 47,
        MODS = 48, MODS_TITULO = 49, MOD_EN_MARCHA = 50, MOD_EN_MARCHA_N = 51, MOD_TERMINADO = 52, MOD_PARADO = 53,
        MOD_PLUGIN = 54, MOD_NO_LEIDO = 55, MOD_SIN_ARRANCAR = 56, MOD_HIJO = 57, MOD_NINGUNO = 58, CERRAR = 59,
        MOD_RESUMEN = 60, MODLOADER = 61, ML_RESUMEN = 62, ML_NINGUNO = 63, ML_REINICIO = 64,
        INVERTIR_Y = 65, FALTA_ARCHIVO = 66,
        ACTUALIZACION = 67, ACTUALIZACION_TEXTO = 68, DESCARGAR = 69, OMITIR_VERSION = 70,
        OCULTAR_CON_MANDO = 71, HUD_DERECHA = 72,
        AJUSTES_CAMARA = 73, SENS_APUNTAR = 74, SENS_VERTICAL = 75, SUAVIZADO = 76, ZONA_MUERTA = 77,
        CAMARA_POR_DEFECTO = 78, VOLVER = 79,
        DISTRIBUCION_RESA = 80, DISTRIBUCION_MOVIL = 81,
        DIRECCION_STICK = 82, DIRECCION_FLECHAS = 83, ZONA_CAMARA = 84, CAMARA_DESDE_BOTONES = 85, ZONA_DESDE = 86,
        ZONA_ARRIBA = 87, ZONA_ABAJO = 88;

    private static final String[][] TEXTOS = {
        { // ingles
            "Edit controls · %s", "Drag a control to move it · tap it to adjust it", "+ Add button", "Design: %s",
            "Import", "Done", "Size", "Opacity", "Camera", "Vibration", "FPS counter", "on", "off", "Reset",
            "Reset all", "Delete", "This layout only", "Every layout", "New button", "PC keys (CLEO)", "Controller",
            "Pressed together: %s", "Choose one or more keys or buttons", "Create", "Cancel", "All controls",
            "Mode: hold", "Mode: toggle",
            "For CLEO mods that ask for a key or a combination: pick it and place the button",
            "Import: a .zip with layouts/, themes/ and icons/ (or loose PNG and JSON); kept in /sdcard/reSA/Controles",
            "Nothing imported", "No file picker: copy the files to /sdcard/reSA/Controles", "%d files imported",
            "; could not import: %s", "Extra button", "Resolution: %d%%", "Limit: %d FPS",
            "Applies when the game restarts",
            "Send logs", "reSA closed unexpectedly",
            "The last game ended with an error. You can open a GitHub issue already filled in with your device and the end of the log (you review it before sending), or share the log.",
            "Report on GitHub", "Share log", "Not now",
            "Camera: touch", "Camera: stick", "Aim: lock-on", "Aim: free",
            "Mods", "CLEO · %s", "Running", "Running (%d copies)", "Finished without errors",
            "Stopped: uses command %s, which reSA does not have yet",
            "Windows plugin (.asi/.dll): cannot run on Android", "Could not read the file",
            "Not started yet: it starts when a game is loaded", "started by another script",
            "There are no mods in the cleo folder", "Close", "%1$d running · %2$d stopped · %3$d not compatible",
            "ModLoader · %s", "%1$d models/textures · %2$d data files · %3$d CLEO scripts",
            "No mods in the modloader folder (one subfolder per mod)",
            "Mods are loaded when the game starts: restart it after adding or removing one",
            "Invert camera (vertical): %s",
            "The game data is missing a file:\n%s\n\nCopy the full GTA San Andreas 1.0 PC folder again.",
            "Update available", "A new version of reSA is out: %1$s (you have %2$s).", "Download", "Skip this version", "Hide with controller: %s", "HUD →",
            "Camera settings", "Aiming", "Vertical", "Smoothing", "Stick dead zone", "Camera defaults", "< Back", "Buttons: reSA", "Buttons: like the mobile game", "Steering: joystick", "Steering: arrows", "Camera area", "Camera from fire/aim buttons: %s", "From", "Top", "Bottom"
        },
        { // frances
            "Modifier les commandes · %s", "Glissez une commande pour la déplacer · touchez-la pour la régler",
            "+ Ajouter un bouton", "Style : %s", "Importer", "OK", "Taille", "Opacité", "Caméra", "Vibration",
            "Compteur FPS", "oui", "non", "Réinitialiser", "Tout réinitialiser", "Supprimer",
            "Cette disposition", "Toutes les dispositions", "Nouveau bouton", "Touches PC (CLEO)", "Manette",
            "Pressés ensemble : %s", "Choisissez une ou plusieurs touches ou boutons", "Créer", "Annuler",
            "Toutes les commandes", "Mode : maintenir", "Mode : basculer",
            "Pour les mods CLEO qui demandent une touche ou une combinaison : choisissez-la et placez le bouton",
            "Importer : un .zip avec layouts/, themes/ et icons/ (ou PNG et JSON) ; gardés dans /sdcard/reSA/Controles",
            "Rien importé", "Pas de sélecteur : copiez les fichiers dans /sdcard/reSA/Controles",
            "%d fichiers importés", " ; impossible : %s", "Bouton extra", "Résolution : %d %%",
            "Limite : %d FPS", "Appliqué au redémarrage du jeu",
            "Envoyer les journaux", "reSA s'est fermé de façon inattendue",
            "La dernière partie s'est terminée par une erreur. Vous pouvez ouvrir un ticket GitHub déjà rempli avec votre appareil et la fin du journal (vous le relisez avant l'envoi), ou partager le journal.",
            "Signaler sur GitHub", "Partager le journal", "Plus tard",
            "Caméra : tactile", "Caméra : stick", "Visée : verrouillage", "Visée : libre",
            "Mods", "CLEO · %s", "En cours", "En cours (%d copies)", "Terminé sans erreur",
            "Arrêté : utilise la commande %s, que reSA n'a pas encore",
            "Plugin Windows (.asi/.dll) : ne fonctionne pas sur Android", "Impossible de lire le fichier",
            "Pas encore lancé : démarre au chargement d'une partie", "lancé par un autre script",
            "Aucun mod dans le dossier cleo", "Fermer", "%1$d en cours · %2$d arrêtés · %3$d incompatibles",
            "ModLoader · %s", "%1$d modèles/textures · %2$d fichiers de données · %3$d scripts CLEO",
            "Aucun mod dans le dossier modloader (un sous-dossier par mod)",
            "Les mods se chargent au lancement du jeu : relancez-le après en avoir ajouté ou retiré un",
            "Inverser la caméra (vertical) : %s",
            "Il manque un fichier dans les données du jeu :\n%s\n\nCopiez à nouveau le dossier complet de GTA San Andreas 1.0 PC.",
            "Mise à jour disponible", "Une nouvelle version de reSA est sortie : %1$s (vous avez la %2$s).", "Télécharger", "Ignorer cette version", "Masquer avec manette : %s", "HUD →",
            "Réglages caméra", "Visée", "Vertical", "Lissage", "Zone morte stick", "Caméra par défaut", "< Retour", "Boutons : reSA", "Boutons : comme sur mobile", "Direction : joystick", "Direction : flèches", "Zone de la caméra", "Caméra depuis tir/visée : %s", "Depuis", "Haut", "Bas"
        },
        { // aleman
            "Steuerung bearbeiten · %s", "Element ziehen zum Verschieben · antippen zum Einstellen",
            "+ Taste hinzufügen", "Design: %s", "Importieren", "Fertig", "Größe", "Deckkraft", "Kamera",
            "Vibration", "FPS-Anzeige", "an", "aus", "Zurücksetzen", "Alles zurücksetzen", "Löschen",
            "Nur dieses Layout", "Alle Layouts", "Neue Taste", "PC-Tasten (CLEO)", "Controller",
            "Zusammen gedrückt: %s", "Eine oder mehrere Tasten wählen", "Erstellen", "Abbrechen",
            "Alle Elemente", "Modus: halten", "Modus: umschalten",
            "Für CLEO-Mods, die eine Taste oder Kombination verlangen: wählen und die Taste platzieren",
            "Importieren: eine .zip mit layouts/, themes/ und icons/ (oder PNG und JSON); in /sdcard/reSA/Controles",
            "Nichts importiert", "Keine Dateiauswahl: Dateien nach /sdcard/reSA/Controles kopieren",
            "%d Dateien importiert", "; fehlgeschlagen: %s", "Zusatztaste", "Auflösung: %d %%",
            "Limit: %d FPS", "Gilt nach dem Neustart des Spiels",
            "Logs senden", "reSA wurde unerwartet beendet",
            "Das letzte Spiel endete mit einem Fehler. Du kannst ein bereits ausgefülltes GitHub-Issue mit deinem Gerät und dem Ende des Logs öffnen (du prüfst es vor dem Senden) oder das Log teilen.",
            "Auf GitHub melden", "Log teilen", "Nicht jetzt",
            "Kamera: Touch", "Kamera: Stick", "Zielen: Aufschalten", "Zielen: frei",
            "Mods", "CLEO · %s", "Läuft", "Läuft (%d Kopien)", "Ohne Fehler beendet",
            "Gestoppt: nutzt Befehl %s, den reSA noch nicht hat",
            "Windows-Plugin (.asi/.dll): läuft nicht unter Android", "Datei konnte nicht gelesen werden",
            "Noch nicht gestartet: startet beim Laden eines Spielstands", "von einem anderen Skript gestartet",
            "Keine Mods im Ordner cleo", "Schließen", "%1$d laufen · %2$d gestoppt · %3$d inkompatibel",
            "ModLoader · %s", "%1$d Modelle/Texturen · %2$d Datendateien · %3$d CLEO-Skripte",
            "Keine Mods im Ordner modloader (ein Unterordner pro Mod)",
            "Mods werden beim Spielstart geladen: nach dem Hinzufügen oder Entfernen neu starten",
            "Kamera umkehren (vertikal): %s",
            "In den Spieldaten fehlt eine Datei:\n%s\n\nKopiere den vollständigen Ordner von GTA San Andreas 1.0 (PC) erneut.",
            "Update verfügbar", "Eine neue Version von reSA ist da: %1$s (du hast %2$s).", "Herunterladen", "Diese Version überspringen", "Mit Controller ausblenden: %s", "HUD →",
            "Kamera-Einstellungen", "Zielen", "Vertikal", "Glättung", "Stick-Totzone", "Kamera-Standard", "< Zurück", "Tasten: reSA", "Tasten: wie auf dem Handy", "Lenkung: Joystick", "Lenkung: Pfeile", "Kamerabereich", "Kamera über Schießen/Zielen: %s", "Ab", "Oben", "Unten"
        },
        { // italiano
            "Modifica comandi · %s", "Trascina un comando per spostarlo · toccalo per regolarlo",
            "+ Aggiungi pulsante", "Stile: %s", "Importa", "Fatto", "Dimensione", "Opacità", "Camera",
            "Vibrazione", "Contatore FPS", "sì", "no", "Ripristina", "Ripristina tutto", "Elimina",
            "Solo questo layout", "Tutti i layout", "Nuovo pulsante", "Tasti PC (CLEO)", "Controller",
            "Premuti insieme: %s", "Scegli uno o più tasti o pulsanti", "Crea", "Annulla", "Tutti i comandi",
            "Modalità: tieni", "Modalità: alterna",
            "Per le mod CLEO che chiedono un tasto o una combinazione: sceglilo e posiziona il pulsante",
            "Importa: un .zip con layouts/, themes/ e icons/ (o PNG e JSON); salvati in /sdcard/reSA/Controles",
            "Niente importato", "Nessun selettore: copia i file in /sdcard/reSA/Controles", "%d file importati",
            "; impossibile: %s", "Pulsante extra", "Risoluzione: %d%%", "Limite: %d FPS",
            "Si applica al riavvio del gioco",
            "Invia log", "reSA si è chiuso in modo imprevisto",
            "L'ultima partita è terminata con un errore. Puoi aprire una issue su GitHub già compilata con il tuo dispositivo e la fine del log (la rivedi prima di inviarla), o condividere il log.",
            "Segnala su GitHub", "Condividi log", "Non ora",
            "Camera: touch", "Camera: stick", "Mira: aggancio", "Mira: libera",
            "Mod", "CLEO · %s", "In esecuzione", "In esecuzione (%d copie)", "Terminato senza errori",
            "Fermato: usa il comando %s, che reSA non ha ancora",
            "Plugin Windows (.asi/.dll): non funziona su Android", "Impossibile leggere il file",
            "Non ancora avviato: parte quando si carica una partita", "avviato da un altro script",
            "Nessun mod nella cartella cleo", "Chiudi", "%1$d attivi · %2$d fermati · %3$d incompatibili",
            "ModLoader · %s", "%1$d modelli/texture · %2$d file di dati · %3$d script CLEO",
            "Nessun mod nella cartella modloader (una sottocartella per mod)",
            "I mod si caricano all'avvio del gioco: riavvialo dopo averne aggiunto o tolto uno",
            "Inverti telecamera (verticale): %s",
            "Manca un file nei dati del gioco:\n%s\n\nCopia di nuovo la cartella completa di GTA San Andreas 1.0 per PC.",
            "Aggiornamento disponibile", "È uscita una nuova versione di reSA: %1$s (hai la %2$s).", "Scarica", "Salta questa versione", "Nascondi col controller: %s", "HUD →",
            "Impostazioni camera", "Mira", "Verticale", "Fluidità", "Zona morta stick", "Camera predefinita", "< Indietro", "Pulsanti: reSA", "Pulsanti: come su mobile", "Sterzo: joystick", "Sterzo: frecce", "Zona telecamera", "Telecamera da sparo/mira: %s", "Da", "Sopra", "Sotto"
        },
        { // espanol
            "Editar controles · %s", "Arrastra un control para moverlo · tócalo para ajustarlo", "+ Añadir botón",
            "Diseño: %s", "Importar", "Listo", "Tamaño", "Opacidad", "Cámara", "Vibración", "Contador de FPS", "sí",
            "no", "Restablecer", "Restablecer todo", "Eliminar", "Solo esta disposición", "Todas las disposiciones",
            "Nuevo botón", "Teclas de PC (CLEO)", "Mando", "Se pulsan juntos: %s",
            "Elige una o más teclas o botones", "Crear", "Cancelar", "Todos los controles", "Modo: mantener",
            "Modo: alternar",
            "Para mods CLEO que piden una tecla o una combinación: elígela y coloca el botón",
            "Importar: un .zip con layouts/, themes/ e icons/ (o PNG y JSON sueltos); quedan en /sdcard/reSA/Controles",
            "Nada importado", "No hay selector de archivos: copia los archivos a /sdcard/reSA/Controles",
            "%d archivos importados", "; no se pudo: %s", "Botón extra", "Resolución: %d %%",
            "Límite: %d FPS", "Se aplica al reiniciar el juego",
            "Enviar logs", "reSA se cerró de forma inesperada",
            "La última partida acabó con un error. Puedes abrir un issue de GitHub ya rellenado con tu dispositivo y el final del registro (lo revisas antes de enviarlo), o compartir el registro.",
            "Informar en GitHub", "Compartir registro", "Ahora no",
            "Cámara: táctil", "Cámara: stick", "Apuntar: fijar", "Apuntar: libre",
            "Mods", "CLEO · %s", "En marcha", "En marcha (%d copias)", "Terminó sin errores",
            "Parado: usa la orden %s, que reSA aún no tiene", "Plugin de Windows (.asi/.dll): no funciona en Android",
            "No se pudo leer el archivo", "Aún sin arrancar: arranca al cargar una partida", "lo arranca otro script",
            "No hay mods en la carpeta cleo", "Cerrar", "%1$d en marcha · %2$d parados · %3$d no compatibles",
            "ModLoader · %s", "%1$d modelos/texturas · %2$d archivos de datos · %3$d scripts CLEO",
            "No hay mods en la carpeta modloader (una subcarpeta por mod)",
            "Los mods se cargan al abrir el juego: reinícialo después de añadir o quitar uno",
            "Invertir cámara (vertical): %s",
            "Falta un archivo en los datos del juego:\n%s\n\nVuelve a copiar la carpeta completa del GTA San Andreas 1.0 de PC.",
            "Actualización disponible", "Hay una versión nueva de reSA: %1$s (tienes la %2$s).", "Descargar", "Omitir esta versión", "Ocultar con mando: %s", "HUD →",
            "Ajustes de cámara", "Al apuntar", "Vertical", "Suavizado", "Zona muerta stick", "Cámara por defecto", "< Volver", "Botones: reSA", "Botones: como en el móvil", "Dirección: joystick", "Dirección: flechas", "Zona de cámara", "Cámara desde disparar/apuntar: %s", "Desde", "Arriba", "Abajo"
        },
    };

    /** El idioma: el del juego si ya se sabe, si no el del sistema. */
    static int idioma = idiomaSistema();

    private static int idiomaSistema() {
        switch (java.util.Locale.getDefault().getLanguage()) {
            case "fr": return 1;
            case "de": return 2;
            case "it": return 3;
            case "es": return 4;
            default: return 0;
        }
    }

    static String t(int id) {
        int i = idioma >= 0 && idioma < TEXTOS.length ? idioma : 0;
        return TEXTOS[i][id];
    }
}
