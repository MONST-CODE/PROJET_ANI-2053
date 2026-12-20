// son/Ambiance.h : ce que le son décide sans jouer un seul son (membre B, S3-S4).
//
// Fichier PUR (aucun include du moteur) : tests/test_son.cpp le vérifie en console.
//   - quel bruitage pour quel événement de la logique ;
//   - le volume de la foule selon la distance du ballon au but le plus proche ;
//   - les réglages du son (volume, coupure), écrits et relus dans un petit fichier texte.
// son/Son.cpp, lui, appelle NKAudio avec ces décisions. La logique (regles/) ne connaît pas
// le son : elle émet des événements, et le son les lit (plan J08, § 2.6).
#pragma once

#include "../regles/Regles.h"

namespace son {

using i32 = match::i32;

// Les bruitages, dans l'ordre des fichiers de ressources/sons/.
enum class Bruitage : i32 {
    Sifflet = 0,      // coup de sifflet court : touche, corner, sortie de but
    SiffletLong,      // mi-temps, fin du match
    Frappe,           // le choc du pied sur le ballon (tir)
    Passe,            // une frappe plus douce
    Tacle,            // glissade sur le sol
    Chute,            // le footballeur fauché tombe
    But,              // l'explosion de joie
    Nombre
};

// Les fichiers, dans le même ordre que Bruitage.
inline const char *FichierBruitage(Bruitage b) {
    static const char *const noms[(i32)Bruitage::Nombre] = {
        "sifflet.wav", "sifflet_long.wav", "frappe.wav", "passe.wav", "tacle.wav", "chute.wav", "but.wav",
    };
    return ((i32)b >= 0 && b < Bruitage::Nombre) ? noms[(i32)b] : "";
}

// Les bruitages d'un événement (au plus 3). Rend leur nombre.
// Une faute siffle ET fait tomber ; un but fait crier la foule ET siffle la remise en jeu.
inline i32 BruitagesDe(match::TypeEvenement type, Bruitage sortie[3]) {
    using T = match::TypeEvenement;
    switch (type) {
        case T::Frappe:      sortie[0] = Bruitage::Frappe; return 1;
        case T::Passe:       sortie[0] = Bruitage::Passe; return 1;
        case T::Tacle:       sortie[0] = Bruitage::Tacle; return 1;
        case T::Faute:       sortie[0] = Bruitage::Tacle; sortie[1] = Bruitage::Chute; sortie[2] = Bruitage::Sifflet; return 3;
        case T::But:         sortie[0] = Bruitage::But; sortie[1] = Bruitage::Sifflet; return 2;
        case T::Touche:
        case T::Corner:
        case T::SortieDeBut: sortie[0] = Bruitage::Sifflet; return 1;
        case T::MiTemps:
        case T::FinDuMatch:  sortie[0] = Bruitage::SiffletLong; return 1;
        case T::Rebond:      sortie[0] = Bruitage::Passe; return 1;
        case T::Changement:  return 0;   // changer de footballeur ne fait pas de bruit
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// La foule : son volume, en millièmes, monte quand le ballon approche d'un but.
//   - à 3 m ou moins du but le plus proche : 1000 (la foule hurle) ;
//   - à 20 m ou plus (le rond central) : 250 (le murmure ne s'arrête jamais) ;
//   - entre les deux : en ligne droite.
// Entiers seulement : le même ballon donne le même volume sur l'hôte et sur l'invité.
// ---------------------------------------------------------------------------------------------
constexpr i32 FOULE_MIN = 250;
constexpr i32 FOULE_MAX = 1000;
constexpr i32 FOULE_PRES = 3000;    // mm
constexpr i32 FOULE_LOIN = 20000;   // mm

inline i32 DistanceAuBut(i32 bx, i32 by) {
    const i32 ax = bx < 0 ? -bx : bx;
    const i32 dx = (match::DEMI_LONGUEUR - ax) / 10;   // en cm : le carré tient dans un int
    const i32 dy = (by < 0 ? -by : by) / 10;
    return match::RacineEntiere(dx * dx + dy * dy) * 10;
}

inline i32 VolumeFoule(i32 bx, i32 by) {
    const i32 d = DistanceAuBut(bx, by);
    if (d <= FOULE_PRES) return FOULE_MAX;
    if (d >= FOULE_LOIN) return FOULE_MIN;
    return FOULE_MAX - (FOULE_MAX - FOULE_MIN) * (d - FOULE_PRES) / (FOULE_LOIN - FOULE_PRES);
}

// ---------------------------------------------------------------------------------------------
// Les réglages du son, enregistrés entre deux parties (S4).
//
// Format : un texte qu'on peut ouvrir et corriger à la main, une clé par ligne.
//     # CALCIO : reglages du son
//     version=1
//     volume=8
//     muet=0
// À la lecture, une ligne inconnue est ignorée, une valeur hors bornes est ramenée dans les
// bornes, et un fichier absent ou abîmé laisse les valeurs par défaut : le jeu démarre toujours.
// ---------------------------------------------------------------------------------------------
constexpr i32 VERSION_REGLAGES = 1;
constexpr i32 VOLUME_MAX = 10;

struct Reglages {
    i32 volume = 8;      // 0 à 10
    bool muet = false;

    // Le facteur appliqué au volume général, en millièmes.
    i32 Gain() const { return muet ? 0 : volume * 1000 / VOLUME_MAX; }
};

namespace detail {
    inline bool Commence(const char *s, const char *prefixe) {
        while (*prefixe) { if (*s++ != *prefixe++) return false; }
        return true;
    }
    // Un entier positif ; rend faux s'il n'y a aucun chiffre.
    inline bool LireNombre(const char *s, i32 &valeur) {
        i32 v = 0, chiffres = 0;
        while (*s >= '0' && *s <= '9' && chiffres < 6) { v = v * 10 + (*s - '0'); ++s; ++chiffres; }
        if (chiffres == 0) return false;
        valeur = v;
        return true;
    }
    inline i32 Ajouter(char *t, i32 n, i32 cap, const char *s) {
        while (*s && n < cap - 1) t[n++] = *s++;
        t[n] = '\0';
        return n;
    }
    inline i32 AjouterNombre(char *t, i32 n, i32 cap, i32 v) {
        char chiffres[12]; i32 k = 0;
        if (v < 0) v = 0;
        do { chiffres[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
        while (k > 0 && n < cap - 1) t[n++] = chiffres[--k];
        t[n] = '\0';
        return n;
    }
}

// Écrit les réglages dans `texte` ; rend le nombre de caractères (0 si la place manque).
inline i32 EcrireReglages(const Reglages &r, char *texte, i32 capacite) {
    if (capacite < 64) return 0;
    i32 n = 0;
    n = detail::Ajouter(texte, n, capacite, "# CALCIO : reglages du son\nversion=");
    n = detail::AjouterNombre(texte, n, capacite, VERSION_REGLAGES);
    n = detail::Ajouter(texte, n, capacite, "\nvolume=");
    n = detail::AjouterNombre(texte, n, capacite, r.volume);
    n = detail::Ajouter(texte, n, capacite, "\nmuet=");
    n = detail::AjouterNombre(texte, n, capacite, r.muet ? 1 : 0);
    n = detail::Ajouter(texte, n, capacite, "\n");
    return n;
}

// Lit les réglages ; rend vrai si le fichier portait au moins une valeur reconnue.
inline bool LireReglages(const char *texte, Reglages &r) {
    if (!texte) return false;
    bool reconnu = false;
    const char *ligne = texte;
    while (*ligne) {
        i32 v = 0;
        if (detail::Commence(ligne, "volume=") && detail::LireNombre(ligne + 7, v)) {
            r.volume = v > VOLUME_MAX ? VOLUME_MAX : v;
            reconnu = true;
        } else if (detail::Commence(ligne, "muet=") && detail::LireNombre(ligne + 5, v)) {
            r.muet = v != 0;
            reconnu = true;
        }
        while (*ligne && *ligne != '\n') ++ligne;   // ligne suivante
        if (*ligne == '\n') ++ligne;
    }
    return reconnu;
}

} // namespace son
