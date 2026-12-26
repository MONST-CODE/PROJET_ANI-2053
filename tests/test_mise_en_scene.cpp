// tests/test_mise_en_scene.cpp : statistiques, ralenti et caméra (membre B, S5).
// Le code de sortie donne le numéro du contrôle qui a échoué.
#include "../ecran/Statistiques.h"
#include "../ecran/Ralenti.h"
#include "../ecran/Camera.h"

using namespace match;
using namespace ecran;

static i32 ControlerStatistiques() {
    Statistiques s;
    if (s.Possession(0) != 50 || s.Possession(1) != 50) return 1;
    Match m; m.Initialiser(1u);
    m.dernierTouche = 0; for (i32 k = 0; k < 2; ++k) s.Relever(m);
    m.dernierTouche = 1; s.Relever(m);
    m.dernierTouche = -1; s.Relever(m);
    if (s.Possession(0) != 66 || s.Possession(1) != 34) return 2;
    s.Evenement({TypeEvenement::Faute, 1, 0, 0});            // la victime est bleue : faute rouge
    s.Evenement({TypeEvenement::Frappe, 1, 0, 0});
    s.Evenement({TypeEvenement::MiTemps, -1, 0, 0});
    if (s.fautes[0] != 1 || s.fautes[1] != 0 || s.tirs[1] != 1 || s.tirs[0] != 0) return 3;
    return 0;
}

static i32 ControlerRalenti() {
    static Ralenti r;
    const Cliche *a, *b; float part;
    for (i32 k = 0; k < 400; ++k) { Cliche c; c.bx = k; r.Noter(c); }     // la mémoire a fait plusieurs tours
    if (r.Age(0).bx != 399 || r.Age(10).bx != 389) return 11;
    r.Rembobiner(); r.Lire(a, b, part);
    if (a->bx != 400 - Ralenti::DUREE || b->bx != a->bx + 1) return 12;    // il commence au bon endroit
    float t = 0.f; i32 avant = -1;
    while (r.Avancer(1.f / 60.f)) {
        r.Lire(a, b, part);
        if (a->bx < avant || part < 0.f || part > 1.f) return 13;          // toujours vers l'avant
        avant = a->bx; t += 1.f / 60.f;
        if (t > 10.f) return 14;                                            // il finit
    }
    r.Lire(a, b, part);
    if (b->bx != 399) return 15;                                            // sur le but
    r.Vider(); Cliche c; c.bx = 7; r.Noter(c);                              // but dès le premier pas
    r.Rembobiner(); r.Lire(a, b, part);
    if (a->bx != 7 || b->bx != 7 || r.Avancer(.1f)) return 16;
    return 0;
}

static i32 ControlerCamera() {
    // Deux écrans, 30 et 120 images par seconde : la même caméra à moins de 30 cm près.
    Camera lent, vite;
    for (i32 k = 0; k < 30; ++k) lent.Suivre(9000.f, 3000.f, 1.4f, 1.f / 30.f, 24600.f, 12700.f, 22600.f, 12600.f);
    for (i32 k = 0; k < 120; ++k) vite.Suivre(9000.f, 3000.f, 1.4f, 1.f / 120.f, 24600.f, 12700.f, 22600.f, 12600.f);
    const float d = lent.x - vite.x;
    if (d > 300.f || d < -300.f) return 21;
    // Jamais au-delà du décor.
    for (i32 k = 0; k < 600; ++k) lent.Suivre(20000.f, 10000.f, 1.4f, 1.f / 60.f, 24600.f, 12700.f, 22600.f, 12600.f);
    if (lent.x + 24600.f / lent.zoom > 22601.f || lent.y + 12700.f / lent.zoom > 12601.f) return 22;
    // Tout le terrain à l'écran : elle reste au centre.
    for (i32 k = 0; k < 600; ++k) lent.Suivre(20000.f, 10000.f, 1.f, 1.f / 60.f, 24600.f, 12700.f, 22600.f, 12600.f);
    if (lent.x != 0.f || lent.y != 0.f) return 23;
    return 0;
}

int main() {
    if (i32 r = ControlerStatistiques()) return r;
    if (i32 r = ControlerRalenti()) return r;
    if (i32 r = ControlerCamera()) return r;
    return 0;
}
