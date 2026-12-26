// effet/Prediction.h : l'invité prédit SON footballeur, avec le même élan que chez l'hôte (membre B).
//
// Même méthode que reseau/Prediction.h (repartir de l'hôte, rejouer les entrées pas encore jouées), mais
// avec la physique de effet/ : vitesse progressive, sprint, ballon au pied. Fichier PUR.
#pragma once

#include "Jeu.h"

namespace effet {

struct Predicteur {
    static constexpr i32 CAPACITE = 128;
    Commande historique[CAPACITE];
    u32 numeros[CAPACITE] = {};
    u32 dernier = 0;

    void Noter(u32 numero, const Commande &c) {
        historique[numero % CAPACITE] = c;
        numeros[numero % CAPACITE] = numero;
        if (numero > dernier) dernier = numero;
    }

    match::Footballeur Predire(const match::Footballeur &autorite, i32 joueur, u32 appliquee, float endurance, bool ballon, bool fige) const {
        match::Footballeur f = autorite;
        // À terre, en plein tacle, ou sur un coup de pied arrêté : c'est l'hôte qui sait.
        if (fige || f.action == match::Action::Chute || f.action == match::Action::Tacle) return f;
        if (appliquee >= dernier || dernier - appliquee >= (u32)CAPACITE) return f;
        Corps k;
        k.v = {(float)f.vx, (float)f.vy};
        for (u32 n = appliquee + 1; n <= dernier; ++n) {
            if (numeros[n % CAPACITE] != n) continue;
            const Commande &c = historique[n % CAPACITE];
            const Vec d = Unite({(float)c.dx, (float)c.dy});
            k.v = Elan(k.v, d * VitesseMax(joueur, c.sprint, ballon, endurance));
            Deplacer(f, k);
            if (c.dx || c.dy) f.direction = VersCran(d, f.direction);
        }
        f.vx = Arrondi(k.v.x); f.vy = Arrondi(k.v.y);
        return f;
    }
};

} // namespace effet
