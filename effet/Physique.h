// effet/Physique.h : des corps qui ont une masse et de l'élan (membre B). Fichier PUR.
//
// Unités de regles/ : millimètres et millimètres par pas (1 pas = 1/60 s).
//   - On ne passe pas de 0 à la pleine vitesse d'un coup : la vitesse change au plus de ACCEL par pas.
//     Lancé, on tourne donc large, et on ne s'arrête pas sur place.
//   - Deux corps ne se traversent pas : choc avec masses, le plus lourd recule moins (impulsion).
//   - Le ballon rebondit sur les corps et les poteaux, et tourne en l'air quand on l'enroule.
#pragma once

#include "Equipes.h"
#include "Outils.h"

namespace effet {

constexpr float RAYON_CORPS = 330.f;
constexpr float RAYON_BALLON = 110.f;
constexpr float RAYON_POTEAU = 60.f;
constexpr float HAUTEUR_BARRE = 2000.f;       // la barre de Match::VerifierBut
constexpr float ACCEL = 5.f;                  // mm par pas, par pas : pleine course en 1/3 s
constexpr float FREIN = 7.f;
constexpr float SPRINT = 1.36f;
constexpr float CHOC_CHUTE = 105.f;           // au-delà, le plus faible tombe
constexpr i32 DUREE_CHUTE = 48;

struct Corps {
    Vec v;                    // vitesse exacte ; regles/ n'en reçoit que l'arrondi
    Vec reste;                // les fractions de millimètre pas encore parcourues
    float endurance = 1.f;    // 1 : frais ; 0 : ne peut plus sprinter
    i32 chute = 0;            // pas encore passés au sol
    i32 glisse = 0;           // pas de tacle glissé (ou de plongeon) restants
    i32 recup = 0;            // pas à se relever après un tacle
    i32 interdit = 0;         // pas pendant lesquels il ne peut pas reprendre le ballon
    bool Libre() const { return chute == 0 && glisse == 0 && recup == 0; }
};

inline float Masse(i32 joueur) { return 62.f + .28f * (float)LaFiche(joueur).physique; }   // 76 à 88 kg

inline float VitesseMax(i32 joueur, bool sprint, bool avecBallon, float endurance) {
    float v = (float)match::VITESSE_COURSE * (.86f + .2f * (float)LaFiche(joueur).vitesse / 100.f);
    if (sprint && endurance > .04f) v *= SPRINT;
    if (avecBallon) v *= .88f + .08f * (float)LaFiche(joueur).technique / 100.f;
    return v * (.9f + .1f * endurance);
}

// La vitesse suit la volonté, mais pas plus vite que les jambes ne le permettent. L'invité appelle la
// même fonction pour prédire son footballeur (effet/Prediction.h).
inline Vec Elan(Vec v, Vec voulu) {
    const Vec d = voulu - v;
    const float n = Norme(d), max = Point(d, v) < 0.f ? FREIN : ACCEL;
    return n <= max ? voulu : v + d * (max / n);
}

inline void Fatiguer(Corps &c, bool sprinte) {
    c.endurance = Borne(c.endurance + (sprinte ? -1.f / 900.f : 1.f / 900.f), 0.f, 1.f);
}

// Avance le corps, en gardant les fractions de millimètre.
inline void Deplacer(match::Footballeur &f, Corps &c) {
    const Vec p = c.v + c.reste;
    const i32 dx = Arrondi(p.x), dy = Arrondi(p.y);
    c.reste = {p.x - (float)dx, p.y - (float)dy};
    f.x += dx; f.y += dy;
    match::Match::Borner(f);
}

// Choc entre deux corps. Rend la force du choc (mm par pas perdus dans l'axe), 0 s'ils ne se touchent pas.
inline float Choquer(match::Footballeur &a, Corps &ca, float ma, match::Footballeur &b, Corps &cb, float mb) {
    Vec n = Ou(b) - Ou(a);
    float d = Norme(n);
    if (d >= 2.f * RAYON_CORPS) return 0.f;
    if (d < 1.f) { n = {1.f, 0.f}; d = 1.f; }
    n = n * (1.f / d);
    // Séparer : le plus lourd bouge le moins.
    const float trop = 2.f * RAYON_CORPS - d, pa = mb / (ma + mb), pb = 1.f - pa;
    a.x -= Arrondi(n.x * trop * pa); a.y -= Arrondi(n.y * trop * pa);
    b.x += Arrondi(n.x * trop * pb); b.y += Arrondi(n.y * trop * pb);
    match::Match::Borner(a); match::Match::Borner(b);
    // Impulsion : la quantité de mouvement est conservée, un peu d'élan est perdu.
    const float approche = Point(ca.v - cb.v, n);
    if (approche <= 0.f) return 0.f;
    const float j = 1.2f * approche / (1.f / ma + 1.f / mb);
    ca.v = ca.v - n * (j / ma);
    cb.v = cb.v + n * (j / mb);
    return approche;
}

// Un corps contre un point fixe (poteau).
inline void Buter(match::Footballeur &f, Corps &c, Vec fixe) {
    Vec n = Ou(f) - fixe;
    const float d = Norme(n), r = RAYON_CORPS + RAYON_POTEAU;
    if (d >= r || d < 1.f) return;
    n = n * (1.f / d);
    f.x += Arrondi(n.x * (r - d)); f.y += Arrondi(n.y * (r - d));
    match::Match::Borner(f);
    const float vers = Point(c.v, n);
    if (vers < 0.f) c.v = c.v - n * (1.2f * vers);
}

// Le ballon va-t-il toucher un cercle fixe pendant ce pas ? Si oui, il rebondit.
inline bool Rebondir(match::Ballon &b, Vec centre, float rayon, float ressort) {
    const Vec p = Ou(b), v{(float)b.vx, (float)b.vy};
    const float vv = Point(v, v);
    if (vv < 1.f) return false;
    const float t = Borne(Point(centre - p, v) / vv, 0.f, 1.f);      // le moment où il en est le plus près
    Vec n = p + v * t - centre;
    const float d = Norme(n);
    if (d >= rayon || Point(v, centre - p) <= 0.f) return false;
    n = d > 1.f ? n * (1.f / d) : Unite(v) * -1.f;
    float vers = Point(v, n);
    if (vers >= 0.f) { n = Unite(p - centre); vers = Point(v, n); }
    if (vers >= 0.f) return false;
    const Vec w = v - n * ((1.f + ressort) * vers);
    b.vx = Arrondi(w.x); b.vy = Arrondi(w.y);
    return true;
}

} // namespace effet
