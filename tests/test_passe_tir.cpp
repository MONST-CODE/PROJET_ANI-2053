// tests/test_passe_tir.cpp : la passe, le tir, la touche et le changement de footballeur.
// Même principe que test_dix_pas : le code de sortie donne le numéro du contrôle qui a échoué.
#include "../regles/Regles.h"

using namespace match;

static const Entree RIEN[2] = {};

static void Jouer(Match &m, Entree e0, i32 nombreDePas) {
    const Entree entrees[2] = {e0, Entree{}};
    for (i32 i = 0; i < nombreDePas; ++i) m.Pas(entrees);
}

// Le footballeur actif de l'équipe 0 reçoit le ballon dans les pieds.
static void DonnerLeBallon(Match &m, i32 x, i32 y) {
    Footballeur &f = m.joueurs[m.actif[0]];
    f.x = x; f.y = y;
    m.ballon = Ballon{};
    m.ballon.x = x + 300; m.ballon.y = y;
}

static i32 Distance(const Entite &a, const Entite &b) {
    const i32 dx = (a.x - b.x) / 10, dy = (a.y - b.y) / 10;
    return RacineEntiere(dx * dx + dy * dy) * 10;
}

static i32 ControlerPasse() {
    Match m; m.Initialiser(2053u);
    DonnerLeBallon(m, -5000, 0);
    const i32 receveur = m.CoequipierLePlusProche(0, m.joueurs[4].x, m.joueurs[4].y, &m.joueurs[4]);
    const i32 avant = Distance(m.ballon, m.joueurs[receveur]);

    Entree passe; passe.passe = true;
    Jouer(m, passe, 1);
    if (m.Compter(TypeEvenement::Passe) != 1) return 1;
    if (m.ballon.z != 0) return 2;                          // une passe reste au sol
    Jouer(m, Entree{}, 10);
    if (Distance(m.ballon, m.joueurs[receveur]) >= avant) return 3; // le ballon va vers le receveur
    return 0;
}

static i32 ControlerTir() {
    Match m; m.Initialiser(2053u);
    DonnerLeBallon(m, 15000, 0);                            // à 5 m du but adverse, en face
    Entree tir; tir.tir = true;
    Jouer(m, tir, 1);
    if (m.Compter(TypeEvenement::Frappe) != 1) return 11;
    if (m.joueurs[4].action != Action::Frappe) return 12;
    i32 buts = 0;
    for (i32 i = 0; i < 60 && m.score[0] == 0; ++i) { m.Pas(RIEN); buts += m.Compter(TypeEvenement::But); }
    if (m.score[0] != 1 || m.score[1] != 0) return 13;
    if (buts != 1) return 14;
    if (m.ballon.x != 0 || m.ballon.y != 0) return 15;      // ballon remis au centre
    return 0;
}

// Depuis S3 il n'y a plus de murets (D5) : un ballon qui passe la ligne de côté donne une touche.
static i32 ControlerTouche() {
    Match m; m.Initialiser(2053u);
    m.ballon.x = 0; m.ballon.y = DEMI_LARGEUR - 200;
    m.ballon.vy = 300;                                      // vers la ligne de touche
    m.dernierTouche = 0;                                    // l'équipe 0 l'a envoyé dehors
    i32 touches = 0;
    for (i32 i = 0; i < 5; ++i) { m.Pas(RIEN); touches += m.Compter(TypeEvenement::Touche); }
    if (touches != 1) return 21;
    if (m.ballon.y != DEMI_LARGEUR || m.ballon.vy != 0) return 22; // posé sur la ligne, arrêté
    const Footballeur &tireur = m.joueurs[m.actif[1]];
    if (tireur.equipe != 1 || tireur.x != m.ballon.x || tireur.y != m.ballon.y) return 23; // l'équipe 1 relance
    return 0;
}

static i32 ControlerChangement() {
    Match m; m.Initialiser(2053u);
    m.ballon.x = m.joueurs[0].x + 100; m.ballon.y = m.joueurs[0].y;  // près du n° 0
    Entree changer; changer.changer = true;
    Jouer(m, changer, 1);
    if (m.actif[0] != 0) return 31;
    if (m.Compter(TypeEvenement::Changement) != 1) return 32;
    if (m.actif[1] != 9) return 33;                         // l'autre équipe n'a pas changé
    return 0;
}

static i32 ControlerArretDuBallon() {
    Match m; m.Initialiser(2053u);
    m.ballon.vx = 31;                                       // l'ancien frottement le laissait rouler sans fin
    for (i32 i = 0; i < 200; ++i) m.Pas(RIEN);
    if (m.ballon.vx != 0) return 41;
    return 0;
}

int main() {
    if (i32 r = ControlerPasse()) return r;
    if (i32 r = ControlerTir()) return r;
    if (i32 r = ControlerTouche()) return r;
    if (i32 r = ControlerChangement()) return r;
    if (i32 r = ControlerArretDuBallon()) return r;
    return 0;
}
