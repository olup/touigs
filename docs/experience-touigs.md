# Touigs • Grandir avec Mousse

Carnet de conception du 13 décembre 2026. Pour une première version jouable à sept ans, de la découverte du pot aux six premiers mois.

![Mousse au matin, à la fête et au coucher. Captures du simulateur.](images/bonjour.png)

> « Attends, je vais te montrer un truc. Maintenant, il se cache avant même que je le chatouille. »

### Ce qu’on veut faire grandir

Au premier allumage, une caresse fait monter un cœur. Après quelques visites, Mousse reconnaît une blague et la commence lui-même. Des mois plus tard, il tend à l’enfant un fruit qu’il a fait pousser. Le plaisir change de main. Au début, elle découvre ce qu’elle peut faire pour lui. Peu à peu, elle découvre ce qu’il sait faire pour elle.

**La grande récompense, c’est Mousse qui grandit.** L’enfant le regarde, comprend une envie, y répond et voit ce que ça lui fait. Avec le temps et les soins répétés, sa silhouette change et il invente un nouveau jeu avec elle. Le premier jour où Mousse lui tape dans la main avec sa branche doit compter plus que n’importe quel cadeau dans le sac.

**Autour de ce geste.** Des tenues pour en faire son Mousse, quatre petits jeux quand elle en a envie et deux cadeaux à offrir. Je retire de la proposition de départ l’étagère, les badges et l’album. Le cactus occupe toute la scène.

### Comment lire ce document

La page suivante décrit la version mesurée. La suite propose les règles à essayer. Ce carnet révise la [première proposition du sac](progression-sac.md). Le [mode d’emploi](mode-emploi.md) reste celui du logiciel actuel. Les images du pansement, des stocks et du fruit sont des maquettes.

## Ce qui se passe aujourd’hui

J’ai rejoué **20 096 visites** avec le moteur de Touigs. J’ai gardé le même scénario en changeant l’intervalle entre deux visites. Le plus gros décalage concerne les souvenirs de l’étagère.

| Rythme | Visites par partie | Faim ou soif | Invitations | 6 souvenirs | Bouquet |
| --- | --- | --- | --- | --- | --- |
| Tous les jours | 181 | 86 | 55 à 56 | J+42 | J+90 |
| Tous les 3 jours | 61 | 27 | 17 à 18 | J+126 | J+90 |
| Tous les 4 jours | 46 | 15 | 9 à 11 | J+64 | J+92 |
| Chaque semaine | 26 | 8 | 5 à 6 | J+112 | J+161 |

**Méthode.** Version 85860cc, quatre rythmes, 64 démarrages par rythme, de J+0 à J+180 inclus à 18 h. À chaque visite, le scénario répond à la faim, à la soif ou à l’histoire, sinon il caresse Mousse. Il laisse passer deux secondes, met en veille et recharge la partie. Les invitations sont comptées sans les accepter. Le [tableau des 256 parties](mesures/visites.csv) donne les résultats par démarrage. Les colonnes de dates sont en jours écoulés, −1 signifie « jamais obtenu ». Le plaisir et la compréhension restent à observer avec l’enfant.

### Trois conséquences concrètes

**La quatrième journée change tout.** Au-delà de trois jours d’absence, les retrouvailles peuvent attribuer un souvenir. À quatre jours d’intervalle, la collection se termine 62 jours plus tôt qu’à trois. Je retire ce circuit de récompenses. Une absence peut encore donner lieu à une scène de retrouvailles.

**Deux gestes reviennent souvent.** À raison d’une visite quotidienne, 86 ouvertures sur 181 commencent par la faim ou la soif. C’est une bonne place pour les soins, à condition que boire et manger changent parfois de forme et que Mousse puisse aussi demander de la tendresse ou du repos.

**Une joueuse câline peut rater le ballon.** Aucune de ces parties n’en obtient, puisque le scénario ne finit aucun jeu. Le point d’interrogation doit montrer comment essayer un jeu très simple, sans bloquer la croissance.

> Autre constat dans le code. Le hoquet est présent. Les bobos et le pansement ont disparu. Le plaid demande dix demi-balancements, autant qu’un bercement sans plaid. Ces deux gestes méritent un rôle plus clair.

