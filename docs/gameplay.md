# Jouer avec Mousse

**La boîte est son pot.** Ce que l'enfant fait à la boîte arrive vraiment au
cactus. Quand on la penche, il boit à la paille. Quand on souffle, la bougie s'éteint.
Quand on la berce, il s'endort.

Ce document décrit les règles de la version jouable avec les sauvegardes `cactus-v9`. Il remplace
[design-cactus.md](design-cactus.md) quand les deux se contredisent. Les durées
et les seuils sont des valeurs de départ, à régler sur la carte avec un enfant.

Nous avons peint à la main les trois boutons du haut de notre prototype. Face à l’écran, le bouton 🔴 **rouge** (MINUS / BOOT) est à gauche, le 🔵 **bleu** (PWR) au milieu et le 🟢 **vert** (PLUS) à droite. Les positions sont les mêmes sur une boîte sans peinture.

## Cinq principes

1. **Un geste, une réponse.** Mousse réagit en moins de 150 ms, même pour
   refuser.
2. **Un geste laisse une trace.** On retrouve à la visite suivante quelque chose
   de ce qu'on a fait.
3. **Jamais de punition.** Mousse fête les retrouvailles. Rien ne meurt, rien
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
| **Cacher**, écran contre la table | Accéléromètre | Dodo après 30 s | Rien | C maintenu |
| **Ouvrir le sac** | 🟢 Vert · PLUS | Quitte d’abord les bulles ou le plaid, sinon ouvre le sac | Le sac, couverture seule | M |
| **Couper le son** | 🔴 Rouge · MINUS, 2 s | Petit bandeau | Pareil | K |
| **Dire au revoir** | 🔵 Bleu · PWR | Il ferme les yeux, l'écran s'éteint | Pareil | Espace |

Reconnaissance, à partir d'une mesure au moins toutes les 20 ms :

- **Position de repos.** On tient la boîte debout, à plat ou sur les genoux. La
  première seconde apprend la position neutre, qui dérive ensuite lentement
  (constante de temps de 20 s, gelée pendant un jeu). Pencher se mesure par
  rapport à elle.
- **Caresse.** Le doigt peut partir au-dessus de la tête et finir sur le pot.
  On mesure le geste à partir du premier contact avec Mousse, avec une marge de
  7 pixels autour du corps. Il faut parcourir 8 pixels à la verticale ou 5 si
  le geste dure au moins 200 ms. Un passage continu compte une fois. Le trajet
  en sens inverse compte aussi, même sans lever le doigt.
- **Chatouille.** Quatre touches en 1,5 s sur le corps.
- **Secousse.** `motion` au-dessus de 60 pendant 300 ms. Tournis après 2,5 s.
- **Bercement.** Inclinaison latérale qui alterne entre 15 et 60 d'amplitude,
  avec une période de 0,8 à 2,5 s et `motion` sous 50. Quatre demi-balancements
  le font bâiller, dix l'endorment.
- **Souffle.** `breath` au-dessus de 55 pendant 200 ms.
- **Écran vers le bas.** Après 30 s, il s’endort. Un retournement bref ne donne aucun soin.

Le micro ne sert qu'à mesurer un niveau. Aucun son n'est enregistré ni envoyé.
Chaque jeu au souffle se termine aussi en touchant l'écran, pour un micro
bruyant ou absent.

## La première rencontre

Une étoile filante tombe dans le pot. Deux yeux apparaissent et un chevron invite à toucher l’écran. Un toucher précoce est retenu jusqu’à l’apparition des yeux. Mousse bondit, son nom apparaît, puis le décor retrouve la lumière et la météo du moment. Le premier cœur invite à une caresse. Elle compte comme un soin et ouvre l’invitation aux bulles.

