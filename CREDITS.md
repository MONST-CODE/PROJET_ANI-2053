# Crédits

Tout ce que l'équipe n'a pas fait elle-même, avec sa source.

## Outils
- NLOMO ONANA BRUNO et YOUBISSI NGATCHEUSSI DELYS
  
  'écriture de regles/Regles.h, des tests
  (test_dix_pas.cpp, test_passe_tir.cpp), des scripts de tests et de MatchQuartier.jenga
  (06/12 et 13/12/2026). Relu, compris et repris par l'équipe.
- YOUBISSI NGATCHEUSSI DAVID DELYS 25P921 : écriture de la fin du match, de l'arbitre
  (touches, corners, sorties de but, tacle et faute) et de tests/test_match_complet.cpp (du 14/12/2026 au 20/12/2026).
  Relu, testé et repris par l'équipe.

## Moteur
- Moteur Nkentseu et Jenga (Rihen) : kit fourni pour le projet.
- Kit complémentaire `BRUNO-NKSonReseau` (NKAudio, NKMedia, NKNetwork) : bibliothèques et en-têtes du même
  moteur Nkentseu (Rihen), construction du 27/09/2026, assemblés par le membre B le 20/12/2026
  (origine dans `BRUNO-NKSonReseau/KIT.txt`).

## Police
- **Inter** (Rasmus Andersson), licence SIL Open Font License 1.1 : embarquée dans NKFont
  (`NkEmbeddedFontId::Inter`), utilisée pour tout le texte du jeu. Aucun fichier de police ajouté au dépôt.

## Images et sons
- `ressources/planches/*.png` : fabriquées par notre programme `outils/fabrique_planches.cpp` (membre NLOMO ONANA BRUNO,
  20/12/2026). Aucune image venue d'ailleurs.
- `ressources/sons/*.wav` (sifflets, frappe, passe, tacle, chute, but, foule, musique du menu) : synthétisés par
  notre programme `outils/fabrique_sons.cpp` (membre NLOMO ONANA BRUNO, 20/12/2026). Aucun son venu d'ailleurs. mais nous aspirons pour une meilleurs immersion a le faire

## Bibliothèques liées dans le programme (26/12/2026, D12)
- **libstdc++ et libgcc** (GCC, Free Software Foundation) : GPL 3 avec la GCC Runtime Library Exception.
- **winpthreads** (projet mingw-w64) : licence MIT et BSD. Les trois viennent de MSYS2 (ucrt64).

## Données consultées (26/12/2026, D19)
- **SDL_GameControllerDB** (projet public) : les numéros de boutons de notre table de manettes (`manettes/Manette.h`)
  ont été comparés aux siens. Aucun fichier ni code repris.

## Inspiration (26/12/2026)
- La jauge de tir, le plan de jeu et la place des boutons sur la manette suivent les habitudes des jeux de football
  sur console. Aucun nom, image, son, menu ni code de ces jeux. Les surnoms des footballeurs sont inventés.

- Les mesures viennent toutes de lancements réels sur la machine du membre NLOMO ONANA BRUNO .

##  (membre A)
- l'écriture de la sauvegarde de la partie (`regles/Sauvegarde.h`,
  `tests/test_sauvegarde.cpp`, `FORMAT.md`, D21, sauvegarde et reprise dans `ecran/NkCanvasGUIApp.cpp`) et de D22.
  Relu, testé et repris par le membre A.


##  (membre A)
-écriture du codec delta (reseau/Codec.h, tests/test_codec.cpp, D23, envoi et réception dans ecran/NkCanvasGUIApp.cpp). Relu, testé et repris par le membre A. »