## Reconnaître ce dont il a besoin

**Une seule chose à regarder à la fois.** Mousse regarde son ventre, une baie apparaît dans sa pensée, puis il attend. Si l’enfant touche la baie, le sac s’ouvre dessus. Elle la fait rouler. Il croque, se frotte le ventre et reprend sa petite vie. Le besoin est réglé dès la bouchée.

![Du premier signe de soif à la flaque. Captures du simulateur.](images/boire.png)

| Besoin | Comment le reconnaître | Quand le soin est réussi |
| --- | --- | --- |
| Manger | Ventre, petite baie. Possible trois jours après le dernier repas. | Il avale une baie ou goûte le gâteau. |
| Boire | Langue sortie, goutte. Possible quatre jours après sa dernière boisson. | Il aspire à la paille. Continuer peut faire une flaque. |
| Affection | Il tend la joue. Une envie de contact revient chaque matin. | Une caresse lente, même sans attendre son invitation. |
| Repos | Il pique du nez après trois parties ou le soir. | Il s’endort, bercé ou posé face contre table pendant 30 s. |
| Jeu | Une bulle, une bille, des yeux cachés ou un escargot. | Un premier échange. Danser ou jouer à cache-cache ensemble convient aussi. |

### Une seule chose à retenir pour grandir

Le premier besoin satisfait de la journée ajoute **une journée de soin**, même si l’enfant a pris l’initiative. Un seul jour compte par date locale, tous gestes confondus. Une petite pousse se déplie sur le pot pendant une seconde. L’enfant peut refaire le geste pour le plaisir. Le signe reviendra un autre jour. Ouvrir le sac, changer la tenue ou laisser l’écran allumé ne suffit jamais.

Si elle le câline alors qu’il a soif, le câlin compte et il garde sa soif. La goutte peut revenir à la prochaine visite. L’indice s’efface après douze secondes. Répondre à la goutte déclenche un grand « aaah », puis Mousse lui tend la paille à son tour. Un verre proposé spontanément repousse aussi la soif de quatre jours.

## Les quinze premières minutes

Le matin de Noël, que peut-elle découvrir seule avant de poser la boîte pour ouvrir un autre paquet ? Ces scènes sont des occasions. Elles peuvent s’étaler sur plusieurs jours.

![Quatre tapotements, une cachette, un saut. Captures du simulateur.](images/cachette.png)

| Quand | Ce que fait Mousse | Ce que l’enfant peut faire |
| --- | --- | --- |
| 0 à 10 s | Il ouvre les yeux et suit le doigt. S’il attend, il frotte sa joue. | Une caresse répond à son envie de tendresse. Un cœur monte et la journée compte déjà. |
| 10 à 40 s | Quand le câlin est fini, une bulle monte. Elle en appelle une autre, étoilée. | Toucher l’invitation, souffler ou tapoter, puis toucher la bulle étoilée. |
| 40 à 90 s | Si elle finit le jeu, il rattrape un ballon et le range du côté du bouton vert. | Ouvrir le sac sur le cadeau. Le donner ou le garder. |
| 2 à 5 min | Le ballon flotte. Mousse rit si on le touche. | Incliner, souffler, essayer les chatouilles ou fermer la boîte. |
| 5 à 15 min | S’il reste éveillé, il reprend son souffle puis joue librement. | Essayer la bille, une baie ou un coucher. On peut tout remettre à plus tard. |

### Si elle ne fait pas ce qu’on attend

Si elle préfère prolonger le câlin, l’invitation se range après douze secondes. Le point d’interrogation reste à sa place. Un tap sur le point d’interrogation fait monter une bulle étoilée. Toucher cette bulle lance directement le jeu. Le geste initial ne dépense rien.

Si elle ferme la boîte au moment de gagner, le cadeau l’attend dans le sac. Si elle revient cinq minutes plus tard, Mousse garde sa moustache de crème ou son ballon. Le jeu ne lui impose jamais de rejouer la première visite.

> Pour le premier allumage, un adulte peut régler le moment de la journée avant d’offrir le jouet. Si l’heure manque, les quatre symboles du soleil suffisent. Aucun compte ni téléphone requis pour jouer.

## Un déguisement et un rituel du soir

