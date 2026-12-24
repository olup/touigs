# Mettre en service la Waveshare ESP32-S3-Touch-LCD-1.54

[English version](hardware.md)

Nous avons peint à la main les trois boutons du haut de notre prototype. Face à l’écran, le bouton 🔴 **rouge** (MINUS / BOOT) est à gauche, le 🔵 **bleu** (PWR) au milieu et le 🟢 **vert** (PLUS) à droite. Les positions sont les mêmes sur une boîte sans peinture.

Prépare un câble USB de données. Pour les essais d'alimentation, utilise une
batterie compatible et vérifie la polarité du connecteur dans la notice
Waveshare. Commence sur USB, batterie débranchée.

## Vérifier la carte avec la mire

1. Lance `make check-board` sur le Mac. Les tests de souffle, de mouvement, du
   tactile, des boutons, de sauvegarde et de synthèse doivent passer.
2. Lance `make cactus-stub`. Charge la mire sur la carte avec cette commande.

   ```sh
   uvx --with pip --from platformio==6.1.19 pio run -e cactus-stub -t upload
   ```

   Si aucun port ne répond, branche la carte en maintenant le bouton rouge (BOOT / MINUS), puis
   relâche le bouton et relance le chargement. Ferme le moniteur avant chaque
   chargement.
3. Ouvre `make cactus-monitor` à 115200 bauds et redémarre la carte. La mire
   affiche quatre bandes rouge, verte, bleue et blanche et une ligne
   horizontale mobile. Un écran noir appelle une vérification du rétroéclairage
   sur GPIO46 et du câblage SPI. Si l'image est corrompue, vérifie le mode SPI,
   l'ordre des couleurs et le signal à 32 MHz avant d'envisager une autre
   fréquence.
4. Appuie aux quatre coins et fais glisser le doigt. Le point noir doit suivre
   le doigt et disparaître au relâchement. `doigt=-1,-1` indique l'absence de
   contact. Si la mire réagit à l'envers, note les coordonnées de chaque coin.
   Dans les lignes `TP`, vérifie que `contacts` augmente à chaque appui et
   que `points` augmente pendant le glissement. Ces compteurs cumulatifs
   permettent de voir les gestes brefs entre les relevés de `doigt`.
   Si la mire ne réagit pas, observe TP_INT sur GPIO48 pendant les touches et
   vérifie ensuite les transactions I²C vers `0x15`. Le CST816 peut dormir au
   démarrage. En cas de perte du paquet de relâchement, le contact expire
   120 ms après le dernier paquet valide.
5. Vérifie que le QMI8658 à `0x6b`, l'ES8311 à `0x18` et l'ES7210 à
   `0x40` répondent. Si plusieurs puces manquent, contrôle SDA sur GPIO42
   et SCL sur GPIO41. Si seul le QMI8658 manque, attends le message de
   réinitialisation puis regarde si le tilt reprend. Si une panne se répète,
   relève les messages et contrôle les lignes I²C.
6. Pose la carte à plat, écran vers le haut, pendant une seconde. Penche le
   bord droit puis le bord du bas. Les deux valeurs de `tilt` doivent monter
   sur leurs axes respectifs. Berce la carte, puis secoue-la séparément.
   `motion` doit rester sous 50 pendant le bercement et dépasser 60 pendant
   une secousse soutenue. Retourne la carte pour vérifier `bas=1`, puis
   relève-la pour revenir à `bas=0`.
7. Donne un appui court sur le bouton vert (PLUS). La mire reste visible et joue un coucou
   doux. Le rapport suivant compte le bouton sous `PLUS`. Maintiens le bouton rouge (MINUS)
   deux secondes et vérifie que `MINUS` augmente d'une unité sans répétition.
   Un appui court sur le bouton bleu (PWR) met la mire en veille. Le stub ne lit et n'écrit
   aucune sauvegarde du jeu.

## Vérifier l'audio et la cadence

1. Vérifie que le démarrage affiche `Audio ES8311=OK ES7210=OK` et que les
   rapports indiquent `micro=1 HP=1`. Rejoue le coucou. Écoute près de la carte
   pour repérer un claquement à l'allumage ou à la coupure de l'ampli. Si le
   haut-parleur reste muet, contrôle le niveau haut sur GPIO7 pendant le
   coucou, puis les données vers l'ES8311 sur GPIO12.
2. Si un codec répond mais reste muet, contrôle les horloges au scope. Attends
   4,096 MHz sur GPIO8 pour MCLK, 512 kHz sur GPIO9 pour BCLK et 16 kHz sur
   GPIO10 pour LRCK. Vérifie le Philips I²S à deux canaux de 16 bits et les
   données du micro sur GPIO11.
3. Laisse la carte au calme au démarrage pour que le micro apprenne le bruit de
   fond. Souffle ensuite à quelques centimètres des micros pendant environ une
   seconde. Dans `souffle=instantané/pic`, le pic doit dépasser 55. Répète
   séparément en parlant, en claquant des doigts puis en frottant brièvement le
   boîtier. Ces essais ne doivent pas déclencher le geste en jeu. Le niveau
   reste à zéro pendant le son et au moins 150 ms après. Si le niveau ne
   décolle jamais, lis `micro_rms`. Cette mesure PCM doit varier quand tu
   parles ou souffles hors lecture audio. Si elle reste nulle, vérifie les
   signaux I²S, le gain de 30 dB et la polarisation de 2,87 V de l'ES7210
   avant de retoucher les seuils.
