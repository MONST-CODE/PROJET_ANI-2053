# Fiche du jeu : « Le Match du Quartier »

> Sujet AN2-J08, « Le match du quartier, en réseau ». Fiche arrêtée en S1 (semaine du 30/11/2026).
> Nom du jeu : **CALCIO**, choisi en S2 (13/12/2026, voir `journal/25P937.md`).

## But
Deux amis, chacun derrière sa machine, s'affrontent dans un match de quartier à cinq contre cinq, vu de dessus.
Chaque joueur commande son équipe un footballeur à la fois ; l'ordinateur tient les quatre autres.

## Règles
- Terrain de quartier vu de dessus, deux buts, deux équipes de cinq (un gardien et quatre joueurs de champ).
- Le match dure **deux mi-temps** de 3 minutes de jeu ; les équipes changent de côté à la mi-temps.
- Le joueur humain commande le footballeur actif : se déplacer, passer, tirer, tacler. Une touche donne
  la main au footballeur de son équipe le plus proche du ballon.
- Les coéquipiers et le gardien sont tenus par l'ordinateur : chacun garde son poste et suit le ballon.
- **Un arbitre tenu par l'ordinateur** siffle :
  - la **touche** quand le ballon sort sur un côté : l'équipe qui n'a pas touché le ballon en dernier relance ;
  - la **sortie de but** quand le ballon sort derrière un but sans y entrer ;
  - la **faute** quand un tacle touche le footballeur avant le ballon : **coup franc** à l'endroit de la faute ;
  - le **penalty** si cette faute a lieu dans la surface (S5, D20) ;
  - l'**engagement** au début de chaque mi-temps et après chaque but.

## Victoire et défaite
- À la fin de la deuxième mi-temps, l'équipe qui a marqué le plus de buts gagne ; l'autre perd.
- À égalité, le match est nul (décision à confirmer : nul accepté, ou tirs au but en extension).

## Le mode à deux
Deux joueurs **en réseau local** (voir `DECISIONS.md`, D1) : une machine accueille la partie et calcule
tout ; l'autre la rejoint par son adresse, affiche la partie et ne prédit que son propre footballeur.

## Contre la machine (S5)
Seul, le joueur affronte l'équipe Bleue tenue par l'ordinateur, sur cinq niveaux : Débutant, Amateur, Confirmé,
Expert, Légende. L'ordinateur a les mêmes gestes et la même vitesse que lui.

## Ce que le sujet J08 ajoute au minimum
- Des footballeurs animés selon leur direction : course, frappe, tacle, chute.
- Le sifflet, le choc du ballon, et les cris des spectateurs qui montent quand le ballon approche du but.
- Un arbitre tenu par l'ordinateur : fautes, coups francs, touches.
- Dix footballeurs et un ballon partagés en réseau, vingt fois par seconde, en n'envoyant que ce qui a changé.

## Rendu
2D vue de dessus, dessinée par NKCanvas ; texte par NKFont ; son par NKAudio ; réseau par NKNetwork.
Aucune autre bibliothèque pour la fenêtre, le dessin, le son ou le réseau.

## Commandes (S3, 20/12/2026)
- Courir : flèches, ou ZQSD sur un clavier AZERTY (les mêmes touches physiques que WASD en QWERTY).
- Depuis S5 : `Maj` sprint · `I` passe en l'air · tir et passes se chargent en tenant la touche · `P` plan de jeu · `T` / `G` consignes.
- `J` passe · `K` ou Espace tir · `L` tacle · `H` donner la main au footballeur le plus proche du ballon.
- `F5` couper le son · `F6` / `F7` baisser / monter le volume (enregistrés) · `F3` mesures · Échap pause.
- `F1` (ou `4` au menu) : « Comment jouer » ; seul, le match se met en pause (S5).
- `C` : caméra proche (avec un radar) ou terrain entier (S5).
- Le jeu donne le footballeur le mieux placé et retient 0,5 s un geste demandé trop tôt (S5, `effet/`, D18).
- Manette (S5, D19) : Croix ou A passe · Rond ou B en l'air, tacle en défense · Carré ou X tir · Triangle ou Y tacle ·
  L1 changer · R1 sprint · L2 / R2 consignes · Select plan · Start pause. Réglée toute seule, modifiable dans « Manettes ».
- `F11` : plein écran. La fenêtre s'agrandit aussi à la souris (S5).
- Le footballeur commandé porte un anneau et une flèche à la couleur de son équipe.