Le **pansement** appartient aux déguisements. Le **plaid** sert au rituel du coucher. Les deux sont réutilisables dès la première visite, y compris quand Mousse va très bien.

![Maquettes après sélection du pansement, une fois porté, puis au coucher avec le plaid brodé.](images/soins-essai.png)

### Le pansement autocollant

L’enfant sort le pansement du sac. Mousse plisse les yeux en le voyant arriver, puis sourit et tend sa patte pour montrer le résultat. Sur la toute petite pousse, le pansement se colle sur le côté, en dessous de la joue. Un seul tap dans le sac suffit. Sur un écran aussi petit, ce serait dommage de devoir viser une patte.

Une coche indique qu’il le porte. Un nouveau tap dans le sac le retire. Comme les lunettes, il reste en place au réveil. On peut le combiner avec les autres vêtements. S’il masque une expression, le déplacer sur le bord du pot le temps de l’animation.

**C’est elle qui invente l’histoire.** Elle peut jouer au docteur, faire semblant que Mousse est un cascadeur ou simplement trouver le dessin joli. Mousse ne demande jamais de pansement. Aucun bobo programmé, aucune maladie, aucun médicament, aucune jauge de santé. Le hoquet reste une blague indépendante.

### Ce que change le plaid

À mains nues, dix demi-balancements suffisent pour dormir. Avec le plaid, quatre suffisent. Mousse tire le bord sous son menton, un motif brodé scintille et la berceuse joue doucement si le son est actif. Le dessin suit la croissance de Mousse. Une pousse, une branche, une fleur, un bouquet puis un fruit. Le plaid lui va un peu différemment à chaque âge.

**Fatigué**, Mousse pique du nez et reste disponible. **Endormi**, il ferme les yeux et un Z monte. Sieste de 2 h le jour, nuit de 7 h le soir, ou deux caresses rapprochées pour un réveil anticipé. La veille de l’électronique conserve cet état.

## Le sac et les petites réserves

Au départ, **sept objets utilisables et une place vide**. Dans l’ordre, eau, baie, gâteau, ?, bulles, bille, plaid et pansement. Le point d’interrogation réserve la place du ballon. Ce sera le seul mystère du sac.

![Maquette du même emplacement encore inconnu, rempli puis épuisé. À droite, deux gâteaux et un bonnet porté.](images/sac-progression.png)

| Objet | Départ et limite | Ce qui donne envie de s’en servir |
| --- | --- | --- |
| Eau | Toujours disponible | À la paille. Si le verre déborde, toucher la flaque pour recevoir une éclaboussure en retour. |
| Baie | Toujours disponible | Encas de base. La faire rouler jusqu’à lui. Après trois baies, une graine fleurit le lendemain. |
| Gâteau | 1 sur 2 | Souffler ou toucher la bougie consomme une part. Mousse flotte 20 s. Une caresse essuie la crème. |
| Ballon | 0 sur 1 | Un mini-jeu terminé le donne. Il attend dans le sac. Une fois offert, il flotte 36 h et descend les 6 dernières heures. |
| Bulles et bille | À volonté | Deux entrées pour jouer sans attendre une invitation. Aucun ticket. |
| Plaid et pansement | À volonté | L’un raccourcit le coucher. L’autre se porte comme un autocollant. |

### Lire le stock sans quitter le sac

Un objet **sans chiffre** se réutilise. Une **coche** signale une tenue portée ou une lampe allumée. **×0** conserve le nom et la silhouette atténuée. Toucher le gâteau vide montre un lever de soleil. Le ballon vide montre le ruban attaché au pot, puis la bulle étoilée quand on peut en regagner un.

Une fois le ballon découvert, le point d’interrogation disparaît pour de bon. Les nouveaux vêtements apparaissent directement à la suite des objets connus. Rien à compléter. Le sac s’ouvre sur le dernier objet choisi, sauf demande explicite ou cadeau tout juste reçu.

> Glisser parcourt le sac. Relâcher centre l’objet. Un tap distinct confirme. Une interruption avant la bougie ou avant l’attache du ballon ne coûte rien. Toucher une demande de baie ou d’eau ouvre le sac au bon endroit.

## Gagner quelque chose et le garder