La rencontre commence après le réglage du soleil si l’heure manque. La veille avant le premier toucher conserve la surprise et suspend le temps de jeu. Le bouton vert permet de passer directement au sac. Dès que Mousse est apparu ou que le sac a été ouvert, le jeu enregistre la rencontre. Un nouveau réglage de l’heure ne la rejoue pas.

## Le rythme d'une visite

1. **Retrouvailles (2 à 4 s).** Moins de 3 h après la dernière visite, un
   regard. Jusqu'à un jour, un sourire et un petit saut. Au-delà, il bondit et
   les cœurs montent.
2. **Le moment.** Le jeu choisit une seule chose : un besoin, une invitation,
   une surprise ou un instant calme.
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

1. **Une transformation** en attente ou un fruit à offrir. À la naissance, une invitation au câlin, suivie des bulles si l’enfant le caresse.
2. Un besoin est dû et le moment précédent n'en était pas un : **le besoin**.
3. Une surprise une fois sur six.
4. La cachette aux retrouvailles, si Mousse l’a apprise et peut la proposer.
5. Un instant calme une fois sur quatre, jamais deux fois de suite.
6. Sinon, une invitation tirée parmi les jeux débloqués. Chaque évolution donne la priorité aux nouveaux jeux. Ensuite, Mousse propose tous les jeux disponibles avant de remélanger le paquet.

Le hasard vient d'une graine sauvegardée, pour des tests reproductibles.

### Le jour et la nuit

- **Matin** de 6 h à 12 h, **après-midi** jusqu'à 19 h, **soir** jusqu'à 21 h,
  puis **nuit**. La lumière change avec l'heure réelle.
- Endormi la nuit, il se réveille de lui-même après 7 h. Endormi en journée, il
  fait une sieste de 2 h.
- **Une météo par jour**, selon la saison, tirée de la date. Elle reste la même
  jusqu'au lendemain.

### Quand la boîte ne connaît pas l'heure

L’horloge interne continue en veille. Le jeu retrouve aussi l’heure après une mise à jour Bluetooth. Après synchronisation à l’heure de Paris, les changements d’heure décalent la lumière et le prochain matin. La croissance, le sommeil et les besoins suivent la durée réellement écoulée. Une extinction complète sur batterie efface l’heure.

À la première mise en route ou après une coupure, Mousse demande **où est le
soleil**. On penche la boîte pour le faire rouler dans le ciel, entre matin,
midi, soir et nuit, puis on ne bouge plus pendant 2 s. Le jeu prend 8 h, 13 h,
19 h ou 22 h. Un toucher sur l’un des quatre symboles suffit aussi. Une coupure ne crédite aucune durée inconnue. La carte reprend la date sauvegardée ou celle de
compilation si elle est plus récente. Les saisons avancent avec cette date
approximative. Le temps écoulé hors tension reste inconnu.

## Les moments

### Les besoins

| Besoin | Rythme | Indice | Réponse |
|---|---|---|---|
| **Soif** | 4 jours | Il tire la langue, une bulle montre une goutte | Le gobelet |
| **Faim** | 3 jours | Il regarde le ventre, une bulle montre une baie | La baie ou le gâteau |

Il a rarement soif. La fatigue n'est plus un besoin, elle suit
l'énergie et le soir. Une **bulle de pensée** translucide apparaît en haut à droite pendant 7 s, puis laisse le ciel libre. Mousse reste centré. La bulle mesure 21 × 17 pixels et la zone tactile couvre les 28 × 28 pixels du coin. Toucher la goutte ou la baie ouvre le sac sur le bon objet. Après deux demandes sans réponse, Mousse peut prendre une baie ou boire la rosée seul. Cela repousse le besoin sans créditer de journée de soin. Le cœur invite à caresser et la lune à ouvrir le sac sur le plaid.

### Les petites scènes libres

- **Cachette.** En temps libre, les quatre tapotements déclenchent un rire de
  700 ms. Mousse se cache ensuite pendant 2,8 s. Un toucher sur le pot le
  fait surgir du côté choisi. Sans réponse, il jaillit de l’autre côté.
  Une caresse le détend et met fin à la blague.
