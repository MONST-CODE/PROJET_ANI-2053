// regles/Sauvegarde.h : la partie en cours, écrite en texte et relue à l'identique (S4).
// Comme Regles.h : aucun fichier, aucune bibliothèque standard. On écrit dans un tampon et on lit
// depuis un texte ; c'est le jeu qui le met sur le disque (écriture temporaire puis remplacement).
// Le format est décrit dans FORMAT.md.
#pragma once

#include "Regles.h"

namespace match {

constexpr i32 VERSION_SAUVEGARDE = 1;
constexpr i32 TAILLE_SAUVEGARDE = 1024;   // largement assez : environ 450 caractères

namespace sauvegarde {

    struct Ecrivain {
        char *t; i32 cap; i32 n = 0; bool ok = true;
        Ecrivain(char *texte, i32 capacite) : t(texte), cap(capacite) { if (cap > 0) t[0] = '\0'; else ok = false; }
        void Texte(const char *s) {
            while (*s) {
                if (n >= cap - 1) { ok = false; return; }
                t[n++] = *s++;
            }
            t[n] = '\0';
        }
        void NombreNonSigne(u32 v) {
            char c[12]; i32 k = 0;
            do { c[k++] = (char)('0' + v % 10u); v /= 10u; } while (v);
            char s[12]; i32 m = 0;
            while (k > 0) s[m++] = c[--k];
            s[m] = '\0';
            Texte(s);
        }
        void Nombre(i32 v) {
            if (v < 0) { Texte("-"); NombreNonSigne(0u - (u32)v); }
            else NombreNonSigne((u32)v);
        }
        // « cle=a b c » puis fin de ligne.
        void Ligne(const char *cle, const i32 *valeurs, i32 nombre) {
            Texte(cle); Texte("=");
            for (i32 i = 0; i < nombre; ++i) { if (i) Texte(" "); Nombre(valeurs[i]); }
            Texte("\n");
        }
    };

    inline bool Commence(const char *s, const char *prefixe) {
        while (*prefixe) { if (*s++ != *prefixe++) return false; }
        return true;
    }

    // Lit au plus `nombre` entiers séparés par des espaces, jusqu'à la fin de la ligne.
    // Rend vrai seulement s'il y en a exactement `nombre`.
    inline bool LireNombres(const char *s, i32 *valeurs, i32 nombre) {
        i32 lus = 0;
        while (*s && *s != '\n' && *s != '\r') {
            if (*s == ' ') { ++s; continue; }
            bool negatif = false;
            if (*s == '-') { negatif = true; ++s; }
            if (*s < '0' || *s > '9') return false;
            u32 v = 0; i32 chiffres = 0;
            while (*s >= '0' && *s <= '9') {
                if (++chiffres > 10) return false;
                v = v * 10u + (u32)(*s - '0');
                ++s;
            }
            if (lus == nombre) return false;   // trop de nombres
            valeurs[lus++] = negatif ? (i32)(0u - v) : (i32)v;
        }
        return lus == nombre;
    }

} // namespace sauvegarde

// Écrit la partie dans `texte` ; rend le nombre de caractères, 0 si la place manque.
// La dernière ligne est l'empreinte de l'état : à la lecture, elle dit si le texte est intact.
inline i32 EcrireSauvegarde(const Match &m, char *texte, i32 capacite) {
    sauvegarde::Ecrivain w(texte, capacite);
    w.Texte("# CALCIO : partie en cours\n");
    i32 v[8];
    v[0] = VERSION_SAUVEGARDE;                       w.Ligne("version", v, 1);
    v[0] = m.pas;                                    w.Ligne("pas", v, 1);
    v[0] = (i32)m.periode;                           w.Ligne("periode", v, 1);
    v[0] = m.score[0]; v[1] = m.score[1];            w.Ligne("score", v, 2);
    v[0] = m.actif[0]; v[1] = m.actif[1];            w.Ligne("actif", v, 2);
    v[0] = m.dernierTouche;                          w.Ligne("dernier", v, 1);
    v[0] = (i32)m.hasard.etat;                       w.Ligne("hasard", v, 1);
    v[0] = m.ballon.x; v[1] = m.ballon.y; v[2] = m.ballon.z;
    v[3] = m.ballon.vx; v[4] = m.ballon.vy; v[5] = m.ballon.vz;
                                                     w.Ligne("ballon", v, 6);
    v[0] = m.arbitre.x; v[1] = m.arbitre.y;          w.Ligne("arbitre", v, 2);
    for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) {
        const Footballeur &f = m.joueurs[i];
        v[0] = i; v[1] = f.x; v[2] = f.y; v[3] = f.vx; v[4] = f.vy; v[5] = f.direction; v[6] = (i32)f.action;
        w.Ligne("joueur", v, 7);
    }
    v[0] = (i32)m.Empreinte();                       w.Ligne("empreinte", v, 1);
    return w.ok ? w.n : 0;
}