Je simplifierais la première proposition. Un gâteau chaque matin, un ballon par le jeu, et des changements durables grâce aux visites. Le moment où l’enfant utilise sa réserve lui appartient.

![Le ballon dans le sac, offert, en plein rebond puis presque dégonflé. Captures du simulateur.](images/ballon.png)

### Deux règles à pouvoir raconter

**« Demain, il y aura du gâteau. »** À la première ouverture après 6 h locales, ajouter une part par matin franchi, dans la limite de deux. Une date déjà créditée ne paie jamais deux fois. Pas de gâteau bonus après un jeu. À 17 h 30, celui de la veille mangé à 18 h a déjà été remplacé.

**« Si on joue ensemble, on peut gagner un ballon. »** Toute partie terminée donne un ballon si le sac et le pot sont libres. Il reste attaché même si l’on remet le jouet en veille. Le jeu reste disponible. Quand le ballon est déjà au pot, Mousse le fait danser en fin de partie. S’il attend dans le sac, il en fait dépasser le ruban.

### Ce que voit une enfant qui revient

| Moment | Gâteaux | Ballon | Ce qui s’est passé |
| --- | --- | --- | --- |
| Samedi, 10 h | 1 puis 0 | ? | Elle souffle la bougie puis lui essuie le nez. |
| Samedi, 10 h 02 | 0 | ×1 puis ×0 | Elle finit les bulles et attache son cadeau au pot. |
| Samedi, 17 h | 0 | Au pot | Elle rejoue à la bille. Le ballon rebondit avec lui. |
| Dimanche, 9 h | 1 | Au pot | Elle garde le gâteau pour le soir. |
| Lundi, 17 h | 2 | ×0 | Le ballon est parti. Une seule partie peut le remplacer. |

> Si elle n’aime aucun mini-jeu, elle peut toujours nourrir, habiller et faire grandir Mousse. Si les réserves sont presque toujours pleines, observer d’abord ce qui donne envie d’offrir. Augmenter les prix n’apporterait aucune nouvelle réaction.

## Quatre jeux, quatre plaisirs

![La bille, l’escargot, le coucou et les bulles. Captures du simulateur.](images/jeux.png)

| Jeu et durée visée | Le premier plaisir | Ce qui change en grandissant |
| --- | --- | --- |
| Bulles • 5 à 15 s | Souffler ou toucher pour faire monter les bulles. La grande étoile suffit pour finir. | À la fleur, l’une des petites bulles peut contenir une luciole à libérer. |
| Bille • 12 à 25 s | Incliner pour faire trois échanges. La bille revient d’elle-même si elle sort. | À la branche, il feinte une fois avec sa patte avant de renvoyer. La cible garde sa taille. |
| Coucou • 2 à 8 s | À l’invitation, retourner l’écran une seconde puis le relever. Mousse réapparaît déguisé. | Il reprend parfois une tenue déjà gagnée. Au fruit, il peut surgir avec son cadeau. |
| Statues • 15 à 35 s | Remuer doucement quand ses yeux se ferment. S’arrêter à leur ouverture. Trois pas pour l’escargot. | La revanche propose cinq pas. Au bouquet, les lucioles imitent l’escargot quand il s’immobilise. |

### Gagner sans prolonger la séance

Un échange de bille, une bulle éclatée, un pas de l’escargot ou un coucou suffit à satisfaire l’envie de jouer. La partie complète ouvre le droit au ballon. Un coucou improvisé hors invitation reste une blague libre. Quitter avec le bouton vert range le jeu et conserve les progrès acquis.

L’aide arrive dans l’action. Après plusieurs ratés à la bille, le bord la renvoie vers le pot. Aux statues, l’escargot rentre dans sa coquille et ressort au même endroit. Mousse peut mimer le geste pour une seconde tentative. Une action au souffle a toujours une solution tactile.

> Après trois parties rapprochées, Mousse bâille et cesse de proposer des jeux pendant son repos. L’enfant peut quand même rejouer. Un seul raccourci de revanche apparaît brièvement. Aucun score à défendre.

## Un compagnon qui apprend

Les soins répétés au fil des jours font grandir Mousse. Ce que l’enfant choisit de faire détermine comment Mousse se comporte. Je commencerais par deux habitudes observables.

