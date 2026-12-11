# Mousse

Une petite grenouille à qui rendre visite de temps en temps. Les soins font
grandir Mousse du stade bébé au stade jeune, puis adulte. Chaque stade change
sa taille et ses marques. Les animations tournent à 10 images par seconde,
avec un affichage fixe entre les animations.

## Jouer sur Mac

Il faut un compilateur C++17, SDL2 et SDL2_ttf
(`brew install sdl2 sdl2_ttf pkgconf` si nécessaire).

```sh
make launch
```

La commande ouvre `build/Mousse.app`. Le simulateur peut aussi être lancé depuis
le terminal avec `make sim`.

| Dans la fenêtre | Sur la Waveshare | Effet |
|---|---|---|
| Clic sur Mousse | Pareil au doigt | Jouer, caresser ou réveiller Mousse |
| Clic sur la goutte | Goutte au doigt | Faire boire Mousse |
| Clic sur la baie, puis flèche maintenue à la souris ou au clavier | Baie au doigt, puis incliner la carte | Faire rouler la baie vers Mousse |
| −90° ou +90° (Q ou E) | Tourner la carte à la main | Tourner l’écran et changer le sens de la gravité |
| À plat | Poser la carte à plat | Remettre l’écran droit |
| Retourner ou Face en haut (R) | Poser l’écran contre la table ou le retourner | Coucher Mousse après 30 s face en bas |
| Souffler (F) | | Déclencher une petite rafale dans la mare |
| Secouer (S) | | Faire bondir Mousse et créer des ronds dans l’eau |
| Faire dodo ou Réveiller (Espace) | PLUS | Coucher ou réveiller Mousse |
| Allumer ou Éteindre (P) | PWR | Éteindre ou rallumer |
| Passer au jour ou à la nuit (N) | | Voir l’autre ambiance en gardant les besoins |
| Échap | | Sauvegarder et quitter |

Un jour et une nuit durent chacun 1 min 30 de jeu allumé. Le simulateur
affiche quatre jauges de trois crans. Une baie apaise la faim, la goutte
apaise la soif, une caresse ou un jeu apaise l’envie de jouer et dormir
réduit la fatigue. Une jauge pleine propose une interaction. Mousse
peut toujours jouer, même avec les jauges pleines.

L’écran s’éteint au bout d’une minute sans interaction. À l’extinction ou
quand on quitte, la mare, les jauges, la croissance et la baie en cours sont
sauvegardées. L’heure de la mare s’arrête jusqu’au prochain réveil.
Les commandes du simulateur restent visibles. Souffler et Secouer simulent
des gestes sur Mac.

Face en bas, Mousse se couche après 30 secondes. Après 30 secondes de plus
dans cette position, le jouet sauvegarde la partie puis s’éteint sur
batterie ou entre en veille profonde s’il est branché en USB. Remettre
l’écran face en haut annule ce décompte. Si Mousse dort déjà, toucher Mousse
ou appuyer sur PLUS le réveille. Après extinction, utiliser PWR.

Sur Mac, la partie est enregistrée dans
`~/Library/Application Support/Mousse/Mousse/pond.bin`.

## À concevoir

Les [règles de soin et d’évolution du cactus](docs/design-cactus.md) décrivent
la prochaine version à tester, avec les indices à l’écran et les informations
que l’application pourrait afficher.

- Caler le jour et la nuit sur le lever et le coucher du soleil à Rennes toute
  l’année. Précalculer les horaires et choisir comment fournir la date et l’heure
  à la carte au réveil.
- Explorer une créature plus abstraite pour le personnage final. Chercher
  une silhouette reconnaissable à petite taille, un visage simple et un
  mouvement qui lui est propre. La grenouille et la mare servent de cadre
  au prototype. Comparer le pixel art à une figurine avec quelques angles
  prérendus ou un petit modèle 3D calculé sur la carte. Vérifier la lisibilité
  à taille réelle, la cadence et la consommation pendant une courte
  animation inclinable.
- Imaginer de petites scènes spontanées. Certains soirs, Mousse peut
  planter une tente sous les roseaux et regarder les lucioles. Montrer
  la scène au fil d’une visite du soir, avec assez de souplesse pour la
  retrouver un autre soir.
- Offrir des accessoires depuis le sac, comme des lunettes de soleil, un
  chapeau de fête ou un bandana. Le cactus essaie le cadeau devant l’enfant.
  L’enfant peut lui remettre un accessoire déjà offert, et le cactus peut
  aussi le ressortir de lui-même à l’occasion.
- Laisser l’enfant choisir le décor du cactus et revenir à ses lieux préférés.
  Imaginer un rebord de fenêtre, une petite serre ou un coin de camping.
  Chaque lieu pourrait avoir une petite scène à lui, comme des lucioles qui
  apparaissent le soir au camping.
