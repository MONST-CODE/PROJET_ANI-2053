# Décisions

Une décision par semaine au moins : le problème, deux options, le choix, la raison.

## D1 (S1, 06/12/2026) : jouer à deux en réseau local ou sur une même machine
- **Problème** : le minimum demande deux joueurs ; la consigne permet la même machine si le sujet s'y prête mal
  ou si le kit ne porte pas NKNetwork.
- **Option A** : réseau local par NKNetwork ; une machine accueille, l'autre rejoint par son adresse.
- **Option B** : deux joueurs sur une même machine, au même clavier.
- **Choix** : A, le réseau local.
- **Raison** : le sujet J08 est « en réseau » : « chacun derrière sa machine », « l'hôte calcule, l'invité affiche
  et ne prédit que son footballeur », et son point difficile est l'envoi de onze corps vingt fois par seconde.
  L'option B retirerait le cœur du sujet. Si NKNetwork manque au kit publié, on revient à B et on l'écrit ici.

## D2 (S1, 06/12/2026) : rendu 2D ou 3D
- **Problème** : un rendu 3D est tentant, mais le projet est « un jeu 2D sur le moteur » et le sujet dit « vu de dessus ».
- **Option A** : 3D par NKRenderer.
- **Option B** : 2D vue de dessus par NKCanvas, soignée (ombres, hauteur du ballon) et optimisée.
- **Choix** : B.
- **Raison** : respecter strictement la consigne ; garder le temps pour la logique, le réseau et les tests,
  qui portent la note.

## D3 (S1, 06/12/2026) : positions en entiers ou en flottants dans `regles/`
- **Option A** : `float`. **Option B** : entiers (millimètres).
- **Choix** : B.
- **Raison** : le rejeu doit être identique à l'octet près (même partie, mêmes entrées) ; les entiers ne dépendent
  ni du compilateur ni de la machine, et se quantifient sans perte pour le réseau.

## D4 (S2, 13/12/2026) : que fait le ballon qui sort du terrain, avant l'arbitre
- **Problème** : en S2, la passe et le tir envoient le ballon hors du terrain ; l'arbitre (touches, sorties de but)
  n'arrive qu'en S3. Sans règle, le ballon se perdait hors champ et les tests ne pouvaient plus rien vérifier.
- **Option A** : écrire tout de suite les touches et les sorties de but.
- **Option B** : fermer provisoirement le terrain par des murets : le ballon rebondit et perd la moitié de sa vitesse.
- **Choix** : B, pour S2 seulement.
- **Raison** : A demande l'arbitre complet (qui relance, d'où, quand le jeu reprend), prévu en S3 avec ses tests.
  B garde le ballon en jeu, se teste en trois lignes, et sera remplacé par l'arbitre sans toucher au reste :
  il ne vit que dans `Match::FaireRebondir()`. Un muret de quartier n'est d'ailleurs pas absurde pour le sujet ;
  on tranchera en S3 entre murets et touches, après l'avoir essayé à l'écran.

## D5 (S3, 20/12/2026) : murets ou touches
- **Problème** : D4 laissait ouvert le choix entre les murets provisoires et de vraies sorties de terrain.
- **Option A** : garder les murets (le ballon rebondit).
- **Option B** : l'arbitre : touche, corner, sortie de but, relancés par l'équipe qui n'a pas touché le ballon en dernier.
- **Choix** : B.
- **Raison** : le sujet demande un arbitre qui siffle « fautes, coups francs, touches ». Les murets enlevaient
  les touches. Tout tient dans `Match::VerifierSortie()` et `Match::Remettre()`, testés dans `test_match_complet`.

## D6 (S3, 20/12/2026) : durée du match
- **Problème** : il faut une durée fixe pour la mi-temps, la fin et le test d'un match entier.
- **Option A** : deux mi-temps de 3 minutes. **Option B** : deux mi-temps de 5 minutes.
- **Choix** : A, `PAS_PAR_MI_TEMPS` = 3 × 60 × 60 pas.
- **Raison** : une partie de quartier courte, qu'on peut rejouer plusieurs fois pendant les tests à deux en S5.
  La valeur est une seule constante : on la changera si les testeurs trouvent le match trop court.


## D7 (S2, prise en retard le 20/12/2026) : d'où viennent les images des footballeurs
- **Problème** : `ecran/` a besoin de planches (course, frappe, tacle, chute, dans quatre directions) pour deux
  équipes, deux gardiens et l'arbitre, avec une licence claire (`CREDITS.md`) et un jeu original.
