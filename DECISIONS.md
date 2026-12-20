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

