# effet/ : notre touche

Ce dossier contient ce que nous avons **ajouté** au sujet : il se pose autour de `regles/`, sans la modifier.
`regles/` reste l'arbitre (score, sorties, fautes, mi-temps, chrono).

| Fichier | Rôle |
| :--- | :--- |
| `Equipes.h` | noms (surnoms inventés), numéros et qualités des dix footballeurs |
| `Tactique.h` | le plan de jeu : dispositif, consigne en attaque, consigne en défense |
| `Physique.h` | élan, freinage, sprint, endurance, chocs avec masses, rebonds |
| `Guidage.h` | du clavier, du stick ou de la croix aux huit directions (diagonales) |
| `Jeu.h` | le tout : jauge, conduite de balle, contrôle, tacle glissé, gardiens, partenaires, coups de pied arrêtés, penalty |
| `Prediction.h` | l'invité prédit son footballeur avec la même physique |
| `Reseau.h` | les deux messages de plus : plan de jeu, état |
| `Affichage.h/.cpp` | la jauge, les noms, l'écran « Plan de jeu » (le seul fichier qui touche au moteur) |

Tests : `tests/test_effet.cpp` (`Build/tests/test_effet detail` écrit les mesures).

Le jour où `regles/` aura sa propre IA des coéquipiers (membre A), il faudra choisir laquelle garder :
`Jeu::Decider` est l'endroit à brancher.
