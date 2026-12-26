// tests/test_guidage.cpp : les huit directions, au clavier, au stick et à la croix (membre B, S5).
#include "../effet/Guidage.h"
#include "../effet/Jeu.h"
#include <stdio.h>

using namespace match;
using namespace effet;

static const Sens8 HAUT{0, -1}, BAS{0, 1}, GAUCHE{-1, 0}, DROITE{1, 0};

static i32 LeClavier() {
    const Sens8 v[2] = {HAUT, BAS}, h[2] = {GAUCHE, DROITE};
    for (Sens8 a : v) for (Sens8 b : h) {
        const Sens8 diag{b.dx, a.dy};
        Clavier8 c;
        c.Touche(a, true);
        if (!(c.Lire() == a)) return 1;
        c.Touche(b, true);
        if (!(c.Lire() == diag)) return 2;                       // tout de suite
        for (i32 k = 0; k < 60; ++k) if (!(c.Lire() == diag)) return 3;
        // Une touche lâchée 3 pas avant l'autre : la diagonale tient jusqu'au bout.
        c.Touche(b, false);
        for (i32 k = 0; k < 3; ++k) if (!(c.Lire() == diag)) return 4;
        c.Touche(a, false);
        if (!c.Lire().Nul()) return 5;
        // Une seule gardée : on repart tout droit après 4 pas.
        c.Touche(a, true); c.Touche(b, true); c.Lire(); c.Touche(b, false);
        for (i32 k = 0; k < Clavier8::PAS_GARDES; ++k) if (!(c.Lire() == diag)) return 6;
        if (!(c.Lire() == a)) return 7;
    }
    Clavier8 c;
    c.Touche(GAUCHE, true); c.Touche(DROITE, true);
    if (!(c.Lire() == DROITE)) return 8;                         // la dernière gagne
    c.Touche(DROITE, false);
    if (!(c.Lire() == GAUCHE)) return 9;
    return 0;
}

static i32 LeStick() {
    for (i32 k = 0; k < 8; ++k) {
        const Sens8 s = LeSens(k);
        const Vec u = Unite({(float)s.dx, (float)s.dy});
        for (float force = .4f; force < 1.1f; force += .3f) { Stick8 m; if (!(m.Lire(u.x * force, u.y * force) == s)) return 20 + k; }
    }
    Stick8 m;
    if (!m.Lire(.2f, .2f).Nul()) return 30;                      // stick usé, au repos
    // À la limite entre Droite et Bas-droite (22,5 degrés), un tremblement de 4 degrés ne change rien.
    m.Lire(1.f, 0.f);
    for (i32 k = 0; k < 20; ++k) if (!(k % 2 ? m.Lire(.948f, .317f) : m.Lire(.898f, .440f)).operator==(DROITE)) return 31;
    if (!(m.Lire(.848f, .530f) == Sens8{1, 1})) return 32;       // 32 degrés : diagonale
    return 0;
}

static i32 LaCroix() {
    for (i32 k = 0; k < 8; ++k) if (!(DeLaCroix((u32)k * 4500u) == LeSens(k))) return 40 + k;
    if (!DeLaCroix(0xFFFFFFFFu).Nul() || !DeLaCroix(0xFFFFu).Nul()) return 50;
    return 0;
}

// Dans le vrai jeu : même vitesse dans les huit directions, et le corps regarde bien par là.
static i32 DansLeJeu(bool detail) {
    float mini = 1e9f, maxi = 0.f;
    for (i32 k = 0; k < 8; ++k) {
        Match m; m.Initialiser(5);
        Jeu j; j.aide[0] = false; j.dort[1] = true;
        j.Preparer(m, 9);
        Commande c[2];
        c[0].passe = true; for (i32 i = 0; i < 12; ++i) j.Pas(m, c);
        c[0].passe = false; for (i32 i = 0; i < 40; ++i) j.Pas(m, c);
        i32 moi = m.actif[0];
        // Seul au centre, le ballon loin : rien ne le gêne.
        m.joueurs[moi].x = 0; m.joueurs[moi].y = 0; j.corps[moi].v = Vec{};
        const Sens8 s = LeSens(k);
        c[0].dx = (signed char)s.dx; c[0].dy = (signed char)s.dy;
        for (i32 i = 0; i < 25; ++i) j.Pas(m, c);
        if (m.actif[0] != moi) return 60;
        const float v = Norme(j.corps[moi].v);
        if (Point(Unite(j.corps[moi].v), Unite({(float)s.dx, (float)s.dy})) < .97f) return 61;
        if (m.joueurs[moi].direction != VersCran({(float)s.dx, (float)s.dy}, -1)) return 62;
        if (v < mini) mini = v;
        if (v > maxi) maxi = v;
    }
    if (detail) printf("huit directions : vitesse de %.1f a %.1f mm/pas\n", mini, maxi);
    return maxi - mini > maxi * .03f ? 63 : 0;
}

int main(int argc, char **) {
    if (i32 e = LeClavier()) return e;
    if (i32 e = LeStick()) return e;
    if (i32 e = LaCroix()) return e;
    return DansLeJeu(argc > 1);
}