- **Option A** : des planches libres trouvées en ligne. **Option B** : les fabriquer par un programme à nous,
  `outils/fabrique_planches.cpp`, qui dessine chaque pose et écrit les PNG par NKImage.
- **Choix** : B.
- **Raison** : aucune licence à vérifier, un style unique pour tous les corps, et une tenue de plus se fait en
  une ligne (`Tenue`). Le programme est déterministe : relancé, il redonne les mêmes fichiers. Même choix pour
  les sons (`outils/fabrique_sons.cpp`). Les images sont simples ; on pourra les retoucher en S5 si les
  testeurs ne distinguent pas les équipes.

## D8 (S3, 20/12/2026) : instantané complet ou delta sur référence acquittée
- **Problème** : le sujet veut « dix footballeurs et un ballon partagés vingt fois par seconde, en n'envoyant que
  ce qui a changé ». Il faut jouer à deux dès S3, avant que le codec delta (tâche S3 du membre A) existe.
- **Option A** : un instantané complet et sans perte (139 octets), vingt fois par seconde, en non fiable : un
  instantané perdu est remplacé 50 ms plus tard. **Option B** : attendre le delta.
- **Choix** : A maintenant ; le delta remplacera `EcrireInstantane` sans toucher au reste.
- **Raison** : mesuré (`MESURES.md`) : **2 787 o/s** de l'hôte vers l'invité, 841 o/s dans l'autre sens. C'est
  peu pour un réseau local, et cela fixe la référence : le delta devra faire mieux que 2 780 o/s utiles, mesure à
  l'appui. Chaque message d'entrées porte déjà le numéro du dernier instantané reçu : l'acquittement dont le
  delta aura besoin est en place.

## D9 (S3, 20/12/2026) : le kit n'a ni NKAudio ni NKNetwork
- **Problème** : D1 disait de revenir à une seule machine si NKNetwork manquait au kit. Il manque au kit
  `BRUNO-NKCanvas`, comme NKAudio.
- **Option A** : jouer sur une seule machine, sans son. **Option B** : compléter le kit avec ces modules, pris
  dans la même construction du moteur (27/09/2026), dans un second dossier `BRUNO-NKSonReseau`.
- **Choix** : B.
- **Raison** : on garde le cœur du sujet (le réseau) et le son qu'il exige, avec uniquement le moteur. Le
  complément vient de la même construction que le kit, ce qui évite un mélange de versions ; son origine est
  écrite dans `BRUNO-NKSonReseau/KIT.txt`. Le même montage (deux `useconfig`) servait déjà au chapitre 06.

## D10 (S4, prise en avance le 20/12/2026) : quand déclarer l'autre joueur parti
- **Problème** : essai de fermeture brutale : NKNetwork ne déclare un pair perdu qu'après 10 s (`kNkTimeoutMs`),
  mesuré à 12,1 s et 12,2 s. Pendant ce temps le match continue face à personne.
- **Option A** : attendre le moteur. **Option B** : un délai de silence propre au jeu : 3 s sans aucun message.
- **Choix** : B, `DELAI_SILENCE_S` = 3 s.
- **Raison** : en match, l'hôte reçoit 60 messages par seconde et l'invité 20 : trois secondes de silence, c'est au
  moins 60 messages perdus d'affilée. Mesuré ensuite entre 3,40 et 3,48 s (six essais). Le temps est ajouté avant
  la lecture des messages : une fenêtre qu'on déplace (boucle gelée) ne coupe pas la partie.

## D11 (S4, prise en avance le 20/12/2026) : quand fabriquer les glyphes de la police
- **Problème** : mesuré : la première image du match prenait 151 à 155 ms. La police Inter fabrique les glyphes
  d'une taille la première fois qu'on l'écrit, et le match emploie des tailles que le menu n'emploie pas.
- **Option A** : laisser faire (un à-coup au coup d'envoi). **Option B** : fabriquer pendant le chargement les
  glyphes de toutes les tailles du jeu.
- **Choix** : B.
- **Raison** : l'à-coup tombe au pire moment (le coup d'envoi), alors que pendant l'écran de chargement il ne gêne
  personne. Coût mesuré : environ 465 ms de plus au chargement ; plus aucune image du match au-delà de 33 ms.

## D12 (S4, 26/12/2026) : comment le jeu démarre sur une machine sans MSYS2
- **Problème** : `JeuMeme.exe` demandait `libstdc++-6.dll` et `libgcc_s_seh-1.dll` (qui demandent à leur tour
  `libwinpthread-1.dll`). Elles viennent de MSYS2 : chez un testeur, le jeu ne se serait pas ouvert.
