# Jouer avec Mousse

**La boîte est son pot.** Ce que l'enfant fait à la boîte arrive vraiment au
cactus. Quand on la penche, il boit à la paille. Quand on souffle, la bougie s'éteint.
Quand on la berce, il s'endort.

Ce document fixe les règles de la prochaine version. Il remplace
[design-cactus.md](design-cactus.md) quand les deux se contredisent. Les durées
et les seuils sont des valeurs de départ, à régler sur la carte avec un enfant.

## Cinq principes

1. **Un geste, une réponse.** Mousse réagit en moins de 150 ms, même pour
   refuser.
2. **Un geste laisse une trace.** On retrouve à la visite suivante quelque chose
   de ce qu'on a fait.
3. **Jamais de punition.** Une absence donne une histoire. Rien ne meurt, rien
   ne régresse.
4. **Une visite a une fin.** Elle dure une à trois minutes, puis Mousse bâille.
5. **Tout se comprend sans lire.**

## Les gestes

Chaque capteur porte un verbe, et ce verbe veut toujours dire la même chose.

| Geste | Capteur | Mousse éveillé | Mousse endormi | Sur Mac |
|---|---|---|---|---|
| **Caresser** lentement | Doigt | Il ferme les yeux, cœurs | Deux caresses le réveillent | Glisser |
| **Chatouiller**, tapoter vite | Doigt | Il se tortille de rire | Il se gratte et se rendort | Cliquer vite |
| **Pencher** | Accéléromètre | Il glisse, les yeux suivent, les objets roulent | Le Z penche | Flèches |
| **Secouer** | Accéléromètre | Il danse. Trop longtemps, il a le tournis | Il grogne sans se réveiller | S |
| **Bercer** | Accéléromètre | Il bâille, puis s'endort | Il sourit en dormant | Flèches en alternance |
| **Souffler** | Micro | Il plisse les yeux, ce qui est léger s'envole | La couverture ondule | F |
| **Cacher**, écran contre la table | Accéléromètre | Coucou au retour | Rien | C maintenu |
| **Ouvrir le sac** | PLUS | Le sac | Le sac, couverture seule | M |
| **Couper le son** | MINUS, appui long | Petit bandeau | Pareil | K |
| **Dire au revoir** | PWR | Il ferme les yeux, l'écran s'éteint | Pareil | Espace |

Reconnaissance, à partir d'une mesure au moins toutes les 20 ms :

- **Position de repos.** On tient la boîte debout, à plat ou sur les genoux. La
  première seconde apprend la position neutre, qui dérive ensuite lentement
  (constante de temps de 20 s, gelée pendant un jeu). Pencher se mesure par
  rapport à elle.
- **Caresse.** Un passage vertical d'au moins 5 pixels sur le corps, en plus
  de 200 ms. Le corps compte 7 pixels de marge, la largeur d'un bout de doigt.
- **Chatouille.** Quatre touches en 1,5 s sur le corps.
- **Secousse.** `motion` au-dessus de 60 pendant 300 ms. Tournis après 2,5 s.
- **Bercement.** Inclinaison latérale qui alterne entre 15 et 60 d'amplitude,
  avec une période de 0,8 à 2,5 s et `motion` sous 50. Quatre demi-balancements
  le font bâiller, dix l'endorment.
- **Souffle.** `breath` au-dessus de 55 pendant 200 ms.
- **Coucou.** Écran vers le bas entre 0,8 et 30 s, puis retourné. Au-delà de
  30 s, il s'endort.

Le micro ne sert qu'à mesurer un niveau. Aucun son n'est enregistré ni envoyé.
Chaque jeu au souffle se termine aussi en touchant l'écran, pour un micro
bruyant ou absent.

## Le rythme d'une visite

1. **Retrouvailles (2 à 4 s).** Moins de 3 h après la dernière visite, un
   regard. Jusqu'à un jour, un sourire et un petit saut. Au-delà, il bondit et
   les cœurs montent.
2. **Le moment.** Le jeu choisit une seule chose : un besoin, une invitation,
   une surprise, une histoire ou un instant calme.
3. **Le temps libre.** Sac, gestes et jeux restent ouverts.
4. **La fatigue douce.** Mousse a trois points d'énergie par visite. Un jeu en
   coûte un. À zéro il bâille et les réactions ralentissent. Il joue encore,
   mais ne propose plus rien.
5. **L'au revoir.** Le jour, il fait un signe. Le soir, un croissant
   apparaît : couverture, bercement, et il s'endort.