- **Mémoire.** Après deux visites distinctes où on le trouve, Mousse peut
  se cacher dès les retrouvailles, après au moins trois heures d’absence.
  Cette fois, la cachette remplace l’invitation. Un besoin,
  une surprise ou une évolution passent en premier et reportent la blague.
  La mémoire reste en sauvegarde. Les animations en cours s’arrêtent au repos.
- **Gobelet.** Après un débordement, redresser la boîte laisse une flaque
  six secondes. Un toucher fait jaillir des gouttes. Mousse répond de
  l’autre côté 650 ms plus tard.
- **Bateau.** Sous la pluie, le bateau en bas à gauche rejoint la flaque quand
  on le touche. L’inclinaison le déplace pendant douze secondes. Mousse le
  suit des yeux et le range. Le mouvement ne déclenche aucun bercement.
- **Chapeau.** Un souffle le fait glisser sur un œil. Un toucher le remet
  droit. Sinon il remonte au bout de 3,6 s.
- **Gâteau.** Mousse lèche la crème et en laisse un peu sur son museau.
  Une caresse l’essuie, même à la visite suivante.

### Les invitations

Mousse pense à un jeu pendant 7 s. Le toucher lance le jeu. On peut aussi le choisir dans le sac. La pousse connaît les bulles. La branche ajoute la bille et les statues, la fleur la mélodie, le bouquet les pots et le fruit le panier. Un geste libre ou un peu d’attente suffit pour décliner.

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

**Mélodie.** Trois notes sur trois grandes zones tactiles. La note qui monte et le mouvement de Mousse indiquent la même position. Après la démonstration, trois flèches invitent à répéter la phrase. Mousse la reprend après une erreur ou huit secondes d’hésitation. Chaque réussite ajoute une note, de deux à trois, quatre ou cinq selon le stade.

**Pots.** La coccinelle se montre 1,8 s. Deux pots voisins échangent leur place en 1,2 s. Après deux échanges, l’enfant choisit un pot. Une erreur révèle le pot vide et laisse les autres en place. La revanche comporte quatre échanges de 850 ms.

**Panier.** L’inclinaison déplace le panier. L’enfant attrape trois baies rouges puis, à la revanche, deux baies et un fruit doré. Les fruits mettent 2,7 s à tomber, puis 2,1 s à la revanche. Une erreur conserve les prises. La récolte du jeu ne consomme aucun objet et le fruit offert par Mousse attend la fin de la revanche.

**Les bulles.** On souffle, des bulles montent. On les éclate au doigt. Dans la
plus grosse, une étoile. Les petites restent jouables jusqu’à leur envol.

### Les surprises

- **Le hoquet.** Il sursaute toutes les 2 s. Boire ou être bercé l’apaise. Il passe seul en une minute.
- **La plume.** Elle se pose sur son nez. On souffle. Sinon il éternue.
- **La visite.** Une abeille, un escargot ou une coccinelle passe. On la touche,
  elle fait un tour.

### Les instants calmes

Il bronze, il regarde la pluie, il suit une feuille du regard, il fredonne. Une
caresse à ce moment-là vaut un gros câlin.

## Les objets du sac

Le sac montre un objet en grand et laisse entrevoir les deux voisins.
Glissez vers le haut ou le bas pour changer d’objet. Un glissement trop
court ramène l’objet à sa place. Seul un appui bref au centre permet de
l’offrir. Pendant le sommeil, le plaid est seul dans le sac.

