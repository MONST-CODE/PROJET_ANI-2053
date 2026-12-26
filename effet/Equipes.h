// effet/Equipes.h : qui joue. Noms, numéros et qualités des dix footballeurs (membre B).
//
// Des surnoms de quartier, INVENTÉS : aucun vrai joueur, aucun vrai club. Pour les changer, il suffit
// de modifier ce tableau. L'ordre est celui de regles/ : de l'attaquant (rang 0) au gardien (rang 4).
// Les qualités vont de 0 à 100 et servent vraiment : effet/Physique.h et effet/Jeu.h les lisent.
#pragma once

#include "../regles/Regles.h"

namespace effet {

struct Fiche {
    const char *nom;
    int numero;
    int vitesse, tir, passe, technique, physique, defense;
};

inline const Fiche &LaFiche(int joueur) {
    static const Fiche fiches[match::NB_FOOTBALLEURS] = {
        // Équipe Rouge              vit tir pas tec phy déf
        {"Zigzag",      10,          84, 84, 74, 88, 56, 38},
        {"Fusée",        7,          92, 76, 70, 78, 54, 48},
        {"Compas",       8,          72, 70, 90, 80, 62, 65},
        {"Béton",        4,          64, 52, 66, 56, 90, 86},
        {"Grand-Bras",   1,          62, 40, 65, 50, 78, 85},
        // Équipe Bleue
        {"Tonnerre",     9,          80, 84, 66, 76, 58, 36},
        {"Éclair",      11,          90, 73, 70, 80, 50, 45},
        {"Boussole",     6,          70, 66, 88, 78, 64, 66},
        {"Le Mur",       5,          64, 50, 64, 54, 91, 85},
        {"Aimant",       1,          62, 40, 65, 50, 78, 85},
    };
    
    return fiches[joueur < 0 ? 0 : (joueur >= match::NB_FOOTBALLEURS ? match::NB_FOOTBALLEURS - 1 : joueur)];
}

constexpr int RANG_DU_GARDIEN = match::JOUEURS_PAR_EQUIPE - 1;
inline int LeGardien(int equipe) { return equipe * match::JOUEURS_PAR_EQUIPE + RANG_DU_GARDIEN; }
inline bool EstGardien(int joueur) { return joueur % match::JOUEURS_PAR_EQUIPE == RANG_DU_GARDIEN; }

} // namespace effet
