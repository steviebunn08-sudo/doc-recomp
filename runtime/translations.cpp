// Stop 84: the port's own menus (the settings window, launcher.cpp, and the Insert menu) in the system's language.
// One row per text: English as written in the sources, then French, German, Spanish, Italian (the languages of the
// European disc). A text without a row, or a language not here, stays English. To correct a translation, change it
// here; the English must stay exactly as in the source (tools/check_translations.py says when the two differ, and
// checks the printf parts). Only characters of Latin-1 (accents, not typographic quotes or dashes): the Insert menu's
// font has no others. This file is UTF-8.
#include "translations.h"

#include "system_language.h"

#include <string_view>
#include <unordered_map>

namespace
{
    struct Row
    {
        const char *text[kSystemLanguageCount]; // in the order of SystemLanguage
    };

    constexpr Row kRows[] = {
    {"Display", "Affichage", "Anzeige", "Pantalla", "Schermo"},
    {"Graphics", "Graphismes", "Grafik", "Gráficos", "Grafica"},
    {"Sound", "Son", "Ton", "Sonido", "Audio"},
    {"Interface", "Interface", "Oberfläche", "Interfaz", "Interfaccia"},
    {"Controls", "Commandes", "Steuerung", "Controles", "Comandi"},
    {"Report", "Signaler", "Melden", "Informe", "Segnala"},
    {"Off", "Désactivé", "Aus", "No", "No"},
    {"On", "Activé", "Ein", "Sí", "Sì"},
    {"Borderless fullscreen",
     "Plein écran sans bordure",
     "Randloses Vollbild",
     "Completa, sin bordes",
     "Schermo intero senza bordi"},
    {"Window", "Fenêtre", "Fenster", "Ventana", "Finestra"},
    {"Vertical sync",
     "Synchro verticale",
     "Vertikale Synchronisation",
     "Sincronización vertical",
     "Sincronia verticale"},
    {"Off (least delay, may tear)",
     "Non (délai minimal, déchirures)",
     "Aus (kaum Verzögerung, Bildrisse)",
     "No (menos retardo, con cortes)",
     "No (meno ritardo, con strappi)"},
    {"On (no tearing)", "Oui (sans déchirures)", "Ein (keine Bildrisse)", "Sí (sin cortes)", "Sì (senza strappi)"},
    {"Fast (no tearing, less delay)",
     "Rapide (sans déchirures, moins de délai)",
     "Schnell (keine Risse, weniger Verzögerung)",
     "Rápida (sin cortes, menos retardo)",
     "Rapida (senza strappi, meno ritardo)"},
    {"Screen", "Écran", "Bildschirm", "Monitor", "Monitor"},
    {", main screen", ", principal", ", primär", ", principal", ", principale"},
    {"1: the main screen",
     "1 : l'écran principal",
     "1: der Hauptbildschirm",
     "1: la pantalla principal",
     "1: lo schermo principale"},
    {"Resolution", "Résolution", "Auflösung", "Resolución", "Risoluzione"},
    {"Fit the screen",
     "Adaptée à l'écran",
     "An den Bildschirm angepasst",
     "Ajustada a la pantalla",
     "Adattata allo schermo"},
    {"Native (the PS2's own 640x448, scaled up)",
     "Native (640x448 de la PS2, agrandie)",
     "Nativ (640x448 der PS2, vergrößert)",
     "Nativa (640x448 de la PS2, ampliada)",
     "Nativa (640x448 della PS2, ingrandita)"},
    {"Saved. Restart the game to apply this.",
     "Enregistré. Redémarrez le jeu pour l'appliquer.",
     "Gespeichert. Starte das Spiel neu, damit es wirkt.",
     "Guardado. Reinicia el juego para aplicarlo.",
     "Salvato. Riavvia il gioco per applicarlo."},
    {"Widescreen", "Écran large", "Breitbild", "Pantalla panorámica", "Schermo panoramico"},
    {"Off (4:3, the original)",
     "Non (4:3, l'original)",
     "Aus (4:3, das Original)",
     "No (4:3, el original)",
     "No (4:3, l'originale)"},
    {"On (16:9, wider view)",
     "Oui (16:9, vue plus large)",
     "Ein (16:9, weitere Sicht)",
     "Sí (16:9, vista más amplia)",
     "Sì (16:9, vista più ampia)"},
    {"HD textures", "Textures HD", "HD-Texturen", "Texturas HD", "Texture HD"},
    {"Off (the game's own)",
     "Non (celles du jeu)",
     "Aus (die des Spiels)",
     "No (las del juego)",
     "No (quelle del gioco)"},
    {"No pack found: put one in a \"textures\" folder next to the game.",
     "Aucun pack trouvé : placez-en un dans un dossier \"textures\" à côté du jeu.",
     "Kein Paket gefunden: Lege eines in einen Ordner \"textures\" neben dem Spiel.",
     "No se encontró ningún paquete: pon uno en una carpeta \"textures\" junto al juego.",
     "Nessun pacchetto trovato: mettine uno in una cartella \"textures\" accanto al gioco."},
    {"Pack: ", "Pack : ", "Paket: ", "Paquete: ", "Pacchetto: "},
    {"Save movies as they play",
     "Enregistrer les vidéos jouées",
     "Filme beim Abspielen speichern",
     "Guardar los vídeos al verlos",
     "Salva i filmati mentre scorrono"},
    {"%d movie saved, %d with an HD version.",
     "%d vidéo enregistrée, %d avec une version HD.",
     "%d Film gespeichert, %d mit HD-Fassung.",
     "%d vídeo guardado, %d con versión HD.",
     "%d filmato salvato, %d con versione HD."},
    {"%d movies saved, %d with an HD version.",
     "%d vidéos enregistrées, %d avec une version HD.",
     "%d Filme gespeichert, %d mit HD-Fassung.",
     "%d vídeos guardados, %d con versión HD.",
     "%d filmati salvati, %d con versione HD."},
    {"Save textures", "Enregistrer les textures", "Texturen speichern", "Guardar las texturas", "Salva le texture"},
    {" texture in ", " texture dans ", " Textur in ", " textura en ", " texture in "},
    {" textures in ", " textures dans ", " Texturen in ", " texturas en ", " texture in "},
    {"Depth of field", "Profondeur de champ", "Tiefenschärfe", "Profundidad de campo", "Profondità di campo"},
    {"Original (the game's own)",
     "D'origine (celle du jeu)",
     "Original (die des Spiels)",
     "Original (la del juego)",
     "Originale (quella del gioco)"},
    {"Off (no blur)", "Non (aucun flou)", "Aus (keine Unschärfe)", "No (sin desenfoque)", "No (nessuna sfocatura)"},
    {"Custom (choose the strength)",
     "Personnalisée (force au choix)",
     "Eigene (Stärke wählbar)",
     "Personalizada (elige la fuerza)",
     "Personalizzata (scegli l'intensità)"},
    {"Blur strength", "Force du flou", "Stärke der Unschärfe", "Fuerza del desenfoque", "Intensità della sfocatura"},
    {" (the game's)", " (celle du jeu)", " (wie im Spiel)", " (la del juego)", " (quella del gioco)"},
    {" (none)", " (aucun)", " (keine)", " (nada)", " (nessuna)"},
    {"Needs Depth of field on Custom.",
     "Il faut Profondeur de champ sur Personnalisée.",
     "Braucht Tiefenschärfe auf Eigene.",
     "Requiere Profundidad de campo en Personalizada.",
     "Richiede Profondità di campo su Personalizzata."},
    {"Glow", "Halo lumineux", "Leuchten", "Resplandor", "Bagliore"},
    {"On (the game's own)", "Oui (celui du jeu)", "Ein (wie im Spiel)", "Sí (el del juego)", "Sì (quello del gioco)"},
    {"Anti-aliasing", "Anticrénelage", "Kantenglättung", "Antialiasing", "Anti-aliasing"},
    {"Supersampling 2x", "Suréchantillonnage 2x", "Supersampling 2x", "Supermuestreo 2x", "Supersampling 2x"},
    {"Supersampling 2x and FXAA",
     "Suréchantillonnage 2x et FXAA",
     "Supersampling 2x und FXAA",
     "Supermuestreo 2x y FXAA",
     "Supersampling 2x e FXAA"},
    {"Sharpening", "Netteté", "Nachschärfen", "Nitidez", "Nitidezza"},
    {"Light (25%)", "Légère (25 %)", "Leicht (25 %)", "Ligera (25 %)", "Leggera (25%)"},
    {"Medium (50%)", "Moyenne (50 %)", "Mittel (50 %)", "Media (50 %)", "Media (50%)"},
    {"Strong (75%)", "Forte (75 %)", "Stark (75 %)", "Fuerte (75 %)", "Forte (75%)"},
    {"Strongest (100%)", "Maximale (100 %)", "Maximal (100 %)", "Máxima (100 %)", "Massima (100%)"},
    {"Field of view", "Champ de vision", "Sichtfeld", "Campo de visión", "Campo visivo"},
    {"Field of view in cutscenes",
     "Champ de vision des cinématiques",
     "Sichtfeld in Zwischenszenen",
     "Campo de visión en las escenas",
     "Campo visivo nelle scene"},
    {"Off (the game's own view)",
     "Non (la vue du jeu)",
     "Aus (die Sicht des Spiels)",
     "No (la vista del juego)",
     "No (la vista del gioco)"},
    {" (the game's own)", " (celui du jeu)", " (wie im Spiel)", " (el del juego)", " (quello del gioco)"},
    {"Does nothing at the game's own 73.5°: choose another field of view first.",
     "Sans effet à 73,5°, la valeur du jeu : choisissez d'abord un autre champ de vision.",
     "Ohne Wirkung bei den 73,5° des Spiels: Wähle zuerst ein anderes Sichtfeld.",
     "No hace nada con los 73,5° del juego: elige antes otro campo de visión.",
     "Non ha effetto con i 73,5° del gioco: scegli prima un altro campo visivo."},
    {"Mute", "Muet", "Stumm", "Silenciar", "Muto"},
    {"On (no sound)", "Oui (aucun son)", "Ein (kein Ton)", "Sí (sin sonido)", "Sì (nessun suono)"},
    {"Volume", "Volume", "Lautstärke", "Volumen", "Volume"},
    {" (full)", " (maximum)", " (voll)", " (máximo)", " (massimo)"},
    {" (silent)", " (silence)", " (still)", " (silencio)", " (silenzio)"},
    {"Muted: turn Mute off to hear the game.",
     "Son coupé : désactivez Muet pour entendre le jeu.",
     "Stumm: Schalte Stumm aus, um das Spiel zu hören.",
     "En silencio: desactiva Silenciar para oír el juego.",
     "Audio disattivato: disattiva Muto per sentire il gioco."},
    {"Stats", "Statistiques", "Statistik", "Estadísticas", "Statistiche"},
    {"Compact", "Compactes", "Kompakt", "Compactas", "Compatte"},
    {"Detailed", "Détaillées", "Ausführlich", "Detalladas", "Dettagliate"},
    {"Compact mode", "Mode compact", "Kompaktmodus", "Modo compacto", "Modalità compatta"},
    {"Off (full screen)",
     "Non (tout l'écran)",
     "Aus (ganzer Bildschirm)",
     "No (toda la pantalla)",
     "No (tutto lo schermo)"},
    {"On (side panel)",
     "Oui (panneau latéral)",
     "Ein (Seitenleiste)",
     "Sí (panel lateral)",
     "Sì (pannello laterale)"},
    {"Keep a replay for bug reports",
     "Garder un replay pour les rapports",
     "Replay für Fehlerberichte behalten",
     "Guardar una repetición para informes",
     "Tieni un replay per le segnalazioni"},
    {"On (the last 5 seconds)",
     "Oui (les 5 dernières secondes)",
     "Ein (die letzten 5 Sekunden)",
     "Sí (los últimos 5 segundos)",
     "Sì (gli ultimi 5 secondi)"},
    {"Menu opacity", "Opacité du menu", "Deckkraft des Menüs", "Opacidad del menú", "Opacità del menu"},
    {"Custom", "Personnalisé", "Eigene", "Personalizado", "Personalizzato"},
    {"Default", "Par défaut", "Standard", "Predeterminado", "Predefinito"},
    {"Modern shooter", "Jeu de tir moderne", "Moderner Shooter", "Shooter moderno", "Sparatutto moderno"},
    {"Southpaw", "Gaucher", "Linkshänder (Sticks getauscht)", "Zurdo", "Mancino"},
    {"Swap shoot and reload",
     "Tir et recharge inversés",
     "Schießen und Nachladen getauscht",
     "Disparar y recargar invertidos",
     "Spara e ricarica invertiti"},
    {"Left-handed", "Pour gauchers", "Für Linkshänder", "Para zurdos", "Per mancini"},
    {"Side buttons", "Boutons latéraux", "Seitentasten", "Botones laterales", "Pulsanti laterali"},
    {"Controller layout",
     "Disposition de la manette",
     "Controller-Belegung",
     "Esquema del mando",
     "Schema del controller"},
    {"Keyboard and mouse layout",
     "Disposition clavier et souris",
     "Tastatur- und Mausbelegung",
     "Esquema de teclado y ratón",
     "Schema di tastiera e mouse"},
    {"Keyboard layout", "Disposition du clavier", "Tastaturbelegung", "Esquema del teclado", "Schema della tastiera"},
    {"Sticks", "Sticks", "Sticks", "Sticks", "Levette"},
    {"Normal (walk left, aim right)",
     "Normaux (gauche marche, droit visée)",
     "Normal (links gehen, rechts zielen)",
     "Normales (izq. andar, der. apuntar)",
     "Normali (sin. cammina, des. mira)"},
    {"Swapped (southpaw)",
     "Inversés (gaucher)",
     "Getauscht (Linkshänder)",
     "Intercambiados (zurdo)",
     "Scambiate (mancino)"},
    {"Zoom / scope", "Zoom / lunette", "Zoom / Zielfernrohr", "Zoom / mira", "Zoom / mirino"},
    {"Toggle (press again to stop)",
     "Bascule (appuyer de nouveau pour arrêter)",
     "Umschalten (nochmals drücken beendet)",
     "Alternar (pulsa otra vez para salir)",
     "Alterna (premi di nuovo per uscire)"},
    {"Hold (look while held)",
     "Maintien (tant qu'il est appuyé)",
     "Halten (solange gedrückt)",
     "Mantener (mientras se pulsa)",
     "Tieni premuto (finché premi)"},
    {"Left stick dead zone",
     "Zone morte du stick gauche",
     "Totzone des linken Sticks",
     "Zona muerta del stick izquierdo",
     "Zona morta della levetta sinistra"},
    {"Right stick dead zone",
     "Zone morte du stick droit",
     "Totzone des rechten Sticks",
     "Zona muerta del stick derecho",
     "Zona morta della levetta destra"},
    {"Keyboard and mouse", "Clavier et souris", "Tastatur und Maus", "Teclado y ratón", "Tastiera e mouse"},
    {"Off (keyboard as a PS2 controller)",
     "Non (clavier comme manette PS2)",
     "Aus (Tastatur als PS2-Controller)",
     "No (teclado como mando de PS2)",
     "No (tastiera come controller PS2)"},
    {"Auto (the game's own support)",
     "Auto (la prise en charge du jeu)",
     "Auto (Unterstützung des Spiels)",
     "Auto (el soporte del juego)",
     "Auto (il supporto del gioco)"},
    {"Keyboard picture", "Image du clavier", "Tastaturbild", "Imagen del teclado", "Immagine della tastiera"},
    {"Auto (desktop)", "Auto (bureau)", "Auto (Desktop)", "Auto (sobremesa)", "Auto (desktop)"},
    {"Auto (laptop)", "Auto (portable)", "Auto (Laptop)", "Auto (portátil)", "Auto (portatile)"},
    {"Desktop", "De bureau", "Desktop", "Sobremesa", "Desktop"},
    {"Laptop", "Portable", "Laptop", "Portátil", "Portatile"},
    {"Logs sent by themselves",
     "Journaux envoyés automatiquement",
     "Automatisch gesendete Protokolle",
     "Registros enviados automáticamente",
     "Registri inviati automaticamente"},
    {"Send logs", "Envoi des journaux", "Protokolle senden", "Enviar registros", "Invio dei registri"},
    {"Do not send anything", "Ne rien envoyer", "Nichts senden", "No enviar nada", "Non inviare nulla"},
    {"Errors only", "Erreurs seulement", "Nur Fehler", "Solo errores", "Solo errori"},
    {"Only when it goes wrong",
     "Seulement en cas de problème",
     "Nur bei Problemen",
     "Solo si algo falla",
     "Solo se qualcosa va storto"},
    {"After every session", "Après chaque partie", "Nach jeder Sitzung", "Tras cada sesión", "Dopo ogni sessione"},
    {"Description", "Description", "Beschreibung", "Descripción", "Descrizione"},
    {"Typing: Esc when done.",
     "Saisie en cours : Échap pour terminer.",
     "Eingabe: Esc, wenn du fertig bist.",
     "Escribiendo: Esc al terminar.",
     "Scrittura in corso: Esc per finire."},
    {"Pictures attached (kept apart, not for GitHub)",
     "Images jointes (à part, pas pour GitHub)",
     "Angehängte Bilder (getrennt, nicht für GitHub)",
     "Imágenes adjuntas (aparte, no para GitHub)",
     "Immagini allegate (a parte, non per GitHub)"},
    {"Left out", "Exclu", "Weggelassen", "Excluido", "Escluso"},
    {"Attached", "Joint", "Angehängt", "Adjunto", "Allegato"},
    {" older ones not shown (they stay as they were).",
     " plus anciens non affichés (ils restent tels quels).",
     " ältere nicht gezeigt (sie bleiben, wie sie waren).",
     " más antiguos no mostrados (se quedan como estaban).",
     " meno recenti non mostrati (restano come erano)."},
    {"Replay ", "Replay ", "Replay ", "Repetición ", "Replay "},
    {" pictures)", " images)", " Bilder)", " imágenes)", " immagini)"},
    {"Screenshot ", "Capture d'écran ", "Screenshot ", "Captura ", "Schermata "},
    {"No replay saved in this run yet: the 5 seconds before this menu opened are saved with the report.",
     "Pas encore de replay : les 5 secondes avant l'ouverture de ce menu seront enregistrées avec le rapport.",
     "Noch kein Replay: Die 5 Sekunden vor dem Öffnen dieses Menüs werden mit dem Bericht gespeichert.",
     "Aún no hay repetición: los 5 segundos antes de abrir este menú se guardan con el informe.",
     "Ancora nessun replay: i 5 secondi prima dell'apertura di questo menu vengono salvati con la "
     "segnalazione."},
    {"The replay is off (Interface tab), so no pictures of the last seconds.",
     "Le replay est désactivé (onglet Interface) : pas d'images des dernières secondes.",
     "Das Replay ist aus (Reiter Oberfläche), also keine Bilder der letzten Sekunden.",
     "La repetición está desactivada (pestaña Interfaz): no hay imágenes de los últimos segundos.",
     "Il replay è disattivato (scheda Interfaccia): nessuna immagine degli ultimi secondi."},
    {"A replay is being saved: it is attached when the report is saved.",
     "Un replay est en cours d'enregistrement : il sera joint au rapport.",
     "Ein Replay wird gerade gespeichert: Es wird dem Bericht angehängt.",
     "Se está guardando una repetición: se adjunta al guardar el informe.",
     "Un replay è in fase di salvataggio: verrà allegato alla segnalazione."},
    {"Add a few words? They help a lot. Save again to save it as it is.",
     "Ajouter quelques mots ? Ils aident beaucoup. Enregistrez de nouveau pour le garder tel quel.",
     "Ein paar Worte dazu? Sie helfen sehr. Nochmals speichern, um es so zu lassen.",
     "¿Añades unas palabras? Ayudan mucho. Guarda otra vez para dejarlo así.",
     "Aggiungi qualche parola? Aiutano molto. Salva di nuovo per lasciarla così."},
    {"Saving the report...",
     "Enregistrement du rapport...",
     "Bericht wird gespeichert...",
     "Guardando el informe...",
     "Salvataggio della segnalazione..."},
    {"Save the report", "Enregistrer le rapport", "Bericht speichern", "Guardar el informe", "Salva la segnalazione"},
    {"Open the reports folder",
     "Ouvrir le dossier des rapports",
     "Berichtsordner öffnen",
     "Abrir la carpeta de informes",
     "Apri la cartella delle segnalazioni"},
    {"Send the report", "Envoyer le rapport", "Bericht senden", "Enviar el informe", "Invia la segnalazione"},
    {"Report on GitHub", "Signaler sur GitHub", "Auf GitHub melden", "Informar en GitHub", "Segnala su GitHub"},
    {"Copy the pictures zip",
     "Copier le zip des images",
     "Bilder-Zip kopieren",
     "Copiar el zip de imágenes",
     "Copia lo zip delle immagini"},
    {"The report could not be saved: ",
     "Le rapport n'a pas pu être enregistré : ",
     "Der Bericht konnte nicht gespeichert werden: ",
     "No se pudo guardar el informe: ",
     "Impossibile salvare la segnalazione: "},
    {"Saved in reports\\",
     "Enregistré dans reports\\",
     "Gespeichert in reports\\",
     "Guardado en reports\\",
     "Salvato in reports\\"},
    {" (your words, report.txt, settings and logs: fine for a public GitHub issue)",
     " (vos mots, report.txt, réglages et journaux : peut aller sur GitHub)",
     " (deine Worte, report.txt, Einstellungen und Protokolle: darf öffentlich auf GitHub)",
     " (tus palabras, report.txt, ajustes y registros: puede ir a GitHub)",
     " (le tue parole, report.txt, impostazioni e registri: può andare su GitHub)"},
    {"): the game's art, so not for GitHub; keep it in case the developer asks for it",
     ") : images du jeu, donc pas pour GitHub ; gardez-le au cas où le développeur le demande",
     "): Bilder des Spiels, also nicht für GitHub; behalte es, falls der Entwickler danach fragt",
     "): arte del juego, así que no va a GitHub; guárdalo por si el desarrollador lo pide",
     "): grafica del gioco, quindi non per GitHub; conservalo nel caso lo sviluppatore lo chieda"},
    {"No pictures were attached.",
     "Aucune image jointe.",
     "Es wurden keine Bilder angehängt.",
     "No se adjuntó ninguna imagen.",
     "Nessuna immagine allegata."},
    {"Insert, Esc or Home: back to the game    Q / E or %s: switch tabs    Left / Right: change",
     "Inser, Échap ou Home : retour au jeu    Q / E ou %s : onglets    Gauche / Droite : changer",
     "Einfg, Esc oder Home: zurück zum Spiel    Q / E oder %s: Reiter    Links / Rechts: ändern",
     "Insert, Esc o Home: volver al juego    Q / E o %s: pestañas    Izquierda / Derecha: cambiar",
     "Ins, Esc o Home: torna al gioco    Q / E o %s: schede    Sinistra / Destra: cambia"},
    {"How the game is shown: fullscreen or a window, which screen, and how sharp.",
     "Comment le jeu s'affiche : plein écran ou fenêtre, sur quel écran, et sa netteté.",
     "Wie das Spiel gezeigt wird: Vollbild oder Fenster, welcher Bildschirm und wie scharf.",
     "Cómo se muestra el juego: pantalla completa o ventana, en qué monitor y con qué nitidez.",
     "Come viene mostrato il gioco: schermo intero o finestra, su quale monitor e con quale nitidezza."},
    {"The picture: widescreen, HD textures and, later, more.",
     "L'image : écran large, textures HD et plus encore.",
     "Das Bild: Breitbild, HD-Texturen und mehr.",
     "La imagen: pantalla panorámica, texturas HD y más.",
     "L'immagine: schermo panoramico, texture HD e altro."},
    {"How loud the game is.",
     "Le volume du jeu.",
     "Wie laut das Spiel ist.",
     "El volumen del juego.",
     "Il volume del gioco."},
    {"The speed numbers on screen and the look of this menu.",
     "Les chiffres de vitesse à l'écran et l'aspect de ce menu.",
     "Die Leistungswerte auf dem Bildschirm und das Aussehen dieses Menüs.",
     "Los números de rendimiento en pantalla y el aspecto de este menú.",
     "I numeri delle prestazioni sullo schermo e l'aspetto di questo menu."},
    {"Some changes take effect when you next start the game.",
     "Certains changements prendront effet au prochain démarrage du jeu.",
     "Einige Änderungen wirken erst beim nächsten Start des Spiels.",
     "Algunos cambios se aplican la próxima vez que inicies el juego.",
     "Alcune modifiche hanno effetto al prossimo avvio del gioco."},
    {"Back to the game", "Retour au jeu", "Zurück zum Spiel", "Volver al juego", "Torna al gioco"},
    {"Closes this menu; the game goes on where it stopped. Insert or Esc does the same.",
     "Ferme ce menu ; le jeu reprend où il s'était arrêté. Inser ou Échap fait de même.",
     "Schließt dieses Menü; das Spiel geht weiter, wo es stand. Einfg oder Esc bewirken dasselbe.",
     "Cierra este menú; el juego sigue donde estaba. Insert o Esc hacen lo mismo.",
     "Chiude questo menu; il gioco riprende da dove era. Ins o Esc fanno lo stesso."},
    {"Take a screenshot",
     "Faire une capture d'écran",
     "Screenshot aufnehmen",
     "Hacer una captura",
     "Cattura una schermata"},
    {"Save the last 5 seconds (bug replay)",
     "Enregistrer les 5 dernières secondes (replay de bug)",
     "Die letzten 5 Sekunden speichern (Fehler-Replay)",
     "Guardar los últimos 5 segundos (repetición)",
     "Salva gli ultimi 5 secondi (replay del problema)"},
    {"Save the last 5 seconds",
     "Enregistrer les 5 dernières secondes",
     "Die letzten 5 Sekunden speichern",
     "Guardar los últimos 5 segundos",
     "Salva gli ultimi 5 secondi"},
    {"Press again to restart (progress since your last save is lost)",
     "Appuyez encore pour redémarrer (progression non sauvegardée perdue)",
     "Nochmals drücken zum Neustart (Fortschritt seit dem letzten Speichern geht verloren)",
     "Pulsa otra vez para reiniciar (se pierde lo no guardado)",
     "Premi di nuovo per riavviare (i progressi non salvati vanno persi)"},
    {"Restart the game", "Redémarrer le jeu", "Spiel neu starten", "Reiniciar el juego", "Riavvia il gioco"},
    {"Press again to quit (progress since your last save is lost)",
     "Appuyez encore pour quitter (progression non sauvegardée perdue)",
     "Nochmals drücken zum Beenden (Fortschritt seit dem letzten Speichern geht verloren)",
     "Pulsa otra vez para salir (se pierde lo no guardado)",
     "Premi di nuovo per uscire (i progressi non salvati vanno persi)"},
    {"Quit the game", "Quitter le jeu", "Spiel beenden", "Salir del juego", "Esci dal gioco"},
    {"Closes the game. Anything since your last save is lost. Press twice.",
     "Ferme le jeu. Tout ce qui suit votre dernière sauvegarde est perdu. Appuyez deux fois.",
     "Beendet das Spiel. Alles seit dem letzten Speichern geht verloren. Zweimal drücken.",
     "Cierra el juego. Se pierde todo lo posterior al último guardado. Pulsa dos veces.",
     "Chiude il gioco. Tutto ciò che segue l'ultimo salvataggio va perso. Premi due volte."},
    {"Nothing", "Rien", "Nichts", "Nada", "Niente"},
    {"Shoot", "Tirer", "Schießen", "Disparar", "Spara"},
    {"Reload", "Recharger", "Nachladen", "Recargar", "Ricarica"},
    {"Melee / lower weapon",
     "Corps à corps / baisser l'arme",
     "Nahkampf / Waffe senken",
     "Cuerpo a cuerpo / bajar arma",
     "Corpo a corpo / abbassa arma"},
    {"Melee", "Mêlée", "Nahkampf", "Golpe", "Mischia"},
    {"Jump / action", "Saut / action", "Springen / Aktion", "Saltar / acción", "Salto / azione"},
    {"Jump\naction", "Saut\naction", "Sprung\nAktion", "Saltar\nacción", "Salto\nazione"},
    {"Crouch / stand",
     "S'accroupir / se lever",
     "Ducken / aufstehen",
     "Agacharse / levantarse",
     "Accovacciati / alzati"},
    {"Crouch\nstand", "S'ac-\ncroupir", "Ducken", "Aga-\ncharse", "Accovac-\nciati"},
    {"Zoom", "Zoom", "Zoom", "Zoom", "Zoom"},
    {"Zoom\nscope", "Zoom\nlunette", "Zoom", "Zoom\nmira", "Zoom\nmirino"},
    {"Magic", "Magie", "Magie", "Magia", "Magia"},
    {"Next weapon", "Arme suivante", "Nächste Waffe", "Arma siguiente", "Arma successiva"},
    {"Next\nweapon", "Arme\nsuiv.", "Waffe\nvor", "Arma\nsig.", "Arma\nsucc."},
    {"Previous weapon", "Arme précédente", "Vorige Waffe", "Arma anterior", "Arma precedente"},
    {"Prev.\nweapon", "Arme\nprécéd.", "Waffe\nzurück", "Arma\nant.", "Arma\nprec."},
    {"Switch weapon", "Changer d'arme", "Waffe wechseln", "Cambiar de arma", "Cambia arma"},
    {"Switch\nweapon", "Changer\nd'arme", "Waffe\nwechseln", "Cambiar\narma", "Cambia\narma"},
    {"Switch weapon back",
     "Arme précédente",
     "Waffe zurückwechseln",
     "Volver al arma anterior",
     "Torna all'arma precedente"},
    {"Reset camera", "Recentrer la caméra", "Kamera zurücksetzen", "Centrar la cámara", "Ricentra la visuale"},
    {"Reset\ncamera", "Centrer\ncaméra", "Kamera\nzentr.", "Centrar\ncámara", "Centra\nvisuale"},
    {"Main menu", "Menu principal", "Hauptmenü", "Menú principal", "Menu principale"},
    {"Main\nmenu", "Menu\nprincipal", "Haupt-\nmenü", "Menú\nprincipal", "Menu\nprincip."},
    {"Map", "Carte", "Karte", "Mapa", "Mappa"},
    {"Use shortcut item",
     "Utiliser l'objet du raccourci",
     "Schnellobjekt benutzen",
     "Usar el objeto rápido",
     "Usa l'oggetto rapido"},
    {"Use\nitem", "Utiliser\nobjet", "Objekt\nnutzen", "Usar\nobjeto", "Usa\noggetto"},
    {"Next shortcut item",
     "Objet suivant",
     "Nächstes Schnellobjekt",
     "Objeto rápido siguiente",
     "Oggetto rapido successivo"},
    {"Next\nitem", "Objet\nsuiv.", "Objekt\nvor", "Objeto\nsig.", "Oggetto\nsucc."},
    {"Previous shortcut item",
     "Objet précédent",
     "Voriges Schnellobjekt",
     "Objeto rápido anterior",
     "Oggetto rapido precedente"},
    {"Prev.\nitem", "Objet\nprécéd.", "Objekt\nzurück", "Objeto\nant.", "Oggetto\nprec."},
    {"Pick\nitem", "Choisir\nobjet", "Objekt\nwählen", "Elegir\nobjeto", "Scegli\noggetto"},
    {"Pause", "Pause", "Pause", "Pausa", "Pausa"},
    {"Forward", "Avancer", "Vor", "Adelante", "Avanti"},
    {"Back", "Reculer", "Zurück", "Atrás", "Indietro"},
    {"Left", "Gauche", "Links", "Izquierda", "Sinistra"},
    {"Right", "Droite", "Rechts", "Derecha", "Destra"},
    {"Weapon 1", "Arme 1", "Waffe 1", "Arma 1", "Arma 1"},
    {"Weapon 2", "Arme 2", "Waffe 2", "Arma 2", "Arma 2"},
    {"Weapon 3", "Arme 3", "Waffe 3", "Arma 3", "Arma 3"},
    {"Weapon 4", "Arme 4", "Waffe 4", "Arma 4", "Arma 4"},
    {"Hold\nto walk", "Tenir :\nmarcher", "Halten:\ngehen", "Mantener:\nandar", "Tieni:\ncammina"},
    {"Aim", "Viser", "Zielen", "Apuntar", "Mira"},
    {"Mouse\nBack", "Souris\narrière", "Maus\nzurück", "Ratón\natrás", "Mouse\nindietro"},
    {"Mouse\nFwd", "Souris\navant", "Maus\nvor", "Ratón\nadelante", "Mouse\navanti"},
    {"This\nmenu", "Ce\nmenu", "Dieses\nMenü", "Este\nmenú", "Questo\nmenu"},
    {"+M: this\nmenu", "+M : ce\nmenu", "+M: dieses\nMenü", "+M: este\nmenú", "+M: questo\nmenu"},
    {"Bug\nreplay", "Replay\nde bug", "Fehler-\nReplay", "Repe-\ntición", "Replay\nprobl."},
    {"Frame\ncapture", "Capture\nimage", "Bild-\naufz.", "Captura\nimagen", "Cattura\nimmag."},
    {"Walk / run", "Marcher / courir", "Gehen / laufen", "Andar / correr", "Cammina / corri"},
    {"walk / run", "marcher / courir", "gehen / laufen", "andar / correr", "cammina / corri"},
    {"Camera / aim", "Caméra / visée", "Kamera / Zielen", "Cámara / apuntar", "Visuale / mira"},
    {"camera / aim", "caméra / visée", "Kamera / Zielen", "cámara / apuntar", "visuale / mira"},
    {"%s key", "Touche %s", "Taste %s", "Tecla %s", "Tasto %s"},
    {"%s key (as the controller)",
     "Touche %s (comme la manette)",
     "Taste %s (als Controller)",
     "Tecla %s (como el mando)",
     "Tasto %s (come controller)"},
    {"Mouse: ", "Souris : ", "Maus: ", "Ratón: ", "Mouse: "},
    {"Trackpad: ", "Pavé tactile : ", "Touchpad: ", "Panel táctil: ", "Touchpad: "},
    {"Controller: ", "Manette : ", "Controller: ", "Mando: ", "Controller: "},
    {"Mouse", "Souris", "Maus", "Ratón", "Mouse"},
    {"Trackpad", "Pavé tactile", "Touchpad", "Panel táctil", "Touchpad"},
    {"Enter", "Entrée", "Enter", "Intro", "Invio"},
    {"Space", "Espace", "Leertaste", "Espacio", "Spazio"},
    {"Backspace", "Retour arrière", "Rücktaste", "Retroceso", "Backspace"},
    {"Caps", "Verr. maj", "Feststell", "Bloq Mayús", "Bloc Maiusc"},
    {"Shift", "Maj", "Umschalt", "Mayús", "Maiusc"},
    {"Ctrl", "Ctrl", "Strg", "Ctrl", "Ctrl"},
    {"Esc", "Échap", "Esc", "Esc", "Esc"},
    {"Insert", "Inser", "Einfg", "Insert", "Ins"},
    {"Delete", "Suppr", "Entf", "Supr", "Canc"},
    {"Home", "Début", "Pos1", "Inicio", "Inizio"},
    {"End", "Fin", "Ende", "Fin", "Fine"},
    {"PgUp", "Pg préc", "Bild auf", "Re Pág", "Pag su"},
    {"PgDn", "Pg suiv", "Bild ab", "Av Pág", "Pag giù"},
    {"PrtSc", "Impr", "Druck", "Impr", "Stamp"},
    {"ScrLk", "Arrêt d", "Rollen", "Bloq D", "Bl Scor"},
    {"D-pad up", "Croix haut", "Steuerkreuz oben", "Cruceta arriba", "Croce su"},
    {"D-pad down", "Croix bas", "Steuerkreuz unten", "Cruceta abajo", "Croce giù"},
    {"D-pad left", "Croix gauche", "Steuerkreuz links", "Cruceta izquierda", "Croce sinistra"},
    {"D-pad right", "Croix droite", "Steuerkreuz rechts", "Cruceta derecha", "Croce destra"},
    {"Cross", "Croix", "Kreuz", "Equis", "Croce (X)"},
    {"Circle", "Rond", "Kreis", "Círculo", "Cerchio"},
    {"Square", "Carré", "Quadrat", "Cuadrado", "Quadrato"},
    {"Triangle", "Triangle", "Dreieck", "Triángulo", "Triangolo"},
    {"Left stick", "Stick gauche", "Linker Stick", "Stick izquierdo", "Levetta sinistra"},
    {"Right stick", "Stick droit", "Rechter Stick", "Stick derecho", "Levetta destra"},
    {"Left stick up", "Stick gauche haut", "Linker Stick oben", "Stick izq. arriba", "Levetta sinistra su"},
    {"Left stick down", "Stick gauche bas", "Linker Stick unten", "Stick izq. abajo", "Levetta sinistra giù"},
    {"Left stick left",
     "Stick gauche à gauche",
     "Linker Stick links",
     "Stick izq. izquierda",
     "Levetta sinistra a sinistra"},
    {"Left stick right",
     "Stick gauche à droite",
     "Linker Stick rechts",
     "Stick izq. derecha",
     "Levetta sinistra a destra"},
    {"Right stick up", "Stick droit haut", "Rechter Stick oben", "Stick der. arriba", "Levetta destra su"},
    {"Right stick down", "Stick droit bas", "Rechter Stick unten", "Stick der. abajo", "Levetta destra giù"},
    {"Right stick left",
     "Stick droit à gauche",
     "Rechter Stick links",
     "Stick der. izquierda",
     "Levetta destra a sinistra"},
    {"Right stick right",
     "Stick droit à droite",
     "Rechter Stick rechts",
     "Stick der. derecha",
     "Levetta destra a destra"},
    {"Press the left stick",
     "Appui sur le stick gauche",
     "Linken Stick drücken",
     "Pulsar el stick izquierdo",
     "Premi la levetta sinistra"},
    {"Press the right stick",
     "Appui sur le stick droit",
     "Rechten Stick drücken",
     "Pulsar el stick derecho",
     "Premi la levetta destra"},
    {"Press the left stick (L3)",
     "Appui sur le stick gauche (L3)",
     "Linken Stick drücken (L3)",
     "Pulsar el stick izquierdo (L3)",
     "Premi la levetta sinistra (L3)"},
    {"Press the right stick (R3)",
     "Appui sur le stick droit (R3)",
     "Rechten Stick drücken (R3)",
     "Pulsar el stick derecho (R3)",
     "Premi la levetta destra (R3)"},
    {" / touchpad", " / pavé tactile", " / Touchpad", " / panel táctil", " / touchpad"},
    {"%s + %s together: end a Limit Break      Home button: this menu",
     "%s + %s ensemble : finir une Limite      Bouton Home : ce menu",
     "%s + %s zusammen: Limit beenden      Home-Taste: dieses Menü",
     "%s + %s a la vez: terminar un Límite      Botón Home: este menú",
     "%s + %s insieme: fine del Limit Break      Pulsante Home: questo menu"},
    {"Left button", "Bouton gauche", "Linke Taste", "Botón izquierdo", "Pulsante sinistro"},
    {"Right button", "Bouton droit", "Rechte Taste", "Botón derecho", "Pulsante destro"},
    {"Wheel up", "Molette vers le haut", "Mausrad nach oben", "Rueda arriba", "Rotellina su"},
    {"Wheel down", "Molette vers le bas", "Mausrad nach unten", "Rueda abajo", "Rotellina giù"},
    {"Press the wheel", "Clic sur la molette", "Mausrad drücken", "Pulsar la rueda", "Premi la rotellina"},
    {"Side button Forward (F12)",
     "Bouton latéral avant (F12)",
     "Seitentaste vor (F12)",
     "Botón lateral adelante (F12)",
     "Pulsante laterale avanti (F12)"},
    {"Side button Back (F11)",
     "Bouton latéral arrière (F11)",
     "Seitentaste zurück (F11)",
     "Botón lateral atrás (F11)",
     "Pulsante laterale indietro (F11)"},
    {"Move the mouse", "Bouger la souris", "Maus bewegen", "Mover el ratón", "Muovi il mouse"},
    {"Click, or tap with one finger",
     "Clic, ou toucher à un doigt",
     "Klick oder mit einem Finger tippen",
     "Clic o toque con un dedo",
     "Clic o tocco con un dito"},
    {"Tap with two fingers, or click here",
     "Toucher à deux doigts, ou clic ici",
     "Mit zwei Fingern tippen oder hier klicken",
     "Toque con dos dedos o clic aquí",
     "Tocco con due dita o clic qui"},
    {"Two fingers up (the wheel; to be checked)",
     "Deux doigts vers le haut (molette ; à vérifier)",
     "Zwei Finger nach oben (Mausrad; ungeprüft)",
     "Dos dedos arriba (rueda; por comprobar)",
     "Due dita su (rotellina; da verificare)"},
    {"Two fingers down (the wheel; to be checked)",
     "Deux doigts vers le bas (molette ; à vérifier)",
     "Zwei Finger nach unten (Mausrad; ungeprüft)",
     "Dos dedos abajo (rueda; por comprobar)",
     "Due dita giù (rotellina; da verificare)"},
    {"Slide one finger", "Glisser un doigt", "Mit einem Finger gleiten", "Deslizar un dedo", "Scorri un dito"},
    {"No wheel press or side buttons: give those actions keys.",
     "Ni clic de molette ni boutons latéraux : donnez des touches.",
     "Kein Raddruck, keine Seitentasten: lege Tasten dafür fest.",
     "Sin clic de rueda ni botones laterales: usa teclas.",
     "Niente clic di rotellina o pulsanti laterali: usa i tasti."},
    {"Plays like a mouse; semi-auto aiming (the game's options) helps.",
     "Comme une souris ; la visée semi-auto (options du jeu) aide.",
     "Wie eine Maus; halbautomatisches Zielen (Spieloptionen) hilft.",
     "Como un ratón; el apuntado semiautomático (opciones) ayuda.",
     "Come un mouse; la mira semiautomatica (opzioni) aiuta."},
    {"Controller (none plugged in; any controller works)",
     "Manette (aucune branchée ; toutes conviennent)",
     "Controller (keiner angeschlossen; jeder geht)",
     "Mando (ninguno conectado; sirve cualquiera)",
     "Controller (nessuno collegato; va bene qualsiasi)"},
    {"Xbox controller", "Manette Xbox", "Xbox-Controller", "Mando de Xbox", "Controller Xbox"},
    {"PlayStation controller (DualShock)",
     "Manette PlayStation (DualShock)",
     "PlayStation-Controller (DualShock)",
     "Mando de PlayStation (DualShock)",
     "Controller PlayStation (DualShock)"},
    {"Nintendo Switch Pro Controller",
     "Manette Nintendo Switch Pro",
     "Nintendo Switch Pro Controller",
     "Mando Nintendo Switch Pro",
     "Controller Nintendo Switch Pro"},
    {"Controller", "Manette", "Controller", "Mando", "Controller"},
    {"Keyboard (the game's own keys: pick one to change it)",
     "Clavier (touches du jeu : choisissez-en une pour la changer)",
     "Tastatur (Tasten des Spiels: zum Ändern auswählen)",
     "Teclado (teclas del juego: elige una para cambiarla)",
     "Tastiera (tasti del gioco: scegline uno per cambiarlo)"},
    {"Laptop keyboard (the game's own keys: pick one to change it)",
     "Clavier de portable (touches du jeu : choisissez-en une pour la changer)",
     "Laptop-Tastatur (Tasten des Spiels: zum Ändern auswählen)",
     "Teclado de portátil (teclas del juego: elige una para cambiarla)",
     "Tastiera del portatile (tasti del gioco: scegline uno per cambiarlo)"},
    {"Keyboard as a PS2 controller (pick a key to change it)",
     "Clavier comme manette PS2 (choisissez une touche pour la changer)",
     "Tastatur als PS2-Controller (Taste zum Ändern auswählen)",
     "Teclado como mando de PS2 (elige una tecla para cambiarla)",
     "Tastiera come controller PS2 (scegli un tasto per cambiarlo)"},
    {"Laptop keyboard as a PS2 controller (pick a key to change it)",
     "Clavier de portable comme manette PS2 (choisissez une touche pour la changer)",
     "Laptop-Tastatur als PS2-Controller (Taste zum Ändern auswählen)",
     "Teclado de portátil como mando de PS2 (elige una tecla para cambiarla)",
     "Tastiera del portatile come controller PS2 (scegli un tasto per cambiarlo)"},
    {"Screenshot saved: ",
     "Capture enregistrée : ",
     "Screenshot gespeichert: ",
     "Captura guardada: ",
     "Schermata salvata: "},
    {"The replay could not be saved (see last-run.log)",
     "Le replay n'a pas pu être enregistré (voir last-run.log)",
     "Das Replay konnte nicht gespeichert werden (siehe last-run.log)",
     "No se pudo guardar la repetición (mira last-run.log)",
     "Impossibile salvare il replay (vedi last-run.log)"},
    {"Replay saved: ", "Replay enregistré : ", "Replay gespeichert: ", "Repetición guardada: ", "Replay salvato: "},
    {" (Insert > Report attaches it)",
     " (Inser > Signaler le joint)",
     " (Einfg > Melden hängt es an)",
     " (Insert > Informe la adjunta)",
     " (Ins > Segnala lo allega)"},
    {"The replay is off: Insert > Interface > Keep a replay for bug reports",
     "Le replay est désactivé : Inser > Interface > Garder un replay pour les rapports",
     "Das Replay ist aus: Einfg > Oberfläche > Replay für Fehlerberichte behalten",
     "La repetición está desactivada: Insert > Interfaz > Guardar una repetición para informes",
     "Il replay è disattivato: Ins > Interfaccia > Tieni un replay per le segnalazioni"},
    {"Saving the replay (the last 5 seconds and the next 2)...",
     "Enregistrement du replay (les 5 dernières secondes et les 2 suivantes)...",
     "Replay wird gespeichert (die letzten 5 Sekunden und die nächsten 2)...",
     "Guardando la repetición (los últimos 5 segundos y los 2 siguientes)...",
     "Salvataggio del replay (gli ultimi 5 secondi e i prossimi 2)..."},
    {" (pre-alpha)", " (pré-alpha)", " (Pre-Alpha)", " (prealfa)", " (pre-alfa)"},
    {" - settings", " - réglages", " - Einstellungen", " - ajustes", " - impostazioni"},
    {"Vsync off (least delay, may tear)",
     "Sans vsync (délai minimal)",
     "Vsync aus (kaum Verzögerung)",
     "Sin vsync (menos retardo)",
     "Vsync no (meno ritardo)"},
    {"Vsync on (no tearing)",
     "Vsync (sans déchirures)",
     "Vsync ein (keine Bildrisse)",
     "Vsync (sin cortes)",
     "Vsync sì (senza strappi)"},
    {"Vsync fast (no tearing, less delay)",
     "Vsync rapide (moins de délai)",
     "Vsync schnell (keine Risse)",
     "Vsync rápida (sin cortes)",
     "Vsync rapida (senza strappi)"},
    {"FXAA (smooths edges, a little soft)",
     "FXAA (bords lissés, un peu flou)",
     "FXAA (glatte Kanten, etwas weich)",
     "FXAA (bordes suaves, algo borroso)",
     "FXAA (bordi lisci, un po' morbido)"},
    {"Supersampling 2x (sharp; needs an RTX 4070 or faster)",
     "Suréchantillonnage 2x (net ; demande une RTX 4070 ou mieux)",
     "Supersampling 2x (scharf; braucht eine RTX 4070 oder schneller)",
     "Supermuestreo 2x (nítido; requiere una RTX 4070 o superior)",
     "Supersampling 2x (nitido; richiede una RTX 4070 o superiore)"},
    {"Supersampling 2x and FXAA (RTX 4070 or faster)",
     "Suréchantillonnage 2x et FXAA (RTX 4070 ou mieux)",
     "Supersampling 2x und FXAA (RTX 4070 oder schneller)",
     "Supermuestreo 2x y FXAA (RTX 4070 o superior)",
     "Supersampling 2x e FXAA (RTX 4070 o superiore)"},
    {"4K (3840x2160, for 4K screens)",
     "4K (3840x2160, pour les écrans 4K)",
     "4K (3840x2160, für 4K-Bildschirme)",
     "4K (3840x2160, para pantallas 4K)",
     "4K (3840x2160, per schermi 4K)"},
    // Stop 86: the graphics card falling behind (pcsx2gs_glue.cpp, the Insert menu's Graphics tab).
    {"Draws at GS scale %d, twice the work of the same resolution without it: needs about an RTX 4070 or RX 7800 XT.",
     "Dessine à l'échelle GS %d, deux fois le travail de la même résolution sans : demande environ une RTX 4070 ou "
     "une RX 7800 XT.",
     "Zeichnet mit GS-Skalierung %d, doppelt so viel Arbeit wie dieselbe Auflösung ohne: braucht etwa eine RTX 4070 "
     "oder RX 7800 XT.",
     "Dibuja a escala GS %d, el doble de trabajo que la misma resolución sin él: requiere una RTX 4070 o RX 7800 XT "
     "aproximadamente.",
     "Disegna a scala GS %d, il doppio del lavoro della stessa risoluzione senza: richiede circa una RTX 4070 o "
     "RX 7800 XT."},
    {"The graphics card is falling behind: FXAA or Off is lighter.",
     "La carte graphique n'arrive pas à suivre : FXAA ou Désactivé est plus léger.",
     "Die Grafikkarte kommt nicht hinterher: FXAA oder Aus ist leichter.",
     "La tarjeta gráfica no da abasto: FXAA o No es más ligero.",
     "La scheda grafica non riesce a stare al passo: FXAA o No è più leggero."},
    {"The graphics card is falling behind: a lower Resolution in the settings window is lighter.",
     "La carte graphique n'arrive pas à suivre : une Résolution plus basse dans la fenêtre des réglages est plus "
     "légère.",
     "Die Grafikkarte kommt nicht hinterher: eine niedrigere Auflösung im Einstellungsfenster ist leichter.",
     "La tarjeta gráfica no da abasto: una Resolución más baja en la ventana de ajustes es más ligera.",
     "La scheda grafica non riesce a stare al passo: una Risoluzione più bassa nella finestra delle impostazioni è "
     "più leggera."},
    {"The graphics card is falling behind: Insert > Graphics > Anti-aliasing, FXAA or Off is lighter",
     "La carte graphique n'arrive pas à suivre : Inser > Graphismes > Anticrénelage, FXAA ou Désactivé est plus "
     "léger",
     "Die Grafikkarte kommt nicht hinterher: Einfg > Grafik > Kantenglättung, FXAA oder Aus ist leichter",
     "La tarjeta gráfica no da abasto: Insert > Gráficos > Antialiasing, FXAA o No es más ligero",
     "La scheda grafica non riesce a stare al passo: Ins > Grafica > Anti-aliasing, FXAA o No è più leggero"},
    {"The graphics card is falling behind: a lower Resolution in the settings window is lighter",
     "La carte graphique n'arrive pas à suivre : une Résolution plus basse dans la fenêtre des réglages est plus "
     "légère",
     "Die Grafikkarte kommt nicht hinterher: eine niedrigere Auflösung im Einstellungsfenster ist leichter",
     "La tarjeta gráfica no da abasto: una Resolución más baja en la ventana de ajustes es más ligera",
     "La scheda grafica non riesce a stare al passo: una Risoluzione più bassa nella finestra delle impostazioni è "
     "più leggera"},
    {" (narrower)", " (plus étroit)", " (enger)", " (más estrecho)", " (più stretto)"},
    {" (wider)", " (plus large)", " (weiter)", " (más amplio)", " (più ampio)"},
    {"Original (the game's own blur)",
     "D'origine (le flou du jeu)",
     "Original (die Unschärfe des Spiels)",
     "Original (el desenfoque del juego)",
     "Originale (la sfocatura del gioco)"},
    {"Custom, light (25% of the game's, cutscenes as the game's)",
     "Personnalisée, légère (25 % ; cinématiques d'origine)",
     "Eigene, leicht (25 %; Zwischenszenen wie im Spiel)",
     "Personalizada, ligera (25 %; escenas como en el juego)",
     "Personalizzata, leggera (25%; scene come nel gioco)"},
    {"Custom, half (50% of the game's, cutscenes as the game's)",
     "Personnalisée, moitié (50 % ; cinématiques d'origine)",
     "Eigene, halb (50 %; Zwischenszenen wie im Spiel)",
     "Personalizada, media (50 %; escenas como en el juego)",
     "Personalizzata, metà (50%; scene come nel gioco)"},
    {"Custom, most (75% of the game's, cutscenes as the game's)",
     "Personnalisée, forte (75 % ; cinématiques d'origine)",
     "Eigene, stark (75 %; Zwischenszenen wie im Spiel)",
     "Personalizada, fuerte (75 %; escenas como en el juego)",
     "Personalizzata, forte (75%; scene come nel gioco)"},
    {"Volume ", "Volume ", "Lautstärke ", "Volumen ", "Volume "},
    {"Muted", "Muet", "Stumm", "Silenciado", "Muto"},
    {"Game disc", "Disque du jeu", "Spieldisc", "Disco del juego", "Disco di gioco"},
    {"Not chosen yet", "Pas encore choisi", "Noch nicht gewählt", "Sin elegir todavía", "Non ancora scelto"},
    {"Browse", "Parcourir", "Wählen", "Examinar", "Sfoglia"},
    {"Clear", "Effacer", "Leeren", "Quitar", "Rimuovi"},
    {"HD movies", "Vidéos HD", "HD-Filme", "Vídeos HD", "Filmati HD"},
    {"Upscale", "Agrandir", "Skalieren", "Ampliar", "Migliora"},
    {"Upscaler", "Agrandissement", "Skalierer", "Ampliador", "Upscaler"},
    {"Detailed (Real-ESRGAN plus, slow)",
     "Détaillé (Real-ESRGAN plus, lent)",
     "Detailliert (Real-ESRGAN plus, langsam)",
     "Detallado (Real-ESRGAN plus, lento)",
     "Dettagliato (Real-ESRGAN plus, lento)"},
    {"Fast (Real-ESRGAN anime video, smoother)",
     "Rapide (Real-ESRGAN anime video, plus lisse)",
     "Schnell (Real-ESRGAN anime video, glatter)",
     "Rápido (Real-ESRGAN anime video, más suave)",
     "Veloce (Real-ESRGAN anime video, più morbido)"},
    {"Widescreen (16:9)",
     "Écran large (16:9)",
     "Breitbild (16:9)",
     "Pantalla panorámica (16:9)",
     "Schermo panoramico (16:9)"},
    {"Field of view also in cutscenes (they are framed for the game's own view)",
     "Champ de vision aussi dans les cinématiques (cadrées pour la vue du jeu)",
     "Sichtfeld auch in Zwischenszenen (für die Sicht des Spiels gestaltet)",
     "Campo de visión también en las escenas (pensadas para la vista del juego)",
     "Campo visivo anche nelle scene (inquadrate per la vista del gioco)"},
    {"Field of view also in cutscenes (choose a field of view other than the game's first)",
     "Champ de vision aussi dans les cinématiques (choisissez d'abord une autre valeur)",
     "Sichtfeld auch in Zwischenszenen (wähle zuerst ein anderes Sichtfeld)",
     "Campo de visión también en las escenas (elige antes otro campo de visión)",
     "Campo visivo anche nelle scene (scegli prima un altro campo visivo)"},
    {"Performance stats (F1 switches compact / detailed / off)",
     "Statistiques (F1 : compactes / détaillées / désactivées)",
     "Leistungswerte (F1: kompakt / ausführlich / aus)",
     "Estadísticas (F1: compactas / detalladas / no)",
     "Statistiche (F1: compatte / dettagliate / no)"},
    {"Save movies as they play (for HD movies; about 400 MB a minute)",
     "Enregistrer les vidéos jouées (pour la HD ; environ 400 Mo par minute)",
     "Filme beim Abspielen speichern (für HD-Filme; etwa 400 MB pro Minute)",
     "Guardar los vídeos al verlos (para HD; unos 400 MB por minuto)",
     "Salva i filmati mentre scorrono (per l'HD; circa 400 MB al minuto)"},
    {"Save textures as they are drawn (to make HD textures; into the textures folder's \"dumps\")",
     "Enregistrer les textures affichées (pour en faire des HD ; dans \"dumps\")",
     "Texturen beim Zeichnen speichern (für HD-Texturen; in den Ordner \"dumps\")",
     "Guardar las texturas mostradas (para hacerlas HD; en la carpeta \"dumps\")",
     "Salva le texture mostrate (per farne versioni HD; nella cartella \"dumps\")"},
    {"Glow (the game's soft light around bright things)",
     "Halo lumineux (la douce lumière du jeu autour des zones claires)",
     "Leuchten (das weiche Licht des Spiels um helle Dinge)",
     "Resplandor (la luz suave del juego alrededor de lo brillante)",
     "Bagliore (la luce soffusa del gioco intorno alle cose luminose)"},
    {"Show this window at every start (hold Shift to see it again)",
     "Afficher cette fenêtre à chaque démarrage (Maj enfoncée pour la revoir)",
     "Dieses Fenster bei jedem Start zeigen (sonst Umschalt gedrückt halten)",
     "Mostrar esta ventana en cada inicio (mantén Mayús para volver a verla)",
     "Mostra questa finestra a ogni avvio (tieni premuto Maiusc per rivederla)"},
    {"Look for a newer version at every start",
     "Chercher une nouvelle version à chaque démarrage",
     "Bei jedem Start nach neuer Version suchen",
     "Buscar una versión nueva en cada inicio",
     "Cerca una nuova versione a ogni avvio"},
    {"Look for a newer version at every start (asks GitHub; nothing about you is sent)",
     "Chercher une nouvelle version à chaque démarrage (sur GitHub ; rien sur vous n'est envoyé)",
     "Bei jedem Start nach neuer Version suchen (bei GitHub; nichts über dich wird gesendet)",
     "Buscar una versión nueva en cada inicio (en GitHub; no se envía nada sobre ti)",
     "Cerca una nuova versione a ogni avvio (su GitHub; nulla su di te viene inviato)"},
    {"Logs: not sent",
     "Journaux : non envoyés",
     "Protokolle: nicht gesendet",
     "Registros: no se envían",
     "Registri: non inviati"},
    {"Logs: errors only",
     "Journaux : erreurs",
     "Protokolle: nur Fehler",
     "Registros: solo errores",
     "Registri: solo errori"},
    {"Logs: when it goes wrong",
     "Journaux : si problème",
     "Protokolle: bei Problemen",
     "Registros: si algo falla",
     "Registri: se va storto"},
    {"Logs: every session",
     "Journaux : chaque partie",
     "Protokolle: jede Sitzung",
     "Registros: cada sesión",
     "Registri: ogni sessione"},
    {"Play", "Jouer", "Spielen", "Jugar", "Gioca"},
    {"Quit", "Quitter", "Beenden", "Salir", "Esci"},
    {"Add to Steam", "Ajouter à Steam", "Zu Steam", "Añadir a Steam", "Aggiungi a Steam"},
    {"Check for updates", "Mises à jour", "Nach Updates suchen", "Actualizaciones", "Aggiornamenti"},
    {"None (the game's own textures)",
     "Aucun (les textures du jeu)",
     "Keines (die Texturen des Spiels)",
     "Ninguno (las texturas del juego)",
     "Nessuno (le texture del gioco)"},
    {"None found (put a pack in a \"textures\" folder next to the game)",
     "Aucun pack dans \"textures\"",
     "Kein Paket in \"textures\"",
     "Ningún paquete en \"textures\"",
     "Nessun pacchetto in \"textures\""},
    {"No movies saved yet (turn on \"Save movies as they play\" below)",
     "Aucune vidéo (activez l'enregistrement ci-dessous)",
     "Noch keine Filme (unten das Speichern einschalten)",
     "Aún no hay vídeos (activa guardarlos abajo)",
     "Ancora nessun filmato (attiva il salvataggio qui sotto)"},
    {" movie saved, ", " vidéo enregistrée, ", " Film gespeichert, ", " vídeo guardado, ", " filmato salvato, "},
    {" movies saved, ",
     " vidéos enregistrées, ",
     " Filme gespeichert, ",
     " vídeos guardados, ",
     " filmati salvati, "},
    {" in HD", " en HD", " in HD", " en HD", " in HD"},
    {" to upscale)", " à agrandir)", " zu skalieren)", " por ampliar)", " da migliorare)"},
    {"Upscaling in its own window (you can play meanwhile)",
     "Agrandissement dans sa propre fenêtre (vous pouvez jouer)",
     "Wird in eigenem Fenster skaliert (du kannst solange spielen)",
     "Ampliando en su propia ventana (puedes jugar mientras)",
     "In corso nella sua finestra (intanto puoi giocare)"},
    {"Could not start the upscale.",
     "Impossible de lancer l'agrandissement.",
     "Die Skalierung konnte nicht gestartet werden.",
     "No se pudo iniciar la ampliación.",
     "Impossibile avviare l'upscaling."},
    {"Choose the HD texture pack folder (PCSX2 layout)",
     "Choisissez le dossier du pack de textures HD (format PCSX2)",
     "Ordner des HD-Texturpakets wählen (PCSX2-Aufbau)",
     "Elige la carpeta del paquete de texturas HD (formato PCSX2)",
     "Scegli la cartella del pacchetto di texture HD (formato PCSX2)"},
    {"Choose your disc image",
     "Choisissez votre image disque",
     "Wähle dein Disc-Abbild",
     "Elige tu imagen de disco",
     "Scegli la tua immagine disco"},
    {"Choose video2x.exe (from Video2X's Windows download, unzipped)",
     "Choisissez video2x.exe (téléchargement Windows de Video2X, décompressé)",
     "video2x.exe wählen (aus dem entpackten Windows-Download von Video2X)",
     "Elige video2x.exe (de la descarga de Video2X para Windows, descomprimida)",
     "Scegli video2x.exe (dal download di Video2X per Windows, estratto)"},
    {"Choose your disc image first (Browse, next to Game disc).",
     "Choisissez d'abord votre image disque (Parcourir, à côté de Disque du jeu).",
     "Wähle zuerst dein Disc-Abbild (Wählen, neben Spieldisc).",
     "Elige antes tu imagen de disco (Examinar, junto a Disco del juego).",
     "Scegli prima la tua immagine disco (Sfoglia, accanto a Disco di gioco)."},
    {"Yes", "Oui", "Ja", "Sí", "Sì"},
    {"No", "Non", "Nein", "No", "No"},
    {"Cancel", "Annuler", "Abbrechen", "Cancelar", "Annulla"},
    {"Borderless fullscreen covers the whole screen without changing its mode, so switching to other windows "
     "is quick. Window shows the game in a normal window.\n\nAlt+Enter switches between the two while you "
     "play. Changes at once, and the next start opens the same way.",
     "Le plein écran sans bordure couvre tout l'écran sans en changer le mode : passer à une autre fenêtre "
     "est rapide. Fenêtre affiche le jeu dans une fenêtre normale.\n\nAlt+Entrée passe de l'un à l'autre "
     "pendant le jeu. Effet immédiat, et le prochain démarrage s'ouvre de la même façon.",
     "Randloses Vollbild füllt den ganzen Bildschirm, ohne dessen Modus zu ändern, daher geht der Wechsel zu "
     "anderen Fenstern schnell. Fenster zeigt das Spiel in einem normalen Fenster.\n\nAlt+Enter wechselt im "
     "Spiel zwischen beiden. Wirkt sofort, und der nächste Start öffnet sich genauso.",
     "La pantalla completa sin bordes cubre todo el monitor sin cambiar su modo, así que pasar a otras "
     "ventanas es rápido. Ventana muestra el juego en una ventana normal.\n\nAlt+Intro cambia entre las dos "
     "mientras juegas. Se aplica al momento, y el próximo inicio se abre igual.",
     "Lo schermo intero senza bordi copre tutto il monitor senza cambiarne la modalità, quindi passare ad "
     "altre finestre è rapido. Finestra mostra il gioco in una finestra normale.\n\nAlt+Invio passa dall'una "
     "all'altra mentre giochi. Effetto immediato, e il prossimo avvio si apre allo stesso modo."},
    {"Vertical sync shows each picture when the screen is ready for it, so the picture never tears.\n\nOn: no "
     "tearing (as before). Off: the least delay between your hands and the picture, but a line can tear "
     "across it when the camera turns. Fast: no tearing with less delay than On (PCSX2's \"mailbox\"), if "
     "your screen and graphics card allow it; else it acts like On.\n\nThe game runs at its own speed "
     "whatever you choose. Changes at once.",
     "La synchro verticale montre chaque image quand l'écran est prêt : l'image ne se déchire jamais.\n\nOui "
     ": sans déchirures. Non : le délai le plus court entre vos mains et l'image, mais une ligne peut la "
     "couper quand la caméra tourne. Rapide : sans déchirures et avec moins de délai que Oui (le mode "
     "\"mailbox\" de PCSX2), si l'écran et la carte graphique le permettent ; sinon, comme Oui.\n\nLe jeu "
     "garde sa vitesse dans tous les cas. Effet immédiat.",
     "Die vertikale Synchronisation zeigt jedes Bild erst, wenn der Bildschirm bereit ist, damit es nie "
     "zerreißt.\n\nEin: keine Bildrisse. Aus: die geringste Verzögerung zwischen Hand und Bild, aber bei "
     "Kameradrehungen kann eine Linie durchs Bild laufen. Schnell: keine Bildrisse und weniger Verzögerung "
     "als Ein (PCSX2s \"mailbox\"), wenn Bildschirm und Grafikkarte es können; sonst wie Ein.\n\nDas Spiel "
     "läuft immer in seiner eigenen Geschwindigkeit. Wirkt sofort.",
     "La sincronización vertical muestra cada imagen cuando la pantalla está lista, para que nunca se "
     "corte.\n\nSí: sin cortes. No: el menor retardo entre tus manos y la imagen, pero puede aparecer una "
     "línea al girar la cámara. Rápida: sin cortes y con menos retardo que Sí (el \"mailbox\" de PCSX2), si "
     "tu pantalla y tu tarjeta gráfica lo permiten; si no, funciona como Sí.\n\nEl juego va a su propia "
     "velocidad elijas lo que elijas. Se aplica al momento.",
     "La sincronia verticale mostra ogni immagine quando lo schermo è pronto, così non si strappa mai.\n\nSì: "
     "senza strappi. No: il minimo ritardo tra le mani e l'immagine, ma una linea può attraversarla quando la "
     "visuale gira. Rapida: senza strappi e con meno ritardo di Sì (il \"mailbox\" di PCSX2), se schermo e "
     "scheda grafica lo permettono; altrimenti si comporta come Sì.\n\nIl gioco va comunque alla sua "
     "velocità. Effetto immediato."},
    {"Keeps the last 5 seconds of pictures in memory (small ones, about 10 MB), so when something goes wrong "
     "you can save what led up to it: press F7 while you play, or \"Save the last 5 seconds\" below. It also "
     "records 2 seconds more, then writes the pictures into the \"reports\" folder next to the game.\n\nThe "
     "pictures are the game's own art: never put them in a public post. The developer asks for them if they "
     "are needed. Changes at once.",
     "Garde en mémoire les 5 dernières secondes d'images (petites, environ 10 Mo) : si quelque chose se passe "
     "mal, vous pouvez enregistrer ce qui a précédé avec F7 pendant le jeu, ou avec \"Enregistrer les 5 "
     "dernières secondes\" ci-dessous. 2 secondes de plus sont enregistrées, puis les images vont dans le "
     "dossier \"reports\" à côté du jeu.\n\nCes images appartiennent au jeu : ne les publiez jamais. Le "
     "développeur les demande s'il en a besoin. Effet immédiat.",
     "Behält die letzten 5 Sekunden als kleine Bilder im Speicher (etwa 10 MB). Geht etwas schief, kannst du "
     "sichern, was davor geschah: F7 im Spiel oder unten \"Die letzten 5 Sekunden speichern\". Es nimmt noch "
     "2 Sekunden auf und schreibt die Bilder in den Ordner \"reports\" neben dem Spiel.\n\nDie Bilder gehören "
     "zum Spiel: Veröffentliche sie nie. Der Entwickler fragt danach, wenn er sie braucht. Wirkt sofort.",
     "Guarda en memoria los últimos 5 segundos de imágenes (pequeñas, unos 10 MB). Si algo falla, puedes "
     "guardar lo que pasó justo antes: pulsa F7 mientras juegas, o \"Guardar los últimos 5 segundos\" más "
     "abajo. Graba 2 segundos más y deja las imágenes en la carpeta \"reports\" junto al juego.\n\nLas "
     "imágenes son arte del juego: nunca las publiques. El desarrollador las pide si hacen falta. Se aplica "
     "al momento.",
     "Tiene in memoria gli ultimi 5 secondi di immagini (piccole, circa 10 MB). Se qualcosa va storto puoi "
     "salvare ciò che è successo prima: premi F7 mentre giochi, o \"Salva gli ultimi 5 secondi\" qui sotto. "
     "Registra altri 2 secondi, poi mette le immagini nella cartella \"reports\" accanto al gioco.\n\nLe "
     "immagini appartengono al gioco: non pubblicarle mai. Lo sviluppatore le chiede se servono. Effetto "
     "immediato."},
    {"How loud the whole game is: music, voices, effects and movies. 100% is the game's own level.\n\nThe "
     "sound pauses while this menu is open, so you hear the change when you go back to the game.",
     "Le volume de tout le jeu : musique, voix, effets et vidéos. 100 % est le niveau d'origine.\n\nLe son "
     "est en pause tant que ce menu est ouvert : vous entendrez le changement en revenant au jeu.",
     "Die Lautstärke des ganzen Spiels: Musik, Stimmen, Effekte und Filme. 100 % ist die des Spiels.\n\nDer "
     "Ton pausiert, solange dieses Menü offen ist. Du hörst die Änderung, wenn du zum Spiel zurückkehrst.",
     "El volumen de todo el juego: música, voces, efectos y vídeos. El 100 % es el nivel original.\n\nEl "
     "sonido se detiene mientras este menú está abierto: oirás el cambio al volver al juego.",
     "Il volume di tutto il gioco: musica, voci, effetti e filmati. 100% è il livello originale.\n\nL'audio è "
     "in pausa mentre questo menu è aperto: sentirai la differenza tornando al gioco."},
    {"On: no sound at all; the volume below is kept for when you turn it off again.\n\nChanges at once.",
     "Oui : aucun son ; le volume ci-dessous est conservé pour plus tard.\n\nEffet immédiat.",
     "Ein: gar kein Ton; die Lautstärke unten bleibt für später erhalten.\n\nWirkt sofort.",
     "Sí: sin ningún sonido; el volumen de abajo se conserva para cuando lo desactives.\n\nSe aplica al "
     "momento.",
     "Sì: nessun suono; il volume qui sotto resta memorizzato per quando lo riattivi.\n\nEffetto immediato."},
    {"The screen the game is shown on, for example a TV next to your monitor. Screens are listed by the names "
     "Windows gives them.\n\nTakes effect when you next start the game.",
     "L'écran où le jeu s'affiche, par exemple une télé à côté de votre moniteur. Les noms sont ceux de "
     "Windows.\n\nPrend effet au prochain démarrage du jeu.",
     "Der Bildschirm, auf dem das Spiel erscheint, zum Beispiel ein Fernseher neben deinem Monitor. Die Namen "
     "sind die von Windows.\n\nWirkt beim nächsten Start des Spiels.",
     "El monitor en el que se ve el juego, por ejemplo una tele junto a tu pantalla. Los nombres son los que "
     "da Windows.\n\nSe aplica la próxima vez que inicies el juego.",
     "Il monitor su cui appare il gioco, per esempio una TV accanto al tuo schermo. I nomi sono quelli di "
     "Windows.\n\nHa effetto al prossimo avvio del gioco."},
    {"How sharp the picture is. Fit the screen draws at your screen's own resolution. 1080p, 1440p and 4K "
     "draw at that size (a size larger than your screen is scaled down to it). Native is the PS2's own "
     "640x448, scaled up, for the original look.\n\nHigher resolutions need a faster graphics card. Takes "
     "effect when you next start the game.",
     "La finesse de l'image. Adaptée à l'écran dessine à la résolution de votre écran. 1080p, 1440p et 4K "
     "dessinent à cette taille (réduite si votre écran est plus petit). Native est le 640x448 de la PS2, "
     "agrandi, pour l'aspect d'origine.\n\nUne résolution plus haute demande une carte graphique plus rapide. "
     "Prend effet au prochain démarrage du jeu.",
     "Wie scharf das Bild ist. An den Bildschirm angepasst zeichnet in der Auflösung deines Bildschirms. "
     "1080p, 1440p und 4K zeichnen in dieser Größe (verkleinert, wenn dein Bildschirm kleiner ist). Nativ "
     "sind die 640x448 der PS2, vergrößert, für den ursprünglichen Look.\n\nHöhere Auflösungen brauchen eine "
     "schnellere Grafikkarte. Wirkt beim nächsten Start des Spiels.",
     "La nitidez de la imagen. Ajustada a la pantalla dibuja a la resolución de tu pantalla. 1080p, 1440p y "
     "4K dibujan a ese tamaño (se reduce si tu pantalla es menor). Nativa es el 640x448 de la PS2, ampliado, "
     "para el aspecto original.\n\nUna resolución mayor exige una tarjeta gráfica más rápida. Se aplica la "
     "próxima vez que inicies el juego.",
     "Quanto è nitida l'immagine. Adattata allo schermo disegna alla risoluzione del tuo schermo. 1080p, "
     "1440p e 4K disegnano a quella dimensione (ridotta se lo schermo è più piccolo). Nativa è il 640x448 "
     "della PS2, ingrandito, per l'aspetto originale.\n\nRisoluzioni più alte richiedono una scheda grafica "
     "più veloce. Ha effetto al prossimo avvio del gioco."},
    {"On: a wider 16:9 view of the world, nothing stretched (from Gabominated's PCSX2 widescreen patch). The "
     "HUD and menus are drawn by the game for 4:3, so they come out a little wider. Movies stay 4:3.\n\nOff: "
     "the original 4:3 picture.\n\nChanges at once.",
     "Oui : une vue 16:9 plus large du monde, sans étirement (d'après le patch écran large de Gabominated "
     "pour PCSX2). Le jeu dessine son interface et ses menus pour le 4:3 : ils sont donc un peu plus larges. "
     "Les vidéos restent en 4:3.\n\nNon : l'image 4:3 d'origine.\n\nEffet immédiat.",
     "Ein: eine weitere 16:9-Sicht auf die Welt, nichts wird gestreckt (nach Gabominateds Breitbild-Patch für "
     "PCSX2). Anzeigen und Menüs zeichnet das Spiel für 4:3, sie werden daher etwas breiter. Filme bleiben "
     "4:3.\n\nAus: das ursprüngliche 4:3-Bild.\n\nWirkt sofort.",
     "Sí: una vista 16:9 más amplia del mundo, sin estirar nada (del parche panorámico de Gabominated para "
     "PCSX2). El juego dibuja los indicadores y menús para 4:3, así que salen algo más anchos. Los vídeos "
     "siguen en 4:3.\n\nNo: la imagen 4:3 original.\n\nSe aplica al momento.",
     "Sì: una vista 16:9 più ampia del mondo, senza deformazioni (dalla patch widescreen di Gabominated per "
     "PCSX2). Il gioco disegna indicatori e menu per il 4:3, quindi risultano un po' più larghi. I filmati "
     "restano in 4:3.\n\nNo: l'immagine 4:3 originale.\n\nEffetto immediato."},
    {"Replaces the game's textures with a high-definition texture pack in PCSX2's format, if you have one. "
     "Put it in a \"textures\" folder next to the game, or choose it in the settings window before the "
     "game.\n\nTakes effect when you next start the game.",
     "Remplace les textures du jeu par un pack de textures haute définition au format PCSX2, si vous en avez "
     "un. Placez-le dans un dossier \"textures\" à côté du jeu, ou choisissez-le dans la fenêtre des réglages "
     "avant le jeu.\n\nPrend effet au prochain démarrage du jeu.",
     "Ersetzt die Texturen des Spiels durch ein HD-Texturpaket im Format von PCSX2, falls du eines hast. Lege "
     "es in einen Ordner \"textures\" neben dem Spiel oder wähle es im Einstellungsfenster vor dem "
     "Spiel.\n\nWirkt beim nächsten Start des Spiels.",
     "Sustituye las texturas del juego por un paquete de texturas en alta definición con el formato de PCSX2, "
     "si tienes uno. Ponlo en una carpeta \"textures\" junto al juego, o elígelo en la ventana de ajustes "
     "antes del juego.\n\nSe aplica la próxima vez que inicies el juego.",
     "Sostituisce le texture del gioco con un pacchetto di texture ad alta definizione nel formato di PCSX2, "
     "se ne hai uno. Mettilo in una cartella \"textures\" accanto al gioco, o sceglilo nella finestra delle "
     "impostazioni prima del gioco.\n\nHa effetto al prossimo avvio del gioco."},
    {"On: each movie is saved from your disc as it plays, to the \"movies_original\" folder next to the game "
     "(lossless, about 400 MB a minute). A skipped movie is saved up to the skip; watching it to the end "
     "later replaces it.\n\nUpscale the saved movies with the Upscale button in the settings window before "
     "the game (or any video upscaler) and the game plays the HD versions from \"movies_hd\" in their "
     "place.\n\nChanges from the next movie.",
     "Oui : chaque vidéo est copiée de votre disque pendant sa lecture, dans le dossier \"movies_original\" à "
     "côté du jeu (sans perte, environ 400 Mo par minute). Une vidéo passée est gardée jusqu'à cet endroit ; "
     "la regarder en entier plus tard la remplace.\n\nAgrandissez-les avec le bouton Agrandir de la fenêtre "
     "des réglages avant le jeu (ou un autre outil) : le jeu lira alors les versions HD du dossier "
     "\"movies_hd\".\n\nEffet dès la prochaine vidéo.",
     "Ein: Jeder Film wird beim Abspielen von deiner Disc in den Ordner \"movies_original\" neben dem Spiel "
     "gespeichert (verlustfrei, etwa 400 MB pro Minute). Ein übersprungener Film wird bis dahin gespeichert; "
     "siehst du ihn später ganz, wird er ersetzt.\n\nSkaliere die Filme mit dem Knopf Skalieren im "
     "Einstellungsfenster vor dem Spiel (oder einem anderen Programm); das Spiel zeigt dann die HD-Fassungen "
     "aus \"movies_hd\".\n\nWirkt ab dem nächsten Film.",
     "Sí: cada vídeo se guarda de tu disco mientras se ve, en la carpeta \"movies_original\" junto al juego "
     "(sin pérdida, unos 400 MB por minuto). Un vídeo saltado se guarda hasta ese punto; si lo ves entero más "
     "tarde, se sustituye.\n\nAmplía los vídeos con el botón Ampliar de la ventana de ajustes antes del juego "
     "(o con otro programa) y el juego mostrará las versiones HD de \"movies_hd\".\n\nSe aplica desde el "
     "próximo vídeo.",
     "Sì: ogni filmato viene salvato dal tuo disco mentre scorre, nella cartella \"movies_original\" accanto "
     "al gioco (senza perdita, circa 400 MB al minuto). Un filmato saltato viene salvato fino a quel punto; "
     "guardandolo per intero più tardi viene sostituito.\n\nMigliora i filmati con il pulsante Migliora della "
     "finestra delle impostazioni prima del gioco (o con un altro programma) e il gioco mostrerà le versioni "
     "HD da \"movies_hd\".\n\nHa effetto dal prossimo filmato."},
    {"On: every texture the game draws is saved once, at its original size, as a PNG in the \"dumps\" folder "
     "shown below (PCSX2's own texture dump, with PCSX2's file names). Only what you see is saved, so play "
     "through the parts you want sharper. With an HD texture pack on, only the textures the pack lacks are "
     "saved.\n\nUpscale them with a tool such as Upscayl or chaiNNer, keep each file's name, and put the "
     "results in the \"replacements\" folder beside \"dumps\": the game then draws them in place of its own "
     "(HD textures on, from the next start).\n\nChanges at once.",
     "Oui : chaque texture affichée est enregistrée une fois, à sa taille d'origine, en PNG dans le dossier "
     "\"dumps\" indiqué ci-dessous (avec les noms de fichiers de PCSX2). Seul ce que vous voyez est "
     "enregistré : jouez donc les passages voulus. Avec un pack HD, seules les textures absentes du pack le "
     "sont.\n\nAgrandissez-les avec un outil comme Upscayl ou chaiNNer, gardez le nom de chaque fichier et "
     "mettez les résultats dans le dossier \"replacements\" à côté de \"dumps\" : le jeu les utilisera "
     "(Textures HD activées, au prochain démarrage).\n\nEffet immédiat.",
     "Ein: Jede gezeichnete Textur wird einmal in Originalgröße als PNG im unten gezeigten Ordner \"dumps\" "
     "gespeichert (mit den Dateinamen von PCSX2). Gespeichert wird nur, was du siehst, also spiele die "
     "gewünschten Stellen. Mit einem HD-Paket nur die Texturen, die ihm fehlen.\n\nSkaliere sie mit einem "
     "Programm wie Upscayl oder chaiNNer, behalte die Dateinamen und lege die Ergebnisse in den Ordner "
     "\"replacements\" neben \"dumps\": Das Spiel zeigt dann diese (HD-Texturen ein, ab dem nächsten "
     "Start).\n\nWirkt sofort.",
     "Sí: cada textura que dibuja el juego se guarda una vez, a su tamaño original, como PNG en la carpeta "
     "\"dumps\" indicada abajo (con los nombres de archivo de PCSX2). Solo se guarda lo que ves, así que "
     "juega las partes que quieras mejorar. Con un paquete HD, solo las que le faltan.\n\nAmplíalas con un "
     "programa como Upscayl o chaiNNer, conserva el nombre de cada archivo y pon los resultados en la carpeta "
     "\"replacements\" junto a \"dumps\": el juego usará esas (con Texturas HD activado, desde el próximo "
     "inicio).\n\nSe aplica al momento.",
     "Sì: ogni texture disegnata dal gioco viene salvata una volta, a dimensione originale, come PNG nella "
     "cartella \"dumps\" indicata sotto (con i nomi di file di PCSX2). Viene salvato solo ciò che vedi, "
     "quindi gioca le parti che vuoi migliorare. Con un pacchetto HD, solo quelle che gli "
     "mancano.\n\nIngrandiscile con un programma come Upscayl o chaiNNer, mantieni il nome di ogni file e "
     "metti i risultati nella cartella \"replacements\" accanto a \"dumps\": il gioco userà quelle (con "
     "Texture HD attivo, dal prossimo avvio).\n\nEffetto immediato."},
    {"The game's own depth of field: the blur that softens distant things in play and what is out of focus in "
     "the in-engine cutscenes.\n\nOriginal: as on the PS2. Off: no blur, a sharper picture (the blur also hid "
     "some of the PS2's rough edges in the distance). Custom: the blur in play at the strength below, 0 to "
     "100% of the game's; cutscenes keep the game's own blur (it is set per pixel there, which cannot be "
     "scaled).\n\nChanges at once.",
     "La profondeur de champ du jeu : le flou qui adoucit les lointains pendant le jeu et ce qui n'est pas "
     "net dans les cinématiques du moteur.\n\nD'origine : comme sur PS2. Non : aucun flou, image plus nette "
     "(il cachait aussi des défauts de la PS2 au loin). Personnalisée : le flou pendant le jeu à la force "
     "choisie ci-dessous, de 0 à 100 % ; les cinématiques gardent celui du jeu (il y est réglé pixel par "
     "pixel).\n\nEffet immédiat.",
     "Die Tiefenschärfe des Spiels: die Unschärfe, die im Spiel Entferntes weich macht und in den "
     "Zwischenszenen alles außerhalb des Fokus.\n\nOriginal: wie auf der PS2. Aus: keine Unschärfe, "
     "schärferes Bild (sie verdeckte auch grobe Stellen in der Ferne). Eigene: die Unschärfe im Spiel mit der "
     "Stärke unten, 0 bis 100 %; Zwischenszenen behalten die des Spiels (dort ist sie pro Pixel "
     "festgelegt).\n\nWirkt sofort.",
     "La profundidad de campo del juego: el desenfoque que suaviza lo lejano al jugar y lo que queda fuera de "
     "foco en las escenas.\n\nOriginal: como en PS2. No: sin desenfoque, imagen más nítida (también tapaba "
     "defectos de la PS2 a lo lejos). Personalizada: el desenfoque al jugar con la fuerza de abajo, del 0 al "
     "100 %; las escenas conservan el del juego (allí se fija píxel a píxel).\n\nSe aplica al momento.",
     "La profondità di campo del gioco: la sfocatura che ammorbidisce le cose lontane mentre giochi e ciò che "
     "è fuori fuoco nelle scene.\n\nOriginale: come su PS2. No: nessuna sfocatura, immagine più nitida "
     "(nascondeva anche i difetti della PS2 in lontananza). Personalizzata: la sfocatura in gioco con "
     "l'intensità qui sotto, da 0 a 100%; le scene mantengono quella del gioco (lì è fissata pixel per "
     "pixel).\n\nEffetto immediato."},
    {"How strong the blur in play is with Depth of field on Custom: 100% is the game's own, 0% none. "
     "Cutscenes keep the game's. Changes at once.",
     "La force du flou pendant le jeu quand Profondeur de champ est sur Personnalisée : 100 % est celle du "
     "jeu, 0 % aucun flou. Les cinématiques gardent celui du jeu. Effet immédiat.",
     "Wie stark die Unschärfe im Spiel ist, wenn Tiefenschärfe auf Eigene steht: 100 % wie im Spiel, 0 % "
     "keine. Zwischenszenen behalten die des Spiels. Wirkt sofort.",
     "La fuerza del desenfoque al jugar con Profundidad de campo en Personalizada: 100 % es la del juego, 0 % "
     "nada. Las escenas conservan el del juego. Se aplica al momento.",
     "L'intensità della sfocatura in gioco con Profondità di campo su Personalizzata: 100% è quella del "
     "gioco, 0% nessuna. Le scene mantengono quella del gioco. Effetto immediato."},
    {"The game's soft glow around bright lights and shiny things.\n\nOn: as on the PS2. Off: a plainer, "
     "sharper picture. Changes at once.",
     "Le doux halo du jeu autour des lumières vives et des objets brillants.\n\nOui : comme sur PS2. Non : "
     "une image plus simple et plus nette. Effet immédiat.",
     "Das weiche Leuchten des Spiels um helle Lichter und glänzende Dinge.\n\nEin: wie auf der PS2. Aus: ein "
     "schlichteres, schärferes Bild. Wirkt sofort.",
     "El resplandor suave del juego alrededor de las luces intensas y lo brillante.\n\nSí: como en PS2. No: "
     "una imagen más sencilla y nítida. Se aplica al momento.",
     "Il bagliore soffuso del gioco intorno alle luci intense e alle cose lucide.\n\nSì: come su PS2. No: "
     "un'immagine più semplice e nitida. Effetto immediato."},
    {"Smooths the jagged edges of 3D objects.\n\nFXAA: a quick filter over the finished picture; edges are "
     "smoother but the picture gets a little soft. Supersampling 2x: the game is drawn at twice the "
     "resolution and shrunk to your screen, the cleanest edges, but it needs a much faster graphics card. "
     "Both: supersampling with FXAA on top.\n\nPCSX2's own FXAA and supersampling. Changes at once "
     "(supersampling takes a moment).",
     "Lisse les bords en escalier des objets 3D.\n\nFXAA : un filtre rapide sur l'image finie ; bords plus "
     "lisses, mais image un peu floue. Suréchantillonnage 2x : le jeu est dessiné au double de la résolution "
     "puis réduit, pour les bords les plus propres, mais il faut une carte graphique bien plus rapide. Les "
     "deux : le suréchantillonnage plus FXAA.\n\nCe sont ceux de PCSX2. Effet immédiat (un instant pour le "
     "suréchantillonnage).",
     "Glättet die Treppenkanten von 3D-Objekten.\n\nFXAA: ein schneller Filter über das fertige Bild; "
     "glattere Kanten, aber das Bild wird etwas weich. Supersampling 2x: Das Spiel wird in doppelter "
     "Auflösung gezeichnet und verkleinert, die saubersten Kanten, braucht aber eine viel schnellere "
     "Grafikkarte. Beides: Supersampling und darüber FXAA.\n\nBeides stammt aus PCSX2. Wirkt sofort "
     "(Supersampling braucht einen Moment).",
     "Suaviza los bordes dentados de los objetos 3D.\n\nFXAA: un filtro rápido sobre la imagen final; bordes "
     "más suaves, pero la imagen queda algo borrosa. Supermuestreo 2x: el juego se dibuja al doble de "
     "resolución y se reduce, los bordes más limpios, pero exige una tarjeta gráfica mucho más rápida. Ambos: "
     "supermuestreo con FXAA encima.\n\nSon los de PCSX2. Se aplica al momento (el supermuestreo tarda un "
     "instante).",
     "Ammorbidisce i bordi seghettati degli oggetti 3D.\n\nFXAA: un filtro veloce sull'immagine finita; bordi "
     "più lisci, ma immagine un po' morbida. Supersampling 2x: il gioco è disegnato al doppio della "
     "risoluzione e poi ridotto, i bordi più puliti, ma serve una scheda grafica molto più veloce. Entrambi: "
     "supersampling con sopra FXAA.\n\nSono quelli di PCSX2. Effetto immediato (il supersampling richiede un "
     "attimo)."},
    {"Sharpens the finished picture with AMD FidelityFX CAS (contrast adaptive sharpening, as in PCSX2), the "
     "sharpening that AMD's FSR builds on. Good with FXAA or the game's soft look; too strong brings out the "
     "PS2's rough textures.\n\nChanges at once.",
     "Renforce la netteté de l'image finie avec AMD FidelityFX CAS (comme dans PCSX2), la base de la netteté "
     "du FSR d'AMD. Utile avec FXAA ou l'aspect doux du jeu ; trop fort, il fait ressortir les textures "
     "grossières de la PS2.\n\nEffet immédiat.",
     "Schärft das fertige Bild mit AMD FidelityFX CAS (wie in PCSX2), auf dem auch AMDs FSR aufbaut. Gut mit "
     "FXAA oder dem weichen Look des Spiels; zu stark betont es die groben Texturen der PS2.\n\nWirkt sofort.",
     "Da nitidez a la imagen final con AMD FidelityFX CAS (como en PCSX2), la base de la nitidez del FSR de "
     "AMD. Va bien con FXAA o con el aspecto suave del juego; en exceso resalta las texturas toscas de la "
     "PS2.\n\nSe aplica al momento.",
     "Rende più nitida l'immagine finita con AMD FidelityFX CAS (come in PCSX2), su cui si basa la nitidezza "
     "dell'FSR di AMD. Utile con FXAA o con l'aspetto morbido del gioco; se troppo forte mette in risalto le "
     "texture grezze della PS2.\n\nEffetto immediato."},
    {"How much of the world the normal camera shows, as its angle. 73.5 degrees is the game's own view; "
     "higher shows more around Vincent, lower brings the view in closer.\n\nAiming, the sniper scope and the "
     "game's special cameras keep their own zoom. Works with widescreen on or off. Changes at once.",
     "La part du monde que montre la caméra normale, donnée par son angle. 73,5 degrés est la vue du jeu ; "
     "plus haut en montre plus autour de Vincent, plus bas rapproche la vue.\n\nLa visée, la lunette et les "
     "caméras spéciales gardent leur propre zoom. Fonctionne avec ou sans écran large. Effet immédiat.",
     "Wie viel von der Welt die normale Kamera zeigt, als Winkel. 73,5 Grad ist die Sicht des Spiels; mehr "
     "zeigt mehr um Vincent herum, weniger holt das Bild näher heran.\n\nZielen, Zielfernrohr und besondere "
     "Kameras behalten ihren eigenen Zoom. Geht mit und ohne Breitbild. Wirkt sofort.",
     "Cuánto mundo muestra la cámara normal, según su ángulo. 73,5 grados es la vista del juego; más muestra "
     "más alrededor de Vincent, menos acerca la vista.\n\nAl apuntar, la mira y las cámaras especiales "
     "conservan su propio zoom. Funciona con o sin pantalla panorámica. Se aplica al momento.",
     "Quanta parte del mondo mostra la visuale normale, come angolo. 73,5 gradi è la vista del gioco; di più "
     "mostra più spazio intorno a Vincent, di meno avvicina la vista.\n\nLa mira, il mirino e le visuali "
     "speciali mantengono il proprio zoom. Funziona con o senza schermo panoramico. Effetto immediato."},
    {"Off: cutscenes keep the game's own view, as they were framed by hand (a wider view can show the edges "
     "of the sets).\n\nOn: the field of view above is used in cutscenes too. Changes at once.",
     "Non : les cinématiques gardent la vue du jeu, cadrée à la main (une vue plus large peut montrer les "
     "bords des décors).\n\nOui : le champ de vision ci-dessus s'y applique aussi. Effet immédiat.",
     "Aus: Zwischenszenen behalten die Sicht des Spiels, so wie sie von Hand gestaltet wurden (eine weitere "
     "Sicht kann die Ränder der Kulissen zeigen).\n\nEin: Das Sichtfeld oben gilt auch dort. Wirkt sofort.",
     "No: las escenas conservan la vista del juego, encuadrada a mano (una vista más amplia puede mostrar los "
     "bordes de los decorados).\n\nSí: el campo de visión de arriba se usa también en ellas. Se aplica al "
     "momento.",
     "No: le scene mantengono la vista del gioco, inquadrata a mano (una vista più ampia può mostrare i bordi "
     "degli scenari).\n\nSì: il campo visivo qui sopra vale anche lì. Effetto immediato."},
    {"Speed numbers at the top of the screen. Compact: frames per second, frame time, CPU use and sound gaps. "
     "Detailed adds a second row of numbers for testing.\n\nF1 switches between off, compact and detailed "
     "while you play. Changes at once.",
     "Des chiffres de vitesse en haut de l'écran. Compactes : images par seconde, durée d'une image, "
     "processeur et coupures du son. Détaillées ajoute une deuxième ligne pour les tests.\n\nF1 passe de "
     "désactivées à compactes puis détaillées pendant le jeu. Effet immédiat.",
     "Leistungswerte am oberen Bildschirmrand. Kompakt: Bilder pro Sekunde, Bildzeit, CPU-Last und Tonlücken. "
     "Ausführlich zeigt eine zweite Zeile zum Testen.\n\nF1 wechselt im Spiel zwischen aus, kompakt und "
     "ausführlich. Wirkt sofort.",
     "Números de rendimiento arriba en la pantalla. Compactas: imágenes por segundo, tiempo por imagen, uso "
     "de CPU y cortes de sonido. Detalladas añade una segunda fila para pruebas.\n\nF1 cambia entre no, "
     "compactas y detalladas mientras juegas. Se aplica al momento.",
     "Numeri delle prestazioni in alto sullo schermo. Compatte: immagini al secondo, tempo per immagine, uso "
     "della CPU e interruzioni dell'audio. Dettagliate aggiunge una seconda riga per i test.\n\nF1 passa tra "
     "no, compatte e dettagliate mentre giochi. Effetto immediato."},
    {"On: this menu is a panel at the left, so you can watch the game change while you try settings. Off: it "
     "covers the whole screen, with help beside each option.\n\nChanges at once.",
     "Oui : ce menu est un panneau à gauche, pour voir le jeu changer pendant vos essais. Non : il couvre "
     "tout l'écran, avec l'aide à côté de chaque option.\n\nEffet immédiat.",
     "Ein: Dieses Menü ist eine Leiste links, damit du siehst, wie sich das Spiel beim Ausprobieren ändert. "
     "Aus: Es füllt den ganzen Bildschirm, mit Hilfe neben jeder Option.\n\nWirkt sofort.",
     "Sí: este menú es un panel a la izquierda, para ver cómo cambia el juego mientras pruebas. No: ocupa "
     "toda la pantalla, con ayuda junto a cada opción.\n\nSe aplica al momento.",
     "Sì: questo menu è un pannello a sinistra, per vedere il gioco cambiare mentre provi. No: copre tutto lo "
     "schermo, con l'aiuto accanto a ogni opzione.\n\nEffetto immediato."},
    {"How solid this menu's backgrounds are: lower lets more of the game show through, 100% is solid. The "
     "text stays solid.\n\nLeft / Right or drag. Changes at once.",
     "L'opacité des fonds de ce menu : plus bas laisse mieux voir le jeu, 100 % est opaque. Le texte reste "
     "opaque.\n\nGauche / Droite ou glisser. Effet immédiat.",
     "Wie deckend die Hintergründe dieses Menüs sind: Weniger lässt mehr vom Spiel durchscheinen, 100 % ist "
     "deckend. Der Text bleibt deckend.\n\nLinks / Rechts oder ziehen. Wirkt sofort.",
     "Lo opacos que son los fondos de este menú: menos deja ver más el juego, 100 % es opaco. El texto sigue "
     "opaco.\n\nIzquierda / Derecha o arrastrar. Se aplica al momento.",
     "Quanto sono opachi gli sfondi di questo menu: di meno lascia vedere di più il gioco, 100% è opaco. Il "
     "testo resta opaco.\n\nSinistra / Destra o trascina. Effetto immediato."},
    {"Which keyboard the pictures below show: a desktop one, or a laptop one (no number pad, the Fn key, a "
     "trackpad). Auto picks the laptop when this PC has a battery and a touchpad.\n\nOn a laptop, Ctrl+M "
     "opens this menu (for keyboards without Insert) and Ctrl with 1, 7, 8 or 0 stands for F1, F7, F8 and F10.",
     "Le clavier montré ci-dessous : de bureau, ou de portable (sans pavé numérique, avec Fn et un pavé "
     "tactile). Auto choisit le portable si ce PC a une batterie et un pavé tactile.\n\nSur un portable, "
     "Ctrl+M ouvre ce menu (pour les claviers sans Inser) et Ctrl avec 1, 7, 8 ou 0 remplace F1, F7, F8 et "
     "F10.",
     "Welche Tastatur die Bilder unten zeigen: eine Desktop- oder eine Laptop-Tastatur (ohne Ziffernblock, "
     "mit Fn und Touchpad). Auto nimmt den Laptop, wenn dieser PC Akku und Touchpad hat.\n\nAuf einem Laptop "
     "öffnet Strg+M dieses Menü (für Tastaturen ohne Einfg), und Strg mit 1, 7, 8 oder 0 steht für F1, F7, F8 "
     "und F10.",
     "Qué teclado muestran las imágenes de abajo: de sobremesa o de portátil (sin teclado numérico, con Fn y "
     "panel táctil). Auto elige el portátil si este PC tiene batería y panel táctil.\n\nEn un portátil, "
     "Ctrl+M abre este menú (para teclados sin Insert) y Ctrl con 1, 7, 8 o 0 equivale a F1, F7, F8 y F10.",
     "Quale tastiera mostrano le immagini qui sotto: da desktop o da portatile (senza tastierino numerico, "
     "con Fn e touchpad). Auto sceglie il portatile se questo PC ha batteria e touchpad.\n\nSu un portatile, "
     "Ctrl+M apre questo menu (per le tastiere senza Ins) e Ctrl con 1, 7, 8 o 0 vale F1, F7, F8 e F10."},
    {"The keyboard works as a PS2 controller; any Xbox, PlayStation or other controller works as the PS2 "
     "pad.\n\nWith Keyboard and mouse on Auto, the game's own keys and mouse buttons are set in its Options > "
     "Config. The pictures follow the controller plugged in.\n\nComing later: the game's own button prompts "
     "in the glyphs of the controller or keyboard you are using.",
     "Le clavier fonctionne comme une manette PS2 ; toute manette Xbox, PlayStation ou autre sert de manette "
     "PS2.\n\nAvec Clavier et souris sur Auto, les touches et boutons de souris du jeu se règlent dans son "
     "menu Options > Config. Les images suivent la manette branchée.\n\nPlus tard : les boutons affichés par "
     "le jeu avec les symboles de la manette ou du clavier utilisé.",
     "Die Tastatur arbeitet als PS2-Controller; jeder Xbox-, PlayStation- oder andere Controller dient als "
     "PS2-Pad.\n\nMit Tastatur und Maus auf Auto legst du die Tasten des Spiels unter Optionen > Config im "
     "Spiel fest. Die Bilder richten sich nach dem angeschlossenen Controller.\n\nKommt später: die "
     "Tastenhinweise des Spiels mit den Symbolen deines Controllers oder deiner Tastatur.",
     "El teclado funciona como mando de PS2; cualquier mando de Xbox, PlayStation u otro sirve como mando de "
     "PS2.\n\nCon Teclado y ratón en Auto, las teclas y botones del ratón del juego se ajustan en su menú "
     "Opciones > Config. Las imágenes siguen al mando conectado.\n\nMás adelante: los botones que muestra el "
     "juego con los símbolos del mando o teclado que uses.",
     "La tastiera funziona come controller PS2; qualsiasi controller Xbox, PlayStation o altro fa da pad "
     "PS2.\n\nCon Tastiera e mouse su Auto, i tasti e i pulsanti del mouse del gioco si impostano nelle sue "
     "Opzioni > Config. Le immagini seguono il controller collegato.\n\nIn futuro: i pulsanti mostrati dal "
     "gioco con i simboli del controller o della tastiera in uso."},
    {"Auto: the game's own USB keyboard and mouse support. They are plugged into the game the first time you "
     "press a key or click in the game; then the Windows pointer is hidden and kept in the window while the "
     "game is in front, so the mouse aims (Alt+Tab or this menu gives it back). Set the keys and the mouse "
     "speed in the game's own Options. The game's mouse has three buttons and the wheel, so the side buttons "
     "reach it as keys: Back = F11, Forward = F12 (map them in the game's controls by pressing them; we "
     "recommend Reload and Melee on F11 and F12, to have them on the mouse). A controller always "
     "works.\n\nOff: the keyboard works as a PS2 controller (when no controller is plugged in) and the game "
     "sees no keyboard or mouse.\n\nInsert, F1 and F8 stay this port's own keys. Changes at once.",
     "Auto : la prise en charge du clavier et de la souris USB par le jeu. Ils sont branchés dans le jeu à la "
     "première touche ou au premier clic ; le pointeur de Windows est alors caché et retenu dans la fenêtre "
     "tant que le jeu est devant, et la souris vise (Alt+Tab ou ce menu le libère). Réglez les touches et la "
     "vitesse de la souris dans les Options du jeu. La souris du jeu a trois boutons et la molette ; les "
     "boutons latéraux arrivent donc comme des touches : arrière = F11, avant = F12 (à attribuer dans les "
     "commandes du jeu ; nous conseillons Recharger et Mêlée). Une manette fonctionne toujours.\n\nNon : le "
     "clavier sert de manette PS2 (si aucune manette n'est branchée) et le jeu ne voit ni clavier ni "
     "souris.\n\nInser, F1 et F8 restent les touches de ce portage. Effet immédiat.",
     "Auto: die eigene Unterstützung des Spiels für USB-Tastatur und -Maus. Sie werden beim ersten "
     "Tastendruck oder Klick im Spiel eingesteckt; dann ist der Windows-Zeiger verborgen und bleibt im "
     "Fenster, solange das Spiel vorn ist, und die Maus zielt (Alt+Tab oder dieses Menü gibt ihn frei). "
     "Tasten und Mausgeschwindigkeit stellst du in den Optionen des Spiels ein. Die Maus des Spiels hat drei "
     "Tasten und das Rad, die Seitentasten kommen daher als Tasten an: zurück = F11, vor = F12 (in der "
     "Steuerung des Spiels zuweisen; wir empfehlen Nachladen und Nahkampf). Ein Controller geht "
     "immer.\n\nAus: Die Tastatur arbeitet als PS2-Controller (wenn keiner angeschlossen ist), und das Spiel "
     "sieht weder Tastatur noch Maus.\n\nEinfg, F1 und F8 bleiben Tasten dieses Ports. Wirkt sofort.",
     "Auto: el soporte del propio juego para teclado y ratón USB. Se conectan al juego la primera vez que "
     "pulsas una tecla o haces clic; entonces el puntero de Windows se oculta y queda en la ventana mientras "
     "el juego está delante, y el ratón apunta (Alt+Tab o este menú lo libera). Ajusta las teclas y la "
     "velocidad del ratón en las Opciones del juego. El ratón del juego tiene tres botones y la rueda, así "
     "que los laterales llegan como teclas: atrás = F11, adelante = F12 (asígnalos en los controles del "
     "juego; recomendamos Recargar y Golpe). Un mando funciona siempre.\n\nNo: el teclado funciona como mando "
     "de PS2 (si no hay ninguno conectado) y el juego no ve teclado ni ratón.\n\nInsert, F1 y F8 siguen "
     "siendo teclas de este port. Se aplica al momento.",
     "Auto: il supporto del gioco stesso per tastiera e mouse USB. Vengono collegati al gioco la prima volta "
     "che premi un tasto o fai clic; allora il puntatore di Windows è nascosto e resta nella finestra finché "
     "il gioco è in primo piano, e il mouse mira (Alt+Tab o questo menu lo libera). Imposta i tasti e la "
     "velocità del mouse nelle Opzioni del gioco. Il mouse del gioco ha tre pulsanti e la rotellina, quindi i "
     "laterali arrivano come tasti: indietro = F11, avanti = F12 (assegnali nei comandi del gioco; "
     "consigliamo Ricarica e Mischia). Un controller funziona sempre.\n\nNo: la tastiera fa da controller PS2 "
     "(se non ce n'è uno collegato) e il gioco non vede tastiera né mouse.\n\nIns, F1 e F8 restano tasti di "
     "questo port. Effetto immediato."},
    {"A layout for the controller's buttons. Default is the game's own. Modern shooter: R2 shoots, L2 zooms, "
     "R1 switches weapon, square reloads, circle crouches, R3 melee. Southpaw: the default buttons with the "
     "sticks swapped. Swap shoot and reload: R2 shoots, R1 reloads.\n\nOr pick any button in the picture "
     "below to give it another action. Goes into the game's own settings (saved on the memory card with "
     "them). Changes at once.",
     "Une disposition des boutons de la manette. Par défaut est celle du jeu. Jeu de tir moderne : R2 tire, "
     "L2 zoome, R1 change d'arme, carré recharge, rond s'accroupit, R3 mêlée. Gaucher : les boutons par "
     "défaut avec les sticks inversés. Tir et recharge inversés : R2 tire, R1 recharge.\n\nOu choisissez un "
     "bouton dans l'image ci-dessous pour lui donner une autre action. Va dans les réglages du jeu "
     "(enregistrés avec eux sur la carte mémoire). Effet immédiat.",
     "Eine Belegung für die Controller-Tasten. Standard ist die des Spiels. Moderner Shooter: R2 schießt, L2 "
     "zoomt, R1 wechselt die Waffe, Quadrat lädt nach, Kreis duckt, R3 Nahkampf. Linkshänder: die "
     "Standardtasten mit getauschten Sticks. Schießen und Nachladen getauscht: R2 schießt, R1 lädt "
     "nach.\n\nOder wähle im Bild unten eine Taste, um ihr eine andere Aktion zu geben. Geht in die "
     "Einstellungen des Spiels (mit ihnen auf der Memory Card gespeichert). Wirkt sofort.",
     "Un esquema para los botones del mando. Predeterminado es el del juego. Shooter moderno: R2 dispara, L2 "
     "hace zoom, R1 cambia de arma, cuadrado recarga, círculo agacha, R3 golpe. Zurdo: los botones "
     "predeterminados con los sticks intercambiados. Disparar y recargar invertidos: R2 dispara, R1 "
     "recarga.\n\nO elige un botón en la imagen de abajo para darle otra acción. Va a los ajustes del juego "
     "(guardados con ellos en la tarjeta de memoria). Se aplica al momento.",
     "Uno schema per i pulsanti del controller. Predefinito è quello del gioco. Sparatutto moderno: R2 spara, "
     "L2 zoom, R1 cambia arma, quadrato ricarica, cerchio accovaccia, R3 mischia. Mancino: i pulsanti "
     "predefiniti con le levette scambiate. Spara e ricarica invertiti: R2 spara, R1 ricarica.\n\nOppure "
     "scegli un pulsante nell'immagine qui sotto per dargli un'altra azione. Va nelle impostazioni del gioco "
     "(salvate con esse sulla memory card). Effetto immediato."},
    {"A layout for the keyboard and mouse. Default is the game's own. Modern shooter: right mouse zooms, C "
     "crouches, G magic, Tab main menu, X and the wheel press reset the camera, mouse Back melee and Forward "
     "reload (R and F do nothing). Left-handed: I J K L move, keys on the right of the keyboard. Side "
     "buttons: the default with Melee on the mouse's Back button and Reload on Forward.\n\nOr pick any key or "
     "mouse button in the pictures below. Goes into the game's own settings (saved on the memory card with "
     "them). Changes at once.",
     "Une disposition du clavier et de la souris. Par défaut est celle du jeu. Jeu de tir moderne : clic "
     "droit zoome, C s'accroupit, G magie, Tab menu principal, X et le clic molette recentrent la caméra, "
     "bouton arrière mêlée et avant recharge (R et F ne font rien). Pour gauchers : I J K L pour marcher, "
     "touches à droite du clavier. Boutons latéraux : par défaut, avec Mêlée sur le bouton arrière et "
     "Recharger sur l'avant.\n\nOu choisissez une touche ou un bouton dans les images ci-dessous. Va dans les "
     "réglages du jeu (enregistrés avec eux sur la carte mémoire). Effet immédiat.",
     "Eine Belegung für Tastatur und Maus. Standard ist die des Spiels. Moderner Shooter: rechte Maustaste "
     "zoomt, C duckt, G Magie, Tab Hauptmenü, X und Raddruck setzen die Kamera zurück, Maus zurück Nahkampf "
     "und vor Nachladen (R und F tun nichts). Für Linkshänder: I J K L gehen, Tasten rechts auf der Tastatur. "
     "Seitentasten: Standard mit Nahkampf auf Maus zurück und Nachladen auf vor.\n\nOder wähle in den Bildern "
     "unten eine Taste. Geht in die Einstellungen des Spiels (mit ihnen auf der Memory Card gespeichert). "
     "Wirkt sofort.",
     "Un esquema para teclado y ratón. Predeterminado es el del juego. Shooter moderno: botón derecho zoom, C "
     "agacharse, G magia, Tab menú principal, X y pulsar la rueda centran la cámara, atrás del ratón golpe y "
     "adelante recargar (R y F no hacen nada). Para zurdos: I J K L para andar, teclas a la derecha del "
     "teclado. Botones laterales: el predeterminado con Golpe en atrás y Recargar en adelante.\n\nO elige una "
     "tecla o un botón en las imágenes de abajo. Va a los ajustes del juego (guardados con ellos en la "
     "tarjeta de memoria). Se aplica al momento.",
     "Uno schema per tastiera e mouse. Predefinito è quello del gioco. Sparatutto moderno: pulsante destro "
     "zoom, C accovacciati, G magia, Tab menu principale, X e clic della rotellina ricentrano la visuale, "
     "mouse indietro mischia e avanti ricarica (R e F non fanno nulla). Per mancini: I J K L per camminare, "
     "tasti a destra della tastiera. Pulsanti laterali: il predefinito con Mischia su indietro e Ricarica su "
     "avanti.\n\nOppure scegli un tasto o pulsante nelle immagini qui sotto. Va nelle impostazioni del gioco "
     "(salvate con esse sulla memory card). Effetto immediato."},
    {"Default puts back this port's keyboard-as-controller keys (W A S D left stick, arrows right stick, I J "
     "K L the D-pad and so on). Pick any key in the picture below to change it (kept in settings.ini).",
     "Par défaut rétablit les touches du clavier comme manette de ce portage (W A S D stick gauche, flèches "
     "stick droit, I J K L la croix, etc.). Choisissez une touche dans l'image ci-dessous pour la changer "
     "(gardé dans settings.ini).",
     "Standard stellt die Tasten dieses Ports für die Tastatur als Controller wieder her (W A S D linker "
     "Stick, Pfeile rechter Stick, I J K L das Steuerkreuz und so weiter). Wähle im Bild unten eine Taste, um "
     "sie zu ändern (steht in settings.ini).",
     "Predeterminado restaura las teclas de este port para el teclado como mando (W A S D stick izquierdo, "
     "flechas stick derecho, I J K L la cruceta, etc.). Elige una tecla en la imagen de abajo para cambiarla "
     "(se guarda en settings.ini).",
     "Predefinito ripristina i tasti di questo port per la tastiera come controller (W A S D levetta "
     "sinistra, frecce levetta destra, I J K L la croce e così via). Scegli un tasto nell'immagine qui sotto "
     "per cambiarlo (salvato in settings.ini)."},
    {"Swapped (southpaw): walk with the right stick and aim with the left. This port's own setting (the game "
     "has none); kept in settings.ini. Changes at once.",
     "Inversés (gaucher) : marcher avec le stick droit et viser avec le gauche. Réglage de ce portage (le jeu "
     "n'en a pas), gardé dans settings.ini. Effet immédiat.",
     "Getauscht (Linkshänder): mit dem rechten Stick gehen und mit dem linken zielen. Eine Einstellung dieses "
     "Ports (das Spiel hat keine), steht in settings.ini. Wirkt sofort.",
     "Intercambiados (zurdo): andar con el stick derecho y apuntar con el izquierdo. Ajuste de este port (el "
     "juego no lo tiene), guardado en settings.ini. Se aplica al momento.",
     "Scambiate (mancino): cammina con la levetta destra e mira con la sinistra. Impostazione di questo port "
     "(il gioco non ne ha), salvata in settings.ini. Effetto immediato."},
    {"Toggle (the game's own): press Zoom to look through the scope, press again to stop.\n\nHold: look "
     "through the scope while the button, key or mouse button is held; letting go stops (the port sends the "
     "game a second press). Works on whatever Zoom is set to. Kept in settings.ini. Changes at once.",
     "Bascule (celle du jeu) : appuyez sur Zoom pour regarder dans la lunette, appuyez encore pour "
     "arrêter.\n\nMaintien : la lunette reste tant que le bouton, la touche ou le bouton de souris est appuyé "
     "; le relâcher arrête (le portage envoie un second appui au jeu). Fonctionne quel que soit le bouton de "
     "Zoom. Gardé dans settings.ini. Effet immédiat.",
     "Umschalten (wie im Spiel): Zoom drücken, um durchs Zielfernrohr zu sehen, nochmals drücken beendet "
     "es.\n\nHalten: durchs Zielfernrohr sehen, solange die Taste gedrückt ist; Loslassen beendet es (der "
     "Port schickt dem Spiel einen zweiten Druck). Geht mit jeder Taste, auf der Zoom liegt. Steht in "
     "settings.ini. Wirkt sofort.",
     "Alternar (lo del juego): pulsa Zoom para mirar por la mira, pulsa otra vez para salir.\n\nMantener: "
     "mira mientras el botón, la tecla o el botón del ratón esté pulsado; al soltarlo termina (el port envía "
     "al juego una segunda pulsación). Funciona con lo que tenga asignado Zoom. Se guarda en settings.ini. Se "
     "aplica al momento.",
     "Alterna (come nel gioco): premi Zoom per guardare nel mirino, premi di nuovo per uscire.\n\nTieni "
     "premuto: guardi nel mirino finché il pulsante, il tasto o il pulsante del mouse è premuto; lasciandolo "
     "si esce (il port invia al gioco una seconda pressione). Funziona con qualunque tasto abbia Zoom. "
     "Salvato in settings.ini. Effetto immediato."},
    {"How far the stick moves before the game sees it, in percent of its travel. Raise it if Vincent walks or "
     "the camera drifts with the stick let go. Round (the same in every direction); past it the rest of the "
     "travel is stretched back, so full tilt still reaches the edge.\n\n0 % = none of this port's own (the "
     "game's own dead zone still applies). Stays with the stick when the sticks are swapped. Kept in "
     "settings.ini. Changes at once.",
     "Le déplacement du stick avant que le jeu ne le voie, en pour cent de sa course. Augmentez-la si Vincent "
     "marche ou si la caméra dérive sans toucher au stick. Ronde (la même dans toutes les directions) ; "
     "au-delà, le reste de la course est étiré, donc le stick à fond atteint toujours le bord.\n\n0 % = "
     "aucune zone de ce portage (celle du jeu s'applique toujours). Suit le stick quand les sticks sont "
     "inversés. Gardé dans settings.ini. Effet immédiat.",
     "Wie weit sich der Stick bewegt, bevor das Spiel es merkt, in Prozent seines Weges. Erhöhe sie, wenn "
     "Vincent von allein geht oder die Kamera ohne Berührung wandert. Rund (in alle Richtungen gleich); der "
     "Rest des Weges wird gestreckt, voller Ausschlag erreicht also weiter den Rand.\n\n0 % = keine von "
     "diesem Port (die des Spiels gilt weiter). Bleibt beim Stick, auch wenn die Sticks getauscht sind. Steht "
     "in settings.ini. Wirkt sofort.",
     "Cuánto se mueve el stick antes de que el juego lo note, en porcentaje de su recorrido. Súbela si "
     "Vincent anda o la cámara se desvía sin tocar el stick. Es redonda (igual en todas direcciones); el "
     "resto del recorrido se estira, así que a fondo sigue llegando al borde.\n\n0 % = ninguna de este port "
     "(la del juego sigue). Acompaña al stick aunque estén intercambiados. Se guarda en settings.ini. Se "
     "aplica al momento.",
     "Quanto si muove la levetta prima che il gioco la veda, in percentuale della corsa. Aumentala se Vincent "
     "cammina o la visuale si sposta senza toccare la levetta. È rotonda (uguale in ogni direzione); il resto "
     "della corsa viene esteso, quindi a fondo raggiunge sempre il bordo.\n\n0% = nessuna di questo port "
     "(quella del gioco resta). Segue la levetta anche se sono scambiate. Salvato in settings.ini. Effetto "
     "immediato."},
    {"Something went wrong? Write what happened in the box, then Save the report.\n\nIt goes into the "
     "\"reports\" folder next to the game as two zips. The \"report\" zip has your words, report.txt (this "
     "port's build, Windows, your CPU, memory and graphics card) and the settings and logs: it can go into a "
     "public GitHub issue. The \"pictures_private\" zip has the replays saved with F7 or \"Save the last 5 "
     "seconds\" and the F10 screenshots of this run (if there is no replay yet, the 5 seconds before this "
     "menu opened): they are the game's own art, so that one never goes on GitHub. Keep it: if it is needed, "
     "the developer asks for it in your GitHub issue and says how to send it privately. Then the button under "
     "\"Send the report\" opens the issue.",
     "Quelque chose s'est mal passé ? Écrivez ce qui est arrivé dans le cadre (en anglais si possible), puis "
     "Enregistrer le rapport.\n\nIl va dans le dossier \"reports\" à côté du jeu, en deux zips. Le zip "
     "\"report\" contient vos mots, report.txt (version du portage, Windows, processeur, mémoire et carte "
     "graphique), les réglages et les journaux : il peut aller dans un ticket public sur GitHub. Le zip "
     "\"pictures_private\" contient les replays (F7) et les captures (F10) de cette partie, ou à défaut les 5 "
     "secondes avant ce menu : ce sont des images du jeu, donc jamais sur GitHub. Gardez-le : si besoin, le "
     "développeur le demande dans votre ticket et dit comment l'envoyer en privé. Le bouton sous \"Envoyer le "
     "rapport\" ouvre ensuite le ticket.",
     "Ist etwas schiefgegangen? Schreib in das Feld, was passiert ist (wenn möglich auf Englisch), dann "
     "Bericht speichern.\n\nEr kommt als zwei Zips in den Ordner \"reports\" neben dem Spiel. Das "
     "\"report\"-Zip enthält deine Worte, report.txt (Version des Ports, Windows, Prozessor, Speicher und "
     "Grafikkarte), Einstellungen und Protokolle: Es darf in ein öffentliches GitHub-Ticket. Das "
     "\"pictures_private\"-Zip enthält die Replays (F7) und Screenshots (F10) dieser Sitzung, sonst die 5 "
     "Sekunden vor diesem Menü: Das sind Bilder des Spiels, also nie auf GitHub. Behalte es: Wenn nötig, "
     "fragt der Entwickler im Ticket danach und sagt, wie du es privat schickst. Der Knopf unter \"Bericht "
     "senden\" öffnet dann das Ticket.",
     "¿Algo salió mal? Escribe en el recuadro lo que pasó (en inglés si puedes) y luego Guardar el "
     "informe.\n\nVa a la carpeta \"reports\" junto al juego, en dos zips. El zip \"report\" tiene tus "
     "palabras, report.txt (versión del port, Windows, procesador, memoria y tarjeta gráfica), los ajustes y "
     "los registros: puede ir a una incidencia pública de GitHub. El zip \"pictures_private\" tiene las "
     "repeticiones (F7) y capturas (F10) de esta partida o, si no hay, los 5 segundos antes de este menú: son "
     "arte del juego, así que nunca van a GitHub. Guárdalo: si hace falta, el desarrollador lo pide en tu "
     "incidencia y dice cómo enviarlo en privado. El botón bajo \"Enviar el informe\" abre la incidencia.",
     "Qualcosa è andato storto? Scrivi nel riquadro cosa è successo (in inglese se puoi), poi Salva la "
     "segnalazione.\n\nVa nella cartella \"reports\" accanto al gioco, in due zip. Lo zip \"report\" contiene "
     "le tue parole, report.txt (versione del port, Windows, processore, memoria e scheda grafica), "
     "impostazioni e registri: può andare in una segnalazione pubblica su GitHub. Lo zip \"pictures_private\" "
     "contiene i replay (F7) e le schermate (F10) di questa partita o, in mancanza, i 5 secondi prima di "
     "questo menu: sono grafica del gioco, quindi mai su GitHub. Conservalo: se serve, lo sviluppatore lo "
     "chiede nella tua segnalazione e dice come inviarlo in privato. Il pulsante sotto \"Invia la "
     "segnalazione\" apre poi la pagina."},
    {"Opens a new bug report on the port's GitHub page in your browser, already filled in with your words and "
     "report.txt, and opens the report's folder with the report zip selected.\n\nCheck the text, drag the "
     "report zip into the box, then Submit. You need a GitHub account (free). The pictures zip never goes "
     "there.",
     "Ouvre un nouveau rapport de bug sur la page GitHub du portage dans votre navigateur, déjà rempli avec "
     "vos mots et report.txt, ainsi que le dossier du rapport avec son zip sélectionné.\n\nVérifiez le texte, "
     "faites glisser le zip du rapport dans le cadre, puis Submit. Il faut un compte GitHub (gratuit). Le zip "
     "des images n'y va jamais.",
     "Öffnet im Browser einen neuen Fehlerbericht auf der GitHub-Seite des Ports, schon ausgefüllt mit deinen "
     "Worten und report.txt, und den Berichtsordner mit markiertem Zip.\n\nPrüfe den Text, zieh das "
     "Berichts-Zip in das Feld, dann Submit. Du brauchst ein GitHub-Konto (kostenlos). Das Bilder-Zip kommt "
     "nie dorthin.",
     "Abre en tu navegador un informe nuevo en la página de GitHub del port, ya relleno con tus palabras y "
     "report.txt, y la carpeta del informe con su zip seleccionado.\n\nRevisa el texto, arrastra el zip del "
     "informe al recuadro y pulsa Submit. Necesitas una cuenta de GitHub (gratis). El zip de imágenes nunca "
     "va ahí.",
     "Apre nel browser una nuova segnalazione sulla pagina GitHub del port, già compilata con le tue parole e "
     "report.txt, e la cartella con lo zip della segnalazione selezionato.\n\nControlla il testo, trascina lo "
     "zip nel riquadro, poi Submit. Serve un account GitHub (gratuito). Lo zip delle immagini non va mai lì."},
    {"Puts the pictures zip on the clipboard, to send it once the developer has asked for it in your GitHub "
     "issue and said where: paste it to attach it, or paste it as text to get where it is.\n\nIt has the "
     "replays and screenshots, which are the game's own art: never put it in the public GitHub issue.",
     "Met le zip des images dans le presse-papiers, pour l'envoyer une fois que le développeur l'a demandé "
     "dans votre ticket GitHub et a dit où : collez-le pour le joindre, ou collez-le comme texte pour avoir "
     "son emplacement.\n\nIl contient les replays et les captures, des images du jeu : ne le mettez jamais "
     "dans le ticket public.",
     "Legt das Bilder-Zip in die Zwischenablage, um es zu senden, sobald der Entwickler im GitHub-Ticket "
     "danach gefragt und gesagt hat, wohin: Einfügen hängt es an, als Text eingefügt ergibt es den "
     "Speicherort.\n\nEs enthält Replays und Screenshots, also Bilder des Spiels: Stelle es nie in das "
     "öffentliche Ticket.",
     "Pone el zip de imágenes en el portapapeles, para enviarlo cuando el desarrollador lo haya pedido en tu "
     "incidencia de GitHub y dicho dónde: pégalo para adjuntarlo, o pégalo como texto para ver dónde "
     "está.\n\nTiene las repeticiones y capturas, que son arte del juego: nunca lo pongas en la incidencia "
     "pública.",
     "Mette lo zip delle immagini negli appunti, per inviarlo quando lo sviluppatore lo ha chiesto nella tua "
     "segnalazione GitHub e ha detto dove: incollalo per allegarlo, o come testo per avere il "
     "percorso.\n\nContiene replay e schermate, cioè grafica del gioco: non metterlo mai nella segnalazione "
     "pubblica."},
    {"What happened? (what you saw or heard)\nWhat were you doing just before? (where, what you "
     "pressed)\nWhat did you expect instead?\nDoes it happen again? (every time, sometimes, once; "
     "how)\nAnything else? (also in PCSX2 or on a real PS2?)",
     "Que s'est-il passé ? (ce que vous avez vu ou entendu)\nQue faisiez-vous juste avant ? (où, quelles "
     "touches)\nQu'attendiez-vous à la place ?\nEst-ce que cela se reproduit ? (toujours, parfois, une fois ; "
     "comment)\nAutre chose ? (aussi dans PCSX2 ou sur une vraie PS2 ?)",
     "Was ist passiert? (was du gesehen oder gehört hast)\nWas hast du kurz davor gemacht? (wo, welche "
     "Tasten)\nWas hattest du stattdessen erwartet?\nPassiert es wieder? (immer, manchmal, einmal; "
     "wie)\nSonst noch etwas? (auch in PCSX2 oder auf einer echten PS2?)",
     "¿Qué pasó? (lo que viste u oíste)\n¿Qué hacías justo antes? (dónde, qué pulsaste)\n¿Qué esperabas en su "
     "lugar?\n¿Vuelve a pasar? (siempre, a veces, una vez; cómo)\n¿Algo más? (¿también en PCSX2 o en una PS2 "
     "real?)",
     "Che cosa è successo? (cosa hai visto o sentito)\nCosa stavi facendo subito prima? (dove, cosa hai "
     "premuto)\nCosa ti aspettavi invece?\nSuccede di nuovo? (sempre, a volte, una volta; come)\nAltro? "
     "(anche in PCSX2 o su una vera PS2?)"},
    {"What the launcher may send to the developer, by itself over the internet, after the game has "
     "closed.\n\nNothing: no log leaves this PC.\n\nErrors only: the port's version and the error lines, when "
     "there are any. After a crash, a freeze or a forced close also your Windows version, processor, graphics "
     "card, screen rate and the game's speed, and the log's last 40 lines.\n\nOnly when it goes wrong: after "
     "a crash, a freeze or a failed build, the log, the port's version and settings, your Windows version, "
     "processor, graphics card and screen rate, and how the port was installed.\n\nAfter every session: the "
     "same, also when all went well.\n\nNever your user name, folder names, saves, pictures or anything of "
     "the game. Deleted after 30 days. The settings window before the game (Logs) shows what is sent and can "
     "delete it.",
     "Ce que le lanceur peut envoyer au développeur par Internet, automatiquement, après la fermeture du "
     "jeu.\n\nNe rien envoyer : aucun journal ne quitte ce PC.\n\nErreurs seulement : la version du portage "
     "et les lignes d'erreur, s'il y en a. Après un plantage, un blocage ou une fermeture forcée, aussi votre "
     "version de Windows, processeur, carte graphique, fréquence d'écran, la vitesse du jeu et les 40 "
     "dernières lignes du journal.\n\nSeulement en cas de problème : après un plantage, un blocage ou une "
     "compilation ratée, le journal, la version et les réglages du portage, votre version de Windows, "
     "processeur, carte graphique et fréquence d'écran, et la façon dont le portage a été installé.\n\nAprès "
     "chaque partie : la même chose, même si tout s'est bien passé.\n\nJamais votre nom d'utilisateur, des "
     "noms de dossiers, des sauvegardes, des images ni rien du jeu. Effacé après 30 jours. La fenêtre des "
     "réglages avant le jeu (Journaux) montre ce qui est envoyé et peut l'effacer.",
     "Was der Launcher nach dem Schließen des Spiels von selbst über das Internet an den Entwickler senden "
     "darf.\n\nNichts senden: Kein Protokoll verlässt diesen PC.\n\nNur Fehler: die Version des Ports und die "
     "Fehlerzeilen, falls es welche gibt. Nach einem Absturz, Einfrieren oder erzwungenen Beenden auch deine "
     "Windows-Version, Prozessor, Grafikkarte, Bildrate des Bildschirms, die Geschwindigkeit des Spiels und "
     "die letzten 40 Zeilen des Protokolls.\n\nNur bei Problemen: nach einem Absturz, Einfrieren oder "
     "fehlgeschlagenen Build das Protokoll, Version und Einstellungen des Ports, deine Windows-Version, "
     "Prozessor, Grafikkarte und Bildrate des Bildschirms und wie der Port installiert wurde.\n\nNach jeder "
     "Sitzung: dasselbe, auch wenn alles gut ging.\n\nNie dein Benutzername, Ordnernamen, Spielstände, Bilder "
     "oder irgendetwas vom Spiel. Nach 30 Tagen gelöscht. Das Einstellungsfenster vor dem Spiel (Protokolle) "
     "zeigt, was gesendet wird, und kann es löschen.",
     "Lo que el lanzador puede enviar al desarrollador por Internet, por sí solo, después de cerrarse el "
     "juego.\n\nNo enviar nada: ningún registro sale de este PC.\n\nSolo errores: la versión del port y las "
     "líneas de error, si las hay. Tras un fallo, un bloqueo o un cierre forzado, también tu versión de "
     "Windows, procesador, tarjeta gráfica, frecuencia de la pantalla, la velocidad del juego y las últimas "
     "40 líneas del registro.\n\nSolo si algo falla: tras un fallo, un bloqueo o una compilación fallida, el "
     "registro, la versión y los ajustes del port, tu versión de Windows, procesador, tarjeta gráfica y "
     "frecuencia de la pantalla, y cómo se instaló el port.\n\nTras cada sesión: lo mismo, también si todo "
     "fue bien.\n\nNunca tu nombre de usuario, nombres de carpetas, partidas guardadas, imágenes ni nada del "
     "juego. Se borra a los 30 días. La ventana de ajustes antes del juego (Registros) muestra qué se envía y "
     "puede borrarlo.",
     "Ciò che il launcher può inviare allo sviluppatore via Internet, da solo, dopo la chiusura del "
     "gioco.\n\nNon inviare nulla: nessun registro lascia questo PC.\n\nSolo errori: la versione del port e "
     "le righe di errore, se ce ne sono. Dopo un arresto anomalo, un blocco o una chiusura forzata anche la "
     "versione di Windows, processore, scheda grafica, frequenza dello schermo, velocità del gioco e le "
     "ultime 40 righe del registro.\n\nSolo se qualcosa va storto: dopo un arresto anomalo, un blocco o una "
     "compilazione fallita, il registro, la versione e le impostazioni del port, la versione di Windows, "
     "processore, scheda grafica e frequenza dello schermo, e come è stato installato il port.\n\nDopo ogni "
     "sessione: lo stesso, anche se è andato tutto bene.\n\nMai il tuo nome utente, nomi di cartelle, "
     "salvataggi, immagini o altro del gioco. Cancellato dopo 30 giorni. La finestra delle impostazioni prima "
     "del gioco (Registri) mostra cosa viene inviato e può cancellarlo."},
    {"The game has not loaded its settings yet: a layout picked now is applied as soon as it does. Single "
     "keys and buttons can be changed in the pictures once it has (from the title screen on).",
     "Le jeu n'a pas encore chargé ses réglages : une disposition choisie maintenant s'appliquera dès que ce "
     "sera fait. Les touches et boutons pourront être changés un par un dans les images ensuite (à partir de "
     "l'écran titre).",
     "Das Spiel hat seine Einstellungen noch nicht geladen: Eine jetzt gewählte Belegung gilt, sobald es so "
     "weit ist. Einzelne Tasten lassen sich danach in den Bildern ändern (ab dem Titelbild).",
     "El juego aún no ha cargado sus ajustes: el esquema que elijas ahora se aplicará en cuanto lo haga. "
     "Después podrás cambiar teclas y botones sueltos en las imágenes (desde la pantalla de título).",
     "Il gioco non ha ancora caricato le impostazioni: uno schema scelto ora si applica appena lo fa. Poi "
     "potrai cambiare singoli tasti e pulsanti nelle immagini (dalla schermata del titolo)."},
    {"Your own words about the problem; any length, every question is optional.\n\nEnter or a click starts "
     "typing, Esc stops it (the text stays). It stays here if you go back to the game, until the report is "
     "saved.\n\nNo keyboard? Save the report now and type in description.txt in its folder later.",
     "Le problème avec vos mots ; aussi long que vous voulez, chaque question est facultative. En anglais si "
     "possible.\n\nEntrée ou un clic commence la saisie, Échap l'arrête (le texte reste). Il reste ici si "
     "vous revenez au jeu, jusqu'à l'enregistrement du rapport.\n\nPas de clavier ? Enregistrez maintenant et "
     "écrivez plus tard dans description.txt, dans son dossier.",
     "Das Problem in deinen Worten, beliebig lang, jede Frage ist freiwillig. Wenn möglich auf "
     "Englisch.\n\nEnter oder ein Klick beginnt die Eingabe, Esc beendet sie (der Text bleibt). Er bleibt "
     "auch hier, wenn du zum Spiel zurückkehrst, bis der Bericht gespeichert ist.\n\nKeine Tastatur? "
     "Speichere den Bericht jetzt und schreib später in description.txt in seinem Ordner.",
     "El problema con tus palabras, tan largo como quieras; ninguna pregunta es obligatoria. En inglés si "
     "puedes.\n\nIntro o un clic empieza a escribir, Esc lo termina (el texto se queda). Sigue aquí si "
     "vuelves al juego, hasta guardar el informe.\n\n¿Sin teclado? Guarda el informe ahora y escribe más "
     "tarde en description.txt, en su carpeta.",
     "Il problema con parole tue, lungo quanto vuoi; ogni domanda è facoltativa. In inglese se puoi.\n\nInvio "
     "o un clic inizia a scrivere, Esc termina (il testo resta). Rimane qui anche se torni al gioco, finché "
     "la segnalazione non è salvata.\n\nNiente tastiera? Salva ora e scrivi più tardi in description.txt "
     "nella sua cartella."},
    {"Enter or a click to type. No keyboard? Save now and write in description.txt in the report's folder "
     "later.",
     "Entrée ou un clic pour écrire. Pas de clavier ? Enregistrez maintenant et écrivez plus tard dans "
     "description.txt, dans le dossier du rapport.",
     "Enter oder ein Klick zum Schreiben. Keine Tastatur? Jetzt speichern und später in description.txt im "
     "Berichtsordner schreiben.",
     "Intro o un clic para escribir. ¿Sin teclado? Guarda ahora y escribe más tarde en description.txt, en la "
     "carpeta del informe.",
     "Invio o un clic per scrivere. Niente tastiera? Salva ora e scrivi più tardi in description.txt nella "
     "cartella della segnalazione."},
    {"Attached: in the pictures zip, which stays with you until the developer asks for it. Left out: not in "
     "this report (the files stay in their folders).",
     "Joint : dans le zip des images, qui reste chez vous jusqu'à ce que le développeur le demande. Exclu : "
     "pas dans ce rapport (les fichiers restent dans leurs dossiers).",
     "Angehängt: im Bilder-Zip, das bei dir bleibt, bis der Entwickler danach fragt. Weggelassen: nicht in "
     "diesem Bericht (die Dateien bleiben in ihren Ordnern).",
     "Adjunto: en el zip de imágenes, que se queda contigo hasta que el desarrollador lo pida. Excluido: no "
     "está en este informe (los archivos siguen en sus carpetas).",
     "Allegato: nello zip delle immagini, che resta a te finché lo sviluppatore non lo chiede. Escluso: non "
     "in questa segnalazione (i file restano nelle loro cartelle)."},
    {"Opens the report's folder in Explorer (the game stays open behind it). The report zip goes into the "
     "GitHub issue; keep the pictures zip until the developer asks for it.",
     "Ouvre le dossier du rapport dans l'Explorateur (le jeu reste ouvert derrière). Le zip du rapport va "
     "dans le ticket GitHub ; gardez celui des images jusqu'à ce que le développeur le demande.",
     "Öffnet den Berichtsordner im Explorer (das Spiel bleibt dahinter offen). Das Berichts-Zip kommt in das "
     "GitHub-Ticket; behalte das Bilder-Zip, bis der Entwickler danach fragt.",
     "Abre la carpeta del informe en el Explorador (el juego sigue abierto detrás). El zip del informe va a "
     "la incidencia de GitHub; guarda el de imágenes hasta que el desarrollador lo pida.",
     "Apre la cartella della segnalazione in Esplora file (il gioco resta aperto dietro). Lo zip della "
     "segnalazione va su GitHub; conserva quello delle immagini finché lo sviluppatore non lo chiede."},
    {"Opened in your browser: check the text, drag the report zip from the folder into the box, then Submit. "
     "(Needs a GitHub account; Alt+Tab if the browser is behind the game.)",
     "Ouvert dans votre navigateur : vérifiez le texte, faites glisser le zip du rapport dans le cadre, puis "
     "Submit. (Compte GitHub nécessaire ; Alt+Tab si le navigateur est derrière le jeu.)",
     "Im Browser geöffnet: Prüfe den Text, zieh das Berichts-Zip aus dem Ordner in das Feld, dann Submit. "
     "(Braucht ein GitHub-Konto; Alt+Tab, falls der Browser hinter dem Spiel liegt.)",
     "Abierto en tu navegador: revisa el texto, arrastra el zip del informe al recuadro y pulsa Submit. "
     "(Requiere una cuenta de GitHub; Alt+Tab si el navegador está detrás del juego.)",
     "Aperto nel browser: controlla il testo, trascina lo zip della segnalazione nel riquadro, poi Submit. "
     "(Serve un account GitHub; Alt+Tab se il browser è dietro il gioco.)"},
    {"Copied: paste it where the developer asked for it (it attaches the zip), or paste its path as text. "
     "Never in the GitHub issue.",
     "Copié : collez-le là où le développeur l'a demandé (le zip sera joint), ou collez son chemin comme "
     "texte. Jamais dans le ticket GitHub.",
     "Kopiert: Füge es dort ein, wo der Entwickler es haben wollte (hängt das Zip an), oder den Pfad als "
     "Text. Nie in das GitHub-Ticket.",
     "Copiado: pégalo donde lo pidió el desarrollador (adjunta el zip), o pega su ruta como texto. Nunca en "
     "la incidencia de GitHub.",
     "Copiato: incollalo dove lo ha chiesto lo sviluppatore (allega lo zip), o incolla il percorso come "
     "testo. Mai nella segnalazione GitHub."},
    {"The pictures zip is the game's own art, so it never goes in the GitHub issue. Keep it: the developer "
     "asks for it in the issue if it is needed, and says how to send it.",
     "Le zip des images contient des images du jeu : il ne va jamais dans le ticket GitHub. Gardez-le : le "
     "développeur le demande dans le ticket si besoin et dit comment l'envoyer.",
     "Das Bilder-Zip enthält Bilder des Spiels und kommt nie in das GitHub-Ticket. Behalte es: Der Entwickler "
     "fragt im Ticket danach, wenn er es braucht, und sagt, wie du es schickst.",
     "El zip de imágenes es arte del juego, así que nunca va a la incidencia de GitHub. Guárdalo: el "
     "desarrollador lo pide ahí si hace falta y dice cómo enviarlo.",
     "Lo zip delle immagini contiene grafica del gioco, quindi non va mai nella segnalazione GitHub. "
     "Conservalo: lo sviluppatore lo chiede lì se serve e dice come inviarlo."},
    {"Auto: the game's own keyboard and mouse, plugged in at the first key or click in the game. A controller "
     "always works.",
     "Auto : le clavier et la souris du jeu, branchés à la première touche ou au premier clic dans le jeu. "
     "Une manette fonctionne toujours.",
     "Auto: Tastatur und Maus des Spiels, beim ersten Tastendruck oder Klick im Spiel eingesteckt. Ein "
     "Controller geht immer.",
     "Auto: el teclado y el ratón del propio juego, conectados con la primera tecla o clic en el juego. Un "
     "mando funciona siempre.",
     "Auto: tastiera e mouse del gioco stesso, collegati al primo tasto o clic nel gioco. Un controller "
     "funziona sempre."},
    {"Off: the keyboard works as a PS2 controller (when no controller is plugged in); the game sees no "
     "keyboard or mouse.",
     "Non : le clavier sert de manette PS2 (si aucune manette n'est branchée) ; le jeu ne voit ni clavier ni "
     "souris.",
     "Aus: Die Tastatur arbeitet als PS2-Controller (wenn keiner angeschlossen ist); das Spiel sieht weder "
     "Tastatur noch Maus.",
     "No: el teclado funciona como mando de PS2 (si no hay ninguno conectado); el juego no ve teclado ni "
     "ratón.",
     "No: la tastiera fa da controller PS2 (se non ce n'è uno collegato); il gioco non vede tastiera né mouse."},
    {"Closes this menu and saves the game's picture (without this menu) as a PNG in the \"screenshots\" "
     "folder next to the game. F10 does the same while you play.",
     "Ferme ce menu et enregistre l'image du jeu (sans ce menu) en PNG dans le dossier \"screenshots\" à côté "
     "du jeu. F10 fait de même pendant le jeu.",
     "Schließt dieses Menü und speichert das Bild des Spiels (ohne dieses Menü) als PNG im Ordner "
     "\"screenshots\" neben dem Spiel. F10 macht im Spiel dasselbe.",
     "Cierra este menú y guarda la imagen del juego (sin este menú) como PNG en la carpeta \"screenshots\" "
     "junto al juego. F10 hace lo mismo mientras juegas.",
     "Chiude questo menu e salva l'immagine del gioco (senza questo menu) come PNG nella cartella "
     "\"screenshots\" accanto al gioco. F10 fa lo stesso mentre giochi."},
    {"Closes this menu and saves the last 5 seconds before it opened, and the 2 seconds after you go back to "
     "the game, into the \"reports\" folder next to the game. F7 does the same while you play.\n\nThe "
     "pictures are the game's own art: never put them in a public post.",
     "Ferme ce menu et enregistre les 5 secondes avant son ouverture et les 2 secondes après votre retour au "
     "jeu, dans le dossier \"reports\" à côté du jeu. F7 fait de même pendant le jeu.\n\nCes images "
     "appartiennent au jeu : ne les publiez jamais.",
     "Schließt dieses Menü und speichert die 5 Sekunden vor dem Öffnen und die 2 Sekunden nach der Rückkehr "
     "ins Spiel im Ordner \"reports\" neben dem Spiel. F7 macht im Spiel dasselbe.\n\nDie Bilder gehören zum "
     "Spiel: Veröffentliche sie nie.",
     "Cierra este menú y guarda los 5 segundos antes de abrirlo y los 2 segundos tras volver al juego, en la "
     "carpeta \"reports\" junto al juego. F7 hace lo mismo mientras juegas.\n\nLas imágenes son arte del "
     "juego: nunca las publiques.",
     "Chiude questo menu e salva i 5 secondi prima dell'apertura e i 2 secondi dopo il ritorno al gioco, "
     "nella cartella \"reports\" accanto al gioco. F7 fa lo stesso mentre giochi.\n\nLe immagini appartengono "
     "al gioco: non pubblicarle mai."},
    {"Closes the game and starts it again with the settings saved here, straight into the game. Anything "
     "since your last save is lost. Press twice.",
     "Ferme le jeu et le relance avec les réglages enregistrés ici, directement dans le jeu. Tout ce qui suit "
     "votre dernière sauvegarde est perdu. Appuyez deux fois.",
     "Beendet das Spiel und startet es mit den hier gespeicherten Einstellungen neu, direkt ins Spiel. Alles "
     "seit dem letzten Speichern geht verloren. Zweimal drücken.",
     "Cierra el juego y lo inicia de nuevo con los ajustes guardados aquí, directo al juego. Se pierde todo "
     "lo posterior al último guardado. Pulsa dos veces.",
     "Chiude il gioco e lo riavvia con le impostazioni salvate qui, direttamente nel gioco. Tutto ciò che "
     "segue l'ultimo salvataggio va perso. Premi due volte."},
    {"Coral keys are this port's own; faded keys do nothing yet. Changes go into the game's own settings (its "
     "Options > Config shows them too) and onto the memory card when the game saves its settings. The mouse's "
     "side buttons reach the game as F11 and F12.",
     "Les touches corail sont celles de ce portage ; les touches pâles ne font encore rien. Les changements "
     "vont dans les réglages du jeu (son menu Options > Config les montre aussi) et sur la carte mémoire "
     "quand le jeu enregistre ses réglages. Les boutons latéraux de la souris arrivent dans le jeu comme F11 "
     "et F12.",
     "Korallenrote Tasten gehören diesem Port; blasse Tasten tun noch nichts. Änderungen gehen in die "
     "Einstellungen des Spiels (auch unter Optionen > Config zu sehen) und auf die Memory Card, wenn das "
     "Spiel sie speichert. Die Seitentasten der Maus kommen im Spiel als F11 und F12 an.",
     "Las teclas coral son de este port; las apagadas aún no hacen nada. Los cambios van a los ajustes del "
     "juego (también se ven en sus Opciones > Config) y a la tarjeta de memoria cuando el juego los guarda. "
     "Los botones laterales del ratón llegan al juego como F11 y F12.",
     "I tasti corallo sono di questo port; quelli sbiaditi non fanno ancora nulla. Le modifiche vanno nelle "
     "impostazioni del gioco (visibili anche nelle sue Opzioni > Config) e sulla memory card quando il gioco "
     "le salva. I pulsanti laterali del mouse arrivano al gioco come F11 e F12."},
    {"The game's own keys are shown once the game has started (its settings are read from its memory).",
     "Les touches du jeu s'affichent une fois le jeu démarré (ses réglages sont lus dans sa mémoire).",
     "Die Tasten des Spiels erscheinen, sobald es gestartet ist (seine Einstellungen werden aus seinem "
     "Speicher gelesen).",
     "Las teclas del juego se muestran cuando el juego ha arrancado (sus ajustes se leen de su memoria).",
     "I tasti del gioco appaiono quando il gioco è avviato (le sue impostazioni vengono lette dalla sua "
     "memoria)."},
    {"Coral keys are this port's own; faded keys do nothing yet. Each key presses a PS2 controller button "
     "(kept in settings.ini).",
     "Les touches corail sont celles de ce portage ; les touches pâles ne font encore rien. Chaque touche "
     "appuie sur un bouton de la manette PS2 (gardé dans settings.ini).",
     "Korallenrote Tasten gehören diesem Port; blasse Tasten tun noch nichts. Jede Taste drückt eine Taste "
     "des PS2-Controllers (steht in settings.ini).",
     "Las teclas coral son de este port; las apagadas aún no hacen nada. Cada tecla pulsa un botón del mando "
     "de PS2 (se guarda en settings.ini).",
     "I tasti corallo sono di questo port; quelli sbiaditi non fanno ancora nulla. Ogni tasto preme un "
     "pulsante del controller PS2 (salvato in settings.ini)."},
    {"Laptop: if F1-F12 change the volume or brightness, hold Fn with them (or turn on Fn Lock). This port's "
     "keys also work as Ctrl+M (this menu, for keyboards without Insert), Ctrl+1 (stats, F1), Ctrl+7 (bug "
     "replay, F7) and Ctrl+0 (screenshot, F10). The game's Pause key is missing on most laptops: give Pause "
     "to a key you have. If the camera stops while you hold W A S D, Windows is ignoring the touchpad while "
     "you type: Settings > Bluetooth & devices > Touchpad > Taps > Touchpad sensitivity, Most sensitive.",
     "Portable : si F1-F12 changent le volume ou la luminosité, maintenez Fn avec elles (ou activez Fn Lock). "
     "Les touches de ce portage existent aussi en Ctrl+M (ce menu, sans Inser), Ctrl+1 (statistiques, F1), "
     "Ctrl+7 (replay, F7) et Ctrl+0 (capture, F10). La touche Pause manque sur la plupart des portables : "
     "donnez Pause à une autre touche. Si la caméra s'arrête pendant que vous tenez W A S D, Windows ignore "
     "le pavé tactile pendant la frappe : dans Paramètres > Bluetooth et appareils > Pavé tactile, réglez la "
     "sensibilité au maximum.",
     "Laptop: Wenn F1-F12 Lautstärke oder Helligkeit ändern, halte Fn dazu (oder schalte Fn Lock ein). Die "
     "Tasten dieses Ports gehen auch als Strg+M (dieses Menü, ohne Einfg), Strg+1 (Statistik, F1), Strg+7 "
     "(Replay, F7) und Strg+0 (Screenshot, F10). Die Pause-Taste fehlt auf den meisten Laptops: Lege Pause "
     "auf eine andere Taste. Bleibt die Kamera stehen, während du W A S D hältst, ignoriert Windows das "
     "Touchpad beim Tippen: Stelle unter Einstellungen > Bluetooth und Geräte > Touchpad die höchste "
     "Empfindlichkeit ein.",
     "Portátil: si F1-F12 cambian el volumen o el brillo, mantén Fn con ellas (o activa Fn Lock). Las teclas "
     "de este port también funcionan como Ctrl+M (este menú, sin Insert), Ctrl+1 (estadísticas, F1), Ctrl+7 "
     "(repetición, F7) y Ctrl+0 (captura, F10). La tecla Pausa falta en la mayoría de portátiles: asigna "
     "Pausa a otra tecla. Si la cámara se para mientras mantienes W A S D, Windows ignora el panel táctil al "
     "escribir: en Configuración > Bluetooth y dispositivos > Panel táctil, pon la sensibilidad al máximo.",
     "Portatile: se F1-F12 cambiano volume o luminosità, tieni premuto Fn insieme (o attiva Fn Lock). I tasti "
     "di questo port funzionano anche come Ctrl+M (questo menu, senza Ins), Ctrl+1 (statistiche, F1), Ctrl+7 "
     "(replay, F7) e Ctrl+0 (schermata, F10). Il tasto Pausa manca su quasi tutti i portatili: assegna Pausa "
     "a un altro tasto. Se la visuale si ferma mentre tieni premuto W A S D, Windows ignora il touchpad "
     "durante la digitazione: in Impostazioni > Bluetooth e dispositivi > Touchpad imposta la sensibilità "
     "massima."},
    {"No movies are saved yet.\n\nTurn on \"Save movies as they play\", play, and each movie is saved from "
     "your disc as it plays. Then come back here to upscale them.",
     "Aucune vidéo n'est encore enregistrée.\n\nActivez \"Enregistrer les vidéos jouées\", jouez, et chaque "
     "vidéo est copiée de votre disque pendant sa lecture. Revenez ensuite ici pour les agrandir.",
     "Es sind noch keine Filme gespeichert.\n\nSchalte \"Filme beim Abspielen speichern\" ein und spiele: "
     "Jeder Film wird beim Abspielen von deiner Disc gespeichert. Komm dann hierher zurück, um sie zu "
     "skalieren.",
     "Aún no hay vídeos guardados.\n\nActiva \"Guardar los vídeos al verlos\", juega, y cada vídeo se guarda "
     "de tu disco mientras se ve. Después vuelve aquí para ampliarlos.",
     "Nessun filmato ancora salvato.\n\nAttiva \"Salva i filmati mentre scorrono\", gioca, e ogni filmato "
     "viene salvato dal tuo disco mentre scorre. Poi torna qui per migliorarli."},
    {"Every saved movie already has an HD version in the movies_hd folder.\n\nTo upscale one again, delete "
     "its file there first.",
     "Chaque vidéo enregistrée a déjà une version HD dans le dossier movies_hd.\n\nPour en agrandir une de "
     "nouveau, supprimez d'abord son fichier dans ce dossier.",
     "Jeder gespeicherte Film hat schon eine HD-Fassung im Ordner movies_hd.\n\nUm einen neu zu skalieren, "
     "lösche dort zuerst seine Datei.",
     "Todos los vídeos guardados ya tienen versión HD en la carpeta movies_hd.\n\nPara ampliar uno de nuevo, "
     "borra antes su archivo ahí.",
     "Ogni filmato salvato ha già una versione HD nella cartella movies_hd.\n\nPer migliorarne uno di nuovo, "
     "elimina prima il suo file da lì."},
    {"Upscaling uses Video2X, a free program (not part of this port).\n\nYes: choose video2x.exe now (unzip "
     "video2x-windows-amd64.zip first; putting the \"video2x\" folder next to the game finds it by "
     "itself).\nNo: open Video2X's download page.",
     "L'agrandissement utilise Video2X, un programme gratuit (qui ne fait pas partie de ce portage).\n\nOui : "
     "choisir video2x.exe maintenant (décompressez d'abord video2x-windows-amd64.zip ; placé dans un dossier "
     "\"video2x\" à côté du jeu, il est trouvé tout seul).\nNon : ouvrir la page de téléchargement de Video2X.",
     "Das Skalieren nutzt Video2X, ein kostenloses Programm (nicht Teil dieses Ports).\n\nJa: video2x.exe "
     "jetzt wählen (entpacke zuerst video2x-windows-amd64.zip; in einem Ordner \"video2x\" neben dem Spiel "
     "wird es von selbst gefunden).\nNein: die Download-Seite von Video2X öffnen.",
     "La ampliación usa Video2X, un programa gratuito (no forma parte de este port).\n\nSí: elegir "
     "video2x.exe ahora (descomprime antes video2x-windows-amd64.zip; en una carpeta \"video2x\" junto al "
     "juego se encuentra solo).\nNo: abrir la página de descarga de Video2X.",
     "L'upscaling usa Video2X, un programma gratuito (non fa parte di questo port).\n\nSì: scegli ora "
     "video2x.exe (estrai prima video2x-windows-amd64.zip; in una cartella \"video2x\" accanto al gioco viene "
     "trovato da solo).\nNo: apri la pagina di download di Video2X."},
    {"DoC Recomp.exe (the launcher) is not in the game's folder, so this copy cannot be added to Steam.",
     "DoC Recomp.exe (le lanceur) n'est pas dans le dossier du jeu : cette copie ne peut donc pas être "
     "ajoutée à Steam.",
     "DoC Recomp.exe (der Launcher) liegt nicht im Ordner des Spiels, daher kann diese Kopie nicht zu Steam "
     "hinzugefügt werden.",
     "DoC Recomp.exe (el lanzador) no está en la carpeta del juego, así que esta copia no se puede añadir a "
     "Steam.",
     "DoC Recomp.exe (il launcher) non è nella cartella del gioco, quindi questa copia non può essere "
     "aggiunta a Steam."},
    };
}

const char *ps2tkTr(const char *english)
{
    const int language = static_cast<int>(systemLanguage());
    if (language == 0 || !english || !*english)
        return english;
    static const std::unordered_map<std::string_view, const Row *> rows = [] {
        std::unordered_map<std::string_view, const Row *> m;
        for (const Row &r : kRows)
            m.emplace(r.text[0], &r);
        return m;
    }();
    const auto it = rows.find(english);
    return it == rows.end() ? english : it->second->text[language];
}

std::wstring ps2tkTr(const wchar_t *english)
{
    if (systemLanguage() == SystemLanguage::English || !english || !*english)
        return english ? english : L"";
    const int n = WideCharToMultiByte(CP_UTF8, 0, english, -1, nullptr, 0, nullptr, nullptr);
    std::string key(static_cast<size_t>(n > 0 ? n : 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, english, -1, key.data(), n, nullptr, nullptr);
    const char *const t = ps2tkTr(key.c_str());
    if (t == key.c_str())
        return english;
    const int w = MultiByteToWideChar(CP_UTF8, 0, t, -1, nullptr, 0);
    std::wstring out(static_cast<size_t>(w > 0 ? w : 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, t, -1, out.data(), w);
    out.resize(out.size() - 1u);
    return out;
}