Le [tableau des dix-sept objets](mode-emploi.md#le-sac) précise leurs effets et leurs seuils. L’eau et la baie sont libres. Le pansement se porte comme un vêtement. Le plaid réduit le bercement de dix à quatre demi-balancements.

Les deux réserves affichent leur quantité, y compris à zéro. Un premier gâteau est disponible au départ. Chaque matin franchi à 6 h ajoute une part, dans la limite de deux. On dépense la part à l’extinction de la bougie. Terminer un jeu donne un ballon si le sac et le pot sont libres. Il reste dans le sac sans limite, puis flotte 36 h après son utilisation. Sa place commence par un point d’interrogation et reste connue après la première découverte.

Le premier geste libre de chacune des cinq dernières journées avec un tel geste influe sur le salut. Un geste répété au moins trois fois peut être imité à un retour calme. L’imitation laisse passer deux visites avant de revenir.

### Ses goûts

À la naissance, la graine choisit un chouchou et une chose qui le fait grimacer,
parmi la baie, le gâteau, le gobelet, les bulles et la bille. Le chouchou
déclenche un feu d'artifice de cœurs. L'autre, une grimace comique, puis il
accepte quand même. Le jeu ne l'explique jamais.

## Grandir

| Stade | Âge minimum | Jours de visite |
|---|---:|---:|
| Première branche | 14 jours | 4 |
| Première fleur | 42 jours | 10 |
| Bouquet | 90 jours | 16 |
| Fruit | 150 jours | 24 |

Une réponse à son invitation, une caresse, des chatouilles, une danse,
une bouchée, une gorgée ou un bercement jusqu’au sommeil comptent
chacun pour un jour partagé, une seule fois par date. On peut prendre
l’initiative sans attendre de demande. Le changement de stade se joue pendant une visite, devant
l'enfant. Un cactus d'une ancienne sauvegarde garde le stade déjà atteint.
Dans les jeux, un échange de bille, un pas d’escargot, une bulle éclatée, une première note correcte, une coccinelle retrouvée ou une première prise au panier suffisent pour la journée. L’icône
pour rejouer reste disponible cinq secondes.

Le premier soin qui remplit les deux conditions prépare une évolution. La scène attend la fin de l’activité ou le réveil si nécessaire. Au cinquième stade, le fruit devient mûr sur trois journées de soin, puis Mousse le tend. Toucher le fruit libère des graines et laisse une fleur jusqu’au lendemain. Sept nouvelles journées de soin permettent de recommencer.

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
notes. Quatre petites mélodies marquent aussi les évolutions, avec une note de plus à chaque stade. La mélodie utilise trois notes distinctes. Le réglage muet est sauvegardé.

## Sur la carte

- 10 images par seconde au moins, et une réponse au geste en moins de 150 ms.
- Après 60 s sans geste, il bâille, puis la carte passe en **veille profonde en
  gardant l'alimentation**, pour que l'heure continue. Les boutons bleu et vert permettent le réveil.
- Sur batterie, maintenir le bouton bleu 2 s coupe l’alimentation.
- La sauvegarde précède toujours la veille. Après cinq échecs, la carte s'endort
  quand même.
- L'autonomie en veille reste à mesurer.

## C'est réussi quand

Vérifiable sur Mac, avec une horloge simulée :

- À une visite par jour pendant 28 jours, 14 besoins au plus, jamais deux de
  suite, au moins 6 invitations, et les trois jeux accessibles dans les 28 premiers jours proposés.
- À trois visites par jour ou une tous les trois jours, aucun type de moment ne
  disparaît.
- Le coucher quotidien ne supprime ni besoin ni invitation, et il se réveille
  seul le matin.
- Chaque geste est reconnu sur une trace simulée, et pas confondu : bercer n'est
  pas secouer, tapoter n'est pas caresser, poser la boîte n'est rien.
- Une absence de 30 jours donne au plus une demande. La commande `--seasons` vérifie les quatre évolutions et la maturité du fruit sur six mois.

Vérifiable seulement sur la carte : cadence, mémoire, seuils du souffle et du
bercement, volume, autonomie.

## Plus tard

La bouture entre deux boîtes, les lucioles musicales, la serre et le camping,
l'application d'accompagnement.
