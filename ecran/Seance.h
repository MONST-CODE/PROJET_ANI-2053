// ecran/Seance.h : la fiche d'une séance d'essai (membre B, S5)
// Pendant que les testeurs jouent on les regarde sans aider. Cette fiche compte ce que l'oeil rate.
// Fichier pur : aucun include du moteur, il se teste en console avec tests/test_seance.cpp
#pragma once

#include "../regles/Regles.h"

namespace ecran {

using i32 = match::i32;

//Les quatre touches qu'on surveille
enum class Commande : i32 { Tir = 0, Passe, Tacle, Changer, Nombre };

struct Seance {
    static constexpr i32 NB = (i32)Commande::Nombre;

    i32 pressions[NB] = {0, 0, 0, 0};       // combien de fois la touche a servi
    i32 effets[NB] = {0, 0, 0, 0};          // combien de fois il s'est vraiment passé quelque chose
    i32 premierPas[NB] = {-1, -1, -1, -1};  // le premier essai, -1 : jamais
    i32 premierMouvement = -1;
    i32 immobile = 0;
    i32 plusLongImmobile = 0;
    i32 fautesCommises = 0;
    i32 aides = 0;                          // ouvertures de l'écran "Comment jouer"
    i32 pas = 0;

    //Appelée à chaque pas avec ce que le joueur de cette machine a demandé
    void Entree(const match::Entree &e) {
        const bool demande[NB] = {e.tir, e.passe, e.tacle, e.changer};
        for (i32 k = 0; k < NB; ++k) {
            if (demande[k]) {
                ++pressions[k];
                if (premierPas[k] < 0) premierPas[k] = pas;
            }
        }

        //On regarde s'il bouge ou s'il est perdu
        if (e.dx != 0 || e.dy != 0) {
            if (premierMouvement < 0) premierMouvement = pas;
            immobile = 0;
        } else {
            ++immobile;
            if (immobile > plusLongImmobile) plusLongImmobile = immobile;
        }
        ++pas;
    }

    //On lit les événements de la logique. "equipe" est celle du joueur de cette machine
    void Evenements(const match::Evenement *ev, i32 nombre, i32 equipe) {
        using T = match::TypeEvenement;
        for (i32 i = 0; i < nombre; ++i) {
            //Attention : une faute porte l'équipe de la VICTIME, pas celle qui a taclé
            if (ev[i].type == T::Faute) {
                if (ev[i].equipe == 1 - equipe) {
                    ++fautesCommises;
                    ++effets[(i32)Commande::Tacle];
                }
                continue;
            }
            if (ev[i].equipe != equipe) continue;

            if (ev[i].type == T::Frappe)     ++effets[(i32)Commande::Tir];
            if (ev[i].type == T::Passe)      ++effets[(i32)Commande::Passe];
            if (ev[i].type == T::Tacle)      ++effets[(i32)Commande::Tacle];
            if (ev[i].type == T::Changement) ++effets[(i32)Commande::Changer];
        }
    }

    //Les pressions qui n'ont rien fait, par exemple un tir loin du ballon
    i32 SansEffet(Commande c) const {
        const i32 n = pressions[(i32)c] - effets[(i32)c];
        return n > 0 ? n : 0;
    }

    //On passe des pas aux dixièmes de seconde pour l'écrire dans la fiche
    static i32 Dixiemes(i32 nbPas) { return nbPas * 10 / match::PAS_PAR_SECONDE; }
};

} // namespace ecran
