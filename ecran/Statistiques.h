// ecran/Statistiques.h : les chiffres du match, montrés à la mi-temps et à la fin (membre B, S5).
// Fichier PUR : tests/test_mise_en_scene.cpp.
#pragma once

#include "../regles/Regles.h"

namespace ecran {

using i32 = match::i32;

struct Statistiques {
    i32 ballon[2] = {0, 0};     // relevés où l'équipe a touché le ballon en dernier
    i32 tirs[2] = {0, 0}, passes[2] = {0, 0}, tacles[2] = {0, 0}, fautes[2] = {0, 0}, corners[2] = {0, 0};

    void Relever(const match::Match &m) { if (m.dernierTouche >= 0) ++ballon[m.dernierTouche]; }

    void Evenement(const match::Evenement &e) {
        if (e.equipe < 0 || e.equipe > 1) return;
        using T = match::TypeEvenement;
        switch (e.type) {
            case T::Frappe: ++tirs[e.equipe]; break;
            case T::Passe:  ++passes[e.equipe]; break;
            case T::Tacle:  ++tacles[e.equipe]; break;
            case T::Corner: ++corners[e.equipe]; break;
            case T::Faute:  ++fautes[1 - e.equipe]; break;   // l'événement porte la victime
            default: break;
        }
    }

    // En pour cent, et les deux font toujours 100. Personne n'a joué : 50 partout.
    i32 Possession(i32 equipe) const {
        const i32 total = ballon[0] + ballon[1];
        const i32 rouge = total ? (i32)((long long)ballon[0] * 100 / total) : 50;
        return equipe == 0 ? rouge : 100 - rouge;
    }
};

} // namespace ecran
