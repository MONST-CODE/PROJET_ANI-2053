# Mesures

Chaque chiffre ici a été mesuré, jamais estimé. Pour chacun : la machine, la méthode, la date.
Les lignes brutes écrites par le jeu sont dans `mesures/` (une ligne par lancement).

## Machine du membre B (25P937)
- Processeur Intel Core i7-10875H (2,30 GHz), 31,6 Go de mémoire.
- Cartes graphiques NVIDIA Quadro RTX 3000 et Intel UHD Graphics (portable).
- Windows 11 Professionnel. Rendu NKCanvas **DirectX 11**.
- Construction **Debug** : le kit `BRUNO-NKCanvas` n'existe qu'en Debug-Windows. Les mesures de S6 se
  referont en Release.

## Comment le jeu mesure
- **Temps d'image** : dans `OnUpdate`, un `NkChrono` donne la durée entre deux images ; `MesureImage`
  (`ecran/Animation.h`, testée par `test_animation`) en tire la moyenne, le pire, et le nombre d'images au-delà
  de 16 ms et de 33 ms. La mesure repart à zéro au coup d'envoi : c'est le temps d'image **du match**.
- **Chargement** : durée du fil de chargement (six PNG, neuf WAV), puis durée de l'envoi à la carte graphique
  dans le fil du jeu (textures et préparation des glyphes de la police).
