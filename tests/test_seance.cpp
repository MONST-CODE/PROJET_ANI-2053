// tests/test_seance.cpp : la fiche d'une séance d'essai compte juste (membre B, S5).
// Le code de sortie donne le numéro du contrôle qui a échoué.
#include "../ecran/Seance.h"

using namespace match;
using ecran::Seance;
using ecran::Commande;

// La fiche branchée sur la vraie logique : un tir au ballon compte, un tir loin du ballon est
// noté « sans effet ».
static i32 ControlerTirs() {
    Match m; m.Initialiser(1u);
    Seance s;
    Footballeur &f = m.joueurs[m.actif[0]];
    m.ballon.x = f.x; m.ballon.y = f.y;            // ballon au pied
    Entree e[2];
    e[0].tir = true;
    s.Entree(e[0]); m.Pas(e); s.Evenements(m.evenements, m.nbEvenements, 0);
    e[0].tir = false;
    for (i32 k = 0; k < 30; ++k) { s.Entree(e[0]); m.Pas(e); s.Evenements(m.evenements, m.nbEvenements, 0); }
    e[0].tir = true;                                // le ballon est loin maintenant
    s.Entree(e[0]); m.Pas(e); s.Evenements(m.evenements, m.nbEvenements, 0);
    if (s.pressions[(i32)Commande::Tir] != 2 || s.effets[(i32)Commande::Tir] != 1) return 1;
    if (s.SansEffet(Commande::Tir) != 1) return 2;
    if (s.premierPas[(i32)Commande::Tir] != 0) return 3;
    if (s.premierPas[(i32)Commande::Changer] != -1) return 4;   // jamais trouvée
    return 0;
}

// Une faute porte l'équipe de la victime : elle se compte chez celui qui a taclé, pas chez l'autre.
static i32 ControlerFautes() {
    Match m; m.Initialiser(1u);
    Footballeur &f = m.joueurs[m.actif[0]], &v = m.joueurs[m.actif[1]];
    v.x = f.x; v.y = f.y;
    m.ballon.x = f.x + 5000; m.ballon.y = f.y;
    Entree e[2];
    e[0].tacle = true;
    m.Pas(e);
    if (m.Compter(TypeEvenement::Faute) != 1) return 11;
    Seance rouge, bleu;
    rouge.Evenements(m.evenements, m.nbEvenements, 0);
    bleu.Evenements(m.evenements, m.nbEvenements, 1);
    if (rouge.fautesCommises != 1 || rouge.effets[(i32)Commande::Tacle] != 1) return 12;
    if (bleu.fautesCommises != 0 || bleu.effets[(i32)Commande::Tacle] != 0) return 13;
    return 0;
}

static i32 ControlerImmobilite() {
    Seance s;
    Entree rien, court; court.dx = 1;
    for (i32 k = 0; k < 120; ++k) s.Entree(rien);
    s.Entree(court);
    for (i32 k = 0; k < 60; ++k) s.Entree(rien);
    if (s.premierMouvement != 120) return 21;
    if (s.plusLongImmobile != 120) return 22;       // le plus long, pas le dernier
    if (Seance::Dixiemes(s.plusLongImmobile) != 20) return 23;   // 2,0 s
    if (s.pas != 181) return 24;
    return 0;
}

int main() {
    if (i32 r = ControlerTirs()) return r;
    if (i32 r = ControlerFautes()) return r;
    if (i32 r = ControlerImmobilite()) return r;
    return 0;
}