L'énergie revient après 3 h.

### Choisir le moment

Un nouveau moment arrive au réveil, si le précédent date d'au moins 3 h. Entre
les deux, la visite est libre. Le premier cas vrai l'emporte :

1. **Une histoire** quand le nombre de jours partagés atteint sept fois le
   prochain numéro sur l'étagère. Une absence de plus de trois jours peut
   aussi en déclencher une. Après le premier souvenir, ce retour laisse
   passer un autre moment si le précédent était une histoire ou un besoin.
2. Un besoin est dû et le moment précédent n'en était pas un : **le besoin**.
3. Une surprise une fois sur six.
4. La cachette aux retrouvailles, si Mousse l’a apprise et peut la proposer.
5. Un instant calme une fois sur quatre, jamais deux fois de suite.
6. Sinon, une invitation tirée d’un paquet mélangé. On joue tout le
   paquet avant de répéter une invitation.

Le hasard vient d'une graine sauvegardée, pour des tests reproductibles.

### Le jour et la nuit

- **Matin** de 6 h à 12 h, **après-midi** jusqu'à 19 h, **soir** jusqu'à 21 h,
  puis **nuit**. La lumière change avec l'heure réelle.
- Endormi la nuit, il se réveille de lui-même après 7 h. Endormi en journée, il
  fait une sieste de 2 h.
- **Une météo par jour**, selon la saison, tirée de la date. Elle reste la même
  jusqu'au lendemain.

### Quand la boîte ne connaît pas l'heure

Aucune puce d'horloge n'est documentée sur la carte, et une extinction complète
sur batterie efface l'heure. En veille, l'heure continue.

À la première mise en route ou après une coupure, Mousse demande **où est le
soleil**. On penche la boîte pour le faire rouler dans le ciel, entre matin,
midi, soir et nuit, puis on ne bouge plus pendant 2 s. Le jeu prend 8 h, 13 h,
19 h ou 22 h. Un toucher sur l’un des quatre symboles suffit aussi. L'absence
inconnue compte pour 8 h. La carte reprend la date sauvegardée ou celle de
compilation si elle est plus récente. Les saisons avancent avec cette date
approximative. Le temps écoulé hors tension reste inconnu.

## Les moments

### Les besoins

| Besoin | Rythme | Indice | Réponse |
|---|---|---|---|
| **Soif** | 4 jours | Il tire la langue, une bulle montre une goutte | Le gobelet |
| **Faim** | 3 jours | Il regarde le ventre, une bulle montre une baie | La baie ou le gâteau |

Il a rarement soif. La fatigue n'est plus un besoin, elle suit
l'énergie et le soir. La **bulle de pensée** occupe au moins 22 × 18 pixels, car
un indice de 6 pixels ne mesure que 2 mm sur l'écran. Toucher la bulle ouvre le
sac sur le bon objet. Un besoin ignoré attend sans s'aggraver.

### Les petites scènes libres

- **Cachette.** En temps libre, les quatre tapotements déclenchent un rire de
  700 ms. Mousse se cache ensuite pendant 2,8 s. Un toucher sur le pot le
  fait surgir du côté choisi. Sans réponse, il jaillit de l’autre côté.
  Une caresse le détend et met fin à la blague.
- **Mémoire.** Après deux visites distinctes où on le trouve, Mousse peut
  se cacher dès les retrouvailles, après au moins trois heures d’absence.
  Cette fois, la cachette remplace l’invitation. Une histoire, un besoin,
  une surprise ou une évolution passent en premier et reportent la blague.
  La mémoire reste en sauvegarde. Les animations en cours s’arrêtent au repos.
- **Gobelet.** Après un débordement, redresser la boîte laisse une flaque
  six secondes. Un toucher fait jaillir des gouttes. Mousse répond de
  l’autre côté 650 ms plus tard.
- **Bateau.** Sous la pluie, le bateau de l’étagère se pose sur l’eau quand
  on le touche. L’inclinaison le déplace pendant douze secondes. Mousse le
  suit des yeux et le range. Le mouvement ne déclenche aucun bercement.
- **Chapeau.** Un souffle le fait glisser sur un œil. Un toucher le remet
  droit. Sinon il remonte au bout de 3,6 s.
- **Gâteau.** Mousse lèche la crème et en laisse un peu sur son museau.
  Une caresse l’essuie, même à la visite suivante.

### Les invitations

