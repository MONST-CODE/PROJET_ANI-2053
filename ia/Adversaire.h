// ia/Adversaire.h : l'ordinateur tient la manette de l'équipe bleue (membre B, S5). Fichier PUR.
//
// Il ne triche pas : il lit le match et rend une Commande, comme un clavier. Il tient la touche de tir
// pour charger la jauge, vise avec les flèches, sprinte et se fatigue comme l'humain.
//
// Cinq niveaux. Ce qui change : le temps de réaction, l'hésitation balle au pied, les mauvais choix, la
// précision de la jauge, l'anticipation, les tacles, et le sérieux de ses partenaires et de son gardien
// (effet::Jeu::qualite). Jamais la vitesse ni la puissance.
//
// Son hasard est À PART de celui du match : même graine, même partie.
#pragma once

#include "../effet/Jeu.h"

namespace ia {

using match::i32;
using match::u32;
using effet::Vec;

constexpr i32 NB_NIVEAUX = 5;

struct Niveau {
    const char *nom;
    const char *description;
    i32 reaction;        // pas entre deux décisions
    i32 hesitation;      // pas balle au pied avant sa première décision
    i32 erreur;          // % de mauvais choix : garder le ballon au lieu de le jouer
    i32 imprecision;     // % d'écart possible sur la jauge
    i32 effort;          // % du temps où il accepte de sprinter
    i32 anticipation;    // pas d'avance : il court où le ballon SERA
    i32 tacle;           // % de chances par décision de tacler quand il le peut
    i32 maladresse;      // % de chances par décision de tacler trop tôt (souvent une faute)
    i32 qualite;         // 0 à 100 : partenaires et gardien
};

// `niveau` de 1 à 5 ; hors bornes, on prend le plus proche.
inline const Niveau &LeNiveau(i32 niveau) {
    static const Niveau niveaux[NB_NIVEAUX] = {
        {"Débutant",  "il découvre le ballon",            40, 70, 60, 45,  5,  0,  2, 3,  10},
        {"Amateur",   "il joue le dimanche",              28, 45, 40, 32, 25,  2,  4, 2,  35},
        {"Confirmé",  "il connaît le terrain",            18, 26, 22, 20, 50,  5,  7, 1,  60},
        {"Expert",    "il anticipe et il va vite",        11, 14, 10, 11, 75,  8,  8, 0,  82},
        {"Légende",   "le quartier parle encore de lui",   7,  6,  3,  5, 95, 10,  8, 0, 100},
    };
    const i32 i = niveau < 1 ? 0 : (niveau > NB_NIVEAUX ? NB_NIVEAUX - 1 : niveau - 1);
    return niveaux[i];
}

// Le plan de jeu que choisit la machine, selon son niveau.
inline effet::Plan LePlan(i32 niveau) {
    using namespace effet;
    static const Plan plans[NB_NIVEAUX] = {
        {Dispositif::Losange, Attaque::Possession, Defense::BlocBas},
        {Dispositif::Mur, Attaque::Direct, Defense::BlocBas},
        {Dispositif::Losange, Attaque::Ailes, Defense::Equilibre},
        {Dispositif::Carre, Attaque::Direct, Defense::Equilibre},
        {Dispositif::Losange, Attaque::Possession, Defense::Pressing},
    };
    return plans[niveau < 1 ? 0 : (niveau > NB_NIVEAUX ? NB_NIVEAUX - 1 : niveau - 1)];
}

struct Adversaire {
    static constexpr float PORTEE = 10500.f;   // mm : au-delà, il ne tire pas

    Niveau n = LeNiveau(1);
    i32 equipe = 1;
    match::Hasard hasard;
    i32 pas = 0;
    i32 balleAuPied = 0;           // pas passés avec le ballon
    i32 tenir = 0;                 // pas pendant lesquels la touche reste enfoncée
    effet::Frappe touche = effet::Frappe::Aucune;
    Vec route;                     // où il a décidé de courir
    Vec visee;

    void Preparer(const Niveau &leNiveau, i32 lEquipe, u32 graine) {
        *this = Adversaire{};
        n = leNiveau;
        equipe = lEquipe;
        hasard.Graine(graine);
    }

    // Les bits de poids fort : ceux de poids faible d'un générateur congruentiel se répètent vite.
    i32 De(i32 max) { return (i32)((hasard.Suivant() >> 16) % (u32)max); }
    bool Chance(i32 pourcent) { return De(100) < pourcent; }

