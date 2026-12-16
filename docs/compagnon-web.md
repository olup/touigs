# Touigs sur Chrome, Android et Mac

[Ouvrir le compagnon dans Chrome](https://touigs-compagnon.olup.workers.dev). La première installation du firmware Bluetooth se fait par USB avec `make cactus-flash`. La page est publique, les données du jeu restent sur la boîte et dans l’onglet.

## Utilisation

1. Réveiller la boîte et relâcher les boutons. Maintenir les **deux boutons extérieurs** ensemble pendant trois secondes. Laisser libre le bouton central PWR. Un point bleu et quatre chiffres apparaissent en haut de l’écran.
2. Dans les 30 secondes, toucher **Connecter ma boîte** et choisir **Touigs**. Entrer le code de l’écran et valider. Le code est renouvelé à chaque ouverture et la boîte se déconnecte après trois échecs. Ce contrôle local ne chiffre pas la liaison Bluetooth. Ne pas l’utiliser tel quel pour de futurs accès aux sauvegardes ou aux mises à jour.
3. La page transmet l’heure UTC, le décalage local et le prochain changement d’heure calculé par le navigateur. Elle vérifie la réponse avant d’afficher le tableau de bord. Reconnecter après un voyage, une batterie totalement vide ou un changement d’heure pour préparer le suivant. L’heure corrigée ne donne pas de journées de soin. Le réglage manuel du soleil reste disponible hors connexion.
4. Le tableau de bord montre le stade actuel, un conseil et les deux conditions de croissance. Une jauge indique l’âge et un cœur représente une journée de soin. La pile à quatre segments indique une estimation basée sur la tension, avec des seuils provisoires à 3,70 V, 3,85 V et 4,00 V. En charge, la mesure peut être surestimée.
5. Le tableau de bord relit la boîte toutes les trois secondes et la garde éveillée. Choisir **Déconnecter la boîte** pour économiser la batterie. Le point bleu disparaît à la déconnexion ou après une minute sans échange.

## Développement

Le site statique se trouve dans `companion/public`. Tester le protocole avec `node companion/test.mjs`, les paquets et les boutons avec `make check-board`, la progression avec `make check-panda`. Pour déployer, lancer `wrangler deploy` depuis `companion`. Seul le répertoire public est servi.

Pour les prochains essais, rendre plus évidente la sortie du plaid et des bulles. Aujourd’hui PLUS quitte l’activité et ouvre le sac, puis un deuxième appui le ferme. Après le coucher, deux caresses rapprochées réveillent Mousse.

## Pistes pour la suite

Prévoir un cache hors connexion pour les déplacements. La première version a besoin du réseau pour charger la page.

### Réglages

- **MINUS court** sur la boîte passe de doux à normal à lumineux. Mémoriser le choix et reprendre au même niveau après la veille. **MINUS long** conserve le réglage actuel du son. Attendre le relâchement avant d’interpréter un appui court.
- **Son** également réglable depuis la page. Envoyer la valeur voulue et relire le résultat pour éviter qu’un nouvel envoi inverse la commande.
- **Batterie** en lecture seule. Afficher l’alerte et la tension mesurée tant que la décharge réelle n’a pas été étalonnée.
- **Heure** en UTC, avec le nom du fuseau, le décalage courant et les prochaines transitions calculées côté navigateur. Renouveler à chaque connexion. Séparer le temps écoulé de l’heure affichée. Un changement de fuseau ou le retour à l’heure d’hiver ne donne aucun jour de soin supplémentaire. Une synchronisation depuis l’écran du soleil préserve la première rencontre.

### Partie et mises à jour

1. Exporter sur le téléphone ou le Mac une copie datée et versionnée de la partie. Pour restaurer, contrôler la compatibilité et le contenu avant toute écriture. Afficher la progression qui va être remplacée puis demander confirmation sur la boîte. Même confirmation pour **Recommencer**, avec possibilité de sauvegarder avant. Prévoir le traitement des anciennes clés de sauvegarde pour que le précédent personnage ne ressurgisse pas.
2. Publier chaque version stable signée pour la bonne carte sur [GitHub Releases](https://docs.github.com/en/rest/releases/releases#get-the-latest-release). Comparer automatiquement à la version installée à la connexion. Distribuer le manifeste et le binaire depuis la même origine que la page via Cloudflare, sans secret GitHub côté navigateur.
3. Sur **Mettre à jour**, vérifier le modèle, la compatibilité des sauvegardes et la batterie, puis sauvegarder et transférer en Bluetooth avec la page au premier plan. Afficher la progression. La carte écrit dans l’emplacement inactif et vérifie la signature avant de démarrer la nouvelle version. Si le transfert s’interrompt, garder la version actuelle.
4. Valider le nouveau démarrage après contrôle de la sauvegarde et du jeu. Prévoir un retour à la version précédente si le premier démarrage échoue. Garder la sauvegarde d’origine lisible jusque-là. Après reconnexion, relire la version et la progression avant d’annoncer la réussite.

### Prochains essais sur la vraie boîte

- Chrome Android puis Mac, jumelage, synchronisation depuis l’écran du soleil, changement de fuseau et réveil après veille. Essayer aussi en mode avion avec le Bluetooth réactivé et la page déjà mise en cache.
- Tester les appuis simples, doubles et interrompus, le son et les trois niveaux de lumière. Mesurer la consommation au repos après déconnexion.
- Exporter puis restaurer sur une partie d’essai. Refuser un fichier tronqué et une version inconnue sans toucher à la partie existante.
- Vérifier le refus d’une mauvaise signature et d’un autre modèle. Couper un transfert à mi-parcours, redémarrer, puis tester une mise à jour complète et un échec au premier démarrage.

Voir les [conditions de connexion dans Chrome](https://developer.chrome.com/docs/capabilities/bluetooth#security-requirements), la [gestion des deux partitions sur ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html) et la [vérification des signatures](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html#signed-app-verification-without-hardware-secure-boot).
