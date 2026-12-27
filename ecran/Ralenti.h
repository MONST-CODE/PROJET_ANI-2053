// ecran/Ralenti.h : revoir un but au ralenti (membre B, S5).
// Fichier PUR : tests/test_mise_en_scene.cpp.
//
// On garde les 2,5 dernières secondes de ce que l'écran a montré, un cliché par pas de logique.
// Revoir un but, c'est relire ces clichés : la logique n'est ni rejouée ni touchée.
#pragma once

#include "Animation.h"

namespace ecran {

struct Cliche {
    i32 x[match::NB_FOOTBALLEURS] = {}, y[match::NB_FOOTBALLEURS] = {};
    ImagePlanche image[match::NB_FOOTBALLEURS];
    i32 bx = 0, by = 0, bz = 0;
};

struct Ralenti {
    static constexpr i32 CAPACITE = 150;
    static constexpr i32 DUREE = 105;          // pas montrés avant le but
    static constexpr float VITESSE = .45f;

    Cliche cliches[CAPACITE];
    i32 nombre = 0, suivant = 0;
    float tete = 0.f;                          // en pas, depuis le premier cliché montré

    void Vider() { nombre = suivant = 0; tete = 0.f; }
    void Noter(const Cliche &c) {
        cliches[suivant] = c;
        suivant = (suivant + 1) % CAPACITE;
        if (nombre < CAPACITE) ++nombre;
    }
    // `age` : 0 pour le dernier cliché. Hors de la mémoire, le plus vieux.
    const Cliche &Age(i32 age) const {
        if (age >= nombre) age = nombre - 1;
        if (age < 0) age = 0;
        return cliches[(suivant - 1 - age + 2 * CAPACITE) % CAPACITE];
    }

    i32 Longueur() const { return nombre < DUREE ? nombre : DUREE; }
    void Rembobiner() { tete = 0.f; }
    // Avance du temps d'image `dt` ; faux quand le but est revu.
    bool Avancer(float dt) {
        tete += dt * match::PAS_PAR_SECONDE * VITESSE;
        return tete < (float)(Longueur() - 1);
    }
    // Les deux clichés à mélanger, et la part du second.
    void Lire(const Cliche *&a, const Cliche *&b, float &part) const {
        const i32 n = Longueur();
        i32 i = (i32)tete;
        if (i > n - 1) i = n - 1;
        if (i < 0) i = 0;
        const i32 j = i + 1 > n - 1 ? i : i + 1;
        a = &Age(n - 1 - i);
        b = &Age(n - 1 - j);
        part = i == j ? 0.f : tete - (float)i;
    }
};

} // namespace ecran
