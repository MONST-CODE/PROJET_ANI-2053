// reseau/Adresses.h : lire l'adresse tapée par l'invité et choisir celles que l'hôte affiche (membre B, S5)
// Fichier pur : aucun include du moteur, il se teste en console avec tests/test_adresses.cpp
#pragma once

#include "../regles/Regles.h"

namespace reseau {

using i32 = match::i32;

//Une adresse IPv4 : quatre nombres de 0 à 255
struct AdresseIPv4 {
    unsigned char o[4] = {0, 0, 0, 0};

    bool operator==(const AdresseIPv4 &a) const {
        return o[0] == a.o[0] && o[1] == a.o[1] && o[2] == a.o[2] && o[3] == a.o[3];
    }
};

//On lit un texte comme "192.168.1.12", et on refuse tout ce qui n'est pas exactement ça
inline bool LireAdresse(const char *texte, AdresseIPv4 &a) {
    if (!texte) return false;

    for (i32 k = 0; k < 4; ++k) {
        i32 valeur = 0;
        i32 chiffres = 0;

        //On lit un nombre, trois chiffres au maximum
        while (*texte >= '0' && *texte <= '9') {
            valeur = valeur * 10 + (*texte - '0');
            ++texte;
            ++chiffres;
            if (chiffres > 3) return false;
        }
        if (chiffres == 0 || valeur > 255) return false;
        a.o[k] = (unsigned char)valeur;

        //Entre deux nombres il faut un point
        if (k < 3) {
            if (*texte != '.') return false;
            ++texte;
        }
    }

    //Il ne doit rien rester après le dernier nombre
    return *texte == '\0';
}

//On donne une note à l'adresse : 0 on ne l'affiche pas, 3 c'est sûrement la bonne
inline i32 NoteAdresse(const AdresseIPv4 &a) {
    //Adresse vide, boucle locale ou multicast : inutile pour jouer
    if (a.o[0] == 0 || a.o[0] == 127 || a.o[0] >= 224) return 0;
    //169.254 : la carte n'est branchée à aucun réseau
    if (a.o[0] == 169 && a.o[1] == 254) return 0;

    bool privee = false;
    if (a.o[0] == 10) privee = true;
    if (a.o[0] == 192 && a.o[1] == 168) privee = true;
    if (a.o[0] == 172 && a.o[1] >= 16 && a.o[1] <= 31) privee = true;
    if (!privee) return 2;

    //Finie par .1 : souvent une carte virtuelle (WSL, Hyper-V). On la garde, mais en dernier
    if (a.o[3] == 1) return 1;
    return 3;
}

//On enlève les adresses inutiles et les doublons, puis on met la meilleure note en premier.
//Rend le nombre d'adresses gardées
inline i32 RangerAdresses(AdresseIPv4 *a, i32 nombre) {
    i32 gardees = 0;

    for (i32 i = 0; i < nombre; ++i) {
        const AdresseIPv4 x = a[i];
        const i32 note = NoteAdresse(x);

        bool garder = note > 0;
        for (i32 k = 0; k < gardees; ++k) {
            if (a[k] == x) garder = false;
        }
        if (!garder) continue;

        //On décale les moins bonnes pour lui faire sa place
        i32 j = gardees;
        while (j > 0 && NoteAdresse(a[j - 1]) < note) {
            a[j] = a[j - 1];
            --j;
        }
        a[j] = x;
        ++gardees;
    }
    return gardees;
}

} // namespace reseau
