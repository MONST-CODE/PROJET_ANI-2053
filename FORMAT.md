# Formats des fichiers écrits par le jeu

## `partie_en_cours.txt` : la partie en cours (membre A, S4)

Écrit par `match::EcrireSauvegarde` (`regles/Sauvegarde.h`), relu par `match::LireSauvegarde`.
Testé par `tests/test_sauvegarde.cpp`.

**Quand.** Seul ou hôte, toutes les 5 s de jeu (`PAS_ENTRE_SAUVEGARDES` = 300 pas), à côté du dossier
`ressources/`. L'invité n'écrit rien : l'état appartient à l'hôte. Les lancements `--mesure` n'écrivent rien.

**Comment.** D'abord dans `partie_en_cours.txt.tmp`, puis l'ancien fichier est effacé et le `.tmp` prend
sa place. Un processus tué pendant l'écriture laisse donc l'ancienne partie. S'il est tué entre
l'effacement et le renommage, seul le `.tmp` reste : le jeu le relit, et l'empreinte dit s'il est complet.

**Reprise.** Au coup d'envoi suivant (seul ou hôte), un fichier valide d'un match inachevé remplace le
match neuf, et l'écran annonce « Partie reprise ». À la fin d'un match, le fichier est effacé.
Au pire, on perd les 5 dernières secondes de jeu.

**Ce qui n'est pas sauvegardé.** Seul l'état de `regles/` l'est (score, temps, positions, ballon).
`effet/` (membre B) repart d'un état neuf : footballeurs arrêtés, endurance pleine, jauges vides, ballon libre,
sans engagement. On perd donc l'élan du moment, pas le match.

### Contenu
Du texte, une clé par ligne, `cle=valeurs` séparées par des espaces. Toutes les valeurs sont des entiers ;
positions en millimètres, vitesses en millimètres par pas (60 pas par seconde), comme dans `Regles.h`.

```
# CALCIO : partie en cours
version=1
pas=300
periode=0
score=0 0
actif=4 9
dernier=-1
hasard=2053
ballon=0 0 0 0 0 0
arbitre=0 9000
joueur=0 -3000 -6000 0 0 0 0
...                          (une ligne par footballeur, 10 en tout)
joueur=9 15000 6000 0 0 8 0
empreinte=1727994421
```

| Clé | Valeurs | Bornes |
| :--- | :--- | :--- |
| `version` | numéro du format | doit valoir `VERSION_SAUVEGARDE` (1) |
| `pas` | pas joués depuis le coup d'envoi | 0 à 21 600 (deux mi-temps) |
| `periode` | 0 première mi-temps, 1 seconde, 2 terminé | 0 à 2 |
| `score` | buts de l'équipe 0, de l'équipe 1 | ≥ 0 |
| `actif` | footballeur commandé par chaque humain | 0 à 4, puis 5 à 9 |
| `dernier` | équipe qui a touché le ballon en dernier | -1 (personne), 0 ou 1 |
| `hasard` | état du générateur maison (entier signé 32 bits) | — |
| `ballon` | x y z vx vy vz | — |
| `arbitre` | x y | — |
| `joueur` | numéro x y vx vy direction action | numéro 0 à 9 ; direction 0 à 15 ; action 0 à 4 (Arret, Course, Frappe, Tacle, Chute) |
| `empreinte` | `Match::Empreinte()` de l'état écrit (signé 32 bits) | doit correspondre à l'état relu |

L'équipe de chaque footballeur n'est pas écrite : elle vient de son numéro (0 à 4 : équipe 0).
Les événements du dernier pas ne sont pas écrits : ils ne vivent que le temps d'un pas.

### Lecture
- Une ligne qui commence par `#` et une clé inconnue sont ignorées ; `\r\n` est accepté.
  On peut donc ouvrir le fichier, le lire, ajouter une note.
- Le fichier est **refusé en entier**, sans toucher au match, si : la version diffère, une clé manque,
  un footballeur manque ou apparaît deux fois, une valeur sort de ses bornes, ou l'empreinte ne correspond
  pas à l'état relu (fichier coupé, chiffre changé). Le jeu part alors d'un match neuf.
- Modifier une valeur à la main fait donc refuser le fichier : c'est voulu, l'empreinte le protège.

### Changer le format
Toute modification de la liste des clés ou de leur sens augmente `VERSION_SAUVEGARDE`. Une ancienne
sauvegarde est alors refusée : on perd au plus un match inachevé, jamais le jeu.

## `reglages_son.txt` : les réglages du son (membre B, S4)
Décrit dans `son/Ambiance.h` (`EcrireReglages`, `LireReglages`), testé par `test_son`.