- **Option A** : copier ces trois DLL dans le zip. **Option B** : les lier dans le programme (`-static`).
- **Choix** : B.
- **Raison** : rien à oublier dans le zip, et aucune chance de charger la mauvaise version trouvée dans le PATH.
  Coût mesuré : le programme passe de 18,5 à 21,1 Mo. `staticruntime()` de Jenga ne suffisait pas
  (`libwinpthread-1.dll` restait demandée). Vérifié avec `objdump` : il ne reste que des DLL de Windows.

## D13 (S5, prise en avance le 26/12/2026) : comment l'invité trouve l'adresse de l'hôte
- **Problème** : l'écran de l'invité dit « l'adresse s'affiche sur l'écran de l'hôte », mais l'hôte affichait
  « commande ipconfig ». Un testeur ne tapera pas ipconfig. Et la machine du membre B a trois adresses, dont deux
  de cartes virtuelles (WSL, Hyper-V).
- **Option A** : chercher les parties du réseau tout seul (diffusion). **Option B** : afficher l'adresse en grand.
- **Choix** : B.
- **Raison** : la diffusion est souvent bloquée par le Wi-Fi d'une école et par le pare-feu, et ajoute un message au
  protocole juste avant les essais. B tient dans `reseau/Adresses.h`, pur et testé : l'adresse la plus probable
  en grand, les autres en petit. À revoir si les testeurs se trompent en la tapant.

## D14 (S5, 26/12/2026) : comment l'ordinateur joue l'équipe bleue
- **Problème** : en mode seul, l'équipe bleue ne bougeait pas. On veut un adversaire, avec cinq niveaux.
- **Option A** : l'écrire dans `regles/`, avec l'IA des coéquipiers. **Option B** : un module à part, `ia/`, qui lit
  le match et rend une `Entree`, comme le clavier d'un deuxième joueur.
- **Choix** : B.
- **Raison** : l'ordinateur ne peut pas tricher (mêmes gestes, même vitesse que l'humain), `regles/` ne change pas,
  et l'IA des coéquipiers (membre A) s'ajoutera sans conflit. Le niveau ne change que son comportement : réaction,
  pauses, hésitation, mauvais choix, anticipation. Après son but, il laisse l'autre engager : sans cette règle, le
  meilleur niveau marquait 168 buts par match contre une équipe immobile.

## D15 (S5, 26/12/2026) : que montre une fenêtre agrandie
- **Problème** : agrandie, la fenêtre gardait le jeu à sa taille de départ dans un coin.
- **Option A** : montrer plus de terrain. **Option B** : agrandir tout le jeu, sans le déformer, avec des bandes si
  les proportions diffèrent (`NK_FIT_LETTERBOX` de NKCanvas).
- **Choix** : B.
- **Raison** : le terrain tient déjà en entier, il n'y a rien de plus à montrer, et en réseau les deux joueurs voient
  la même chose quelle que soit leur fenêtre. Taille minimale : 854 x 480 pixels de jeu.

## D16 (S5, 26/12/2026) : comment aider l'humain à commander son équipe (remplacée le jour même par D18)
- **Problème** : on ne tenait qu'un footballeur, souvent loin du ballon. Dans une partie jouée le 26/12 à 16 h 08
  (`seances/`), 15 tirs sur 22 n'ont rien fait, et ni la passe ni le changement n'ont servi une seule fois.
- **Option A** : changer `regles/` (portée du pied, ballon collé). **Option B** : une couche entre le clavier et la
  logique, `ia/Assistance.h`, qui rend une `Entree` ordinaire.
- **Choix** : B.
- **Raison** : le sujet demande « un footballeur à la fois », et B le respecte : le jeu donne le mieux placé, garde
  0,5 s un tir ou une passe demandés trop tôt, et fait arrêter la passe par celui qui la reçoit. `regles/` et le
  protocole ne changent pas. En réseau, l'hôte applique la même aide aux deux joueurs. Elle se coupe (pause, 4).
- **Limite** : les footballeurs que personne ne commande restent immobiles. C'est l'IA des coéquipiers (membre A).
- **Suite** : `ia/Assistance.h` a été retirée ; ses trois idées sont reprises dans `effet/Jeu.h` (D18).