    effet::Commande Jouer(const match::Match &m, const effet::Jeu &jeu) {
        const i32 moi = m.actif[equipe];
        const bool regard = ++pas % n.reaction == 0;
        effet::Commande c;

        if (jeu.reprise.equipe >= 0) {
            if (jeu.reprise.equipe != equipe || !jeu.reprise.pret) { tenir = 0; touche = effet::Frappe::Aucune; return c; }
            if (tenir == 0 && jeu.reprise.pretDepuis > 25 + n.reaction && touche == effet::Frappe::Aucune) {
                if (jeu.reprise.type == effet::Arret::Penalty) {
                    const i32 cote = De(5);                                 // deux fois sur cinq à gauche, deux à droite, une au milieu
                    Appuyer(effet::Frappe::Tir, .52f, effet::Unite({(float)m.Sens(equipe), cote < 2 ? 1.f : cote < 4 ? -1.f : 0.f}));
                    return Tenir(c);
                }
                const bool loin = jeu.reprise.type == effet::Arret::Corner || jeu.reprise.type == effet::Arret::SortieDeBut;
                Appuyer(loin ? effet::Frappe::Lob : effet::Frappe::Passe, .45f, VersLePlusLibre(m, moi));
            }
            return Tenir(c);
        }
        const bool balle = jeu.porteur == moi;
        balleAuPied = balle ? balleAuPied + 1 : 0;
        if (tenir > 0 && !balle && jeu.receveur != moi) tenir = 0;           // on lui a pris le ballon
        if (tenir > 0) return Tenir(c);
        touche = effet::Frappe::Aucune;

        if (balle) { if (regard && balleAuPied > n.hesitation) DeciderAvecBallon(m, jeu, moi); if (tenir > 0) return Tenir(c); if (regard || balleAuPied == 1) route = Percer(m, moi); }
        else if (jeu.receveur == moi) return c;                              // il va au ballon tout seul
        else SansBallon(m, jeu, moi, regard, c);
        Diriger(c, route);
        c.sprint = c.sprint || (balle && AdversaireLePlusProche(m, moi) > 2600.f && pas % 200 < 2 * n.effort);
        return c;
    }

private:
    void Appuyer(effet::Frappe f, float force, Vec dir) {
        force += (float)(De(201) - 100) / 100.f * (float)n.imprecision / 100.f;
        touche = f;
        tenir = 1 + (i32)(effet::Borne(force, .08f, 1.f) * (f == effet::Frappe::Tir ? 54.f : 44.f));
        visee = dir;
    }
    effet::Commande Tenir(effet::Commande c) {
        Diriger(c, visee);
        if (tenir > 0) {
            --tenir;
            c.tir = touche == effet::Frappe::Tir;
            c.passe = touche == effet::Frappe::Passe;
            c.lob = touche == effet::Frappe::Lob;
        }
        return c;
    }
    static void Diriger(match::Entree &e, Vec d) {        // huit directions, comme les flèches
        e.dx = (signed char)(d.x > .38f ? 1 : (d.x < -.38f ? -1 : 0));
        e.dy = (signed char)(d.y > .38f ? 1 : (d.y < -.38f ? -1 : 0));
    }

    float AdversaireLePlusProche(const match::Match &m, i32 moi) const {
        float min = 1e9f;
        for (i32 i = (1 - equipe) * 5; i < (1 - equipe) * 5 + 5; ++i) {
            const float d = effet::Norme(effet::Ou(m.joueurs[i]) - effet::Ou(m.joueurs[moi]));
            if (d < min) min = d;
        }
        return min;
    }

    // Le partenaire démarqué, de préférence vers l'avant, sans adversaire sur le chemin.
    Vec VersLePlusLibre(const match::Match &m, i32 moi) const {
        const Vec p = effet::Ou(m.joueurs[moi]);
        const float sens = (float)m.Sens(equipe);
        Vec meilleure{sens, 0.f};
        float max = -1e9f;
        for (i32 i = equipe * 5; i < equipe * 5 + 4; ++i) {
            if (i == moi) continue;
            const Vec q = effet::Ou(m.joueurs[i]), d = q - p;
            const float loin = effet::Norme(d);
            float note = d.x * sens * .5f - effet::Abs(loin - 6000.f) * .3f;
            for (i32 k = (1 - equipe) * 5; k < (1 - equipe) * 5 + 5; ++k) {
                const Vec o = effet::Ou(m.joueurs[k]);
                const float t = effet::Borne(effet::Point(o - p, d) / (loin * loin + 1.f), 0.f, 1.f);
                const float ecart = effet::Norme(o - (p + d * t));
                if (ecart < 1600.f) note -= (1600.f - ecart) * 3.f;
            }
            if (note > max) { max = note; meilleure = effet::Unite(d); }
        }
        return meilleure;
    }