Mousse montre un objet pendant 12 s. Le toucher lance le jeu. On peut aussi
répondre au coucou en retournant la boîte directement. Si on préfère un autre
geste ou qu’on attend, Mousse range son invitation.

**La bille.** Il pousse une bille. On penche pour la lui renvoyer dans une zone
large. Il la rattrape et change légèrement la direction. Trois échanges, puis il
rattrape la bille dans son pot et saute de joie. Une bille perdue revient
toujours. Si l’enfant peine, seuls les gestes qui la ramènent comptent et
le bord la renvoie.

**Un, deux, trois, cactus !** Il ferme les yeux et compte. Tant qu'ils sont
fermés, on remue doucement la boîte et un escargot avance. Dès qu'il les ouvre,
il faut rester immobile. Si ça bouge, l'escargot rentre dans sa coquille, Mousse
éclate de rire puis l’escargot ressort au même endroit. On joue trois pas à
l’invitation et cinq en choisissant de rejouer. Mousse ferme les yeux pendant
1,5 à 4 s et les ouvre pendant 1,5 à 2,5 s, avec 400 ms de grâce.

**Coucou.** On le cache contre la table. Au retour, il a changé : caché derrière
le pot, avec un chapeau, à l'envers, déguisé en fleur, ou absent une seconde
avant de surgir. Une variante rare sur huit.

**Les bulles.** On souffle, des bulles montent. On les éclate au doigt. Dans la
plus grosse, une étoile. Les petites restent jouables jusqu’à leur envol.

### Les surprises

- **Le hoquet.** Il sursaute toutes les 2 s. Trois remèdes marchent : le
  surprendre avec un coucou, le faire boire, ou le bercer. Il passe seul en une
  minute. Cela remplace le bobo et le pansement.
- **La plume.** Elle se pose sur son nez. On souffle. Sinon il éternue.
- **La visite.** Une abeille, un escargot ou une coccinelle passe. On la touche,
  elle fait un tour.

### Les histoires

Après une longue absence, ou tous les sept jours partagés tant que l'étagère
n'est pas pleine, Mousse a fait quelque chose. Il en garde un **souvenir**, posé sur une étagère derrière lui. C'est la collection du jeu,
visible sans menu. L'ordre est tiré au sort, sans doublon : une écharpe tricotée,
une fleur dans un dé à coudre, une guirlande, un coquillage, un bateau en papier,
une lanterne. La lanterne reste utilisable la nuit. Une fois les six trouvés,
il change leur arrangement.

### Les instants calmes

Il bronze, il regarde la pluie, il suit une feuille du regard, il fredonne. Une
caresse à ce moment-là vaut un gros câlin.

## Les objets du sac

Le sac montre un objet en grand et laisse entrevoir les deux voisins.
Glissez vers le haut ou le bas pour changer d’objet. Un glissement trop
court ramène l’objet à sa place. Seul un appui bref au centre permet de
l’offrir. Pendant le sommeil, le plaid est seul dans le sac.

Douze objets, chacun avec son geste, son effet et sa trace.

| Objet | Geste | Ce qui se passe | Trace |
|---|---|---|---|
| **Gobelet** | Pencher pour boire, redresser pour arrêter | Il aspire à la paille. Trop, il patauge et ça le fait rire | Terre foncée pendant 6 h |
| **Baie** | La faire rouler jusqu'à lui | Il la gobe | Toutes les trois baies, il crache une graine qui fleurit le lendemain |
| **Gâteau** | Souffler la bougie | Il gonfle comme un ballon et flotte selon l'inclinaison pendant 20 s | Moustache de crème jusqu'à la prochaine caresse |
| **Bulles** | Souffler | Le jeu des bulles | |
| **Bille** | Pencher | Le jeu de la bille | Elle reste près du pot |
| **Couverture** | Toucher, puis bercer | Il s'endort | Il dort encore au retour |
| **Chapeau** | Toucher | Il le porte, à partir de la première branche | Il le garde |
| **Lanterne** | Toucher, la nuit | Lumière chaude, deux lucioles | Elle reste allumée |
| **Lunettes** | Incliner la boîte | Le reflet glisse sur les verres | Il les remet au réveil |
| **Bonnet** | Toucher le pompon | Il rebondit et Mousse rit | Il remplace le chapeau |
| **Écharpe** | Souffler | Le bout rayé flotte au vent | Il la garde |
| **Ballon** | Toucher pour l'offrir, puis incliner, souffler ou tapoter | Il flotte au bout d'un ruban et Mousse rit quand il rebondit | Il reste attaché au pot pendant 36 h |

