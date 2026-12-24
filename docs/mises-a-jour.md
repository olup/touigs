# Mettre à jour Touigs

[English version](updates.md)

Nous avons peint à la main les trois boutons du haut de notre prototype. Face à l’écran, le bouton 🔴 **rouge** (MINUS / BOOT) est à gauche, le 🔵 **bleu** (PWR) au milieu et le 🟢 **vert** (PLUS) à droite. Les positions sont les mêmes sur une boîte sans peinture.

La [page compagnon](https://touigs-compagnon.olup.workers.dev) prend en charge les mises à jour Bluetooth sur Chrome, sur Android et Mac, pour la Waveshare ESP32-S3-Touch-LCD-1.54. La boîte n’a pas besoin de connaître le Wi-Fi. Le téléphone a besoin d’Internet pour télécharger la version publiée.

1. Branchez la boîte si nécessaire. Au moins 3,70 V sont requis. Gardez les deux appareils proches et la page au premier plan.
2. Si nécessaire, réveillez la boîte par un appui bref sur le **bouton bleu** et relâchez-le. Maintenez les deux boutons extérieurs, **rouge et vert**, ensemble pendant trois secondes. Choisissez **Connecter ma boîte**, **Touigs**, puis entrez les quatre chiffres.
3. En bas du tableau de bord, vérifiez la version et choisissez **Mettre à jour**. Un transfert interrompu avant validation peut être relancé depuis le début. Ne coupez pas l’alimentation pendant l’installation.
4. Au redémarrage, la boîte retrouve l’heure et la partie. Vous pouvez la reconnecter pour vérifier la version et la progression. Pensez à renouveler le code en maintenant de nouveau les boutons **rouge et vert** pendant trois secondes. Si Android ne trouve pas la nouvelle fonction après la première installation USB, fermez la page, désactivez et réactivez le Bluetooth du téléphone puis réessayez.

## L’heure après la mise à jour

À partir de la version 0.1.2, la boîte sauvegarde le décalage horaire et le prochain changement d’heure à côté de la partie avant une mise à jour. Elle les relit au premier démarrage du nouveau programme, après vérification de la partie. Si l’horloge a perdu son repère, le jeu reprend à la dernière heure enregistrée. Une vraie coupure d’alimentation demande toujours de replacer le soleil ou de synchroniser la boîte.

Les versions 0.1.0 et 0.1.1 enregistraient uniquement l’heure locale. Lors du passage à la 0.1.2, la boîte retrouve le décalage en comparant cette heure à son horloge interne. Si la comparaison échoue, elle conserve l’heure affichée et utilise les règles de Rennes jusqu’à la prochaine synchronisation. En dehors de France, reconnectez-la une fois pour confirmer votre fuseau.

La boîte calcule chaque année les changements d’heure de Paris quand le calendrier transmis par le téléphone correspond à celui de la France métropolitaine. Pour les autres calendriers, elle applique le prochain changement annoncé par le téléphone. La synchronisation suivante fournit le nouveau calendrier.

## Première installation USB

Le firmware antérieur à la prise en charge OTA demande une dernière installation USB. Sur un appareil de développement resté sur le premier emplacement de démarrage, construisez la version de départ avec `make build/JetConfig.hpp` puis `pio run -e cactus-bootstrap`. Installez uniquement le binaire de l’application à l’adresse 0x10000 sur une carte déjà initialisée avec la table default_16MB et amorcée sur app0. Vérifiez la table et faites une copie locale de la partition NVS avant toute intervention. Ne faites pas d’effacement complet. Pour une carte neuve, `make cactus-flash` installe directement la version du dépôt avec les mises à jour activées.

## Contrôles de la boîte

- La page demande le manifeste de la dernière [release stable](https://github.com/olup/touigs/releases/latest). Cloudflare relaie seulement les fichiers publics de ce dépôt. Le tableau de bord reste local. La vérification utilise le numéro de version envoyé par la boîte.
- Le navigateur vérifie la taille et le SHA-256 avant envoi. Chaque paquet indique sa position. Le récepteur n’accepte que la prochaine plage contiguë. Le fichier est assemblé en PSRAM après la saisie du code. Un transfert incomplet ne sélectionne aucun autre emplacement de démarrage.
- La boîte prend un instantané de la partie, écrit une seconde copie sous la clé NVS `ota_backup` et relit les deux copies. Elle contrôle la version strictement croissante, le modèle, la signature ECDSA P-256 et le SHA-256 du programme. Elle écrit dans la partition inactive et vérifie les octets avant de changer la cible de démarrage.
- Au premier démarrage OTA, la validation automatique d’Arduino est différée. Le programme vérifie que la partie est lisible et identique à la copie, construit le jeu, envoie une première image à l’écran et contrôle que le jeu peut produire une sauvegarde lisible. En cas d’échec, le retour arrière repose sur le chargeur ESP-IDF avec rollback activé. La copie de secours ne remplace jamais silencieusement une partie illisible. Elle reste disponible pour une récupération manuelle.
- Le code temporaire limite l’accès au service. Le contrôle de signature s’effectue sur la boîte indépendamment de la page. Cette version ne configure ni chiffrement Bluetooth ni Secure Boot matériel. Elle ne modifie aucun eFuse.

## Publier une version

Le numéro de version est codé sur trois octets dans `src/board/update.hpp` (0x100 pour v0.1.0). Conserver le format des parties ou fournir une migration testée avant de publier.

1. Incrémenter TOUIG_RELEASE, puis lancer `make check-board check-panda cactus-firmware`, `node companion/test.mjs` et `node companion/update.test.mjs`.
2. Lancer `python3 tools/release.py sign` puis `python3 tools/release.py verify build/ota/touigs.ota`. La clé privée locale `~/.config/touigs/release.pem` doit correspondre à la clé publique du dépôt. Garder une copie privée et sécurisée de cette clé. Sa perte exigerait un nouveau chargement par USB.
3. Publier le commit testé avec un tag vMAJEUR.MINEUR.CORRECTIF et joindre **touigs.json** et **touigs.ota** à une release stable. Le Worker lit le manifeste de la dernière release puis récupère le paquet du tag précis. Une nouvelle release ne demande pas de redéployer la page.
4. Pour une modification de la page ou du relais, lancer `wrangler deploy` depuis `companion`. Vérifier les routes `/updates/latest` et `/updates/v0.1.0` en remplaçant le numéro par celui de la version publiée.

Pour une distribution indépendante, générer sa propre paire P-256, remplacer `tools/release-public.pem` et produire `src/board/release_key.hpp` avec `python3 tools/release.py key-header`. Adapter le dépôt GitHub dans le Worker et les liens de la page, puis installer le firmware initial par USB. Ne jamais déposer une clé privée dans Git.

## Format du paquet

L’en-tête signé de 48 octets contient la constante TG154S3 suivie de l’octet 1, la version et la taille de l’image sur 32 bits petit-boutistes, puis son SHA-256. Suivent un octet de longueur, la signature DER de l’en-tête avec SHA-256 et du remplissage nul. À partir de l’octet 128, le fichier contient exactement le firmware de l’application ESP32-S3. Le fichier .ota complet ne doit pas être écrit directement par USB.
