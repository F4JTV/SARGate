#!/usr/bin/env python3
"""Fills i18n/sargate_fr.ts with the French translations below.

Run after `cmake --build build --target sargate_lupdate` when strings change:
    python3 i18n/tools/fill_fr.py
Entries already translated in the .ts are kept unless listed here.
"""
import os
import sys
import xml.etree.ElementTree as ET

UI = {
    "SELF-TEST": "AUTO-TEST",
    "TEST": "TEST",
    "BCH %1": "BCH %1",
    "Select a beacon to see the full decode.": "Sélectionnez une balise pour voir le décodage complet.",
    "Type": "Type",
    "Identification": "Identification",
    "Country": "Pays",
    "Position": "Position",
    "Beacon resolution %1%2": "Résolution de la balise %1%2",
    "Position format": "Format de position",
    "Degrees, minutes, seconds (DMS)": "Degrés, minutes, secondes (DMS)",
    "Degrees and decimal minutes (DM)": "Degrés et minutes décimales (DM)",
    "Decimal degrees (DD)": "Degrés décimaux (DD)",
    "UTM (WGS84)": "UTM (WGS84)",
    "MGRS (WGS84)": "MGRS (WGS84)",
    "Example: %1": "Exemple : %1",
    "Applies to the beacon list, the details and the activity log. APRS objects always use the APRS format (degrees and minutes to 0.01'). Above 84°N and below 80°S, UTM and MGRS fall back to DMS.":
        "S'applique à la liste des balises, au détail et au journal d'activité. Les objets APRS utilisent toujours le format APRS (degrés et minutes au 0,01'). Au-delà de 84°N et en deçà de 80°S, UTM et MGRS repassent en DMS.",
    "  ·  internal GNSS": "  ·  GNSS interne",
    "  ·  external GNSS": "  ·  GNSS externe",
    "121.5 MHz homing": "Radioralliement 121,5 MHz",
    "Yes": "Oui",
    "No": "Non",
    "9 GHz SART": "SART 9 GHz",
    "Other": "Autre",
    "Unknown": "Inconnu",
    "15 Hex ID": "Hex ID 15",
    "Message (30 hex)": "Message (30 hex)",
    "Message (22 hex)": "Message (22 hex)",
    "Reception": "Réception",
    "%1  ·  BCH-1 %2, BCH-2 %3 bit(s) corrected  ·  eye %4 dB%5": "%1  ·  BCH-1 %2, BCH-2 %3 bit(s) corrigé(s)  ·  œil %4 dB%5",
    "  ·  inverted audio": "  ·  audio inversé",
    "Seen": "Reçue",
    "APRS": "APRS",
    "Object %1  ·  ": "Objet %1  ·  ",
    "No encoded position": "Pas de position codée",
    "406 MHz beacons": "Balises 406 MHz",
    "First-generation Cospas-Sarsat bursts decoded from the receiver audio: FM Biphase-L and PM ±1.1 rad, NFM or USB audio, all decoders running in parallel.":
        "Salves Cospas-Sarsat de première génération décodées depuis l'audio du récepteur : FM Biphase-L et PM ±1,1 rad, audio NFM ou USB, tous les décodeurs en parallèle.",
    "Audio input": "Entrée audio",
    "starting...": "démarrage...",
    "stopped": "arrêtée",
    "Decoders": "Décodeurs",
    "all running": "tous actifs",
    "selection": "sélection",
    "Chain": "Chaîne",
    "Syncs": "Synchros",
    "Frames": "Trames",
    "A sync is a 24-bit frame header seen on the audio; a frame is a message that passed the BCH checks. %1 candidate(s) rejected so far.":
        "Une synchro est un en-tête de trame de 24 bits repéré dans l'audio ; une trame est un message qui a passé les contrôles BCH. %1 candidat(s) rejeté(s) jusqu'ici.",
    "Last frame": "Dernière trame",
    "Waiting for a 406 MHz burst...": "En attente d'une salve 406 MHz...",
    "Beacons heard": "Balises reçues",
    "most recent first": "la plus récente en premier",
    "No beacon decoded yet. Check the receiver audio level on a burst, and that the receiver gives a flat (discriminator) NFM output or USB audio.":
        "Aucune balise décodée pour l'instant. Vérifiez le niveau audio du récepteur pendant une salve, et que le récepteur fournit une sortie NFM plate (discriminateur) ou de l'audio USB.",
    "Clear list": "Vider la liste",
    "Beacon details": "Détail de la balise",
    "APRS gateway": "Passerelle APRS",
    "Each decoded beacon with an encoded position is sent as an APRS object, on RF through a TNC program (Direwolf, UZ7HO SoundModem...) and/or on APRS-IS.":
        "Chaque balise décodée avec une position codée est envoyée en objet APRS, en RF via un programme TNC (Direwolf, UZ7HO SoundModem...) et/ou sur APRS-IS.",
    "EXERCISE MODE": "MODE EXERCICE",
    "Exercise mode": "Mode exercice",
    "ON: every object comment starts with [EXERCISE]. Turn it off at the end of the exercise.":
        "ACTIF : le commentaire de chaque objet commence par [EXERCISE]. Désactivez-le à la fin de l'exercice.",
    "Turn it on during exercises (SARGen on 433.025 MHz...): every object comment then starts with [EXERCISE], so nobody takes it for a real distress.":
        "À activer pendant les exercices (SARGen sur 433,025 MHz...) : le commentaire de chaque objet commence alors par [EXERCISE], pour que personne ne le prenne pour une vraie détresse.",
    "Station": "Station",
    "Callsign": "Indicatif",
    "e.g. F4ABC-10": "ex. F4ABC-10",
    "Symbol": "Symbole",
    "By beacon type (ship, aircraft, person)": "Selon le type de balise (navire, aéronef, personne)",
    "Emergency for every beacon": "Urgence pour toutes les balises",
    "Reminder": "Rappel",
    "min between two sends of the same position": "min entre deux envois de la même position",
    "Reminder interval in minutes": "Intervalle de rappel en minutes",
    "Object name: the MMSI for EPIRB-MMSI beacons, otherwise the 9 characters of the 15 Hex ID that carry the beacon identity (the full Hex ID is in the comment). A beacon is sent at its first frame, again as soon as its position changes, then as a reminder while it keeps transmitting.":
        "Nom de l'objet : le MMSI pour les balises EPIRB-MMSI, sinon les 9 caractères du Hex ID 15 qui portent l'identité de la balise (le Hex ID complet est dans le commentaire). Une balise est envoyée dès sa première trame, de nouveau dès que sa position change, puis en rappel tant qu'elle émet.",
    "TNC (RF)": "TNC (RF)",
    "off": "désactivé",
    "Link": "Liaison",
    "Off": "Désactivé",
    "KISS TCP": "KISS TCP",
    "AGWPE TCP": "AGWPE TCP",
    "Host": "Hôte",
    "TCP port": "Port TCP",
    "Direwolf default: 8000": "Direwolf par défaut : 8000",
    "Direwolf default: 8001": "Direwolf par défaut : 8001",
    "Radio port": "Port radio",
    "KISS channel": "Canal KISS",
    "0 = first radio channel": "0 = premier canal radio",
    "Path": "Chemin",
    "empty = direct": "vide = direct",
    "Reconnect": "Reconnecter",
    "APRS-IS": "APRS-IS",
    "Send the objects to APRS-IS": "Envoyer les objets sur APRS-IS",
    "Server": "Serveur",
    "Port": "Port",
    "14580 (user-defined filter port)": "14580 (port à filtre utilisateur)",
    "Passcode": "Passcode",
    "From the callsign": "Calculé depuis l'indicatif",
    "APRS-IS passcode": "Passcode APRS-IS",
    "set a callsign": "indiquez un indicatif",
    "A valid callsign is needed to log in": "Un indicatif valide est nécessaire pour la connexion",
    "Relay rules": "Règles de relais",
    "Self-test frames are never relayed.": "Les trames d'auto-test ne sont jamais relayées.",
    "Test protocols are relayed with [TEST] in the comment.": "Les protocoles de test sont relayés avec [TEST] dans le commentaire.",
    "Ship security alerts (SSAS) are never relayed: they are covert by design.":
        "Les alertes de sûreté navire (SSAS) ne sont jamais relayées : elles sont discrètes par conception.",
    "Beacons without an encoded position are listed but not relayed (no Doppler location from audio).":
        "Les balises sans position codée sont listées mais pas relayées (pas de localisation Doppler à partir de l'audio).",
    "A frame that needed BCH corrections is held until an identical frame confirms it.":
        "Une trame qui a nécessité des corrections BCH est retenue jusqu'à ce qu'une trame identique la confirme.",
    "Objects use destination %1 and are timestamped in UTC.": "Les objets utilisent la destination %1 et sont horodatés en UTC.",
    "Sent packets": "Paquets envoyés",
    "Nothing sent yet.": "Rien d'envoyé pour l'instant.",
    "Enable a TNC link or APRS-IS to relay the beacons.": "Activez une liaison TNC ou APRS-IS pour relayer les balises.",
    "Clear": "Effacer",
    "Input level %1 dBFS": "Niveau d'entrée %1 dBFS",
    "%1 dBFS": "%1 dBFS",
    "No input": "Pas d'entrée",
    "CLIPPING - lower the input level": "SATURATION - baissez le niveau d'entrée",
    "Very low level": "Niveau très faible",
    "Aim for -30 to -10 dBFS on a burst": "Visez -30 à -10 dBFS sur une salve",
    "Activity log": "Journal d'activité",
    "Nothing yet": "Rien pour l'instant",
    "SARGate - exercise mode": "SARGate - mode exercice",
    "SARGate": "SARGate",
    "Menu": "Menu",
    "DECODER": "DÉCODEUR",
    "Beacons": "Balises",
    "None decoded yet": "Aucune décodée",
    "Output off": "Sortie désactivée",
    "SYSTEM": "SYSTÈME",
    "Audio & settings": "Audio et réglages",
    "Decoding": "Décodage en cours",
    "Input error": "Erreur d'entrée",
    "Stopped": "Arrêté",
    "Self-test frames and ship security alerts are never relayed. Frames that needed BCH corrections are relayed once confirmed by an identical frame.":
        "Les trames d'auto-test et les alertes de sûreté navire ne sont jamais relayées. Les trames corrigées par BCH sont relayées une fois confirmées par une trame identique.",
    "Device": "Périphérique",
    "Audio input device": "Périphérique d'entrée audio",
    "Refresh": "Actualiser",
    "Channel": "Voie",
    "Mix of left and right": "Mélange gauche et droite",
    "Left only": "Gauche seule",
    "Right only": "Droite seule",
    "At start-up": "Au démarrage",
    "Start decoding when SARGate opens": "Démarrer le décodage à l'ouverture de SARGate",
    "Stop decoding": "Arrêter le décodage",
    "Start decoding": "Démarrer le décodage",
    "Windows: a sound card input or a virtual audio cable (VB-CABLE...) from the SDR program. Set the cable to 48 kHz if you can.":
        "Windows : une entrée de carte son ou un câble audio virtuel (VB-CABLE...) venant du logiciel SDR. Réglez le câble sur 48 kHz si possible.",
    "Android: a USB sound card through an OTG adapter, or the microphone input. Keep SARGate in the foreground while decoding.":
        "Android : une carte son USB via un adaptateur OTG, ou l'entrée micro. Gardez SARGate au premier plan pendant le décodage.",
    "Linux: any PulseAudio / PipeWire source. Qt does not list monitor sources: for a virtual cable, give the SDR program a null sink and add a remapped source on its monitor (see the README).":
        "Linux : n'importe quelle source PulseAudio / PipeWire. Qt n'affiche pas les sources « monitor » : pour un câble virtuel, donnez au logiciel SDR une sortie nulle et ajoutez une source remappée sur son moniteur (voir le README).",
    "Demodulation": "Démodulation",
    "Run every decoder in parallel (recommended)": "Faire tourner tous les décodeurs en parallèle (recommandé)",
    "FM Biphase-L: exercise signal carried on frequency (SARGen FM mode, dec406-style decoders), NFM receiver.\nPM ±1.1 rad, NFM audio: real beacons and SARGen PM mode, NFM receiver; use the flat discriminator output if the radio has one, the 300 Hz high-pass and de-emphasis of a speaker output degrade it.\nPM ±1.1 rad, USB audio: receiver in USB, carrier tone between about 1.4 and 2.2 kHz.":
        "FM Biphase-L : signal d'exercice porté en fréquence (mode FM de SARGen, décodeurs type dec406), récepteur NFM.\nPM ±1,1 rad, audio NFM : vraies balises et mode PM de SARGen, récepteur NFM ; utilisez la sortie discriminateur plate si la radio en a une, le passe-haut 300 Hz et la désaccentuation d'une sortie haut-parleur le dégradent.\nPM ±1,1 rad, audio USB : récepteur en USB, tonalité de porteuse entre environ 1,4 et 2,2 kHz.",
    "Appearance": "Apparence",
    "Theme": "Thème",
    "Dark": "Sombre",
    "Light": "Clair",
    "Follow the system": "Suivre le système",
    "Language": "Langue",
    "System language": "Langue du système",
    "Keep the screen on while decoding": "Garder l'écran allumé pendant le décodage",
    "About": "À propos",
    "SARGate %1 - GPL-3.0-or-later. Decoder for first-generation Cospas-Sarsat 406 MHz beacons (C/S T.001) with an APRS gateway. Second-generation beacons (T.018, spread spectrum) are not decoded.":
        "SARGate %1 - GPL-3.0-or-later. Décodeur de balises Cospas-Sarsat 406 MHz de première génération (C/S T.001) avec passerelle APRS. Les balises de deuxième génération (T.018, étalement de spectre) ne sont pas décodées.",
    "Decoding a beacon does not replace the Cospas-Sarsat alert chain: report any real distress beacon to the rescue coordination centre.":
        "Décoder une balise ne remplace pas la chaîne d'alerte Cospas-Sarsat : signalez toute vraie balise de détresse au centre de coordination des secours.",
    "Ready": "Prêt",
    "%1 frames  ·  %2 beacons  ·  %3 APRS objects": "%1 trames  ·  %2 balises  ·  %3 objets APRS",
    "406 MHz beacon decoder and APRS gateway": "Décodeur de balises 406 MHz et passerelle APRS",
    "EX": "EX",
    "EXERCISE": "EXERCICE",
    "Audio": "Audio",
    "KISS": "KISS",
    "AGWPE": "AGWPE",
    "Stop": "Arrêt",
    "Start": "Départ",
    "SARGate %1 started": "SARGate %1 démarré",
    "Exercise mode ON: every APRS object is marked [EXERCISE]": "Mode exercice ACTIF : chaque objet APRS est marqué [EXERCISE]",
    "Exercise mode OFF": "Mode exercice DÉSACTIVÉ",
    "Not relayed: self-test frame": "Non relayée : trame d'auto-test",
    "Not relayed: ship security alerts are confidential": "Non relayée : les alertes de sûreté navire sont confidentielles",
    "Not relayed: ELT(DT) cancellation message": "Non relayée : message d'annulation ELT(DT)",
    "Not relayed: no encoded position": "Non relayée : pas de position codée",
    "Held: frame needed BCH corrections, waiting for a second identical frame": "Retenue : trame corrigée par BCH, en attente d'une deuxième trame identique",
    "APRS output is off": "Sortie APRS désactivée",
    "Not relayed: set a valid callsign in APRS gateway": "Non relayée : indiquez un indicatif valide dans Passerelle APRS",
    "Sent at %1, next reminder after %2": "Envoyée à %1, prochain rappel après %2",
    "Sent at %1 via %2%3": "Envoyée à %1 via %2%3",
    " (new position)": " (nouvelle position)",
    " (reminder)": " (rappel)",
    "Invalid RF path \"%1\": sent without digipeater path": "Chemin RF \"%1\" invalide : envoi sans chemin de digipeaters",
    "APRS-IS: no data from the server for 2 minutes, reconnecting": "APRS-IS : aucune donnée du serveur depuis 2 minutes, reconnexion",
    "APRS-IS: login verified (%1)": "APRS-IS : connexion vérifiée (%1)",
    "Login refused or unverified: check the callsign and passcode": "Connexion refusée ou non vérifiée : vérifiez l'indicatif et le passcode",
    "System default input": "Entrée par défaut du système",
    "FM Biphase-L, NFM audio": "FM Biphase-L, audio NFM",
    "PM ±1.1 rad, NFM audio": "PM ±1,1 rad, audio NFM",
    "PM ±1.1 rad, USB audio": "PM ±1,1 rad, audio USB",
    "Microphone permission refused": "Autorisation du micro refusée",
    "Microphone permission refused: allow it in the Android settings": "Autorisation du micro refusée : autorisez-la dans les paramètres Android",
    "Decoding %1 (%2)": "Décodage de %1 (%2)",
    "Decoding stopped": "Décodage arrêté",
    "No audio input device": "Aucun périphérique d'entrée audio",
    "Unsupported audio format on %1": "Format audio non pris en charge sur %1",
    "Cannot open %1 (error %2)": "Impossible d'ouvrir %1 (erreur %2)",
    "Audio input stopped (error %1)": "Entrée audio arrêtée (erreur %1)",
    " [self-test]": " [auto-test]",
    "no position": "pas de position",
    "406 frame %1 (%2) - %3 - BCH %4+%5 - %6": "Trame 406 %1 (%2) - %3 - BCH %4+%5 - %6",
    "Connected to %1:%2, logging in": "Connecté à %1:%2, identification",
    "Disconnected from %1:%2, retrying": "Déconnecté de %1:%2, nouvel essai",
    "%1: connection to %2:%3 lost": "%1 : connexion à %2:%3 perdue",
    "%1:%2 - %3": "%1:%2 - %3",
    "No host or port": "Pas d'hôte ou de port",
    "Connecting to %1:%2": "Connexion à %1:%2",
    "Connected to %1:%2": "Connecté à %1:%2",
    "%1: connected to %2:%3": "%1 : connecté à %2:%3",
    # ---- Integrated modem (Dire Wolf) ----
    "Each decoded beacon with an encoded position is sent as an APRS object, on RF through the integrated modem (Dire Wolf built in) or a TNC program (Direwolf, UZ7HO SoundModem...), and/or on APRS-IS.":
        "Chaque balise décodée avec une position codée est envoyée comme objet APRS, en RF par le modem intégré (Dire Wolf embarqué) ou un programme TNC (Direwolf, UZ7HO SoundModem...), et/ou sur APRS-IS.",
    "Integrated modem (Dire Wolf)": "Modem intégré (Dire Wolf)",
    "Restart": "Redémarrer",
    "Test transmission": "Émission de test",
    "Sends an APRS status packet (\">SARGate ... test\") on the air, to check the audio level and the PTT":
        "Émet un paquet de statut APRS (« >SARGate ... test ») pour vérifier le niveau audio et le PTT",
    "Set a valid callsign first": "Indiquez d'abord un indicatif valide",
    "Modem": "Modem",
    "Integrated modem": "Modem intégré",
    "Dire Wolf %1, built in": "Dire Wolf %1, embarqué",
    "Configuration": "Configuration",
    "From these settings": "Selon ces réglages",
    "My own direwolf.conf": "Mon propre direwolf.conf",
    "Transmit audio": "Audio émission",
    "Transmit audio device": "Périphérique audio d'émission",
    "Receive": "Réception",
    "Listen to the radio": "Écouter la radio",
    "Receive audio": "Audio réception",
    "Receive audio device": "Périphérique audio de réception",
    "Sample rate": "Échantillonnage",
    "Speed": "Vitesse",
    "1200 baud (VHF APRS)": "1200 bauds (APRS VHF)",
    "300 baud (HF APRS)": "300 bauds (APRS HF)",
    "PTT": "PTT",
    "VOX (no PTT line)": "VOX (pas de ligne PTT)",
    "Serial port, RTS": "Port série, RTS",
    "Serial port, DTR": "Port série, DTR",
    "CM108 GPIO (USB sound card)": "GPIO CM108 (carte son USB)",
    "Serial port": "Port série",
    "GPIO": "GPIO",
    "3 on most interfaces": "3 sur la plupart des interfaces",
    "CM108 GPIO pin": "Broche GPIO du CM108",
    "HID device": "Périphérique HID",
    "found automatically": "trouvé automatiquement",
    "CM108 HID device": "Périphérique HID du CM108",
    "TX delay": "TX delay",
    "ms of flags before the data": "ms de fanions avant les données",
    "TX delay in milliseconds": "TX delay en millisecondes",
    "TX tail": "TX tail",
    "ms of flags after the data": "ms de fanions après les données",
    "TX tail in milliseconds": "TX tail en millisecondes",
    "File": "Fichier",
    "full path of direwolf.conf": "chemin complet de direwolf.conf",
    "Dire Wolf configuration file": "Fichier de configuration Dire Wolf",
    "Radio channel": "Canal radio",
    "CHANNEL the objects are sent on": "CHANNEL sur lequel les objets sont émis",
    "Dire Wolf channel": "Canal Dire Wolf",
    "The modem hears the channel and waits for it to be clear before transmitting, as Dire Wolf does on its own.":
        "Le modem écoute le canal et attend qu'il soit libre avant d'émettre, comme Dire Wolf seul.",
    "Transmit only: the modem does not listen, its input is silence. Use it when the 406 MHz receiver takes the sound card input (a phone, or one sound card for both).":
        "Émission seule : le modem n'écoute pas, son entrée est du silence. À utiliser quand le récepteur 406 MHz occupe l'entrée de la carte son (un téléphone, ou une seule carte son pour les deux).",
    "PTT through the first CM108 USB sound card found.":
        "PTT par la première carte son USB CM108 trouvée.",
    "PTT through the first USB serial adapter found (CDC, FTDI, CP210x, CH34x, PL2303).":
        "PTT par le premier adaptateur série USB trouvé (CDC, FTDI, CP210x, CH34x, PL2303).",
    "Android asks for permission the first time.":
        "Android demande l'autorisation la première fois.",
    "USB devices: %1": "Périphériques USB : %1",
    "none": "aucun",
    "DCD": "DCD",
    "Sound cards": "Cartes son",
    "Read the list of sound cards again": "Relire la liste des cartes son",
    "Hide direwolf.conf": "Masquer direwolf.conf",
    "Show direwolf.conf": "Afficher direwolf.conf",
    "Written to %1 when the modem starts.": "Écrit dans %1 au démarrage du modem.",
    "No valid callsign: the modem configuration says MYCALL N0CALL.":
        "Pas d'indicatif valide : la configuration du modem indique MYCALL N0CALL.",
    "The output sound card \"%1\" is not connected.":
        "La carte son de sortie « %1 » n'est pas branchée.",
    "The input sound card \"%1\" is not connected.":
        "La carte son d'entrée « %1 » n'est pas branchée.",
    "System default": "Défaut du système",
    "%1 (not connected)": "%1 (non branchée)",
    "Modem core is %1; wait for it to stop before starting it again":
        "Le cœur du modem est %1 ; attendez son arrêt avant de le redémarrer",
    "stopping": "en cours d'arrêt",
    "running": "en marche",
    "Cannot read %1": "Impossible de lire %1",
    "Starting Dire Wolf %1": "Démarrage de Dire Wolf %1",
    "Running, %1": "En marche, %1",
    "Running, %1, transmit only": "En marche, %1, émission seule",
    "The modem configuration file %1 does not exist":
        "Le fichier de configuration du modem %1 n'existe pas",
    "Integrated modem: %1 declares no CHANNEL %2, the channel frames are sent on":
        "Modem intégré : %1 ne déclare pas de CHANNEL %2, le canal d'émission des trames",
    "Integrated modem: %1": "Modem intégré : %1",
    "The modem configuration could not be written: %1":
        "La configuration du modem n'a pas pu être écrite : %1",
    "Integrated modem: starting Dire Wolf %1 with %2":
        "Modem intégré : démarrage de Dire Wolf %1 avec %2",
    "%1 - next attempt in %2 s": "%1 - nouvel essai dans %2 s",
    "Integrated modem: channel %1 is not a radio channel of the configuration, nothing can be sent":
        "Modem intégré : le canal %1 n'est pas un canal radio de la configuration, rien ne peut être émis",
    "Integrated modem running: %1, channel %2": "Modem intégré en marche : %1, canal %2",
    "Dire Wolf could not start: %1": "Dire Wolf n'a pas pu démarrer : %1",
    "Dire Wolf stopped after a fault%1": "Dire Wolf s'est arrêté après une erreur%1",
    "Integrated modem stopped": "Modem intégré arrêté",
    "Integrated modem: the frame was refused (channel %1)":
        "Modem intégré : trame refusée (canal %1)",
    "No TNC selected": "Aucun TNC choisi",
    "Test packet not sent": "Paquet de test non émis",
    "Test packet sent via %1": "Paquet de test émis via %1",
    "Test packet sent via %1 at %2": "Paquet de test émis via %1 à %2",
}

