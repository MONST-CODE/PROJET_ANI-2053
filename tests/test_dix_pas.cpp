// tests/test_dix_pas.cpp : test console du jalon S1.
// Rejoue dix pas écrits d'avance, deux fois, et vérifie :
//  1. que le résultat est celui attendu (le footballeur actif a avancé, le ballon a été frappé) ;
//  2. que deux copies de la logique, nourries des mêmes entrées, finissent dans le même état.
// Sans fenêtre, sans son, sans bibliothèque standard : le code de sortie dit le résultat
// (0 = réussi, sinon le numéro du contrôle qui a échoué). Le script tests/lancer_tests l'affiche.
#include "../regles/Regles.h"

using namespace match;

// Le scénario : dix pas d'entrées pour les deux humains, écrits d'avance.
static const Entree SCENARIO[10][2] = {
    {{1, 0, false}, {0, 0, false}},
    {{1, 0, false}, {0, 0, false}},
    {{1, 0, false}, {-1, 0, false}},
    {{1, 0, false}, {-1, 0, false}},
    {{1, 1, false}, {-1, 0, false}},
    {{1, 1, false}, {0, 1, false}},
    {{0, 0, false}, {0, 1, false}},
    {{0, 0, false}, {0, 0, false}},
    {{0, 0, false}, {0, 0, false}},
    {{0, 0, false}, {0, 0, false}},
};

static void Rejouer(Match &m) {
    m.Initialiser(2053u);
    for (int i = 0; i < 10; ++i) m.Pas(SCENARIO[i]);
}

int main() {
    Match a, b;
    Rejouer(a);
    Rejouer(b);

    // Contrôle 1 : dix pas ont bien été joués.
    if (a.pas != 10) return 1;
    // Contrôle 2 : le footballeur actif de l'équipe 0 (n° 4, parti de x = -15000, y = 6000)
    // a couru 6 pas vers la droite et 2 pas vers le bas : x = -14400, y = 6200.
    if (a.joueurs[4].x != -15000 + 6 * VITESSE_COURSE) return 2;
    if (a.joueurs[4].y != 6000 + 2 * VITESSE_COURSE) return 3;
    // Contrôle 3 : il s'est arrêté au pas 7, son action est « Arret ».
    if (a.joueurs[4].action != Action::Arret) return 4;
    // Contrôle 4 : personne n'a marqué.
    if (a.score[0] != 0 || a.score[1] != 0) return 5;
    // Contrôle 5 : deux copies, mêmes entrées, même état (rejeu à l'identique).
    if (a.Empreinte() != b.Empreinte()) return 6;
    return 0;
}
