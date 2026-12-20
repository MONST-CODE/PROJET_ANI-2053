// tests/test_match_complet.cpp : l'arbitre et la fin du match (jalon S3).
// Même principe que les autres tests : le code de sortie donne le numéro du contrôle qui a échoué.
#include "../regles/Regles.h"

using namespace match;

static const Entree RIEN[2] = {};

// Entrées pseudo-aléatoires mais rejouables : le même générateur maison que la logique.
static Entree EntreeAuHasard(Hasard &h) {
    const u32 r = h.Suivant() >> 16;
    Entree e;
    e.dx = (signed char)((i32)(r % 3) - 1);
    e.dy = (signed char)((i32)((r / 3) % 3) - 1);
    e.tir = (r & 0x700) == 0x100;
    e.passe = (r & 0x700) == 0x200;
    e.tacle = (r & 0x700) == 0x300;
    e.changer = (r & 0xF000) == 0x1000;
    return e;
}

// Joue un match entier sur deux copies, avec les mêmes entrées : elles doivent rester identiques
// à chaque pas, siffler une seule mi-temps et une seule fin, puis ne plus bouger.
static i32 ControlerMatchComplet() {
    Match a, b;
    a.Initialiser(2053u); b.Initialiser(2053u);
    Hasard h; h.Graine(25921u);
    i32 mitemps = 0, fins = 0, buts = 0;
    for (i32 i = 0; i < 2 * PAS_PAR_MI_TEMPS; ++i) {
        const Entree entrees[2] = {EntreeAuHasard(h), EntreeAuHasard(h)};
        a.Pas(entrees); b.Pas(entrees);
        if (a.Empreinte() != b.Empreinte()) return 1;
        mitemps += a.Compter(TypeEvenement::MiTemps);
        fins += a.Compter(TypeEvenement::FinDuMatch);
        buts += a.Compter(TypeEvenement::But);
        if (a.ballon.x < -DEMI_LONGUEUR || a.ballon.x > DEMI_LONGUEUR) return 2;   // jamais perdu hors du terrain
        if (a.ballon.y < -DEMI_LARGEUR || a.ballon.y > DEMI_LARGEUR) return 2;
    }
    if (mitemps != 1 || fins != 1) return 3;
    if (a.periode != Periode::Termine) return 4;
    if (buts != a.score[0] + a.score[1]) return 5;
    const i32 attendu = a.score[0] == a.score[1] ? -1 : (a.score[0] > a.score[1] ? 0 : 1);
    if (a.Vainqueur() != attendu) return 6;
    const u32 finale = a.Empreinte();
    for (i32 i = 0; i < 100; ++i) a.Pas(RIEN);
    if (a.Empreinte() != finale || a.pas != 2 * PAS_PAR_MI_TEMPS) return 7;        // plus rien ne bouge
    return 0;
}

// À la mi-temps, les équipes changent de côté : l'équipe 0 marque alors à gauche.
static i32 ControlerChangementDeCote() {
    Match m; m.Initialiser(2053u);
    for (i32 i = 0; i < PAS_PAR_MI_TEMPS; ++i) m.Pas(RIEN);
    if (m.periode != Periode::SecondeMiTemps) return 11;
    if (m.ballon.x != 0 || m.ballon.y != 0) return 12;                             // ballon au centre
    if (m.joueurs[0].x <= 0 || m.joueurs[5].x >= 0) return 13;                     // chacun dans l'autre moitié
    Footballeur &f = m.joueurs[m.actif[0]];
    f.x = -15000; f.y = 0;
    m.ballon.x = -15300; m.ballon.y = 0;
    Entree tir; tir.tir = true;
    const Entree entrees[2] = {tir, Entree{}};
    m.Pas(entrees);
    for (i32 i = 0; i < 60 && m.score[0] == 0; ++i) m.Pas(RIEN);
    if (m.score[0] != 1 || m.score[1] != 0) return 14;
    return 0;
}

// Ballon sorti derrière le but : corner si le défenseur l'a touché en dernier, sinon sortie de but.
static i32 ControlerSortiesDeBut() {
    Match m; m.Initialiser(2053u);
    m.ballon.x = DEMI_LONGUEUR - 100; m.ballon.y = 5000; m.ballon.vx = 300;      // à côté du but de droite
    m.dernierTouche = 1;                                                           // l'équipe 1 défend ce but
    m.Pas(RIEN);
    if (m.Compter(TypeEvenement::Corner) != 1) return 21;
    if (m.ballon.x != DEMI_LONGUEUR || m.ballon.y != DEMI_LARGEUR) return 22;
    if (m.joueurs[m.actif[0]].x != m.ballon.x) return 23;                          // l'équipe 0 le tire

    m.Initialiser(2053u);
    m.ballon.x = DEMI_LONGUEUR - 100; m.ballon.y = 5000; m.ballon.vx = 300;
    m.dernierTouche = 0;                                                           // l'attaquant l'a sorti
    m.Pas(RIEN);
    if (m.Compter(TypeEvenement::SortieDeBut) != 1) return 24;
    if (m.ballon.x != DEMI_LONGUEUR - 2000 || m.ballon.y != 0) return 25;
    if (m.joueurs[m.actif[1]].x != m.ballon.x) return 26;                          // l'équipe 1 relance
    return 0;
}

// Le tacle : sur le ballon il le prend, sur l'adversaire loin du ballon c'est faute et coup franc.
static i32 ControlerTacle() {
    Match m; m.Initialiser(2053u);
    Footballeur &f = m.joueurs[m.actif[0]];
    f.x = 0; f.y = 0;
    m.ballon.x = 300; m.ballon.y = 0; m.ballon.vx = 200;
    Entree tacle; tacle.tacle = true;
    const Entree entrees[2] = {tacle, Entree{}};
    m.Pas(entrees);
    if (m.Compter(TypeEvenement::Tacle) != 1 || m.Compter(TypeEvenement::Faute) != 0) return 31;
    if (m.ballon.vx != 0 || m.dernierTouche != 0) return 32;

    m.Initialiser(2053u);
    Footballeur &g = m.joueurs[m.actif[0]];
    Footballeur &victime = m.joueurs[m.actif[1]];
    g.x = 5000; g.y = 0;
    victime.x = 5400; victime.y = 0;                                               // ballon au centre, loin
    m.Pas(entrees);
    if (m.Compter(TypeEvenement::Faute) != 1) return 33;
    if (victime.action != Action::Chute) return 34;                                // l'entrée de l'équipe 1 ne l'efface pas
    if (m.ballon.x != 5400 || m.ballon.y != 0 || m.ballon.vx != 0) return 35;      // coup franc sur place
    if (m.joueurs[m.actif[1]].equipe != 1) return 36;
    return 0;
}

int main() {
    if (i32 r = ControlerMatchComplet()) return r;
    if (i32 r = ControlerChangementDeCote()) return r;
    if (i32 r = ControlerSortiesDeBut()) return r;
    if (i32 r = ControlerTacle()) return r;
    return 0;
}