NUMERUS = {
    "%1  ·  %2  ·  last %3  ·  %n frame(s)": ("%1  ·  %2  ·  dernière %3  ·  %n trame", "%1  ·  %2  ·  dernière %3  ·  %n trames"),
    "first %1  ·  last %2  ·  %n frame(s)": ("première %1  ·  dernière %2  ·  %n trame", "première %1  ·  dernière %2  ·  %n trames"),
    "%n object(s)": ("%n objet", "%n objets"),
    "%n beacon(s)": ("%n balise", "%n balises"),
    "%n object(s) sent": ("%n objet envoyé", "%n objets envoyés"),
    "%n entries": ("%n entrée", "%n entrées"),
    "%n frame(s) sent": ("%n trame émise", "%n trames émises"),
    "%n heard": ("%n entendue", "%n entendues"),
    "Integrated modem turned off: %n frame(s) not sent": ("Modem intégré arrêté : %n trame non émise", "Modem intégré arrêté : %n trames non émises"),
    "Integrated modem not running yet: frame held (%n waiting)": ("Modem intégré pas encore en marche : trame en attente (%n en attente)", "Modem intégré pas encore en marche : trame en attente (%n en attente)"),
}

FIELD = {
    "None": "Aucun", "121.5 MHz": "121,5 MHz", "9 GHz SART": "SART 9 GHz", "Other": "Autre",
    "Auxiliary radio-locating device": "Dispositif auxiliaire de radiorepérage", "Unknown": "Inconnu",
    "Bit sync": "Synchro bit", "15 x 1": "15 × 1", "Frame sync": "Synchro trame",
    "Self-test (011010000)": "Auto-test (011010000)", "Normal (000101111)": "Normale (000101111)",
    "Format flag": "Indicateur de format", "Long message": "Message long", "Short message": "Message court",
    "Protocol flag": "Indicateur de protocole", "User protocol": "Protocole utilisateur",
    "Location protocol": "Protocole de localisation", "Country code": "Code pays",
    "Unknown location protocol": "Protocole de localisation inconnu", "Protocol code": "Code protocole",
    "Data": "Données", "BCH-1": "BCH-1", "Valid": "Valide", "PDF-2": "PDF-2", "BCH-2": "BCH-2",
    "EPIRB - MMSI": "EPIRB - MMSI", "ELT - 24-bit aircraft address": "ELT - adresse aéronef 24 bits",
    "ELT - serial": "ELT - numéro de série", "ELT - aircraft operator designator": "ELT - indicatif d'exploitant",
    "EPIRB - serial": "EPIRB - numéro de série", "PLB - serial": "PLB - numéro de série",
    "Ship security (SSAS)": "Sûreté du navire (SSAS)", "Standard location test": "Test localisation standard",
    "Standard location: ": "Localisation standard : ", "MMSI (last 6 digits)": "MMSI (6 derniers chiffres)",
    "Specific beacon number": "Numéro de balise", "Spare": "Réserve",
    "Aircraft 24-bit address": "Adresse aéronef 24 bits", "Aircraft operator designator": "Indicatif d'exploitant",
    "Serial number": "Numéro de série", "C/S type approval certificate": "Certificat d'homologation C/S",
    "Test data": "Données de test", "Latitude (coarse)": "Latitude (grossière)",
    "Default (no position)": "Par défaut (pas de position)", "Longitude (coarse)": "Longitude (grossière)",
    "Fixed (1101)": "Fixe (1101)", "Position data source": "Source de la position",
    "Internal navigation device": "Récepteur de navigation interne",
    "External navigation device": "Récepteur de navigation externe",
    "121.5 MHz homing": "Radioralliement 121,5 MHz", "Yes": "Oui", "No": "Non",
    "Latitude offset": "Décalage de latitude", "Default (no offset)": "Par défaut (pas de décalage)",
    "Longitude offset": "Décalage de longitude", "4 seconds": "4 secondes", "15 minutes": "15 minutes",
    "National ELT": "ELT nationale", "National EPIRB": "EPIRB nationale", "National PLB": "PLB nationale",
    "National location test": "Test localisation nationale", "National location: ": "Localisation nationale : ",
    "National ID": "Identifiant national", "Latitude": "Latitude", "Longitude": "Longitude",
    "Fixed (110)": "Fixe (110)", "Additional data flag": "Indicateur de données supplémentaires",
    "Position offset": "Décalage de position", "National use": "Usage national",
    "Additional beacon ID": "Identifiant de balise supplémentaire", "2 minutes": "2 minutes",
    "ELT": "ELT", "EPIRB": "EPIRB", "PLB": "PLB", "Test": "Test",
    "RLS location: ": "Localisation RLS : ", "Return-link service (RLS)": "Service de liaison retour (RLS)",
    "Beacon type": "Type de balise", "MMSI option": "Option MMSI",
    "TAC or national RLS number": "TAC ou numéro RLS national", "ELT(DT) location": "Localisation ELT(DT)",
    "ELT(DT) - distress tracking": "ELT(DT) - suivi de détresse", "24-bit aircraft address": "Adresse aéronef 24 bits",
    "Operator designator and serial": "Indicatif d'exploitant et numéro de série",
    "TAC and serial": "TAC et numéro de série", "Reserved": "Réservé", "Identity type": "Type d'identité",
    "ELT(DT) location test": "Test localisation ELT(DT)", "Identity": "Identité", "Cancellation": "Annulation",
    "RLM request capability": "Capacité de demande RLM", "RLM feedback": "Retour RLM",
    "Galileo": "Galileo", "GLONASS": "GLONASS", "RLS provider": "Fournisseur RLS", "Manual": "Manuel",
    "Automatic (beacon)": "Automatique (balise)", "Automatic (external)": "Automatique (externe)",
    "Means of activation": "Mode de déclenchement", "Altitude": "Altitude", "Not available": "Non disponible",
    "Location freshness": "Fraîcheur de la position", "Rotating field": "Champ tournant",
    "Rotating field type": "Type de champ tournant", "Operator designator": "Indicatif d'exploitant",
    "30 minutes": "30 minutes", "User-location: ": "Utilisateur-localisation : ", "User: ": "Utilisateur : ",
    "Maritime (MMSI / call sign)": "Maritime (MMSI / indicatif)", "Maritime user": "Utilisateur maritime",
    "Radio call sign": "Indicatif radio", "Radio call sign user": "Utilisateur indicatif radio",
    "Aviation (registration)": "Aviation (immatriculation)", "Aviation user": "Utilisateur aviation",
    "Aircraft registration": "Immatriculation de l'aéronef", "ELT number": "Numéro d'ELT",
    "Serial user": "Utilisateur numéro de série", "ELT with serial number": "ELT avec numéro de série",
    "ELT with operator designator and serial": "ELT avec indicatif d'exploitant et numéro de série",
    "Float-free EPIRB with serial number": "EPIRB à largage automatique avec numéro de série",
    "ELT with 24-bit aircraft address": "ELT avec adresse aéronef 24 bits",
    "Non float-free EPIRB with serial number": "EPIRB sans largage automatique avec numéro de série",
    "PLB with serial number": "PLB avec numéro de série", "Serial - ": "Numéro de série - ",
    "C/S certificate flag": "Indicateur de certificat C/S", "TAC in bits 74-83": "TAC dans les bits 74-83",
    "Additional ELT number": "Numéro d'ELT supplémentaire", "Test user": "Utilisateur test",
    "User: Orbitography": "Utilisateur : orbitographie", "Orbitography": "Orbitographie",
    "Orbitography data": "Données d'orbitographie", "Orbitography beacon": "Balise d'orbitographie",
    "User: National": "Utilisateur : national", "National user": "Utilisateur national",
    "User: Spare protocol": "Utilisateur : protocole de réserve", "Spare (101)": "Réserve (101)",
    "4 minutes": "4 minutes", "Non-protected data field": "Champ de données non protégé",
    "Ship security alert": "Alerte de sûreté navire", "Test beacon": "Balise de test", "National": "Nationale",
    # identification words
    ", beacon ": ", balise ", "Aircraft address ": "Adresse aéronef ", "Operator ": "Exploitant ",
    "Call sign ": "Indicatif ", "Registration ": "Immatriculation ", "Test data ": "Données de test ",
    "National ID ": "ID national ", "S/N ": "N/S ", "National data ": "Données nationales ",
    "Identity ": "Identité ",
}


