# Touigs

Touigs est un petit compagnon de poche à fabriquer avec une **Waveshare ESP32-S3 Touch LCD 1.54**. Son premier habitant, Mousse, est un cactus qui boit à la paille et s’endort quand on le berce. On peut le retrouver après plusieurs jours d’absence sans perdre ses progrès.

<table>
<tr>
<td width="34%"><img src="docs/images/touigs-sur-la-carte.jpg" alt="Mousse sous la lune sur l’écran du prototype dans son boîtier blanc"></td>
<td width="66%"><img src="docs/images/matin.png" alt="Mousse avec un ballon, en tenue de fête et endormi sous son plaid"><br><img src="docs/images/jouer.png" alt="Les bulles, la bille et le jeu des statues dans le simulateur"></td>
</tr>
</table>

*Le prototype sur le bureau et six captures du simulateur. La carte et le Mac exécutent le même jeu.*

## Une visite à Mousse

Une goutte dans sa bulle de pensée ? Ouvrez le sac avec **PLUS**, faites défiler les objets verticalement et touchez le verre. Le sac se referme. Penchez la boîte pour que Mousse boive. Vous pouvez aussi lui faire une caresse ou souffler pour lancer des bulles.

Un appui sur **PLUS** suffit pour quitter les bulles ou enlever le plaid quand Mousse est réveillé. S’il dort, passez deux fois le doigt sur son visage pour le réveiller. Un appui court sur **PWR** met la boîte en veille.

![Les cinq stades de Mousse, de la pousse au fruit](docs/images/grandir-v8.png)

