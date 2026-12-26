// effet/Outils.h : les petits calculs de la physique (membre B). Fichier PUR.
#pragma once

#include "../regles/Regles.h"

namespace effet {

using i32 = match::i32;
using u32 = match::u32;

inline float Abs(float v) { return v < 0.f ? -v : v; }
inline float Borne(float v, float min, float max) { return v < min ? min : (v > max ? max : v); }

// Racine carrée par Newton : pas de bibliothèque, et le même résultat à chaque partie.
inline float Racine(float v) {
    if (v <= 0.f) return 0.f;
    float x = v > 1.f ? v * .5f : 1.f;
    for (i32 k = 0; k < 24; ++k) {
        const float y = .5f * (x + v / x);
        if (Abs(y - x) < 1e-3f * y) return y;
        x = y;
    }
    return x;
}

struct Vec {
    float x = 0.f, y = 0.f;
    Vec operator+(Vec b) const { return {x + b.x, y + b.y}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y}; }
    Vec operator*(float k) const { return {x * k, y * k}; }
};
inline float Point(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }   // produit scalaire
inline float Norme(Vec a) { return Racine(a.x * a.x + a.y * a.y); }
inline Vec Unite(Vec a) { const float n = Norme(a); return n > .001f ? Vec{a.x / n, a.y / n} : Vec{}; }
inline Vec Perpendiculaire(Vec a) { return {-a.y, a.x}; }
inline Vec Ou(const match::Entite &e) { return {(float)e.x, (float)e.y}; }
inline i32 Arrondi(float v) { return (i32)(v < 0.f ? v - .5f : v + .5f); }

// Les seize directions de regles/ : 0 à droite, 4 en bas, 8 à gauche, 12 en haut.
inline Vec DuCran(i32 cran) {
    static const float c[16] = {1.f, .9239f, .7071f, .3827f, 0.f, -.3827f, -.7071f, -.9239f,
                                -1.f, -.9239f, -.7071f, -.3827f, 0.f, .3827f, .7071f, .9239f};
    return {c[cran & 15], c[(cran + 12) & 15]};
}
inline i32 VersCran(Vec d, i32 sinon) {
    if (Abs(d.x) + Abs(d.y) < .001f) return sinon;
    i32 meilleur = 0;
    float max = -1e30f;
    for (i32 k = 0; k < 16; ++k) { const float p = Point(d, DuCran(k)); if (p > max) { max = p; meilleur = k; } }
    return meilleur;
}

} // namespace effet