def main():
    root_dir = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    path = os.path.join(root_dir, "i18n", "sargate_fr.ts")
    tree = ET.parse(path)
    missing = []
    for ctx in tree.getroot().findall("context"):
        cname = ctx.find("name").text
        for msg in ctx.findall("message"):
            src = msg.find("source").text
            tr = msg.find("translation")
            if tr is None:
                tr = ET.SubElement(msg, "translation")
            table = FIELD if cname == "Field406" else UI
            if msg.get("numerus") == "yes":
                forms = NUMERUS.get(src)
                if not forms:
                    missing.append((cname, src))
                    continue
                for child in list(tr):
                    tr.remove(child)
                tr.text = None
                for f in forms:
                    nf = ET.SubElement(tr, "numerusform")
                    nf.text = f
                tr.attrib.pop("type", None)
                continue
            if src in table:
                tr.text = table[src]
                tr.attrib.pop("type", None)
            elif tr.get("type") == "unfinished" or not tr.text:
                missing.append((cname, src))
    ET.indent(tree, space="    ")
    with open(path, "wb") as fh:
        fh.write(b'<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n')
        tree.write(fh, encoding="utf-8", xml_declaration=False)
    for c, s in missing:
        print("missing:", c, repr(s))
    print("missing translations:", len(missing))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
