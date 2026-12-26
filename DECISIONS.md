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