## D17 (S5, 26/12/2026) : ce que montre la caméra
- **Problème** : le terrain entier à l'écran rend les footballeurs petits et l'action lointaine.
- **Option A** : garder le terrain entier. **Option B** : une caméra qui suit, avec un radar.
- **Choix** : B, et la touche `C` revient à A.
- **Raison** : toujours en 2D vue de dessus, mais 1,45 fois plus près. La caméra garde à l'écran le ballon et le
  footballeur commandé, et recule jusqu'au terrain entier s'ils sont loin l'un de l'autre. Le ralenti des buts et la
  pause n'existent que seul : à deux, arrêter l'hôte ferait croire à l'invité qu'il est parti.

## D18 (S5, 26/12/2026) : où mettre la physique, la jauge et le plan de jeu
- **Problème** : on voulait un vrai football (élan, chocs, jauge de tir, partenaires qui bougent, consignes), et le
  sujet ne le demande pas. `regles/` appartient au membre A et n'a rien de tout cela.
- **Option A** : l'écrire dans `regles/`. **Option B** : un dossier à part, `effet/`, qui se pose autour de `Match::Pas`.
- **Choix** : B.
- **Raison** : on voit d'un coup d'œil ce que nous avons ajouté, `regles/` reste l'arbitre et ne change pas d'une
  ligne. `effet/` donne leurs vitesses aux corps et au ballon, laisse `regles/` jouer son pas, puis règle la frappe et
  les chocs. Il reste pur (sauf `Affichage`) : `tests/test_effet.cpp` le vérifie sans écran.
- **Conséquences** : le protocole passe en version 2 (sprint, passe en l'air, plan, état) ; un ancien jeu ne peut pas
  rejoindre un nouveau. L'invité prédit avec `effet/Prediction.h` ; `reseau/Prediction.h` (S4) n'est plus appelée par le jeu.
- **À décider avec le membre A** : `effet/` fait bouger les partenaires et les gardiens, ce qui était prévu dans
  `regles/`. Si son IA arrive, il faudra choisir laquelle garder ; `Jeu::Decider` est l'endroit à brancher.

## D19 (S5, 26/12/2026) : comment jouer avec n'importe quelle manette
- **Problème** : le moteur numérote les boutons de toutes les manettes comme ceux d'une Xbox. Sur une PS4, Croix serait
  lue comme Rond ; sur un adaptateur PS1, tout serait mélangé.
- **Option A** : lire les manettes nous-mêmes avec DirectInput et la base de données de SDL. **Option B** : rester sur
  `NkGamepads()`, prendre ses valeurs brutes et les traduire avec une petite table à nous.
- **Choix** : B, dans un dossier à part, `manettes/`.
- **Raison** : le sujet n'autorise que le moteur. La table connaît 17 modèles (adaptateurs PS1 et PS2, PS3, PS4, PS5,
  Switch Pro, manettes USB) ; toutes les Xbox se règlent seules. Une manette inconnue reçoit la disposition la plus
  répandue, et le joueur peut lui montrer ses boutons un par un. Tout se change dans l'écran « Manettes ».
- **Essayé en vrai** : une manette USB `0079:0006`. Les autres modèles n'ont été essayés qu'avec une fausse manette
  (`--manette`), qui envoie ce que le moteur enverrait.
- **Défauts du moteur trouvés** : il échange la marque et le modèle, donc il montre aussi les Xbox deux fois (contourné
  dans `Manette.h`) ; et la croix des manettes autres que Xbox perd ses diagonales (pas de contournement : prendre le
  stick). La correction est proposée dans `moteur/NkWin32Gamepad-VidPid-Croix.diff`, pas appliquée.
- **Limites** : vibrations sur Xbox seulement ; une manette autre que Xbox branchée en plein match n'est vue qu'en pause.

## D20 (S5, 26/12/2026) : que devient une faute dans la surface
- **Problème** : `regles/` siffle un coup franc partout. À trois mètres du but, avec tout le monde devant, il ne vaut rien :
  défendre en fauchant devenait une bonne idée.
- **Option A** : garder le coup franc. **Option B** : un penalty, joué par `effet/`.
- **Choix** : B.
- **Raison** : `regles/` (membre A) ne change pas : elle siffle la faute et dit où, `effet/` regarde si c'est dans la
  surface. Le ballon va au point, à 4 m ; le meilleur tireur s'avance, les autres sortent. À cette distance un gardien
  n'a pas le temps de voir partir le ballon : il choisit un côté. Le joueur qui défend le choisit avec haut ou bas.