- Tester une scène « jouer au docteur » autour d’un petit bobo occasionnel.
  Par exemple, Mousse a le hoquet. L’enfant l’ausculte, puis l’aide à boire ou
  à se reposer. La scène peut aussi se résoudre toute seule. Sa progression
  se met en pause quand le jouet s’éteint.
- Afficher la quantité restante de l’objet choisi dans le sac et sauvegarder
  le stock entre les visites. Vérifier sur la carte le bouton PLUS, le
  glissement vertical et la sélection tactile.
- Commencer avec des gâteaux, des encas, de l’eau et des médicaments.
  Donner aux objets des effets différents. Une série de gâteaux peut faire
  gonfler Mousse façon ballon pour un moment. L’excès d’eau ne le rend pas
  malade. Un médicament peut soigner un bobo, tandis qu’un excès peut
  entraîner un malaise passager. Ces effets sont réversibles et suivent la
  pause du jeu.
- Tester des stocks limités qui se renouvellent avec le temps de jeu, les
  trouvailles dans la mare ou les mini-jeux. Garder la baie et l’eau
  ordinaires accessibles dans la mare quand le sac est vide.
- Imaginer une invitation occasionnelle à jouer. Le cactus fait rouler un
  objet vers l’enfant, qui peut le toucher pour lancer une courte partie.
  Au bout de quelques secondes, le cactus range l’objet et reprend son
  activité. Une invitation manquée n’a aucun effet sur ses besoins.
- Comparer des mini-jeux à un geste. Au camping, toucher les lucioles pour
  les faire clignoter ensemble. Dans la serre, incliner le jouet pour guider
  une bille entre les pots. Pour un jeu de vol, toucher l’écran pour donner
  un coup d’aile à une libellule et ramasser une goutte de rosée avant qu’elle
  se pose. Une courte partie pourrait parfois rapporter un objet pour le sac.
- Prévoir un mode maintenance Bluetooth LE, activé par un geste volontaire
  distinct des gestes de jeu. Une combinaison de boutons reste à choisir.
  Tester une fenêtre de connexion de 30 secondes, prolongée pendant une
  session avec le Mac. Synchroniser l’horloge lors de la première connexion
  et lors des suivantes. Étudier l’envoi du firmware par la même liaison et
  laisser finir une mise à jour avant le retour en veille.
- Au premier démarrage ou après une coupure complète, retrouver la date et
  l’heure. Le Mac peut les transmettre en Bluetooth. Autre piste, configurer
  une fois le Wi-Fi depuis le mode Bluetooth puis garder les paramètres en
  mémoire. Sur un réseau connu, le jouet pourrait remettre son horloge à
  l’heure et recevoir ses mises à jour en Wi-Fi. Décider si la mise à l’heure
  valide seulement le cycle solaire de Rennes ou conditionne le premier accès
  au jeu après une coupure complète.

## Compiler et charger sur la carte

Cible prévue : **Waveshare ESP32-S3-Touch-LCD-1.54** (SKU 33869 ou 33868).
La compilation utilise PlatformIO via `uvx` (`brew install uv` si nécessaire).

```sh
make firmware
make flash
```

La commande de chargement remplace le firmware présent sur la carte. Brancher
la carte avec un câble USB de données. Si le port ne répond pas, maintenir
BOOT pendant le branchement ou le redémarrage, puis relâcher BOOT et relancer
`make flash`. Le firmware compilé est
`.pio/build/waveshare-lcd-154/firmware.bin`.

Le firmware a été compilé. Sur la carte physique, vérifier le repère du
tactile, le sens des deux axes en inclinant la baie, la détection face en bas
et le réveil après mise en veille, sur batterie et sur USB.

## Simulateur et firmware

`src/game.cpp` contient les règles, les animations, le format de sauvegarde
et le dessin. Il reçoit des événements et l'heure écoulée. Les deux exécutables
mettent à l'échelle la même image RGB565 de 80 × 80 pixels. L'adaptateur Mac
utilise SDL2. L'adaptateur Waveshare pilote le ST7789, le CST816 et le QMI8658
sur SPI et I²C. Sur la carte, l'état est sauvegardé en NVS et le rétroéclairage
est éteint avant la coupure de l'alimentation sur batterie.

`make check` vérifie les gestes, la croissance, les jauges, le cycle,
la veille et la reprise avec le pilote vidéo de test de SDL. Les sauvegardes
de la version précédente conservent leurs fleurs et l’état de la couverture.