Un mini-jeu terminé dépose un ballon dans le sac s'il n'y en a ni dans le sac
ni au pot. Il attend aussi longtemps qu'on veut. Les 36 heures commencent
au moment du cadeau. Pendant les six dernières heures, il descend peu à peu
et rapetisse. Sa disparition ne change ni l'humeur ni la croissance.

Le gâteau se reconstitue en un jour. La baie et l'eau sont toujours là.
Le sac ne montre que les objets disponibles. Trois jours partagés, même
espacés, donnent le bonnet. La première branche donne le chapeau et les
lunettes. Trouver l'écharpe ou la lanterne sur l'étagère permet de s'en servir.

À l'ouverture, le sac présente une fois chaque cadeau en attente
(bonnet, lunettes, écharpe ou ballon). Si Mousse a besoin d'un soin ou dort, la surprise attend.
On peut remettre ou retirer chaque vêtement à volonté. Bonnet et chapeau occupent
la même place. Les lunettes et l'écharpe vont avec les deux.

### Ses goûts

À la naissance, la graine choisit un chouchou et une chose qui le fait grimacer,
parmi la baie, le gâteau, le gobelet, les bulles et la bille. Le chouchou
déclenche un feu d'artifice de cœurs. L'autre, une grimace comique, puis il
accepte quand même. Le jeu ne l'explique jamais.

## Grandir

| Stade | Âge minimum | Jours de visite |
|---|---:|---:|
| Première branche | 14 jours | 4 |
| Première fleur | 42 jours | 12 |
| Bouquet | 90 jours | 24 |

Une réponse à son invitation, une caresse, des chatouilles, une danse,
un coucou, une bouchée, une gorgée ou un bercement jusqu’au sommeil comptent
chacun pour un jour partagé, une seule fois par date. On peut prendre
l’initiative sans attendre de demande. Le changement de stade se joue pendant une visite, devant
l'enfant. Un cactus d'une ancienne sauvegarde garde le stade déjà atteint.
Dans les jeux, le premier échange de bille, le premier pas de l’escargot,
un coucou réussi ou une bulle éclatée suffit à compter le jour. L’icône
pour rejouer mémorise le dernier jeu terminé.

Pendant le temps libre, la première branche devient une patte qui répond au
« tape m’en cinq ». Toucher la fleur du haut ou souffler sans chapeau fait apparaître
une luciole à la première fleur, puis trois au bouquet. On peut les toucher
pendant dix secondes. Elles repartent sans pénalité. Mousse peut aussi imiter
une fois un geste de la visite précédente, sans bruit ni prolongation de la visite.
Les caresses et les secousses ont chacune leur propre charge qui retombe avec
le temps. Les gestes rapprochés déclenchent une explosion de cœurs ou d’étoiles.

## Les sons

Neuf sons courts, synthétisés sans fichier, doux et sans stridence : coucou,
miam, plic, rire, pop, hic, bâillement, bravo, et une berceuse originale de huit
notes. Le réglage muet est sauvegardé.

## Sur la carte

- 10 images par seconde au moins, et une réponse au geste en moins de 150 ms.
- Après 60 s sans geste, il bâille, puis la carte passe en **veille profonde en
  gardant l'alimentation**, pour que l'heure continue. PWR ou PLUS réveille.
- PWR maintenu 2 s coupe vraiment l'alimentation.
- La sauvegarde précède toujours la veille. Après cinq échecs, la carte s'endort
  quand même.
- L'autonomie en veille reste à mesurer.

## C'est réussi quand

Vérifiable sur Mac, avec une horloge simulée :

- À une visite par jour pendant 28 jours, 14 besoins au plus, jamais deux de
  suite, au moins 6 invitations, et les quatre jeux proposés.
- À trois visites par jour ou une tous les trois jours, aucun type de moment ne
  disparaît.
- Le coucher quotidien ne supprime ni besoin ni invitation, et il se réveille
  seul le matin.
- Chaque geste est reconnu sur une trace simulée, et pas confondu : bercer n'est
  pas secouer, tapoter n'est pas caresser, poser la boîte n'est rien.
- Une absence de 30 jours donne une histoire, pas une suite de demandes.

Vérifiable seulement sur la carte : cadence, mémoire, seuils du souffle et du
bercement, volume, autonomie.

## Plus tard

La bouture entre deux boîtes, les lucioles musicales, la serre et le camping,
l'application d'accompagnement.