    void DeciderAvecBallon(const match::Match &m, const effet::Jeu &jeu, i32 moi) {
        const Vec p = effet::Ou(m.joueurs[moi]);
        const float sens = (float)m.Sens(equipe), presse = AdversaireLePlusProche(m, moi);
        if (jeu.dansLesMains || effet::EstGardien(moi)) {
            if (balleAuPied > 40) Appuyer(presse < 3000.f ? effet::Frappe::Lob : effet::Frappe::Passe, .5f, VersLePlusLibre(m, moi));
            return;
        }
        if (Chance(n.erreur)) return;
        const Vec but{(float)m.ButAttaque(equipe), 0.f};
        const float loin = effet::Norme(but - p);
        const bool angle = (but.x - p.x) * sens > effet::Abs(p.y) * .45f;
        if (loin < PORTEE && angle && (loin < 6000.f || Chance(30))) {
            const float gardien = (float)m.joueurs[effet::LeGardien(1 - equipe)].y;
            const float cote = gardien > 150.f ? -1.f : (gardien < -150.f ? 1.f : (Chance(50) ? 1.f : -1.f));
            Appuyer(effet::Frappe::Tir, .42f + loin / 30000.f, effet::Unite({sens, cote}));
            return;
        }
        if (presse < 1900.f || Chance(12)) Appuyer(effet::Frappe::Passe, .35f, VersLePlusLibre(m, moi));
    }

    // Vers le but, en contournant celui qui barre la route.
    Vec Percer(const match::Match &m, i32 moi) const {
        const Vec p = effet::Ou(m.joueurs[moi]);
        const float sens = (float)m.Sens(equipe);
        Vec d = effet::Unite(Vec{(float)m.ButAttaque(equipe) - sens * 3000.f, 0.f} - p);
        for (i32 i = (1 - equipe) * 5; i < (1 - equipe) * 5 + 4; ++i) {
            const Vec o = effet::Ou(m.joueurs[i]) - p;
            const float loin = effet::Norme(o);
            if (loin > 2600.f || effet::Point(effet::Unite(o), d) < .5f) continue;
            const Vec cote = effet::Perpendiculaire(d) * (effet::Point(effet::Perpendiculaire(d), o) > 0.f ? -1.f : 1.f);
            d = effet::Unite(d + cote * 1.1f);
        }
        if (effet::Abs(p.y) > 8700.f && d.y * p.y > 0.f) d.y = 0.f;       // il ne sort pas tout seul
        return d;
    }

    void SansBallon(const match::Match &m, const effet::Jeu &jeu, i32 moi, bool regard, effet::Commande &c) {
        const Vec p = effet::Ou(m.joueurs[moi]), b = effet::Ou(m.ballon);
        const float loin = effet::Norme(b - p);
        if (regard) {
            Vec but = b + Vec{(float)m.ballon.vx, (float)m.ballon.vy} * (float)n.anticipation;
            if (jeu.porteur >= 0) but = b + effet::Unite(Vec{-(float)m.ButAttaque(equipe), 0.f} - b) * 300.f;
            route = effet::Norme(but - p) < 250.f ? Vec{} : effet::Unite(but - p);
            const bool aLui = jeu.porteur >= 0 && jeu.porteur / 5 != equipe && !jeu.dansLesMains;
            if (aLui) {
                const Vec corps = effet::Ou(m.joueurs[jeu.porteur]) - p;
                if (loin < 1500.f && loin < effet::Norme(corps) && Chance(n.tacle)) c.tacle = true;      // le ballon d'abord
                else if (loin < 2300.f && Chance(n.maladresse)) c.tacle = true;
            }
        }
        c.sprint = loin > 1800.f && pas % 200 < 2 * n.effort;
    }
};

} // namespace ia
