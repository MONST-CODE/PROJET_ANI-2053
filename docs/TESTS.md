# Essais avec de vrais joueurs (S5)

> **État au 26/12/2026 : préparé, aucun testeur n'a encore joué.** Les fiches ci-dessous sont vides et le
> restent jusqu'aux vraies séances. On n'écrit ici que ce qu'on a vu et ce que le jeu a enregistré.

Attendu par la consigne : trois personnes hors de la classe, dont deux qui jouent ensemble ; ce qu'elles ont fait,
où elles ont hésité ; une correction qui en découle.

## Préparer
1. `jenga package --platform windows --type zip --config Debug --project JeuMeme` donne `dist/JeuMeme.zip` (6,8 Mo).
2. L'extraire sur les machines des testeurs, si possible des machines sans MSYS2 ni le kit.
3. Deux machines sur le même Wi-Fi. L'hôte autorise le jeu dans le pare-feu (réseaux privés).
4. Si l'on filme : faire signer `docs/ACCORD.md` avant.

## Mener la séance (15 minutes)
- Dire seulement : « C'est un match de foot à cinq contre cinq. Gagne le match. » Ne pas citer les touches.
- **Observer sans aider.** Si la personne demande : « Que ferais-tu si je n'étais pas là ? », et le noter.
- N'aider qu'après une minute de blocage complet, et l'écrire dans la fiche.
- À la fin, trois questions : qu'est-ce qui t'a gêné ? as-tu compris pourquoi l'arbitre sifflait ? tu rejouerais ?

| Séance | Qui | Mode |
| :--- | :--- | :--- |
| 1 | T1 et T2 ensemble | deux machines, hôte et invité |
| 2 | T3 | contre la machine : niveau 1, puis 3, puis celui de son choix |

Noter si la personne joue au clavier ou à la manette, et le modèle : c'est aussi un essai des manettes (D19).
Noter le score de T3 à chaque niveau : c'est la première vraie mesure de la difficulté. Noter aussi si
la jauge de tir est comprise sans explication.

## Ce qu'on regarde
1. Trouve-t-elle comment lancer une partie, et l'invité comment rejoindre ? En combien de temps ?
2. Sait-elle quel footballeur elle commande ? Le changement automatique l'aide-t-il ou la surprend-il ?
3. Tire-t-elle loin du ballon en croyant que la touche ne marche pas ?
4. Comprend-elle un coup franc, une touche, et le changement de côté à la mi-temps ?
5. Ouvre-t-elle « Comment jouer » (F1), et est-ce que cela suffit ?

Le jeu écrit une fiche par partie dans `seances/` : pressions de chaque touche, pressions sans effet, moment du
premier essai, plus longue immobilité, ouvertures de l'aide. `jamais` devant une touche veut dire qu'elle n'a pas
été trouvée. Ajouter ces fichiers au dépôt avec cette page. Ils ne contiennent ni nom ni adresse.

## Fiches (à remplir pendant la séance)

### T1
- Date, lieu, machine :
- Âge approximatif, habitude des jeux (jamais / parfois / souvent) :
- Ce qu'elle a fait :
- Où elle a hésité (moment, durée) :
- Aide donnée :
- Ses mots, tels quels :
- Fichier `seances/` :

### T2
- Date, lieu, machine :
- Âge approximatif, habitude des jeux :
- Ce qu'elle a fait :
- Où elle a hésité :
- Aide donnée :
- Ses mots :
- Fichier `seances/` :

### T3
- Date, lieu, machine :
- Âge approximatif, habitude des jeux :
- Ce qu'elle a fait :
- Où elle a hésité :
- Aide donnée :
- Ses mots :
- Fichier `seances/` :

## Ce qu'on en tire (après les séances)
- Hésitation la plus fréquente :
- Correction choisie, commit, et décision dans `DECISIONS.md` :
- Ce qu'on ne corrige pas, et pourquoi :