### Une blague à deux

Après quatre petits taps, Mousse se cache. Toucher le pot le fait ressortir du côté choisi. Après deux visites où l’enfant le trouve, il peut commencer la blague lui-même au prochain moment libre. Si elle ne répond pas, il ressort en riant. Ce comportement existe déjà. On peut le faire découvrir en un après-midi.

### Un geste qui devient leur salut

Je proposerais une extension à la mémoire actuelle du dernier geste. Mousse retient le premier geste libre de chacune des cinq dernières journées de soin. Si le même geste revient trois fois, il le reprend parfois au réveil. Un pas de danse pour les secousses, une joue tendue pour les caresses, les yeux cachés pour le coucou.

Une seule imitation, au plus une fois toutes les trois visites espacées. Elle s’efface si la préférence change. Mousse n’imite jamais une détresse. S’il y a un autre événement, son salut attend. Ce détail est celui que je testerais avant de fabriquer dix friandises.

![Mousse avec son bonnet, ses lunettes, son écharpe et les trois à la fois. Captures du simulateur.](images/tenues.png)

### Les goûts restent les siens

Conserver le favori et la grimace déjà tirés à la naissance. S’il adore le gâteau alors qu’il n’en reste plus, les caresses rapprochées permettent toujours une pluie de cœurs. Sa préférence modifie le spectacle, jamais la vitesse de croissance.

> Test décisif à la deuxième semaine. Demander « Comment est-ce qu’il te dit bonjour, à toi ? » Si l’enfant peut montrer un rituel qu’elle lui a appris, on a une raison de revenir même quand le sac est plein.

## Cinq âges, cinq façons de jouer

Le temps laisse pousser Mousse. Les journées où l’enfant s’occupe de lui lui donnent assez d’élan pour changer. L’âge et les journées de soin se comptent depuis la naissance. Dès que les deux seuils sont atteints, le prochain soin déclenche la transformation. Le soin qui atteint le seuil compte aussi.

| Stade | Âge et journées de soin | Ce qu’ils savent faire ensemble |
| --- | --- | --- |
| Pousse | Dès l’arrivée | Il suit le doigt, se cache dans le pot et réclame des câlins. |
| Branche | 14 jours et 4 soins sur 4 dates | Pour la première fois il lève une patte. Toucher sa patte donne un « tape m’en cinq ». |
| Fleur | 42 jours et 10 dates | Souffler sur la fleur ou la toucher libère une luciole à rattraper. |
| Bouquet | 90 jours et 16 dates | Trois lucioles sortent. Elles se posent sur lui si on les laisse faire. |
| Fruit | 150 jours et 24 dates | Une fleur se transforme. Cette fois, Mousse a préparé un cadeau pour l’enfant. |

![Maquette du cinquième stade. Le fruit rougit, Mousse le tend puis une graine fleurit au pied du pot.](images/fruit-essai.png)

### Le jour où il donne quelque chose en retour

Le fruit rougit sur trois journées de soin, celle de la transformation comprise. Mousse le tend vers l’écran. Un tap l’ouvre, les graines volent et l’une d’elles fleurit au pied du pot. La fleur y reste jusqu’au lendemain. Si elle s’en va, il garde le fruit et le lui repropose au retour.

Après le premier cadeau, un fruit revient toutes les sept nouvelles journées de soin, une fois le précédent accepté. Un fruit à la fois. On garde le même compagnon, ses jeux, ses habitudes et sa tenue. Aucun inventaire de fruits.

## À quel rythme grandit-il ?

![Les quatre âges actuels, de la pousse au bouquet. Captures du simulateur.](images/grandir.png)

### Projection des nouveaux seuils

Hypothèse simple pour comparer les rythmes. La première visite a lieu à J+0. Chaque visite contient un soin. Les nombres donnent le premier jour où un stade peut apparaître. Ce calcul est distinct des mesures du moteur actuel.

| Un soin… | Branche | Fleur | Bouquet | Fruit |
| --- | --- | --- | --- | --- |
| Chaque jour | J+14 | J+42 | J+90 | J+150 |
| Tous les 3 jours | J+15 | J+42 | J+90 | J+150 |
| Tous les 4 jours | J+16 | J+44 | J+92 | J+152 |
| Chaque semaine | J+21 | J+63 | J+105 | J+161 |

