# PROJET_ANI-2053
C++ , NKENTSEU , JENGA

* ##  IDENTITER DU JEU ET COMPREHENSION TERRE A TERRE DE CE DERNIER 

Sur la Plateforme Notre Jeu es le Jeu Numero 8 et es nommmer  **"Le match du quartier, en réseau"** Il consiste a developer un jeu de football unique  cinq contre cinq sur un terrain de quartier vu de dessus ; deux joueurs en réseau commandent chacun son équipe, un footballeur à la fois, et l'ordinateur tient les autres. Le match dure deux mi-temps.

* ### CONSTRUIRE ET LANCER

- **Kit** : `BRUNO-NKCanvas` (construit le 2026-10-01, jenga 2.8.0, Debug-Windows) complété par
  `BRUNO-NKSonReseau` (NKAudio, NKMedia, NKNetwork de la même construction du moteur, 27/09/2026 ; voir
  `BRUNO-NKSonReseau/KIT.txt` et `DECISIONS.md` D9). Testé avec jenga 2.8.18 et clang++ (MSYS2 ucrt64).
- **Construire** : `jenga build` à la racine du dépôt. Le jeu sort dans `Build/Bin/Debug-Windows/JeuMeme/`.
- **Lancer les tests** : `tests\lancer_tests.bat` sous Windows, `bash tests/lancer_tests.sh` sous Linux ou Git Bash.
- **Lancer le jeu** : `jenga run JeuMeme`, ou `Build\Bin\Debug-Windows\JeuMeme\JeuMeme.exe` depuis la racine
  (le jeu cherche `ressources/` dans le dossier courant et ses parents).
  - Menu : `1` jouer contre la machine (niveaux 1 à 5, 0 pour l'entraînement), `2` accueillir une partie (hôte), `3` rejoindre (taper l'adresse affichée
    par l'hôte), `4` comment jouer, `5` manettes. Ou les flèches et Entrée.
  - Direct : `JeuMeme machine 3` (niveau 1 à 5), `JeuMeme seul`, `JeuMeme hote`, `JeuMeme invite 192.168.1.12` (port UDP 7853, à autoriser dans le
    pare-feu de l'hôte).
  - Touches : flèches ou ZQSD (WASD en QWERTY) pour courir, Maj sprint, `J` passe, `I` passe en l'air, `K` ou Espace tir (tenir pour charger la jauge), `L` tacle,
    `P` plan de jeu, `T` consigne en attaque, `G` consigne en défense, `H` changer de
    footballeur, `F5` couper le son, `F6`/`F7` volume, `F3` mesures, `F11` plein écran, `C` caméra proche ou terrain entier, Échap pause.
  - Penalty : une faute dans la surface. Haut ou bas choisit le côté, pour tirer comme pour faire plonger son gardien (D20).
    Pour l'essayer : `JeuMeme machine 3 --penalty 0` (Rouges) ou `1` (Bleus).
  - Manettes : de la PS1 (adaptateur USB) à la PS5, Xbox, USB. Croix ou A passe, Rond ou B en l'air (tacle en défense), Carré ou X tir,
    Triangle ou Y tacle, L1 changer, R1 sprint, L2 et R2 consignes, Select plan, Start pause. Tout se change dans `5` manettes (D19).
  - Mesures : `JeuMeme seul --auto --mesure 1800` joue seul 1 800 images et écrit `mesures/` (voir `MESURES.md`).
- **Zip pour jouer ailleurs** : `jenga package --platform windows --type zip --config Debug --project JeuMeme` donne
  `dist/JeuMeme.zip`, sans rien à installer (Windows 10 ou 11, 64 bits). Essais avec des joueurs : `docs/TESTS.md`.
- **Refaire les images et les sons** : `jenga build`, puis lancer `Outil_Planches` et `Outil_Sons` depuis la racine.
- Vidéo : à venir (S6).
- Documents : `docs/FICHE.md` · `EQUIPE.md` · `DECISIONS.md` · `MESURES.md` · `CREDITS.md` · `journal/`

* ### ROADMAP 

# 📅 Plan de développement semaine par semaine (Sujet J08)

> **⚠️ Rappel hebdomadaire obligatoire :**  
> Chaque semaine, **chaque membre** doit pousser au moins **un commit utile** ($\ge 10$ lignes de code ou de document), au plus tard le **samedi soir**. Le journal seul ne suffit pas.

---

## 🛠️ S1 (du lundi 30/11 au dimanche 06/12) : Poser les fondations

**🎯 Attendus :**
* `docs/FICHE.md`, `EQUIPE.md`
* Le mode à deux décidé, avec sa raison (`DECISIONS.md`)
* Jenga qui construit chez chaque membre
* Les objets de la logique existent et le test console rejoue dix étapes

| Jour | Membre A | Membre B |
| :--- | :--- | :--- |
| **Mar 01/12** | • Confirmer le sujet **J08** sur le portail (avant mer. 12 h) ✅.<br>• Créer le dépôt public, ajouter l’autre en collaborateur, déclarer le dépôt sur le portail ✅.<br>• Déclarer son adresse de commit (`git config user.email`). | • Déclarer son adresse de commit (`git config user.email`).<br>• Ouvrir le kit et vérifier l'existence de `NKNetwork`, `NKAudio`, `NKThreading`, `NKFont` (en-têtes, exemples).<br>• Noter la version du kit. |
| **Mer 02/12** | • Configurer l'espace Jenga : `.jenga` du jeu (chemins depuis `%{wks.location}`), une cible console `tests` et une cible fenêtre `jeu`.<br>• Construire chez soi. | • Construire chez soi.<br>• Faire un petit essai `NKNetwork` : deux programmes qui s’envoient un message sur la même machine. |
| **Jeu 03/12** | • Créer `regles/` : `Entite`, `Footballeur`, `Gardien`, `Ballon`, `Arbitre`, `Match` (pas fixe, entiers, hasard maison). | • Rédiger `docs/FICHE.md` (nom original, règles, victoire, défaite, mode à deux, ajouts de J08).<br>• Rassembler/commencer les planches d’images et la police avec leurs licences $\rightarrow$ `CREDITS.md`. |
| **Ven 04/12** | • Écrire le test console : dix pas rejoués (mêmes entrées $\rightarrow$ même état, vérifié).<br>• Rédiger `DECISIONS.md` **D1** : mode à deux en réseau local (ou même machine si `NKNetwork` manque), deux options, choix, raison. | • Remplir `EQUIPE.md` à deux. |
| **Sam 05/12** | • Rédiger `README.md` (but en 3 lignes, construire, lancer, version du kit).<br>• Remplir le Journal S1.<br>• Tout pousser. | • Remplir le Journal S1.<br>• Tout pousser.<br>• Vérifier sur GitHub que chaque commit porte bien la bonne adresse e-mail. |
| **Dim 06/12** | *Filet de sécurité seulement.* | *Filet de sécurité seulement.* |

---

## 🖥️ S2 (du lundi 07/12 au dimanche 13/12) : Voir la logique à l’écran

**🎯 Attendus :**
* La fenêtre montre l’état réel de la logique
* Entrées branchées
* Une première animation et le texte affiché dans sa police
* Première mesure du temps d’image par chaque membre

* **Membre A :**
  * Déplacements, passe, tir, ballon (frottement, rebonds sur les bords).
  * Changement de footballeur.
  * File d’événements.
  * Tests du scénario « passe, tir ».
* **Membre B :**
  * Créer `ecran/` : terrain vu de dessus, footballeurs et ballon dessinés depuis l’état de la logique.
  * Brancher entrées clavier $\rightarrow$ entrées de la logique.
  * Animation de course chargée depuis une planche.
  * Affichage du score et du chrono avec la police (gestion des accents).
  * Implémenter la mesure du temps d’image.
* **Les deux :**
  * Chacun prend sa mesure du temps d’image sur sa machine $\rightarrow$ `MESURES.md`.
  * Rédiger une décision dans `DECISIONS.md` (ex. pas fixe 60 ou 30 Hz ; entiers ou flottants).

---

## ⚽ S3 (du lundi 14/12 au dimanche 20/12) : Le match complet, et à deux

> 💡 *Note : C’est la semaine la plus lourde. Commencer le réseau dès S2 si possible.*

**🎯 Attendus :**
* Logique complète (victoire, défaite, score) vérifiée par les tests
* Son branché sur les événements
* Deux copies de la logique qui restent identiques
* Une première partie à deux en réseau

* **Membre A :**
  * Arbitre (touches, fautes, coups francs, engagements), mi-temps, fin de match.
  * IA des coéquipiers.
  * Test « deux copies, mêmes entrées, même état ».
  * Codec instantané + delta, avec son test de pertes.
* **Membre B :**
  * Transport `NKNetwork` (accueillir / rejoindre par adresse), entrées de l’invité vers l’hôte, instantanés vers l’invité, dans un fil (`thread`).
  * Créer `son/` : sifflet, frappe, tacle, chute, but, foule qui monte près du but.
  * Animations : frappe, tacle, chute.
* **Les deux :**
  * Jouer la première vraie partie à deux sur deux machines.
  * Rédiger une décision dans `DECISIONS.md` (ex. « delta sur référence acquittée » contre « instantané complet », avec les octets/s mesurés).

---

## 💾 S4 (du lundi 21/12 au dimanche 27/12 — Jalon léger) : Ne rien perdre

> 🎄 *Attention Noël : pousser tôt dans la semaine.*

**🎯 Attendus :**
* Sauvegarde et reprise avec numéro de version et essai de la fermeture brutale
* Le fil de travail (`threading`) opérationnel
* Une décision argumentée

* **Membre A :**
  * Sauvegarde de la partie (état complet + graine + pas), réglages, meilleurs scores.
  * Sauvegarde auto toutes les 5–10 s (écriture temporaire puis renommage atomique).
  * Rédiger `FORMAT.md`.
  * Écrire le test « relue à l’identique ».
* **Membre B :**
  * Chargement des planches et des sons dans un fil (l’image ne doit pas figer).
  * Prédiction du footballeur de l’invité et correction.
  * Réglages du son (volume, coupure) enregistrés.
* **Les deux :**
  * Essai de fermeture brutale (tuer le processus en plein match, relancer, noter ce qui est perdu) $\rightarrow$ `MESURES.md`.

---

## 🎮 S5 (du lundi 28/12 au dimanche 03/01 — Jalon léger) : De vrais joueurs

> 🎆 *Attention Nouvel An : pousser au plus tard le **samedi 2 janvier**.*

**🎯 Attendus :**
* Trois personnes hors de la classe y jouent, dont deux ensemble
* `docs/TESTS.md` décrit ce qu’elles ont fait et où elles ont hésité
* Une correction en découle

* **Tâches communes :**
  * Préparer un `.zip` de test.
  * Faire jouer les testeurs et **observer sans aider**, en notant les hésitations (ex. changer de footballeur ? comprendre une faute ?).
  * Rédiger `docs/TESTS.md` de manière honnête et datée.
  * Commiter une correction qui découle des retours (et ajouter une décision dans `DECISIONS.md`).
  * Demander l’**accord écrit** des personnes filmées pour la vidéo finale.

---

## 🚀 S6 (du lundi 04/01 au dimanche 10/01) : Livrer

**🎯 Attendus :**
* Zip *Release* lancé sur une autre machine
* Mesures finales (latence comprise)
* Vidéo, rapport, étiquette `v1.0`

| Jour | Tâches |
| :--- | :--- |
| **Lun 04 – Mar 05** | • Générer le build **Release** et créer le `.zip`.<br>• Faire un essai sur une machine qui n’a pas servi au développement.<br>• Vérifier la liste des dépendances. |
| **Mer 06** | • Effectuer les mesures finales sur la machine de chaque membre : temps d’image moyen et pire, temps de chargement, mémoire, latence, octets/s ($\rightarrow$ `MESURES.md`). |
| **Jeu 07 – Ven 08** | • Rédiger `RAPPORT.md` (6 pages : ce qui marche, ce qui ne marche pas, mesures, part de chaque membre).<br>• Tourner la vidéo (3–5 min) : `git log -1` dans un terminal, une partie à deux sur deux machines, puis chacun présente sa part.<br>• Ajouter le lien de la vidéo dans le `README.md`. |
| **Sam 09** | • Publier la **Release GitHub `v1.0`** avec le `.zip` et l’étiquette `v1.0`.<br>• Remplir le Journal S6.<br>• Tout pousser. |
| **Dim 10** | *Filet de sécurité.* **Fermeture définitive à 23 h 59.** |

---

## 🎓 Après la livraison : La soutenance *(date à venir)*

* **Format :** 10 minutes par membre :
  1. Lancer le build livré.
  2. Faire sur place une modification demandée dans son propre module.
  3. Répondre à deux questions sur ses commits.
  4. Expliquer le code du moteur que son module appelle.
* **Préparation :**
  * Relire ses propres commits.
  * Réviser les en-têtes `NKNetwork` / `NKCanvas` / `NKAudio` utilisés dans le projet.
