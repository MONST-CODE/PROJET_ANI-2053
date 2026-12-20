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

// Un match de quartier : deux mi-temps de 3 minutes de jeu.
constexpr i32 PAS_PAR_MI_TEMPS = 3 * 60 * PAS_PAR_SECONDE;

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
        // frottement : le ballon perd 1/32 de sa vitesse par pas. Écrit `v * 31 / 32` et non
        // `v -= v / 32` : la troncature fait alors tomber la vitesse à zéro au lieu de la
        // laisser bloquée à 31 mm par pas (le ballon ne s'arrêtait jamais).
        vx = vx * 31 / 32; vy = vy * 31 / 32;
        if (z > 0 || vz > 0) { z += vz; vz -= 10; if (z < 0) { z = 0; vz = -vz / 2; } }
    }
};

struct Arbitre : Entite {};

// Une entrée de joueur pour un pas (ce que l'invité enverra au réseau).
struct Entree {
    signed char dx = 0, dy = 0;   // -1, 0 ou 1
    bool tir = false;
    bool passe = false;
    bool changer = false;         // prendre le coéquipier le plus proche du ballon
    bool tacle = false;           // glisser : prend le ballon, ou fait faute sur l'adversaire
};

enum class Periode : unsigned char { PremiereMiTemps, SecondeMiTemps, Termine };

// Ce qui s'est passé pendant un pas. L'écran et le son les lisent après Pas() ;
// la logique ne sait rien d'eux.
// Les nouveaux types s'ajoutent à la fin : les numéros déjà utilisés ne bougent pas.
enum class TypeEvenement : unsigned char {
    Frappe, Passe, Rebond, But, Changement,   // Rebond : murets de S2, plus émis depuis S3
    Touche, SortieDeBut, Corner, Tacle, Faute, MiTemps, FinDuMatch
};

struct Evenement {
    TypeEvenement type;
    i32 equipe;                   // équipe concernée (-1 si aucune)
    i32 x, y;                     // où, pour placer le son ou un effet
};

constexpr i32 MAX_EVENEMENTS = 32;

constexpr i32 VITESSE_COURSE = 100;  // mm par pas = 6 m/s
constexpr i32 FORCE_TIR      = 400;  // mm par pas
constexpr i32 FORCE_PASSE    = 250;  // mm par pas
constexpr i32 LEVEE_TIR      = 60;   // vitesse verticale d'un tir (mm par pas)
constexpr i32 DEMI_BUT       = 2500; // le but fait 5 m de large
constexpr i32 PORTEE_PIED    = 800;  // distance à laquelle on touche le ballon

// Racine carrée entière (méthode de Newton) : assez précise pour orienter une passe,
// et identique sur toutes les machines, contrairement à sqrtf.
inline i32 RacineEntiere(i32 n) {
    if (n <= 0) return 0;
    i32 x = n, y = (x + 1) / 2;
    while (y < x) { x = y; y = (x + n / x) / 2; }
    return x;
}

// Le cran de direction (0..15) d'un déplacement clavier : 0 vers la droite,
// 4 vers le bas de l'écran, 8 vers la gauche, 12 vers le haut.
inline i32 CranDirection(i32 dx, i32 dy) {
    static const i32 crans[3][3] = {
        {10, 8, 6},   // dx = -1 : haut-gauche, gauche, bas-gauche
        {12, -1, 4},  // dx =  0 : haut, (immobile), bas
        {14, 0, 2},   // dx = +1 : haut-droite, droite, bas-droite
    };
    return crans[dx + 1][dy + 1];
}

struct Match {
    Footballeur joueurs[NB_FOOTBALLEURS];
    Ballon ballon;
    Arbitre arbitre;
    Hasard hasard;
    i32 score[2] = {0, 0};
    i32 pas = 0;
    i32 actif[2] = {4, 9};       // footballeur commandé par chaque humain
    Periode periode = Periode::PremiereMiTemps;
    i32 dernierTouche = -1;      // équipe qui a touché le ballon en dernier (-1 : personne)

    void Initialiser(u32 graine) {
        hasard.Graine(graine);
        periode = Periode::PremiereMiTemps;
        PlacerLesEquipes();
        arbitre = Arbitre{}; arbitre.y = DEMI_LARGEUR - 1000;
        score[0] = score[1] = 0;
        pas = 0;
        actif[0] = 4; actif[1] = 9;
        nbEvenements = 0;
    }