**Pourquoi ces seuils ?** Aujourd’hui la fleur exige douze journées et le bouquet vingt-quatre. À un soin par semaine, cela donne J+77 puis J+161. Passer à dix et seize laisse une place au fruit vers le sixième mois. Une enfant qui vient tous les jours découvre davantage de petites scènes entre les étapes.

### Trois cas qui comptent

**Dix jeux le samedi.** Une seule date de soin. Elle peut obtenir un ballon, apprendre une blague et faire des étincelles, puis s’arrêter à sa guise.

**Deux mois dans un tiroir.** L’âge avance si l’horloge le permet. Les jours de soin restent acquis. Avec trois dates avant la pause, le premier vrai soin du retour peut faire pousser la branche. Il ne faudra rien rattraper.

**Une étape arrive pendant un jeu.** Conserver le stade acquis et montrer la transformation dès le premier moment libre. Si elle éteint l’écran, garder la scène pour le réveil. Une seule transformation par visite. Une nouvelle forme ne doit jamais passer inaperçue dans le sac.

> Entre deux stades, un petit bourgeon apparaît quand il manque au plus un soin et sept jours. Le voir frémir sous le doigt donne une raison de regarder Mousse de près.

## S’habiller, jouer, se retrouver

L’enfant doit retrouver ses vêtements au même endroit que ses jouets. Le bouton vert ouvre et referme le sac. En haut, un mot court indique la famille de l’objet. Un glissement vertical passe au voisin. Un tap distinct sur l’objet l’utilise et ferme le sac.

| Objet permanent | Dès que… | Son petit tour |
| --- | --- | --- |
| Pansement | Dès le début | Il fait une grimace puis montre fièrement son autocollant. |
| Bonnet | 3 journées de soin | Toucher le pompon le fait rebondir. |
| Lunettes noires | 5 journées de soin | Pencher la boîte déplace le reflet sur les verres. |
| Chapeau de fête | La branche pousse | Un souffle le fait tomber sur un œil. Un tap le redresse. |
| Écharpe | La fleur s’ouvre | Son bout rayé flotte quand on souffle et dans le vent. |
| Lanterne | Le bouquet apparaît | Une lueur chaude au coucher. Elle s’allume aussi depuis le sac le jour. |

Le bonnet et le chapeau se remplacent. Le reste se combine. Un second tap sur une pièce cochée la retire. Quand deux cadeaux arrivent ensemble, les deux sont acquis immédiatement. Le sac n’en présente qu’un à la fois. La transformation garde la priorité à l’écran.

### Où passent le bateau et les autres souvenirs ?

Dans la version actuelle, ils viennent d’histoires tirées au sort. **Je retirerais cette collection de la première version.** L’écharpe et la lanterne se gagnent en grandissant. Le bateau passe de temps en temps sous la pluie. On peut le faire naviguer douze secondes en inclinant la boîte, puis il repart.

Le coquillage, la guirlande et la fleur dans le dé à coudre peuvent rester en réserve. Les anciennes découvertes restent en mémoire. Aucun bouton d’album, aucune étagère permanente et aucune liste de badges à finir.

> Si l’idée revient, commencer par un seul souvenir d’une action vécue, comme le bateau après leur première bataille d’eau. Le garder uniquement si l’enfant aime raconter ce qui s’est passé.

## Dix secondes ou trois minutes

**Au réveil**, laisser Mousse saluer pendant deux à quatre secondes. Un geste interrompt le salut immédiatement. Après trois heures de repos, il peut proposer un moment. Entre deux, elle le retrouve libre ou endormi. Trois heures de repos rendent aussi son énergie à Mousse. Une mise en veille ne crée jamais une nouvelle demande à elle seule.

| Durée choisie | Exemple de visite | Bonne occasion de s’arrêter |
| --- | --- | --- |
| 10 secondes | Il tend la joue. Elle le caresse et le voit se détendre. | Un cœur s’envole et le pot bourgeonne. |
| 30 à 90 secondes | Il a soif. Elle lui donne à boire, fait déborder le verre, puis touche la flaque. | Il l’éclabousse à son tour. |
| 1 à 3 minutes | Ils jouent à la bille. Elle lui offre le ballon, change sa tenue et le berce. | Mousse soulève le plaid, bâille et ferme les yeux. |

