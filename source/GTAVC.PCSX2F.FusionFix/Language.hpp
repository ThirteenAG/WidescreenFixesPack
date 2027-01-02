#pragma once

// The frontend font uses the game's character table. Keep compact labels in
// its basic Latin range so the widest entries fit the option columns.
namespace
{
    struct Translation
    {
        const char* labels[22];
        const char* presets[4];
        const char* toggle[2];
        const char* modes[4];
        const char* hint[22];
    };
    constexpr Translation languages[] = {
        {
            { "Skip intro", "Force aspect ratio", "HUD size", "HUD Constraint", "Field of view", "Cutscene borders", "Disable motion trails",
              "Fast loading", "Modern controls", "PC controls", "Preset", "", "Restore defaults", "FPS limit",
              "Stick speed", "Invert pad Y", "Hold vehicle camera", "Mouse speed", "Invert mouse Y", "Subtitle size", "Buttons", "Lock radio station" },
            { "Vanilla", "Recommended", "Enhanced", "Custom" },
            { "Off", "On" }, { "Off", "Letterbox", "Pillarbox", "Both" },
            { "Skip movies on next boot", "Auto follows the emulator", "Resize the HUD and radar",
              "Keep the HUD within this ratio", "Adjust the gameplay view", "Black bars in cutscenes",
              "No trails, original colors", "Speed up startup loading", "Use triggers to drive and fire",
              "Enable keyboard and mouse", "Apply a group of settings", "Controls and performance",
              "Reset plugin settings", "Choose 30 or 60 FPS",
              "Right stick camera speed", "Reverse vertical stick input", "Keep car view for two seconds", "Turn per mouse count", "Reverse vertical mouse input", "Resize dialogue text", "Controller button style", "Keep the station when changing cars" }
        },
        {
            { "Passer intro", "Format", "Taille HUD", "Limite du HUD", "Champ de vision", "Bandes", "Sans trainees",
              "Chargement rapide", "Pad moderne", "Commandes PC", "Profil", "", "Par defaut", "Limite IPS",
              "Vitesse pad", "Inverser Y pad", "Vue voiture", "Vitesse souris", "Inverser Y souris", "Sous-titres", "Boutons", "Garder radio" },
            { "Original", "Conseille", "Ameliore", "Perso" },
            { "Non", "Oui" }, { "Non", "Haut et bas", "Cotes", "Les deux" },
            { "Passer les films au demarrage", "Auto suit le format affiche", "Taille du HUD et du radar",
              "Limiter la largeur du HUD", "Changer la vue en jeu", "Bandes noires des scenes",
              "Sans trainees, teinte du jeu", "Accelerer le chargement", "Gachettes pour rouler et tirer",
              "Activer clavier et souris", "Appliquer plusieurs reglages", "Commandes et performances",
              "Retablir les reglages", "Choisir 30 ou 60 IPS",
              "Vitesse du stick droit", "Inverser le stick vertical", "Garder la vue deux secondes", "Sensibilite de la souris", "Inverser la souris verticale", "Taille des sous-titres", "Style des boutons", "Garder la station en voiture" }
        },
        {
            { "Intro aus", "Format", "HUD-Groesse", "HUD-Begrenzung", "Sichtfeld", "Balken", "Ohne Nachzieheffekt",
              "Schnell laden", "Modernes Pad", "PC-Steuerung", "Profil", "", "Zuruecksetzen", "FPS-Limit",
              "Stick-Tempo", "Stick Y drehen", "Autokamera", "Maustempo", "Maus Y drehen", "Untertitel", "Tasten", "Sender merken" },
            { "Original", "Empfohlen", "Erweitert", "Eigene" },
            { "Aus", "Ein" }, { "Aus", "Oben unten", "Seitlich", "Beide" },
            { "Filme beim Start auslassen", "Auto folgt dem Emulator", "HUD und Radar skalieren",
              "Breite des HUD begrenzen", "Sichtfeld im Spiel anpassen", "Balken in Zwischenszenen",
              "Ohne Spuren, Farben bleiben", "Laden beim Start beschleunigen", "Trigger zum Fahren und Feuern",
              "Tastatur und Maus aktivieren", "Mehrere Optionen anwenden", "Steuerung und Leistung",
              "Standardwerte laden", "30 oder 60 FPS waehlen",
              "Tempo des rechten Sticks", "Vertikale Bewegung umkehren", "Blick zwei Sekunden halten", "Empfindlichkeit der Maus", "Vertikale Bewegung umkehren", "Untertitel skalieren", "Tastensymbole waehlen", "Sender beim Wechsel behalten" }
        },
        {
            { "Salta intro", "Formato", "Scala HUD", "Limite HUD", "Campo visivo", "Bande", "Senza scie",
              "Carica veloce", "Pad moderno", "Comandi PC", "Profilo", "", "Ripristina", "Limite FPS",
              "Velocita pad", "Inverti Y pad", "Vista auto", "Velocita mouse", "Inverti Y mouse", "Sottotitoli", "Tasti", "Mantieni radio" },
            { "Originale", "Consigliato", "Avanzato", "Personale" },
            { "No", "Si" }, { "No", "Orizzontali", "Laterali", "Entrambe" },
            { "Salta i filmati al riavvio", "Auto segue il formato video", "Regola HUD e radar",
              "Limita la larghezza dello HUD", "Regola la visuale di gioco", "Bande nere nei filmati",
              "Niente scie, colori originali", "Accelera il caricamento", "Grilletti per guida e fuoco",
              "Attiva tastiera e mouse", "Applica varie impostazioni", "Comandi e prestazioni",
              "Ripristina le impostazioni", "Scegli 30 o 60 FPS",
              "Velocita levetta destra", "Inverti asse verticale", "Mantieni la vista due secondi", "Sensibilita del mouse", "Inverti asse verticale", "Dimensione dei sottotitoli", "Stile dei tasti", "Mantieni la stessa stazione" }
        },
        {
            { "Saltar intro", "Formato", "Escala HUD", "Limite del HUD", "Campo visual", "Bandas", "Sin estelas",
              "Carga rapida", "Mando moderno", "Controles PC", "Perfil", "", "Restablecer", "Limite FPS",
              "Velocidad pad", "Invertir Y pad", "Vista coche", "Velocidad raton", "Invertir Y raton", "Subtitulos", "Botones", "Guardar radio" },
            { "Original", "Recomendado", "Mejorado", "Personal" },
            { "No", "Si" }, { "No", "Horizontales", "Laterales", "Ambas" },
            { "Omitir videos al reiniciar", "Auto sigue al emulador", "Ajustar el HUD y el radar",
              "Limitar el ancho del HUD", "Ajustar la vista en juego", "Bandas negras en escenas",
              "Sin estelas, color original", "Acelerar la carga inicial", "Gatillos para conducir y tirar",
              "Activar teclado y raton", "Aplicar varios ajustes", "Controles y rendimiento",
              "Recuperar valores iniciales", "Elegir 30 o 60 FPS",
              "Velocidad de la palanca", "Invertir movimiento vertical", "Mantener vista dos segundos", "Sensibilidad del raton", "Invertir movimiento vertical", "Tamano de los subtitulos", "Estilo de botones", "Mantener la misma emisora" }
        }
    };