4. Lis les rapports toutes les cinq secondes. `capteurs_ms_max` doit rester
   proche de 20 ms pendant les animations, et `lectures_perdues` à zéro.
   `update_retard_ms_max` mesure l'attente de l'échantillon avant son
   traitement. `rendu_us` inclut la copie de l'image. `SPI_us` mesure l'envoi
   et inclut les interruptions par la tâche des capteurs. Si les délais
   augmentent, relève ces valeurs pendant une animation puis pendant une
   sauvegarde pour isoler le retard.

## Essayer le jeu, la sauvegarde et l'alimentation

1. Lance `make cactus-diag`, puis charge la version de jeu instrumentée.

   ```sh
   uvx --with pip --from platformio==6.1.19 pio run -e cactus-diag -t upload
   ```

   Regarde le débit quand une scène s'anime. Vise au moins 10 images par
   seconde et moins de 150 ms entre un geste simple et la réaction visible.
   Pour mesurer ce dernier délai, filme en même temps le geste et l'écran.
   Le premier rapport doit situer la copie écran en RAM interne. L'image Jet
   et sa profondeur occupent 12 800 octets chacune dans le même objet, que
   le constructeur essaie de placer en RAM interne. Si leur rapport indique
   `PSRAM`, relève le tas interne disponible et les temps avant de modifier
   la répartition des allocations.
2. Au premier démarrage, choisis l'heure en inclinant la carte puis en la
   laissant immobile deux secondes. Vérifie `heure_connue=1`. Essaie une
   caresse, le bercement, la secousse, la mise au lit après 30 s écran en bas et un
   jeu au souffle. Vérifie qu'un bruit bref ne déclenche pas ce dernier.
3. Modifie un état observable, par exemple le réglage muet. Appuie brièvement
   sur le bouton bleu (PWR) et laisse l'écran s'éteindre. Réveille la carte avec le bouton vert (PLUS). Le
   moniteur doit indiquer EXT1 avec le masque `0x10`. Recommence avec le bouton bleu (PWR)
   et attends le masque `0x20`. L'heure et l'état sauvegardé doivent survivre
   aux deux réveils. Avec le firmware de diffusion, vérifie sur le port USB
   que `heure_connue=1` et que `utc` a avancé de la durée de la veille. Ignore
   cette valeur tant que l'heure est inconnue. Après un réglage manuel, elle
   correspond à l'heure locale approximative choisie avec le soleil.
   Les pics sur cinq secondes `micro_pic` et `souffle_pic` indiquent le niveau
   du micro et le souffle détecté. Aucun son n'est transmis par USB.
   Si la série disparaît en veille, rouvre le port USB au
   réveil. Vérifie aussi la veille automatique après environ une minute
   d'inactivité.
4. Branche la batterie compatible et débranche l'USB. Répète veille et
   réveil plusieurs fois. Si la carte s'éteint au réveil, observe GPIO2 et
   l'alimentation au scope. GPIO2 doit rester haut pendant la veille et au
   réveil. En cas de réveils sans appui, observe GPIO4 et GPIO5. Ils doivent
   rester hauts au repos, avec les pull-up RTC actifs.
5. Sur batterie seule, maintiens le bouton bleu (PWR) deux secondes et relâche. La sauvegarde
   et l'extinction doivent précéder la perte d'alimentation. Rallume avec
   le bouton bleu (PWR). Le jeu doit retrouver sa sauvegarde et redemander l'heure. Si le
   firmware indique une erreur de lecture NVS, conserve la partition avant
   toute intervention. Une session qui rencontre cette erreur bloque les
   écritures. Le jeu écrit et relit la nouvelle partie dans la clé NVS
   `world9`. En son absence, il cherche d’abord `world8`, puis `world`. Il conserve
   ces clés pour un retour à l’ancien firmware. Si la sauvegarde est illisible, il
   tente une copie de secours et désactive les écritures pour la session.
6. Avec la batterie branchée, relève `BAT_ADC`, `GPIO1_mV`, `BAT_mV` et
   `faible` en série. Le [schéma Waveshare](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.54/ESP32-S3-LCD-1.54-Schematic.pdf)
   indique 200 kΩ pour R27 et 100 kΩ pour R32. On multiplie donc la tension
   de GPIO1 par trois pour estimer celle de la batterie. À raison d’une
   mesure par seconde, trois mesures consécutives à 3,55 V ou moins font
   apparaître un point rouge. Trois mesures à 3,70 V ou plus l’effacent.
   Ces seuils sont provisoires. Pour les étalonner, comparer au multimètre
   et mesurer le temps de jeu restant sur batterie seule après l’alerte.
7. Mesure le courant en batterie seule après stabilisation en veille.
   Vérifie que l'écran et l'ampli restent coupés. Note le courant, la tension
   batterie et les conditions du test.

Une fois ces contrôles passés, compile la version de jeu avec
`make cactus-firmware`. Charge-la avec `make cactus-flash`.

[Notice Waveshare](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54)