### Comment choisir une seule proposition

**D’abord**, laisser dormir un Mousse déjà couché. Au réveil, montrer une transformation en attente. Ensuite seulement, aux visites suivantes, privilégier la faim ou la soif la plus ancienne. Alterner ces demandes avec au moins une autre visite. Une envie de repos le soir peut remplacer une invitation.

**Quand rien ne presse**, piocher une invitation parmi les quatre jeux, sans répétition avant d’avoir vu les quatre. Environ une fois sur trois, laisser place à un câlin, une blague apprise, un visiteur, une plume ou un moment calme. Le hoquet passe seul ou avec une gorgée, un coucou ou quatre demi-balancements.

**Si elle oublie un besoin**, il ne s’aggrave jamais. Après deux propositions ignorées pour le même besoin, Mousse se débrouille. La prochaine fois, il boit une goutte de rosée ou croque une baie tombée dans son pot. Ce geste autonome relance le délai du besoin sans créditer une journée de soin.

**Le décor donne l’heure.** Matin à 6 h, journée à midi, soir à 19 h, nuit à 21 h. Le jeu choisit une météo fictive pour la journée selon la saison. Neige en hiver, journées ensoleillées, nuages, vent et pluie. Garder les gestes disponibles par tous les temps. Les heures solaires de Rennes pourront affiner la lumière plus tard.

> Après une longue absence, un bond et des cœurs suffisent. Le verre ou la baie attendra si une transformation se prépare. Le temps libre appartient toujours à l’enfant.


## La boîte et ses trois boutons

Nous avons peint les trois boutons du haut à la main sur notre prototype. Les positions se lisent de gauche à droite, écran face à soi. Elles restent les mêmes sur une boîte sans peinture.

| Commande | Effet | À retenir |
| --- | --- | --- |
| Rouge à gauche (MINUS) | Maintenir 2 s pour couper ou rétablir le son. | Le haut-parleur se remplit pendant l’appui. |
| Bleu au centre (PWR) | Appuyer brièvement pour mettre en veille ou réveiller la boîte. | Sur batterie, un appui de 2 s coupe l’alimentation. |
| Vert à droite (PLUS) | Ouvrir ou fermer le sac. Quitter une activité. | Un appui quitte les bulles ou enlève le plaid quand Mousse est réveillé. Le suivant ouvre le sac. |
| Rouge et vert | Maintenir les deux boutons extérieurs 3 s pour le Bluetooth. | Relâcher le bleu avant de commencer. Le point bleu et le code apparaissent. |

### Le geste qui compte est celui qu’elle croit avoir fait

Dans le sac, le doigt fait défiler les objets. Sur Mousse, il caresse. Pendant la bille, l’inclinaison dirige la bille et ne le berce jamais. Un coucou dure environ une seconde. Poser la boîte face en bas trente secondes le couche. Après soixante secondes sans interaction, la boîte passe en veille. La veille conserve la partie, que Mousse soit couché ou éveillé.

Une série de caresses rapprochées fait éclater des cœurs. Les petites secousses font monter des étoiles. Les deux élans retombent vite et séparément. Trois gestes espacés restent trois petites réactions. Un souffle dans le chapeau fait glisser celui-ci. Toucher la fleur reste possible pour appeler les lucioles.

### Le son accompagne la scène

Conserver les notes brèves, la berceuse et le mode muet mémorisé. Réserver la phrase musicale la plus reconnaissable à une transformation. Une note de plus à chaque stade. Mousse doit rester compréhensible en silence. Aucun rappel sonore quand le jouet est posé.

> Essayer les gestes sur le vrai écran de 1,54 pouce. Cible initiale de 10 images par seconde et réaction en moins de 150 ms. Ces objectifs restent à mesurer sur batterie.

## Retrouver son Mousse après une mise à jour

Le format actuel s’appelle **cactus-v7**. Le lecteur connaît aussi les versions 1 à 6. Les règles ci-dessous sont les conditions à vérifier avant de distribuer une version qui change la progression.

### Ce qu’on garde