// Relit une partie. Rend faux, sans toucher à `m`, si le texte vient d'une autre version,
// s'il manque une ligne, si une valeur sort des bornes ou si l'empreinte ne correspond pas
// (fichier abîmé ou coupé) : le jeu repart alors d'un match neuf.
inline bool LireSauvegarde(const char *texte, Match &m) {
    if (!texte) return false;
    Match lu;
    lu.Initialiser(1u);                       // equipe de chaque footballeur, événements vides
    enum : u32 { VERSION = 1u, PAS = 2u, PERIODE = 4u, SCORE = 8u, ACTIF = 16u, DERNIER = 32u,
                 HASARD = 64u, BALLON = 128u, ARBITRE = 256u, EMPREINTE = 512u };
    const u32 TOUT = 1023u;
    u32 vus = 0, joueursVus = 0, empreinte = 0;
    i32 v[8];
    for (const char *ligne = texte; *ligne; ) {
        using sauvegarde::Commence;
        using sauvegarde::LireNombres;
        if (Commence(ligne, "version=")) {
            if (!LireNombres(ligne + 8, v, 1) || v[0] != VERSION_SAUVEGARDE) return false;
            vus |= VERSION;
        } else if (Commence(ligne, "pas=")) {
            if (!LireNombres(ligne + 4, v, 1) || v[0] < 0 || v[0] > 2 * PAS_PAR_MI_TEMPS) return false;
            lu.pas = v[0]; vus |= PAS;
        } else if (Commence(ligne, "periode=")) {
            if (!LireNombres(ligne + 8, v, 1) || v[0] < 0 || v[0] > (i32)Periode::Termine) return false;
            lu.periode = (Periode)v[0]; vus |= PERIODE;
        } else if (Commence(ligne, "score=")) {
            if (!LireNombres(ligne + 6, v, 2) || v[0] < 0 || v[1] < 0) return false;
            lu.score[0] = v[0]; lu.score[1] = v[1]; vus |= SCORE;
        } else if (Commence(ligne, "actif=")) {
            if (!LireNombres(ligne + 6, v, 2)) return false;
            if (v[0] < 0 || v[0] >= JOUEURS_PAR_EQUIPE) return false;
            if (v[1] < JOUEURS_PAR_EQUIPE || v[1] >= NB_FOOTBALLEURS) return false;
            lu.actif[0] = v[0]; lu.actif[1] = v[1]; vus |= ACTIF;
        } else if (Commence(ligne, "dernier=")) {
            if (!LireNombres(ligne + 8, v, 1) || v[0] < -1 || v[0] > 1) return false;
            lu.dernierTouche = v[0]; vus |= DERNIER;
        } else if (Commence(ligne, "hasard=")) {
            if (!LireNombres(ligne + 7, v, 1)) return false;
            lu.hasard.etat = (u32)v[0]; vus |= HASARD;
        } else if (Commence(ligne, "ballon=")) {
            if (!LireNombres(ligne + 7, v, 6)) return false;
            lu.ballon.x = v[0]; lu.ballon.y = v[1]; lu.ballon.z = v[2];
            lu.ballon.vx = v[3]; lu.ballon.vy = v[4]; lu.ballon.vz = v[5];
            vus |= BALLON;
        } else if (Commence(ligne, "arbitre=")) {
            if (!LireNombres(ligne + 8, v, 2)) return false;
            lu.arbitre.x = v[0]; lu.arbitre.y = v[1]; vus |= ARBITRE;
        } else if (Commence(ligne, "joueur=")) {
            if (!LireNombres(ligne + 7, v, 7)) return false;
            const i32 i = v[0];
            if (i < 0 || i >= NB_FOOTBALLEURS || (joueursVus & (1u << i))) return false;
            if (v[5] < 0 || v[5] > 15 || v[6] < 0 || v[6] > (i32)Action::Chute) return false;
            Footballeur &f = lu.joueurs[i];
            f.x = v[1]; f.y = v[2]; f.vx = v[3]; f.vy = v[4];
            f.direction = v[5]; f.action = (Action)v[6];
            joueursVus |= 1u << i;
        } else if (Commence(ligne, "empreinte=")) {
            if (!LireNombres(ligne + 10, v, 1)) return false;
            empreinte = (u32)v[0]; vus |= EMPREINTE;
        }
        // Les commentaires (#) et les clés inconnues sont ignorés.
        while (*ligne && *ligne != '\n') ++ligne;
        if (*ligne == '\n') ++ligne;
    }
    if (vus != TOUT || joueursVus != (1u << NB_FOOTBALLEURS) - 1u) return false;
    if (lu.Empreinte() != empreinte) return false;
    m = lu;
    return true;
}

} // namespace match
