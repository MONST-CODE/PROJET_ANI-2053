// tests/test_adversaire.cpp : l'ordinateur joue sans tricher, et chaque niveau bat le précédent
// (membre B, S5). Le code de sortie donne le numéro du contrôle qui a échoué.
// `test_adversaire detail` écrit les scores (pour MESURES.md).
#include "../ia/Adversaire.h"
#include <stdio.h>

using namespace match;
using ia::Adversaire;

struct Bilan { i32 buts[2] = {0, 0}; i32 victoires[2] = {0, 0}; };

static void UnMatch(i32 rouge, i32 bleu, u32 graine, Bilan &b) {
    Match m; m.Initialiser(graine);
    effet::Jeu j;
    j.qualite[0] = (float)ia::LeNiveau(rouge).qualite / 100.f;
    j.qualite[1] = (float)ia::LeNiveau(bleu).qualite / 100.f;
    j.Preparer(m, graine * 31u + 7u);
    Adversaire a[2];
    a[0].Preparer(ia::LeNiveau(rouge), 0, graine * 7u + 1u);
    a[1].Preparer(ia::LeNiveau(bleu), 1, graine * 13u + 5u);
    effet::Commande c[2];
    while (m.periode != Periode::Termine) {
        c[0] = a[0].Jouer(m, j); c[1] = a[1].Jouer(m, j);
        j.Pas(m, c);
        if (j.reprise.type == effet::Arret::Engagement && j.reprise.depuis == 0) j.Placer(m);    // comme après le ralenti
    }
    b.buts[0] += m.score[0]; b.buts[1] += m.score[1];
    if (m.Vainqueur() >= 0) ++b.victoires[m.Vainqueur()];
}

constexpr i32 MATCHS = 20;

// Chaque niveau contre celui d'en dessous, dix fois dans chaque équipe.
static i32 ControlerProgression(bool detail) {
    for (i32 n = 2; n <= ia::NB_NIVEAUX; ++n) {
        Bilan aller, retour;
        for (i32 k = 0; k < MATCHS / 2; ++k) {
            UnMatch(n, n - 1, (u32)(k + 1), aller);
            UnMatch(n - 1, n, (u32)(k + 101), retour);
        }
        const i32 fort = aller.victoires[0] + retour.victoires[1], faible = aller.victoires[1] + retour.victoires[0];
        const i32 pour = aller.buts[0] + retour.buts[1], contre = aller.buts[1] + retour.buts[0];
        if (detail) printf("niveau %d contre %d : %d victoires, %d defaites, %.1f buts a %.1f par match\n", n, n - 1, fort, faible, pour / (double)MATCHS, contre / (double)MATCHS);
        if (fort <= faible || pour <= contre) return 10 + n;
    }
    return 0;
}

// À niveau égal, aucune équipe n'est nettement avantagée.
static i32 ControlerEquite(bool detail) {
    Bilan b;
    for (i32 k = 0; k < 2 * MATCHS; ++k) UnMatch(3, 3, (u32)(k + 1), b);
    if (detail) printf("niveau 3 contre 3 : %d victoires rouges, %d bleues, %.1f buts a %.1f par match\n", b.victoires[0], b.victoires[1],
                       b.buts[0] / (2. * MATCHS), b.buts[1] / (2. * MATCHS));
    return b.victoires[0] > 2 * b.victoires[1] + 3 || b.victoires[1] > 2 * b.victoires[0] + 3 ? 21 : 0;
}

// Il ne demande que ce qu'un clavier peut demander, et ne change pas le match en le lisant.
static i32 ControlerSansTriche() {
    Match m; m.Initialiser(9u);
    effet::Jeu j; j.Preparer(m, 9u);
    Adversaire a; a.Preparer(ia::LeNiveau(5), 1, 9u);
    effet::Commande c[2];
    for (i32 k = 0; k < 3000; ++k) {
        const u32 avant = m.Empreinte();
        c[1] = a.Jouer(m, j);
        if (m.Empreinte() != avant) return 41;
        if (c[1].dx < -1 || c[1].dx > 1 || c[1].dy < -1 || c[1].dy > 1) return 42;
        if ((c[1].tir ? 1 : 0) + (c[1].passe ? 1 : 0) + (c[1].lob ? 1 : 0) + (c[1].tacle ? 1 : 0) > 1) return 43;
        j.Pas(m, c);
    }
    if (ia::LeNiveau(0).nom != ia::LeNiveau(1).nom || ia::LeNiveau(99).nom != ia::LeNiveau(5).nom) return 44;
    return 0;
}

int main(int argc, char **) {
    const bool detail = argc > 1;
    if (i32 r = ControlerSansTriche()) return r;
    if (i32 r = ControlerEquite(detail)) return r;
    if (i32 r = ControlerProgression(detail)) return r;
    return 0;
}