- **Octets/s** : les octets **utiles** comptés par `reseau/Transport` (nos messages, sans les en-têtes de
  NKNetwork ni d'UDP), moyennés sur chaque seconde de match.
- **Aller-retour** : l'invité envoie un ping par seconde avec son heure ; l'hôte le renvoie tel quel.
- Lancements : `JeuMeme seul --auto --mesure 1800`, et `JeuMeme hote --auto --mesure 4200` puis, 2 s
  après, `JeuMeme invite 127.0.0.1 --auto --mesure 3600`. `--auto` : un joueur automatique tient le clavier
  (il court vers le ballon, tire, passe, tacle et change de footballeur à intervalles fixes), pour que deux
  lancements jouent la même chose. `--f3` affiche ces mesures en jeu ; F3 aussi.

## S2-S3 : temps d'image (20/12/2026, membre B)

| Lancement | Images | Moyenne | Pire | > 33 ms |
| :--- | ---: | ---: | ---: | ---: |
| seul, 1 | 1 797 | 16,81 ms | 24,41 ms | 0 |
| seul, 2 | 1 797 | 16,82 ms | 25,15 ms | 0 |
| seul, 3 | 1 797 | 16,80 ms | 30,68 ms | 0 |
| hôte (60 s de match) | 3 602 | 16,84 ms | 19,18 ms | 0 |
| invité (60 s de match) | 3 568 | 16,88 ms | 24,83 ms | 0 |

- La moyenne colle à 16,7 ms : l'image est cadencée par l'écran (60 Hz). Le compteur « au-delà de 16 ms »
  (1 043 à 2 360 images) ne dit donc rien ici : une image de 16,8 ms est une image normale à 60 Hz.
  Il servira en Release, sur une machine plus faible.
- **Ce qu'on a corrigé grâce à la mesure** : avant le 20/12, la première image du match prenait
  **151 à 155 ms** (2 lancements), à cause de la police qui fabrique ses glyphes à la première demande de
  chaque taille. Ils sont maintenant fabriqués pendant l'écran de chargement : aucune image du match ne
  dépasse 33 ms (5 lancements ci-dessus). Voir D11.

## S4 : chargement dans un fil (20/12/2026, membre B)

| Lancement | Fil de chargement (6 PNG + 9 WAV) | Fil du jeu : textures + glyphes |
| :--- | ---: | ---: |
| seul 1 / 2 / 3 | 17,2 / 15,3 / 13,9 ms | 475,7 / 490,1 / 472,2 ms |
| hôte / invité | 13,9 / 14,6 ms | 462,4 / 459,1 ms |

- Sans la préparation des glyphes, l'envoi des textures seul prend 4,8 ms (2 lancements) : les ~465 ms
  restants sont les glyphes, payés une fois pendant l'écran « Chargement… » au lieu du coup d'envoi.

## S3 : réseau, instantané complet (20/12/2026, membre B, **boucle locale** 127.0.0.1)

| Sens | Mesuré | Calcul |
| :--- | ---: | :--- |
| hôte → invité | 2 787 o/s | 20 instantanés/s × 139 o = 2 780 o/s, plus les événements et les pongs |
| invité → hôte | 841 o/s | 60 messages d'entrées/s × 14 o = 840 o/s, plus un ping/s |

- Instantanés reçus par l'invité : 1 205 pour 3 621 pas joués (60,4 s) : 20 par seconde, **aucune perte**
  (boucle locale : on ne peut rien conclure sur les pertes d'un vrai réseau).
- Aller-retour mesuré par l'invité : **moyenne 37,5 ms, pire 54,0 ms** (59 pings). En boucle locale, ce n'est
  pas la latence d'un réseau : c'est l'attente des boucles. Le ping part à l'image suivante (jusqu'à 16,7 ms),
  le fil de NKNetwork tourne toutes les 16 ms de chaque côté, et le pong est lu à l'image suivante de l'invité.
  La vraie mesure sur deux machines reste à faire (S5-S6).
- Essai NKNetwork de S1 (`Essai_Reseau`, 20/12) : un message fiable et sa réponse en 314 ms, juste après la
  connexion, sur la même machine.

## S4 : fermeture brutale (20/12/2026, membre B, boucle locale, trois essais chacun)
Méthode : hôte et invité en match (joueurs automatiques), puis `Stop-Process -Force` sur l'un des deux après
8 s ; on chronomètre jusqu'à la fin du processus de l'autre (qui revient au menu, écrit ses mesures et quitte).

| Cas | Avant (délai du moteur seul) | Après (délai de silence de 3 s, D10) |
| :--- | ---: | ---: |
| hôte tué : l'invité s'en aperçoit en | 12 110 ms | 3 444 / 3 402 / 3 464 ms |
| invité tué : l'hôte s'en aperçoit en | 12 210 ms | 3 452 / 3 411 / 3 476 ms |
| l'invité quitte normalement (« au revoir ») | 3 286 ms (l'adieu n'arrivait pas) | l'hôte a fini avant le processus de l'invité, 3 fois sur 3 |

- Le message « au revoir » partait de `Transport::Arreter()` par un appel direct à NKNetwork et n'arrivait
  jamais : l'hôte attendait la fin du délai de silence. Il passe maintenant par le fil réseau, comme les autres
  messages (mesuré à 187-227 ms avant le dernier réglage, puis plus rapide que la fermeture de l'invité).
- **Ce qui est perdu** : le match en cours (score, temps de jeu) ; la sauvegarde de la partie est la tâche S4 du
  membre A, pas encore faite.
- **Ce qui ne l'est pas** : les réglages du son. Essai : volume 8 → 5 et son coupé (vraies touches F6, F6, F6,
  F5), processus tué ; au relancement, le journal dit `[Son] Reglages relus : volume 5/10, muet 1.`
  Le fichier est écrit à chaque changement (écriture dans `.tmp` puis remplacement).

## S4-S5 : le zip de test (26/12/2026, membre B)
Méthode : `dist/JeuMeme.zip` extrait dans un dossier vide, lancé avec un PATH réduit à `C:\Windows\System32` et
`C:\Windows` (ni MSYS2, ni le kit), hôte et invité sur la même machine. **Ce n'est pas encore une autre machine** :
cet essai-là reste à faire (S5-S6). Le disque de la machine était presque plein (environ 100 Mo libres).

| Quoi | Mesuré |
| :--- | :--- |
| Taille du zip / du programme (Debug) | 6,8 Mo / 21,1 Mo |
| DLL demandées hors de Windows | aucune (`objdump -p`) ; trois avant D12 |
| Mémoire en plein match, par processus (`Get-Process`, un relevé) | 155 et 163 Mo occupés, pic 166 et 172 Mo ; 264 et 305 Mo réservés |

Partie à deux par l'adresse de la carte réseau (192.168.43.161) au lieu de 127.0.0.1, deux lancements :

| Lancement | Images | Moyenne | Pire | > 33 ms | Aller-retour moyen / pire |
| :--- | ---: | ---: | ---: | ---: | ---: |
| 1, hôte | 1 084 | 16,74 ms | 19,39 ms | 0 | |
| 1, invité | 1 058 | 16,96 ms | **238,98 ms** | 2 | 40,5 / 50,9 ms |
| 2, hôte | 1 469 | 16,75 ms | 41,76 ms | 1 | |
| 2, invité | 1 458 | 16,74 ms | 42,74 ms | 1 | 37,8 / 51,5 ms |

- Même débit que le 20/12 : 2 738 o/s de l'hôte vers l'invité, 810 à 821 o/s dans l'autre sens.
- **Pas expliqué** : l'image de 239 ms de l'invité au lancement 1. Au lancement 2, le pire tombe au même moment chez
  l'hôte et chez l'invité (images 1 389 et 1 380), ce qui fait penser à la machine plutôt qu'au jeu. À remesurer
  avec de la place sur le disque avant d'écrire « aucune image au-delà de 33 ms » dans le rapport.
- Préparation des textures et des glyphes : 756 à 846 ms, contre 459 à 490 ms le 20/12. Même remarque.
- Trouvé en regardant la capture, pas par un test : l'hôte affichait `192.192.192.192`. `NkAddress::HostString()`
  du moteur répète le premier octet ; contourné dans `reseau/Transport.cpp`, correctif proposé dans `moteur/`.

## S5 : l'adversaire et la fenêtre (26/12/2026, membre B)
> Les scores de cette section et de la suivante datent d'AVANT `effet/` (D18) : ils ne décrivent plus le jeu actuel.

`Build/tests/test_adversaire detail` : matchs entiers de 6 minutes, joués sans écran. Le « joueur moyen » est un
**réglage supposé** (il réagit en 0,25 s), pas un vrai joueur : la difficulté réelle se verra aux essais de S5.

| Niveau | Joueur moyen contre lui, 20 matchs | Buts par match (moyen / machine) | Contre le niveau d'en dessous, 20 matchs |
| :--- | :--- | :--- | :--- |
| 1 Débutant | 20 victoires | 36,4 / 0,0 | |
| 2 Amateur | 20 victoires | 28,4 / 0,0 | 20 victoires |
| 3 Confirmé | 20 victoires | 7,4 / 0,2 | 20 victoires |
| 4 Expert | 10 victoires, 10 défaites | 2,9 / 2,6 | 20 victoires |
| 5 Légende | 2 victoires, 17 défaites | 1,2 / 4,8 | 20 victoires |

- Les scores des niveaux 1 et 2 sont très hauts parce qu'aucun gardien ne bouge encore (IA des coéquipiers,
  membre A). Il faudra relancer ce test, et sans doute régler les niveaux, quand elle existera.
- Fenêtre : 300 x 200 demandés donnent 854 x 480 de jeu ; agrandie, 1920 x 1009 ; F11, 1920 x 1080 puis retour à la
  taille et à la place d'avant.
- Fenêtre de l'hôte en cours de redimensionnement pendant toute une partie en boucle locale (3,9 s) : 223 images, la
  pire à 30,5 ms, aucune coupure.

## S5 : l'aide aux commandes et la mise en scène (26/12/2026, membre B)
Le même « joueur moyen » supposé, avec l'aide aux commandes (D16), 20 matchs par niveau :

| Niveau | Sans l'aide (victoires - défaites) | Avec l'aide | Buts par match avec l'aide |
| :--- | :--- | :--- | :--- |
| 1 Débutant | 20 - 0 | 20 - 0 | 44,8 / 0,0 |
| 2 Amateur | 20 - 0 | 20 - 0 | 36,3 / 0,0 |
| 3 Confirmé | 20 - 0 | 20 - 0 | 15,1 / 0,4 |
| 4 Expert | 10 - 10 | 18 - 2 | 9,1 / 1,2 |
| 5 Légende | 2 - 17 | 6 - 14 | 3,5 / 4,1 |

- L'aide rend donc le jeu plus facile. Les niveaux n'ont **pas** été durcis : la seule vraie partie enregistrée
  (humain, sans l'aide, niveau 1, 105 s) finit à 2 - 1, très loin des 36 buts du joueur simulé. À régler après les
  essais, avec de vrais scores.
- Temps d'image, joueur automatique, 1 297 images avec deux buts et leurs ralentis : moyenne 16,74 ms, pire 24,2 ms,
  aucune au-delà de 33 ms.
- Trois jeux ouverts en même temps : 21 à 23 images au-delà de 33 ms, pire 95 à 101 ms. À ne pas faire en mesurant.
- Réseau en boucle locale : hôte 696 images, pire 19,3 ms ; invité 656 images, pire 20,5 ms, 220 instantanés reçus.

## S5 : la physique et le plan de jeu de `effet/` (26/12/2026, membre B)
`Build/tests/test_effet detail` et `Build/tests/test_adversaire detail` : matchs entiers entre deux ordinateurs, sans écran.

**La jauge** (tireur seul à 11 m, sans gardien)

| Touche tenue | Départ du ballon | Hauteur au but |
| :--- | :--- | :--- |
| 4 pas (0,07 s) | 57 km/h | s'arrête avant le but |
| 22 pas (0,37 s) | 84 km/h | au sol |
| 44 pas (0,73 s) | 117 km/h | 6 cm |
| 60 pas (1 s, dans le rouge) | 133 km/h | 4,8 m : au-dessus (la barre est à 2 m) |

**Les consignes** (12 matchs par consigne, quatre joueurs de champ ; « avancée » : par rapport au milieu du terrain)

| Défense, quand l'autre a le ballon | Avancée de l'équipe | 2e joueur le plus près du ballon |
| :--- | ---: | ---: |
| Pressing haut | + 3,5 m | 3,7 m |
| Équilibre | + 0,7 m | 4,3 m |
| Bloc bas | - 1,6 m | 4,8 m |

| Attaque, quand on a le ballon | Écart vers les touches | Joueur le plus avancé, devant le ballon |
| :--- | ---: | ---: |
| Possession | 2,1 m | 5,9 m |
| Jeu direct | 2,5 m | 8,2 m |
| Par les ailes | 3,3 m | 7,5 m |

**Les matchs**
- Niveau 3 contre 3, 40 matchs : 16 victoires rouges, 13 bleues, 11 nuls ; 3,0 buts à 3,0. En moyenne 19 tirs,
  175 passes, 12 arrêts, 19 tacles réussis, 1,9 faute.
- Chaque niveau contre celui d'en dessous, 20 matchs : 16-2, 14-4, 12-4, 17-1 (victoires-défaites).
- Deux corps debout ne se rapprochent jamais à moins de 648 mm (contact à 660) ; vitesse maximale 172 mm par pas (10,3 m/s, tacle glissé).
- Prédiction de l'invité avec 10 pas de retard, seul et sans choc : 7 mm d'écart au pire.
- Réseau en boucle locale, 18 s : hôte pire image 33,8 ms (une au-delà de 33 ms), invité 18,7 ms ; 2,9 Ko/s de l'hôte
  vers l'invité, 1,05 Ko/s dans l'autre sens.

- Penalty (`test_effet detail`), 200 tirs par ligne : 142 buts (71 %) si le gardien parie, 105 (52 %) s'il part du bon côté,
  174 (87 %) du mauvais ; tirés par la machine de niveau 3, 122 (61 %). Un seul penalty sifflé en 20 matchs entre ordinateurs.
- Un match commencé par un penalty, 897 images : moyenne 16,9 ms, pire 18,5 ms, aucune au-delà de 33 ms.
- Avec une vraie manette USB branchée et lue à chaque image, contre le niveau 3 : 1 196 images, moyenne 16,8 ms, pire
  20,2 ms, aucune au-delà de 33 ms.

**Pas mesuré** : la difficulté pour un vrai joueur. Tous ces matchs opposent deux ordinateurs.
## S4 : fermeture brutale avec la sauvegarde (26/12/2026, membre A)
Machine du membre A (25P921) : PC portable sous Windows (64 bits), construction Debug.
Méthode : match contre la machine, `Stop-Process -Name JeuMeme -Force` pendant la première mi-temps,
puis relance du jeu et touche 1.

| Quoi | Relevé |
| :--- | :--- |
| Dernière sauvegarde avant l'arrêt | `partie_en_cours.txt`, 465 octets, pas 1500 (25 s de jeu), score 0-0 |
| Moment de l'arrêt | entre 25 et 30 s de jeu (la sauvegarde suivante, à 30 s, n'a pas été écrite) |
| Après la reprise | « Partie reprise », 25 s de jeu, score 0-0 |

- Ce qui est perdu : moins de 5 s de jeu, et l'élan des joueurs (`effet/` repart de corps arrêtés).
- Ce qui est gardé : le score, le temps de jeu, la mi-temps, les positions et le ballon.

## S5 : réseau, instantané delta (28/12/2026, membre A, **boucle locale** 127.0.0.1, trois lancements)
Même méthode que S3 : `JeuMeme hote --auto --mesure 4200`, puis 2 s après `JeuMeme invite 127.0.0.1 --auto --mesure 3600`.
Sans `partie_en_cours.txt`, pour que chaque match parte du coup d'envoi. Lignes brutes : `mesures/mesures_hote.txt`
et `mesures/mesures_invite.txt` (les trois dernières).

| Sens | S3, instantané complet | S5, delta (D23), lancements 1 / 2 / 3 |
| :--- | ---: | ---: |
| hôte → invité, reçu par l'invité | 2 787 o/s | 1 554 / 1 594 / 1 618 o/s |
| invité → hôte, envoyé par l'invité | 841 o/s | 1 078 / 1 078 / 1 078 o/s |

| Lancement | Images | Moyenne | Pire | > 33 ms | Aller-retour moyen / pire | Instantanés reçus / pas joués |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1, hôte | 3 560 | 16,81 ms | 63,45 ms | 18 | | |
| 1, invité | 3 566 | 16,72 ms | 111,07 ms | 5 | 40,5 / 82,2 ms | 1 193 / 3 585 |
| 2, hôte | 3 571 | 16,69 ms | 45,95 ms | 5 | | |
| 2, invité | 3 566 | 16,65 ms | 18,33 ms | 0 | 40,5 / 67,3 ms | 1 188 / 3 570 |
| 3, hôte | 3 578 | 16,69 ms | 39,81 ms | 2 | | |
| 3, invité | 3 567 | 16,69 ms | 35,74 ms | 2 | 36,4 / 50,5 ms | 1 190 / 3 579 |

- De l'hôte vers l'invité : 1 554 à 1 618 o/s au lieu de 2 787, soit **42 à 44 % de moins**. La simulation hors du jeu
  de D23 annonçait environ 1 600 o/s : c'est ce qu'on mesure.
- Toujours 20 instantanés par seconde (1 188 à 1 193 pour environ 3 580 pas), aucune perte en boucle locale.
- De l'invité vers l'hôte : 1 078 o/s au lieu de 841. Ce sens n'a pas changé avec le delta (les messages d'entrées
  ont pris un octet de plus en S5, voir Messages.h version 2).
- Hors du jeu (`tests/test_codec.cpp`, regles/ seules, un match entier) : 46,7 octets par instantané en moyenne au
  lieu de 139 ; avec 25 % de messages perdus et mélangés, chaque instantané lu est exact.
- **Pas expliqué** : des images au-delà de 33 ms (18 puis 5 puis 2 côté hôte), alors qu'il n'y en avait aucune
  en S2-S3. Elles diminuent d'un lancement à l'autre, et la préparation des textures et des glyphes prend 643 à 759 ms
  (459 à 490 ms le 20/12), comme au zip de test : cela fait penser à la machine plutôt qu'au delta. À remesurer
  machine au calme.
- L'hôte s'arrête vers 3 570 images au lieu de 4 200 : il quitte quand l'invité a fini ses 3 600.