- [Documentation de la Waveshare ESP32-S3-Touch-LCD-1.54](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54)
- [Composants simulés par Wokwi](https://docs.wokwi.com/getting-started/supported-hardware)
- [Périphériques pris en charge par QEMU Espressif](https://github.com/espressif/esp-toolchain-docs/blob/main/qemu/README.md#supported-features)

## Jouer avec le cactus sur Mac

Lancez `make cactus`.

- **Caresse.** Glissez de haut en bas ou de bas en haut pour faire monter des
  cœurs. Enchaînez les caresses rapidement pour déclencher une explosion.
- **Jeu.** Appuyez sur **S** pour simuler une secousse. Le cactus rigole,
  se dandine et les étoiles montent. Plusieurs secousses rapprochées les font
  éclater en pluie d’étincelles.
- **Souffle.** Appuyez sur **F**. Un courant d’air passe et le cactus ferme
  les yeux, penche sur le côté, puis se redresse.

Les caresses et les secousses remplissent chacune une jauge invisible qui
se vide rapidement. Des gestes espacés font donc monter les cœurs ou les
étoiles sans déclencher d’explosion.

Ces réactions durent quelques instants. Un cactus somnolent peut encore jouer
et reprendre à piquer du nez ensuite.

Appuyez sur **M** pour ouvrir le sac sur un écran séparé. Il affiche le
nom et le modèle 3D animé de l’objet choisi. Glissez vers le haut ou le bas pour faire défiler les
objets, puis touchez l’objet affiché pour l’offrir. Le sac se ferme et le
cactus réagit. Appuyez sur **M** pour refermer le sac sans rien offrir.

- La **baie** et l’**eau** sont toujours disponibles. La baie est l’encas de base.
- Le **gâteau**, le **soda** et les **bulles** se reconstituent 24 h après usage.
  Le chiffre dans le sac indique le stock. Les bulles éclatent autour du cactus.
- Le **pansement** soigne un bobo et la **couverture** permet de coucher le cactus.
- Le **chapeau de fête** apparaît à la première branche. Touchez-le pour le
  mettre ou le retirer. **G** permet de l’essayer pendant un aperçu de croissance.

| Touche | Effet dans le simulateur |
|---|---|
| **M** | Simuler le bouton physique **PLUS**, qui ouvre ou ferme le sac |
| **S** | Simuler une secousse |
| **F** | Simuler un souffle |
| **Espace** | Coucher le cactus |
| **G** | Prévisualiser le stade de croissance suivant |
| **N** | Passer du jour à la nuit ou l’inverse |
| **P** | Déclencher ou arrêter la pluie |
| **H** | Déclencher ou arrêter l’aperçu de la neige |
| **U** | Prévisualiser le soleil, les nuages et une brise d’été |
| **T** | Tester les états faim, soif, fatigue et bobo, puis revenir à l’état réel |
| **B** | Déclencher un bobo de test. Offrez le pansement depuis le sac. |
| **R** | Revenir au stade, au besoin et à la météo automatiques |

Le cactus commence à avoir soif après 18 h, faim après 24 h et devient
somnolent après 30 h d’éveil. Il affiche un seul besoin à la fois et attend
6 h après le soin correspondant avant d’en montrer un autre.

- **Somnolent (sleepy).** Le cactus est éveillé. Il a les paupières lourdes,
  pique du nez et réagit encore aux cadeaux et aux caresses.
- **Endormi (sleeping).** On le couche avec **Espace**. Il ferme les yeux et
  de petits Z montent à l’écran. Deux caresses amorcent son réveil et relancent
  le compteur de fatigue.

La pousse fait une branche à 14 jours, une fleur à 42 jours et un bouquet à
90 jours. L’âge avance même quand le simulateur est fermé. Le simulateur
conserve la progression dans `cactus.progress` dans le dossier de données
Mousse. **G** et **T** donnent un aperçu des stades et des besoins.

La météo du cactus suit les saisons météorologiques d’après la date locale
du Mac. La neige tombe parfois de décembre à février. Il pleut plus souvent
en automne et moins souvent en été. L’été alterne surtout entre le soleil
et quelques nuages. Une brise passagère peut faire voler trois feuilles et
incliner le cactus. Sur la carte, le module météo pourra recevoir le mois
local une fois l’horloge synchronisée.

## Tester le panda et le SPI dans Wokwi

`make panda-wokwi` compile le rendu Jet pour l’ESP32-S3 et produit
`build/panda-spi-wokwi.bin`. Ouvrir un [projet ESP32-S3](https://wokwi.com/projects/new/esp32-s3),
remplacer son schéma par [sim/wokwi/diagram.json](sim/wokwi/diagram.json), puis
choisir **Upload Firmware and Start Simulation…** depuis le menu **F1** de
l’éditeur. Sélectionner le binaire généré.

Le test reprend le pilote Adafruit ST7789, son initialisation et les broches
SPI de la Waveshare. Le composant ILI9341 de Wokwi affiche le rendu du panda,
avec des couleurs inversées puisque l’inversion reste activée comme sur la
Waveshare.

Le port série donne les durées de rendu et de transfert en microsecondes
simulées par groupes de trente images. Le pourcentage à côté du chronomètre
indique la vitesse de l’émulation par rapport au temps réel. À 5 %, dix
images par seconde simulée donnent une image toutes les deux secondes
dans le navigateur. La cadence sur la Waveshare se mesure sur la carte.
