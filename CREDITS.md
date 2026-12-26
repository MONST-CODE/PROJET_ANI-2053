# Crédits

Tout ce que l'équipe n'a pas fait elle-même, avec sa source.

## Outils
- moi et mon coequipiers
  
  'écriture de regles/Regles.h, des tests
  (test_dix_pas.cpp, test_passe_tir.cpp), des scripts de tests et de MatchQuartier.jenga
  (06/12 et 13/12/2026). Relu, compris et repris par l'équipe.
- YOUBISSI NGATCHEUSSI DAVID DELYS 25P921 : écritUure de la fin du match, de l'arbitre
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
- `ressources/planches/*.png` : fabriquées par notre programme `outils/fabrique_planches.cpp` (membre B,
  20/12/2026). Aucune image venue d'ailleurs.
- `ressources/sons/*.wav` (sifflets, frappe, passe, tacle, chute, but, foule, musique du menu) : synthétisés par
  notre programme `outils/fabrique_sons.cpp` (membre B, 20/12/2026). Aucun son venu d'ailleurs.

## Bibliothèques liées dans le programme (26/12/2026, D12)
- **libstdc++ et libgcc** (GCC, Free Software Foundation) : GPL 3 avec la GCC Runtime Library Exception.
- **winpthreads** (projet mingw-w64) : licence MIT et BSD. Les trois viennent de MSYS2 (ucrt64).