Mousse grandit au fil des semaines et des journées où l’on prend soin de lui. Les cinq stades débloquent six mini-jeux et de nouveaux accessoires. [Découvrir les gestes et le sac](docs/mode-emploi.md) · [Feuilleter le guide PDF](docs/guide-touigs.pdf) · [Voir le projet sur The Attic](https://attic.olup.me/projects/touigs)

## Connecter ou mettre à jour la boîte

1. Ouvrez le [compagnon Web](https://touigs-compagnon.olup.workers.dev) dans Chrome sur Android ou Mac. Maintenez les deux boutons extérieurs de la boîte pendant trois secondes.
2. Choisissez **Connecter ma boîte**, puis **Touigs** et saisissez les quatre chiffres. La page synchronise l’heure et affiche la batterie, la croissance et les journées de soin.
3. Si une [nouvelle version](https://github.com/olup/touigs/releases/latest) est proposée, touchez **Mettre à jour**. Gardez la boîte alimentée et la page ouverte jusqu’au redémarrage.

La boîte conserve la partie et l’heure après une mise à jour Bluetooth. Une fois synchronisée à l’heure de Paris, elle gère les prochains passages à l’heure d’été et d’hiver, y compris en veille. Après une coupure complète, reconnectez-la ou replacez le soleil à l’écran.

[Première installation USB](#installer-le-jeu-sur-la-waveshare) · [Compagnon Bluetooth](docs/compagnon-web.md) · [Fonctionnement des mises à jour signées](docs/mises-a-jour.md)

## Jouer sur Mac

Il faut un compilateur C++17, SDL2, pkg-config et uv. Sur Mac, installez les
dépendances avec `brew install sdl2 pkgconf uv`. Le premier lancement télécharge
Jet et le modèle du panda utilisés par le simulateur.

- `make cactus` lance la partie normale avec sauvegarde.
- `make playground` ouvre un essai à part, sans lecture ni écriture de votre sauvegarde.
  **1** rejoue la première rencontre sous les étoiles. **2 à 5** choisissent un âge. **J** avance de quatre heures, **D** d’un jour et **W** d’une semaine.
  **B** prépare le bateau sous la pluie. Touchez-le en bas à gauche.
- **V** simule les visites quotidiennes jusqu’au seuil suivant. Attendez la fin du salut,
  puis caressez Mousse pour le voir grandir. Répétez jusqu’au fruit et utilisez **D**
  suivi d’une caresse deux fois pour le faire mûrir. Le titre de la fenêtre
  indique l’âge et les journées de soin.

Le [mode d'emploi](docs/mode-emploi.md) explique comment jouer, sur la boîte
et sur Mac. Les [règles du jeu](docs/gameplay.md) décrivent les gestes, les objets et
les six mini-jeux. Les bulles sont disponibles dès la naissance. La branche
ajoute la bille et les statues, la fleur la mélodie, le bouquet les pots et le
fruit le panier. En mode essai, tapez **3**, **4** ou **5**, puis **M** pour
retrouver directement le nouveau jeu dans le sac.

| Commande | Geste |
|---|---|
| Souris | Glissez verticalement sur Mousse pour le caresser. Cliquez quatre fois de suite pour le chatouiller. |
| **Flèches** | Penchez la boîte. Alternez **←** et **→** à peu près toutes les demi-secondes pour le bercer. |
| **S** | Secouez la boîte. Maintenez la touche pour lui donner le tournis. |
| **F** | Soufflez. Touchez la bougie ou l’écran du jeu des bulles si vous jouez sans souffle. |
| **C** | Maintenez la touche 30 secondes pour coucher Mousse, écran contre la table. |
| **M** | Quittez les bulles ou le plaid en un appui. Sinon, ouvrez ou refermez le sac. |
| **K** | Coupez ou rétablissez le son. |
| **Espace** | Dites au revoir. Appuyez sur **Espace** ou **M** pour réveiller le simulateur. |

Dans le sac, glissez vers le haut ou le bas pour changer d’objet.
Relâchez, puis touchez le centre pour l’utiliser. Penchez la boîte pour faire rouler la
baie ou l’aider à boire à la paille. Bercez Mousse avec sa couverture pour le coucher.
Une part de gâteau revient chaque matin à 6 h. Le pansement est disponible
dès le début. Le bonnet arrive à trois jours de soin, les lunettes à cinq.
La branche donne le chapeau, la fleur l’écharpe et le bouquet la lampe.
Touchez à nouveau un accessoire dans le sac pour
l’enlever. La tenue reste en mémoire entre deux visites.
Terminez un mini-jeu pour gagner un ballon. Une fois offert, il flotte au bout
d'un ruban pendant 36 h. Touchez-le pour le faire rebondir.

Le simulateur prend l’heure locale du Mac pour la lumière et la météo.
Quand l’heure est inconnue, penchez la boîte pour placer le soleil puis
gardez-la immobile deux secondes, ou touchez le symbole voulu. Mousse conserve l’âge, les jours
partagés et les traces dans `cactus.progress` dans le dossier de données
Mousse. Les anciennes sauvegardes de `cactus-v1` à `cactus-v8` passent au
format `cactus-v9` à l’enregistrement. La copie précédente reste dans `cactus.progress.before-v9.N`. Le simulateur verrouille la partie
et met les fichiers illisibles de côté sous `cactus.progress.bak.N`.

[Carnet de conception illustré](docs/experience-touigs.pdf) · [Proposition de progression sur six mois](docs/experience-touigs.md)

### Aperçus et vérifications du cactus

Appuyez sur **G** dans le simulateur pour afficher la première branche.
Les appuis suivants montrent la première fleur, le bouquet, le fruit puis la pousse.
Le cycle reprend à la première branche. **N** change la lumière, **P** montre
la pluie, **H** la neige, **U** le ciel d’été et **T** la bulle de faim ou de soif pendant sept secondes.
La touche **L** affiche ou masque le point rouge de batterie faible dans le jeu et les aperçus.
Appuyez sur **R** pour revenir à la partie. Les aperçus laissent la progression intacte.

Compilez le simulateur avec `make build/mousse-panda`.

- `make check-panda` joue les traces synthétiques du cactus, vérifie les
  sauvegardes, mesure la mémoire de `World` et vérifie le rendu du panda.
- `./build/mousse-panda --seasons` simule 180 jours à quatre fréquences de visite
  et vérifie les dates des transformations et du premier cadeau.
- `./build/mousse-panda --life` imprime le calendrier des moments sur 28
  jours, un retour après 30 jours et deux rythmes occasionnels sur 91 jours.
- `make check-board` teste les entrées, la synthèse audio et les reprises de
  sauvegarde sur l’ordinateur.

- `./build/mousse-panda --scenes-frames > build/scenes.rgb565 2> build/scenes.txt`
  exporte une image RGB565 little-endian de 80 × 80 pixels par scène.
  Le fichier texte donne les noms dans le même ordre.

## Installer le jeu sur la Waveshare

La cible est la Waveshare ESP32-S3-Touch-LCD-1.54. Commencez par le
[guide de mise en service](docs/carte.md) pour vérifier les capteurs,
le son et la veille sur votre exemplaire.

| Commande | Effet |
|---|---|
| `make cactus-stub` | Compiler la mire de test |
| `make cactus-diag` | Compiler le jeu avec mesures de performance |
| `make cactus-firmware` | Compiler le jeu |
| `make cactus-flash` | Remplacer le firmware de la carte par le jeu |

Le simulateur et le firmware partagent les règles de `src/touig.cpp` et de `src/touig_play.cpp` et le
rendu Jet de `sim/jet/cactus.cpp`. La carte agrandit chaque pixel de l’image
80 × 80 en un carré de 3 × 3. Le cactus, ses fleurs, le chapeau, le plaid et
les objets du sac sont en 3D. Les yeux, les joues et la bouche suivent des
points de la tête projetés à l’écran. Le jeu dessine leurs expressions en
pixel art, comme les bulles de pensée et les effets. La cadence et l’autonomie
restent à mesurer sur la carte.

Les commandes `make launch`, `make firmware` et `make flash` concernent le
[prototype de la grenouille](docs/prototype-grenouille.md).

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
