// regles/Regles.h : la logique du match, sans écran, sans son, sans réseau.
// Aucun include de NKWindow, NKCanvas, NKAudio ni NKNetwor
// aucune bibliothèque standard. Positions en millimètres pas de temps fixe.
#pragma once

namespace match {

using i32 = int;
using u32 = unsigned int;

// Pas de temps fixe : 60 pas par seconde. La logique n'utilise jamais le temps d'image.
constexpr i32 PAS_PAR_SECONDE = 60;

// Terrain de quartier : 40 m x 20 m, origine au centre, en millimètres.
constexpr i32 DEMI_LONGUEUR = 20000;
constexpr i32 DEMI_LARGEUR  = 10000;

constexpr i32 JOUEURS_PAR_EQUIPE = 5;
constexpr i32 NB_FOOTBALLEURS    = 2 * JOUEURS_PAR_EQUIPE;

// Hasard maison (générateur congruentiel linéaire) : même graine, même suite,
// sur toutes les machines. Jamais rand(), sinon pas de rejeu possible.
struct Hasard {
    u32 etat = 1u;
    void Graine(u32 g) { etat = g ? g : 1u; }
    u32 Suivant() { etat = etat * 1664525u + 1013904223u; return etat; }
};

// La famille d'objets : une Entite a une position et une vitesse (mm et mm par pas).
struct Entite {
    i32 x = 0, y = 0;
    i32 vx = 0, vy = 0;
    void Avancer() { x += vx; y += vy; }
};

enum class Action : unsigned char { Arret, Course, Frappe, Tacle, Chute };

struct Footballeur : Entite {
    i32 equipe = 0;            // 0 ou 1
    i32 direction = 0;         // 0..15 : seize crans de 22,5 degrés
    Action action = Action::Arret;
};

struct Gardien : Footballeur {};

struct Ballon : Entite {
    i32 z = 0, vz = 0;         // hauteur (mm) : le ballon peut monter
    void AvancerBallon() {
        Avancer();
        // frottement au sol : 1/32 de la vitesse par pas (entiers, donc rejeu exact)
        vx -= vx / 32; vy -= vy / 32;
        if (z > 0 || vz > 0) { z += vz; vz -= 10; if (z < 0) { z = 0; vz = -vz / 2; } }
    }
};

struct Arbitre : Entite {};

// Une entrée de joueur pour un pas (ce que l'invité enverra au réseau).
struct Entree {
    signed char dx = 0, dy = 0;   // -1, 0 ou 1
    bool tir = false;
};

constexpr i32 VITESSE_COURSE = 100;  // mm par pas = 6 m/s
constexpr i32 FORCE_TIR      = 400;  // mm par pas

struct Match {
    Footballeur joueurs[NB_FOOTBALLEURS];
    Ballon ballon;
    Arbitre arbitre;
    Hasard hasard;
    i32 score[2] = {0, 0};
    i32 pas = 0;
    i32 actif[2] = {4, 9};       // footballeur commandé par chaque humain

    void Initialiser(u32 graine) {
        hasard.Graine(graine);
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) {
            Footballeur &f = joueurs[i];
            f.equipe = i / JOUEURS_PAR_EQUIPE;
            const i32 rang = i % JOUEURS_PAR_EQUIPE;
            const i32 cote = f.equipe == 0 ? -1 : 1;
            f.x = cote * (3000 + rang * 3000);
            f.y = (rang - 2) * 3000;
            f.vx = f.vy = 0;
            f.direction = f.equipe == 0 ? 0 : 8;
            f.action = Action::Arret;
        }
        ballon = Ballon{};
        arbitre = Arbitre{}; arbitre.y = DEMI_LARGEUR - 1000;
        score[0] = score[1] = 0;
        pas = 0;
    }

    // Un pas de logique, avec l'entrée de chaque humain.
    void Pas(const Entree entrees[2]) {
        for (i32 e = 0; e < 2; ++e) {
            Footballeur &f = joueurs[actif[e]];
            f.vx = entrees[e].dx * VITESSE_COURSE;
            f.vy = entrees[e].dy * VITESSE_COURSE;
            f.action = (f.vx || f.vy) ? Action::Course : Action::Arret;
            if (entrees[e].tir && Proche(f, ballon)) {
                ballon.vx = (f.equipe == 0 ? 1 : -1) * FORCE_TIR;
                ballon.vy = 0;
                f.action = Action::Frappe;
            }
        }
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) { joueurs[i].Avancer(); Borner(joueurs[i]); }
        ballon.AvancerBallon();
        VerifierBut();
        ++pas;
    }

    static bool Proche(const Entite &a, const Entite &b) {
        const i32 dx = a.x - b.x, dy = a.y - b.y;
        return dx * dx + dy * dy <= 800 * 800;   // distances au carré : pas de racine
    }
    static void Borner(Entite &e) {
        if (e.x < -DEMI_LONGUEUR) e.x = -DEMI_LONGUEUR;
        if (e.x >  DEMI_LONGUEUR) e.x =  DEMI_LONGUEUR;
        if (e.y < -DEMI_LARGEUR)  e.y = -DEMI_LARGEUR;
        if (e.y >  DEMI_LARGEUR)  e.y =  DEMI_LARGEUR;
    }
    void VerifierBut() {
        const i32 demiBut = 2500;
        if (ballon.y > -demiBut && ballon.y < demiBut) {
            if (ballon.x >  DEMI_LONGUEUR) { ++score[0]; ballon = Ballon{}; }
            if (ballon.x < -DEMI_LONGUEUR) { ++score[1]; ballon = Ballon{}; }
        }
    }

    // Empreinte de l'état : deux états égaux ont la même empreinte (FNV-1a sur les champs).
    u32 Empreinte() const {
        u32 h = 2166136261u;
        auto melange = [&h](i32 v) { h ^= (u32)v; h *= 16777619u; };
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) {
            melange(joueurs[i].x); melange(joueurs[i].y);
            melange(joueurs[i].vx); melange(joueurs[i].vy);
            melange((i32)joueurs[i].action);
        }
        melange(ballon.x); melange(ballon.y); melange(ballon.z);
        melange(ballon.vx); melange(ballon.vy); melange(ballon.vz);
        melange(score[0]); melange(score[1]); melange(pas);
        melange((i32)hasard.etat);
        return h;
    }
};

} // namespace match