    struct KeyLabels
    {
        const char* heading;
        const char* hint;
        const char* disabled;
        const char* action[vc::bindingCount];
    };
    constexpr KeyLabels keyLabels[] = {
        { "Key bindings", "Select a key. Del clears, Esc cancels", "Enable PC controls to assign keys",
          { "Forward", "Backward", "Left", "Right", "Sprint", "Walk", "Jump", "Crouch", "Attack", "Aim", "Next Target", "Prev Target", "Enter Vehicle", "Next Weapon", "Prev Weapon", "Look Behind", "Camera", "Zoom In", "Zoom Out", "Phone", "Mission", "Accelerate", "Brake", "Steer Left", "Steer Right", "Handbrake", "Horn", "Vehicle Fire", "Next Radio", "Prev Radio", "Look Left", "Look Right", "Lean Forward", "Lean Back", "Turret Left", "Turret Right", "Turret Up", "Turret Down", "Pause" } },
        { "Touches", "Suppr efface, Echap annule", "Activer les commandes PC",
          { "Avancer", "Reculer", "Gauche", "Droite", "Sprinter", "Marcher", "Sauter", "S'accroupir", "Attaquer", "Viser", "Cible suivante", "Cible prec.", "Entrer ou sortir", "Arme suivante", "Arme prec.", "Regard arriere", "Camera", "Zoom avant", "Zoom arriere", "Telephone", "Mission", "Accelerer", "Freiner", "Tourner a gauche", "Tourner a droite", "Frein a main", "Klaxon", "Tir du vehicule", "Radio suivante", "Radio prec.", "Regard a gauche", "Regard a droite", "Pencher en avant", "Pencher en arriere", "Tourelle a gauche", "Tourelle a droite", "Tourelle en haut", "Tourelle en bas", "Pause" } },
        { "Tasten", "Entf leert, Esc bricht ab", "PC-Steuerung einschalten",
          { "Vorwarts", "Ruckwarts", "Links", "Rechts", "Sprinten", "Gehen", "Springen", "Ducken", "Angreifen", "Zielen", "Nachstes Ziel", "Vorh. Ziel", "Ein- und Aussteigen", "Nachste Waffe", "Vorh. Waffe", "Zuruckblicken", "Kamera", "Heranzoomen", "Wegzoomen", "Telefon", "Mission", "Gas geben", "Bremsen", "Links lenken", "Rechts lenken", "Handbremse", "Hupe", "Fahrzeugwaffe", "Nachster Sender", "Vorh. Sender", "Links sehen", "Rechts sehen", "Nach vorn lehnen", "Nach hinten lehnen", "Geschutz links", "Geschutz rechts", "Geschutz hoch", "Geschutz runter", "Pause" } },
        { "Tasti", "Canc elimina, Esc annulla", "Attiva i comandi PC",
          { "Avanti", "Indietro", "Sinistra", "Destra", "Scatto", "Cammina", "Salta", "Accovacciati", "Attacca", "Mira", "Bersaglio succ.", "Bersaglio prec.", "Sali o scendi", "Arma succ.", "Arma prec.", "Guarda dietro", "Telecamera", "Zoom avanti", "Zoom indietro", "Telefono", "Missione", "Accelera", "Frena", "Sterza a sinistra", "Sterza a destra", "Freno a mano", "Clacson", "Fuoco veicolo", "Radio succ.", "Radio prec.", "Guarda a sinistra", "Guarda a destra", "Inclina avanti", "Inclina indietro", "Torretta a sinistra", "Torretta a destra", "Torretta su", "Torretta giu", "Pausa" } },
        { "Teclas", "Supr borra, Esc cancela", "Activa los controles de PC",
          { "Adelante", "Atras", "Izquierda", "Derecha", "Correr", "Caminar", "Saltar", "Agacharse", "Atacar", "Apuntar", "Objetivo sig.", "Objetivo ant.", "Entrar o salir", "Arma sig.", "Arma ant.", "Mirar atras", "Camara", "Acercar", "Alejar", "Telefono", "Mision", "Acelerar", "Frenar", "Girar izquierda", "Girar derecha", "Freno de mano", "Claxon", "Disparo vehiculo", "Radio sig.", "Radio ant.", "Mirar izquierda", "Mirar derecha", "Inclinar adelante", "Inclinar atras", "Torreta izquierda", "Torreta derecha", "Torreta arriba", "Torreta abajo", "Pausa" } }
    };

    const Translation& Language()
    {
        constexpr const char* codes[] = { "en", "fr", "de", "it", "es" };
        for (unsigned i = 0; i < sizeof(codes) / sizeof(*codes); ++i)
            if (!std::strcmp(settings[19].value, codes[i]))
                return languages[i];
        const auto index = *reinterpret_cast<const unsigned*>(0x4BA7C0);
        return languages[index < 5 ? index : 0];
    }
}
