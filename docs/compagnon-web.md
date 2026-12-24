# Touigs sur Chrome, Android et Mac

[Ouvrir le compagnon dans Chrome](https://touigs-compagnon.olup.workers.dev). La première installation du firmware Bluetooth se fait par USB avec `make cactus-flash`. La page est publique, les données du jeu restent sur la boîte et dans l’onglet.

Nous avons peint à la main les trois boutons du haut de notre prototype. Face à l’écran, le bouton 🔴 **rouge** (MINUS / BOOT) est à gauche, le 🔵 **bleu** (PWR) au milieu et le 🟢 **vert** (PLUS) à droite. Les positions sont les mêmes sur une boîte sans peinture.

## Utilisation

1. Si la boîte dort, appuyer brièvement sur le **bouton bleu** au milieu et le relâcher. Maintenir les deux boutons extérieurs, **rouge et vert**, pendant trois secondes. Un point bleu et quatre chiffres apparaissent en haut de l’écran.
2. Dans les 30 secondes, toucher **Connecter ma boîte** et choisir **Touigs**. Entrer le code de l’écran et valider. Le code est renouvelé à chaque ouverture et la boîte se déconnecte après trois échecs. Ce contrôle local ne chiffre pas la liaison Bluetooth. La boîte vérifie séparément la signature du programme avant de l’installer.
3. La page transmet l’heure UTC, le décalage local et le prochain changement d’heure calculé par le navigateur. Elle vérifie la réponse avant d’afficher le tableau de bord. À l’heure de Paris, la boîte calcule les changements suivants toute seule. Pour les autres calendriers, se reconnecter après le changement pour préparer le suivant. Reconnecter aussi après un voyage ou une batterie totalement vide. L’heure corrigée ne donne pas de journées de soin. Le réglage manuel du soleil reste disponible hors connexion.
4. Le tableau de bord montre le stade actuel, un conseil et les deux conditions de croissance. Une jauge indique l’âge et un cœur représente une journée de soin. La pile à quatre segments indique une estimation basée sur la tension, avec des seuils provisoires à 3,70 V, 3,85 V et 4,00 V. En charge, la mesure peut être surestimée.
5. Le tableau de bord relit la boîte toutes les trois secondes et la garde éveillée. Choisir **Déconnecter la boîte** pour économiser la batterie. Le point bleu disparaît à la déconnexion ou après une minute sans échange.

## Développement

Le site statique se trouve dans `companion/public`. Tester le protocole avec `node companion/test.mjs`, les paquets et les boutons avec `make check-board`, la progression avec `make check-panda`. Pour déployer, lancer `wrangler deploy` depuis `companion`. Seul le répertoire public est servi.

Un appui sur le **bouton vert** quitte les bulles ou le plaid sans ouvrir le sac. Après le coucher, deux caresses rapprochées réveillent Mousse.

## Mises à jour

[Installer une release depuis le tableau de bord](mises-a-jour.md).

## Pistes pour la suite

Prévoir un cache hors connexion pour les déplacements. La première version a besoin du réseau pour charger la page.

### Réglages

- Un **appui court sur le bouton rouge** pourrait régler la luminosité sur trois niveaux. Mémoriser le choix et reprendre au même niveau après la veille. Le **bouton rouge maintenu deux secondes** garderait sa fonction actuelle pour le son. Attendre le relâchement avant d’interpréter un appui court.
- **Son** également réglable depuis la page. Envoyer la valeur voulue et relire le résultat pour éviter qu’un nouvel envoi inverse la commande.
- **Batterie** en lecture seule. Afficher l’alerte et la tension mesurée tant que la décharge réelle n’a pas été étalonnée.
- **Heure** en UTC, avec le nom du fuseau, le décalage courant et les prochaines transitions calculées côté navigateur. Renouveler à chaque connexion. Séparer le temps écoulé de l’heure affichée. Un changement de fuseau ou le retour à l’heure d’hiver ne donne aucun jour de soin supplémentaire. Une synchronisation depuis l’écran du soleil préserve la première rencontre.

### Partie

L’[installation par Bluetooth](mises-a-jour.md) est disponible dans la page compagnon. L’export de la partie sur le téléphone, la restauration manuelle et la réinitialisation restent à développer.

### Prochains essais sur la vraie boîte

- Chrome Android puis Mac, jumelage, synchronisation depuis l’écran du soleil, changement de fuseau et réveil après veille. Essayer aussi en mode avion avec le Bluetooth réactivé et la page déjà mise en cache.
- Tester les appuis simples, doubles et interrompus, le son et les trois niveaux de lumière. Mesurer la consommation au repos après déconnexion.
- Exporter puis restaurer sur une partie d’essai. Refuser un fichier tronqué et une version inconnue sans toucher à la partie existante.
- Vérifier le refus d’une mauvaise signature et d’un autre modèle. Couper un transfert à mi-parcours, redémarrer, puis tester une mise à jour complète et un échec au premier démarrage.

Voir les [conditions de connexion dans Chrome](https://developer.chrome.com/docs/capabilities/bluetooth#security-requirements), la [gestion des deux partitions sur ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html) et la [vérification des signatures](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html#signed-app-verification-without-hardware-secure-boot).