**Son histoire.** Reprendre la naissance, l’âge écoulé, les journées partagées comme journées de soin déjà acquises, la dernière date comptée, le stade et les gestes appris. Garder ses goûts, sa graine aléatoire, ses besoins, son sommeil, sa tenue et le son. Un stade acquis reste acquis, quels que soient les prochains seuils.

**Ses affaires.** Conserver tout objet déjà gagné, porté ou en attente, y compris l’écharpe et la lanterne provenant de l’ancienne étagère. Garder l’ordre et les identifiants des anciens souvenirs en réserve. Les nouveaux droits s’ajoutent aux anciens. Conserver le ballon et le temps restant. Si l’ancien format ne dit pas si un ballon a déjà été gagné, afficher ×0 plutôt qu’un mystère.

**Les réserves.** Convertir un gâteau disponible en une part. Si la recharge est en cours, respecter sa fin puis passer au prochain matin de 6 h. Enregistrer ensemble le geste réussi, la dépense et le cadeau obtenu. Deux chargements successifs donnent exactement les mêmes réserves.

### Quand l’heure manque

La veille alimentée garde l’heure. Après une coupure, le jeu actuel propose quatre soleils et estime l’absence à huit heures. Pour la suite, conserver un temps de jeu qui ne recule jamais. Seule une horloge fiable permet de rattraper une longue absence. Garder la dernière date créditée. Une date de compilation récente ou plusieurs redémarrages rapprochés ne doivent donner ni anniversaire ni deuxième gâteau.

Le réglage manuel suffit pour jouer. Plus tard, le Mac pourra remettre l’heure à jour, proposer une mise à jour et expliquer les conditions de croissance à un adulte. Pas de connexion requise au réveil.

> Avant toute migration, garder une copie valide. Écrire la nouvelle partie séparément, vérifier son intégrité et la relire avant de la choisir. Si la conversion échoue, garder l’original intact et permettre le retour à la version précédente. Une sauvegarde inconnue ne doit jamais être remplacée par une naissance.

## Ce que je lancerais d’abord

### Une première version à observer

**En premier**, offrir un cycle complet. Voir une demande de boisson, comprendre le geste, recevoir une réponse, voir le pot frémir, puis découvrir la première branche après plusieurs retrouvailles. Faire fonctionner ce chemin sur la boîte, en silence et après une coupure.

**Dès le départ**, garder le sac, les deux réserves, les quatre jeux existants, les déguisements et le coucher. Préparer les cinq stades dans la sauvegarde. Le fruit peut arriver par mise à jour avant le cinquième mois. Différer le salut appris sur cinq jours, les variantes de jeux et la connexion au Mac si le premier geste manque encore de clarté.

### Une contre-lecture et quelques choix

J’ai demandé à **Claude Opus 5.5** de critiquer les règles du jeu et la première proposition du sac. Fable n’a pas pu répondre, faute de crédits disponibles. Opus a relevé le piège du gâteau qui revient trente minutes trop tard et a proposé le fruit offert par Mousse. Je retiens les deux idées.

J’écarte le doublement des journées après une absence. Les seuils allégés suffisent à rendre le fruit accessible le week-end. Je garde son idée de broder le plaid en reliant le motif au stade. Je laisse de côté l’album et les bobos. Le pansement suffit pour inventer une histoire.

### Trois essais avant d’ajouter quoi que ce soit

| Essai | Ce qu’on regarde | Si ça coince |
| --- | --- | --- |
| Sans explication | Sur trois présentations de la goutte, trouve-t-elle l’eau deux fois et voit-elle qu’il a bu ? | Agrandir le geste et la réponse du visage avant d’ajouter du texte. |
| Le lendemain | Après un gâteau à zéro, sait-elle quoi offrir tout de suite et ce qui reviendra demain ? | Revoir la baie et le lever du soleil. Essayer de retirer le ? si elle le croit cassé. |
| À la branche | Voit-elle seule la nouvelle patte et essaie-t-elle de lui taper dans la main ? | Faire tendre la patte vers elle et retarder la présentation du chapeau. |

> La meilleure question après quelques visites est « Qu’est-ce que tu veux me montrer, chez lui ? » Sa réponse dira ce qu’elle a envie de refaire. La durée de la séance ne le dira pas.