- **Réglé en mesurant** : le premier gardien arrêtait tout du bon côté (0 but sur 200). Voir `MESURES.md`.
- **À décider avec le membre A** : les tirs au but en cas d'égalité (notés « en extension » dans la fiche).

## D21 (S4, 26/12/2026) : comment sauvegarder la partie en cours
- **Problème** : l'essai de fermeture brutale du membre B (MESURES.md, S4) perd tout le match en cours.
- **Option A** : un fichier binaire, copie des octets de `Match`. **Option B** : un texte, une clé par ligne,
  protégé par l'empreinte de l'état.
- **Choix** : B (`regles/Sauvegarde.h`, `FORMAT.md`).
- **Raison** : A dépend du compilateur (alignement, taille des `enum`) et ne se lit pas ; B se relit à
  l'identique sur toute machine (vérifié par `test_sauvegarde` : la partie relue reste identique, pas après
  pas, jusqu'au coup de sifflet final), s'ouvre dans un éditeur, et l'empreinte (déjà là pour le rejeu)
  détecte un fichier coupé ou abîmé. Environ 430 caractères toutes les 5 s.
- **Limites** : seul `regles/` est écrit ; `effet/` (D18) repart d'un état neuf, sans engagement. La reprise
  est automatique au coup d'envoi suivant, sans question : un écran « reprendre ou non ? » toucherait les menus
  (membre B) juste avant les essais de S5. À revoir avec lui si les testeurs sont surpris.

## D22 (S4, 26/12/2026) : quelles règles du football le jeu applique
- **Problème** : « toutes les règles du football » comprennent le hors-jeu, les cartons, les fautes cumulées.
  Le sujet J08 demande « fautes, coups francs, touches » pour un 5 contre 5 de quartier.
- **Option A** : les règles du foot à 5 (futsal, foot de quartier), sans hors-jeu. **Option B** : ajouter le hors-jeu
  du football à 11.
- **Choix** : A.
- **Raison** : le foot à 5 et le futsal se jouent sans hors-jeu ; sur 40 m sur 20 m avec cinq joueurs, il couperait le
  jeu sans cesse. Déjà en place : passe, tir, but, touche, corner, sortie de but relancée par le gardien, faute sur tacle
  et coup franc, deux mi-temps avec changement de côté et vainqueur (`regles/`, `test_match_complet`) ; penalty, gardien
  qui prend le ballon à la main dans sa surface et le relance en 5 s au plus, adversaires écartés sur les arrêts de jeu
  (`effet/`, D18 et D20).
- **Pas fait, volontairement** : cartons, fautes cumulées, passe en retrait au gardien, tirs au but en cas d'égalité.

## D23 (S5, 28/12/2026) : comment n'envoyer que ce qui a changé
- **Problème** : le sujet demande d'envoyer « seulement les changements ». L'instantané complet (D8) fait 139 octets,
  20 fois par seconde : 2 780 octets/s utiles de l'hôte vers l'invité.
- **Option A** : un delta depuis l'instantané précédent. **Option B** : un delta depuis le dernier instantané que
  l'invité a **acquitté** (`MessageEntrees::instantaneRecu`, déjà en place depuis S3).
- **Choix** : B (`reseau/Codec.h`, message `InstantaneDelta`, protocole version 3).
- **Raison** : avec A, un seul message perdu rend tous les suivants illisibles. Avec B, l'invité a toujours la
  référence : un message perdu est simplement remplacé par le suivant. Sans référence commune (début du match,
  invité en retard de plus de 32 instantanés), l'hôte renvoie l'instantané complet.
- **Forme** : l'état vu comme 76 nombres ; un masque de 10 octets dit lesquels ont changé ; chaque changement est une
  différence écrite en 1 octet le plus souvent. Sans perte : l'invité retrouve la même `Empreinte()` que l'hôte.
- **Mesuré** (`tests/test_codec.cpp`, regles/ seules, un match entier) : 46,7 octets par instantané en moyenne ;
  avec 25 % de messages perdus et mélangés, chaque instantané lu est exact. Avec `effet/` (dix footballeurs qui
  bougent, accusé reçu 100 ms plus tard), simulation hors du jeu : 79,9 octets en moyenne, 124 au pire, soit
  environ 1 600 octets/s au lieu de 2 780. **Reste à mesurer dans le vrai jeu**, hôte et invité (MESURES.md).
- **Si ce n'est pas assez** : écrire la différence avec la position prédite (position + vitesse) au lieu de la position
  de la référence ; la plupart des changements tiendraient alors en zéro.