    // Sens d'attaque : en première mi-temps l'équipe 0 attaque vers +x, puis on change de côté.
    i32 Sens(i32 equipe) const {
        const i32 sens = equipe == 0 ? 1 : -1;
        return periode == Periode::SecondeMiTemps ? -sens : sens;
    }
    i32 ButAttaque(i32 equipe) const { return Sens(equipe) * DEMI_LONGUEUR; }

    // Chaque équipe dans sa moitié, face au but adverse, ballon au centre.
    void PlacerLesEquipes() {
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) {
            Footballeur &f = joueurs[i];
            f.equipe = i / JOUEURS_PAR_EQUIPE;
            const i32 rang = i % JOUEURS_PAR_EQUIPE;
            f.x = -Sens(f.equipe) * (3000 + rang * 3000);
            f.y = (rang - 2) * 3000;
            f.vx = f.vy = 0;
            f.direction = Sens(f.equipe) > 0 ? 0 : 8;
            f.action = Action::Arret;
        }
        ballon = Ballon{};
        dernierTouche = -1;
    }

    // -1 : match nul ou pas fini ; sinon l'équipe gagnante.
    i32 Vainqueur() const {
        if (periode != Periode::Termine || score[0] == score[1]) return -1;
        return score[0] > score[1] ? 0 : 1;
    }

    Evenement evenements[MAX_EVENEMENTS];
    i32 nbEvenements = 0;

    // Un pas de logique, avec l'entrée de chaque humain.
    // Une fois le match terminé, Pas() ne change plus rien.
    void Pas(const Entree entrees[2]) {
        nbEvenements = 0;
        if (periode == Periode::Termine) return;
        // D'abord les deux déplacements, puis les deux actions : une chute causée par l'équipe 0
        // n'est pas effacée par l'entrée de l'équipe 1 dans le même pas.
        for (i32 e = 0; e < 2; ++e) {
            if (entrees[e].changer) ChangerFootballeur(e);
            Deplacer(joueurs[actif[e]], entrees[e]);
        }
        for (i32 e = 0; e < 2; ++e) Agir(joueurs[actif[e]], entrees[e]);
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) { joueurs[i].Avancer(); Borner(joueurs[i]); }
        ballon.AvancerBallon();
        if (!VerifierBut()) VerifierSortie();
        ++pas;
        AvancerChrono();
    }

    // Sifflet de la mi-temps puis de la fin. Le score est gardé, les équipes changent de côté.
    void AvancerChrono() {
        if (periode == Periode::PremiereMiTemps && pas == PAS_PAR_MI_TEMPS) {
            periode = Periode::SecondeMiTemps;
            PlacerLesEquipes();
            Signaler(TypeEvenement::MiTemps, -1, 0, 0);
        } else if (periode == Periode::SecondeMiTemps && pas == 2 * PAS_PAR_MI_TEMPS) {
            periode = Periode::Termine;
            for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) { joueurs[i].vx = joueurs[i].vy = 0; joueurs[i].action = Action::Arret; }
            ballon.vx = ballon.vy = ballon.vz = 0;
            Signaler(TypeEvenement::FinDuMatch, Vainqueur(), 0, 0);
        }
    }

    void Deplacer(Footballeur &f, const Entree &entree) {
        f.vx = entree.dx * VITESSE_COURSE;
        f.vy = entree.dy * VITESSE_COURSE;
        f.action = (f.vx || f.vy) ? Action::Course : Action::Arret;
        if (f.action == Action::Course) f.direction = CranDirection(entree.dx, entree.dy);
    }

    void Agir(Footballeur &f, const Entree &entree) {
        if (entree.tacle) { Tacler(f); return; }
        if (!Proche(f, ballon)) return;
        if (entree.tir) Tirer(f);
        else if (entree.passe) Passer(f);
    }

    // Vers le milieu du but adverse, un peu en l'air.
    void Tirer(Footballeur &f) {
        LancerBallon(ButAttaque(f.equipe) - ballon.x, -ballon.y, FORCE_TIR);
        ballon.vz = LEVEE_TIR;
        dernierTouche = f.equipe;
        f.action = Action::Frappe;
        Signaler(TypeEvenement::Frappe, f.equipe, f.x, f.y);
    }

    // Au sol, vers le coéquipier le plus proche.
    void Passer(Footballeur &f) {
        const i32 cible = CoequipierLePlusProche(f.equipe, f.x, f.y, &f);
        if (cible < 0) return;
        LancerBallon(joueurs[cible].x - ballon.x, joueurs[cible].y - ballon.y, FORCE_PASSE);
        dernierTouche = f.equipe;
        f.action = Action::Frappe;
        Signaler(TypeEvenement::Passe, f.equipe, f.x, f.y);
    }

    // Le tacle prend le ballon s'il est à portée. Sinon, s'il touche un adversaire, c'est une faute :
    // l'adversaire tombe et son équipe obtient un coup franc à l'endroit de la faute.
    void Tacler(Footballeur &f) {
        f.action = Action::Tacle;
        if (Proche(f, ballon) && ballon.z == 0) {
            ballon.vx = ballon.vy = 0;
            dernierTouche = f.equipe;
            Signaler(TypeEvenement::Tacle, f.equipe, f.x, f.y);
            return;
        }
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) {
            Footballeur &victime = joueurs[i];
            if (victime.equipe == f.equipe || !Proche(f, victime)) continue;
            victime.vx = victime.vy = 0;
            victime.action = Action::Chute;
            Signaler(TypeEvenement::Faute, victime.equipe, victime.x, victime.y);
            Remettre(victime.equipe, victime.x, victime.y);
            return;
        }
    }

    void LancerBallon(i32 dx, i32 dy, i32 force) {
        const i32 distance = RacineEntiere(dx * dx + dy * dy);
        if (distance == 0) return;
        ballon.vx = dx * force / distance;
        ballon.vy = dy * force / distance;
    }

    void ChangerFootballeur(i32 equipe) {
        const i32 nouveau = CoequipierLePlusProche(equipe, ballon.x, ballon.y, &joueurs[actif[equipe]]);
        if (nouveau < 0) return;
        joueurs[actif[equipe]].vx = joueurs[actif[equipe]].vy = 0;
        joueurs[actif[equipe]].action = Action::Arret;
        actif[equipe] = nouveau;
        Signaler(TypeEvenement::Changement, equipe, joueurs[nouveau].x, joueurs[nouveau].y);
    }

    // Le footballeur de l'équipe le plus proche du point (x, y), sauf `exclu`.
    i32 CoequipierLePlusProche(i32 equipe, i32 x, i32 y, const Footballeur *exclu) const {
        i32 meilleur = -1, meilleureDistance = 0;
        for (i32 i = equipe * JOUEURS_PAR_EQUIPE; i < (equipe + 1) * JOUEURS_PAR_EQUIPE; ++i) {
            if (&joueurs[i] == exclu) continue;
            const i32 dx = (joueurs[i].x - x) / 10, dy = (joueurs[i].y - y) / 10; // en cm : pas de dépassement
            const i32 d = dx * dx + dy * dy;
            if (meilleur < 0 || d < meilleureDistance) { meilleur = i; meilleureDistance = d; }
        }
        return meilleur;
    }

    static bool Proche(const Entite &a, const Entite &b) {
        const i32 dx = a.x - b.x, dy = a.y - b.y;
        return dx * dx + dy * dy <= PORTEE_PIED * PORTEE_PIED;   // distances au carré : pas de racine
    }
    static void Borner(Entite &e) {
        if (e.x < -DEMI_LONGUEUR) e.x = -DEMI_LONGUEUR;
        if (e.x >  DEMI_LONGUEUR) e.x =  DEMI_LONGUEUR;
        if (e.y < -DEMI_LARGEUR)  e.y = -DEMI_LARGEUR;
        if (e.y >  DEMI_LARGEUR)  e.y =  DEMI_LARGEUR;
    }

    // Un but se marque au ras du sol ou sous la barre (2 m). Rend vrai s'il y a eu but.
    bool VerifierBut() {
        if (ballon.y <= -DEMI_BUT || ballon.y >= DEMI_BUT || ballon.z > 2000) return false;
        i32 marqueur = -1;
        if (ballon.x >  DEMI_LONGUEUR) marqueur = Sens(0) > 0 ? 0 : 1;   // le but de droite
        if (ballon.x < -DEMI_LONGUEUR) marqueur = Sens(0) > 0 ? 1 : 0;   // le but de gauche
        if (marqueur < 0) return false;
        ++score[marqueur];
        Signaler(TypeEvenement::But, marqueur, ballon.x, ballon.y);
        ballon = Ballon{};
        dernierTouche = -1;
        return true;
    }

    // L'arbitre (S3, remplace les murets de D4) : ballon sorti, la relance va à l'équipe
    // qui ne l'a pas touché en dernier.
    void VerifierSortie() {
        const i32 relance = dernierTouche < 0 ? -1 : 1 - dernierTouche;
        if (ballon.y < -DEMI_LARGEUR || ballon.y > DEMI_LARGEUR) {
            const i32 bord = ballon.y < 0 ? -DEMI_LARGEUR : DEMI_LARGEUR;
            const i32 x = ballon.x < -DEMI_LONGUEUR ? -DEMI_LONGUEUR : ballon.x > DEMI_LONGUEUR ? DEMI_LONGUEUR : ballon.x;
            const i32 equipe = relance < 0 ? (ballon.x < 0 ? 0 : 1) : relance;
            Signaler(TypeEvenement::Touche, equipe, x, bord);
            Remettre(equipe, x, bord);
            return;
        }
        if (ballon.x < -DEMI_LONGUEUR || ballon.x > DEMI_LONGUEUR) {
            const i32 cote = ballon.x < 0 ? -1 : 1;
            // L'équipe qui défend ce but est celle qui attaque de l'autre côté.
            const i32 defense = Sens(0) == cote ? 1 : 0;
            if (dernierTouche == defense) {           // le défenseur l'a sorti : corner
                const i32 x = cote * DEMI_LONGUEUR, y = ballon.y < 0 ? -DEMI_LARGEUR : DEMI_LARGEUR;
                Signaler(TypeEvenement::Corner, 1 - defense, x, y);
                Remettre(1 - defense, x, y);
            } else {                                  // sinon : sortie de but pour la défense
                const i32 x = cote * (DEMI_LONGUEUR - 2000);
                Signaler(TypeEvenement::SortieDeBut, defense, x, 0);
                Remettre(defense, x, 0);
            }
        }
    }

    // Ballon arrêté au point de reprise ; le footballeur le plus proche de l'équipe qui relance
    // vient le prendre et devient le footballeur actif de son humain.
    void Remettre(i32 equipe, i32 x, i32 y) {
        ballon = Ballon{};
        ballon.x = x; ballon.y = y;
        dernierTouche = -1;
        const i32 tireur = CoequipierLePlusProche(equipe, x, y, nullptr);
        joueurs[tireur].x = x; joueurs[tireur].y = y;
        joueurs[tireur].vx = joueurs[tireur].vy = 0;
        actif[equipe] = tireur;
    }

    void Signaler(TypeEvenement type, i32 equipe, i32 x, i32 y) {
        if (nbEvenements < MAX_EVENEMENTS) evenements[nbEvenements++] = Evenement{type, equipe, x, y};
    }

    i32 Compter(TypeEvenement type) const {
        i32 n = 0;
        for (i32 i = 0; i < nbEvenements; ++i) if (evenements[i].type == type) ++n;
        return n;
    }

    // Empreinte de l'état : deux états égaux ont la même empreinte (FNV-1a sur les champs).
    u32 Empreinte() const {
        u32 h = 2166136261u;
        auto melange = [&h](i32 v) { h ^= (u32)v; h *= 16777619u; };
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) {
            melange(joueurs[i].x); melange(joueurs[i].y);
            melange(joueurs[i].vx); melange(joueurs[i].vy);
            melange((i32)joueurs[i].action); melange(joueurs[i].direction);
        }
        melange(ballon.x); melange(ballon.y); melange(ballon.z);
        melange(ballon.vx); melange(ballon.vy); melange(ballon.vz);
        melange(score[0]); melange(score[1]); melange(pas);
        melange(actif[0]); melange(actif[1]);
        melange((i32)periode); melange(dernierTouche);
        melange((i32)hasard.etat);
        return h;
    }
};

} // namespace match
