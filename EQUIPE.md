# Équipe

Sujet : **AN2-J08, « Le match du quartier, en réseau »**. Répartition arrêtée en S1.

| Membre | Matricule | Rôle |
|---|---|---|
| SENAT (à compléter : nom complet) | À COMPLÉTER | membre A, « le terrain » |
| À COMPLÉTER (binôme) | À COMPLÉTER | membre B, « la tribune » |

## Modules et responsables

| Module | Responsable | Relecteur |
|---|---|---|
| `regles/` : match, entités (footballeur, gardien, ballon, arbitre), pas fixe | A | B |
| `regles/` : IA des coéquipiers, arbitre (touches, fautes, coups francs) | A | B |
| `reseau/` codec : instantanés et deltas, test des pertes | A | B |
| Sauvegarde et `FORMAT.md` | A | B |
| `reseau/` transport : NKNetwork, fil NKThreading, prédiction de l'invité, latence | B | A |
| `ecran/` : NKCanvas, animations, texte NKFont, menus NKGui | B | A |
| `son/` : NKAudio, sifflet, bruitages, foule | B | A |
| Livraison zip, `docs/TESTS.md`, vidéo | B | A |
| `tests/` | chacun ses tests | l'autre |

## Règles de travail
- Une branche par tâche ; fusion après relecture de l'autre membre.
- Le script `tests/lancer_tests` passe avant chaque fusion.
- Chaque membre pousse au moins un commit utile par semaine, au plus tard le samedi soir.
