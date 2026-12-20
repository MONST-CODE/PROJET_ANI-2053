// ecran/Animation.h : quelle image de la planche montrer pour un footballeur (membre B, S2-S3).
//
// Fichier PUR (aucun include du moteur) : il se teste en console, tests/test_animation.cpp.
//
// La planche d'un footballeur (ressources/planches/*.png, fabriquée par outils/fabrique_planches)
// est une grille d'images de 32 x 32 pixels :
//   - 4 colonnes : les 4 images d'une action ;
//   - 12 lignes  : 4 actions (course, frappe, tacle, chute) x 3 directions (droite, bas, haut).
//     La gauche n'est pas dessinée : c'est la droite retournée (SetFlipX), comme le conseille
//     le plan J08 (§ 2.4).
//
// La cadence se compte en PAS DE LOGIQUE, jamais en images affichées : Animateur::Pas() est
// appelé une fois par pas de 1/60 s. Un écran à 144 Hz et un écran à 30 Hz montrent donc la
// même image au même moment du match.
#pragma once

#include "../regles/Regles.h"

namespace ecran {

using i32 = match::i32;

constexpr i32 TAILLE_IMAGE = 32;           // une image de planche : 32 x 32 pixels
constexpr i32 IMAGES_PAR_ACTION = 4;
constexpr i32 DIRECTIONS_DESSINEES = 3;    // droite, bas, haut
constexpr i32 LIGNES_PLANCHE = 4 * DIRECTIONS_DESSINEES;

// Durée d'une image, en pas de logique.
constexpr i32 PAS_PAR_IMAGE_COURSE = 6;    // 10 images par seconde : un pas de course naturel
constexpr i32 PAS_PAR_IMAGE_GESTE  = 5;    // frappe et tacle : 4 x 5 = 20 pas = 1/3 s
constexpr i32 PAS_PAR_IMAGE_CHUTE  = 8;    // chute : 4 x 8 = 32 pas, puis on reste au sol
constexpr i32 PAS_AU_SOL           = 28;   // ... encore 28 pas couché : une chute dure 1 s

// L'ordre des blocs de lignes dans la planche.
enum class Geste : i32 { Course = 0, Frappe = 1, Tacle = 2, Chute = 3 };

// Les quatre directions affichées. La logique en a seize (crans de 22,5 degrés).
enum class Sens4 : i32 { Droite = 0, Bas = 1, Gauche = 2, Haut = 3 };

// Cran 0 = droite, 4 = bas, 8 = gauche, 12 = haut (voir CranDirection dans regles/Regles.h).
// Les diagonales (crans 2, 6, 10, 14) sont données au mouvement horizontal : vu de dessus,
// un footballeur qui court en biais se lit mieux de profil.
inline Sens4 SensDepuisCran(i32 cran) {
    const i32 c = cran & 15;
    if (c >= 3 && c <= 5) return Sens4::Bas;
    if (c >= 11 && c <= 13) return Sens4::Haut;
    if (c >= 6 && c <= 10) return Sens4::Gauche;
    return Sens4::Droite;
}

// Où lire l'image dans la planche.
struct ImagePlanche {
    i32 colonne = 0;
    i32 ligne = 0;
    bool miroir = false;   // vrai : dessiner retournée (la gauche)
};

inline ImagePlanche Image(Geste geste, Sens4 sens, i32 numero) {
    ImagePlanche im;
    i32 ligneSens = 0;
    switch (sens) {
        case Sens4::Droite: ligneSens = 0; break;
        case Sens4::Gauche: ligneSens = 0; im.miroir = true; break;
        case Sens4::Bas:    ligneSens = 1; break;
        case Sens4::Haut:   ligneSens = 2; break;
    }
    im.ligne = (i32)geste * DIRECTIONS_DESSINEES + ligneSens;
    im.colonne = numero % IMAGES_PAR_ACTION;
    return im;
}

// L'état d'animation d'un footballeur à l'écran.
//
// Frappe, tacle et chute ne durent qu'un pas dans la logique (le pas suivant, Deplacer remet
// Course ou Arret). L'écran, lui, doit jouer le geste en entier : l'animateur le « tient »
// jusqu'à sa dernière image, puis revient à ce que dit la logique.
// Un geste démarre au moment où la logique PASSE à cette action (pas à chaque pas où elle y
// reste) : un footballeur tombé que personne ne relève ne retombe pas en boucle.
struct Animateur {
    Geste geste = Geste::Course;
    bool enGeste = false;          // un geste (frappe, tacle, chute) est en cours
    i32 pasDansGeste = 0;
    i32 pasDeCourse = 0;           // compte les pas de course, pour faire défiler les foulées
    bool immobile = true;
    match::Action precedente = match::Action::Arret;

    static i32 DureeGeste(Geste g) {
        if (g == Geste::Chute) return IMAGES_PAR_ACTION * PAS_PAR_IMAGE_CHUTE + PAS_AU_SOL;
        return IMAGES_PAR_ACTION * PAS_PAR_IMAGE_GESTE;
    }

    // Un pas de logique vient d'être joué ; `action` est celle du footballeur après ce pas.
    void Pas(match::Action action) {
        const bool nouveau = action != precedente;
        precedente = action;

        if (nouveau && (action == match::Action::Frappe || action == match::Action::Tacle ||
                        action == match::Action::Chute)) {
            // Une chute coupe tout ; un geste ne coupe pas une chute en cours.
            if (!(enGeste && geste == Geste::Chute) || action == match::Action::Chute) {
                geste = action == match::Action::Frappe ? Geste::Frappe
                      : action == match::Action::Tacle  ? Geste::Tacle : Geste::Chute;
                enGeste = true;
                pasDansGeste = 0;
                return;
            }
        }

        if (enGeste) {
            if (++pasDansGeste >= DureeGeste(geste)) { enGeste = false; geste = Geste::Course; }
            else return;
        }

        immobile = action != match::Action::Course;
        if (immobile) pasDeCourse = 0;
        else ++pasDeCourse;
    }

    // Lance un geste sans attendre que la logique le montre : l'invité ne voit qu'un état sur
    // trois pas, et apprend la frappe par l'événement (reseau/, canal fiable). `action` est
    // l'action de la logique qui correspond : si l'instantané la montre ensuite, le geste ne
    // recommence pas.
    void Lancer(Geste g, match::Action action) {
        geste = g;
        enGeste = true;
        pasDansGeste = 0;
        precedente = action;
    }

    // L'image à montrer maintenant, pour la direction `cran` (0..15) du footballeur.
    ImagePlanche ImageCourante(i32 cran) const {
        const Sens4 sens = SensDepuisCran(cran);
        if (enGeste) {
            const i32 duree = geste == Geste::Chute ? PAS_PAR_IMAGE_CHUTE : PAS_PAR_IMAGE_GESTE;
            i32 numero = pasDansGeste / duree;
            if (numero >= IMAGES_PAR_ACTION) numero = IMAGES_PAR_ACTION - 1;   // reste au sol
            return Image(geste, sens, numero);
        }
        // À l'arrêt : la première image de course, pieds joints.
        if (immobile) return Image(Geste::Course, sens, 0);
        return Image(Geste::Course, sens, (pasDeCourse / PAS_PAR_IMAGE_COURSE) % IMAGES_PAR_ACTION);
    }
};

// ---------------------------------------------------------------------------------------------
// La mesure du temps d'image (S2) : moyenne, pire cas et nombre d'images lentes.
// Les durées sont en microsecondes, données par l'appelant (NkChrono côté écran).
// ---------------------------------------------------------------------------------------------
struct MesureImage {
    long long somme = 0;
    long long pire = 0;
    i32 nombre = 0;
    i32 auDela16ms = 0;   // plus lent qu'une image à 60 Hz
    i32 auDela33ms = 0;   // plus lent qu'une image à 30 Hz : ça se voit

    void Ajouter(long long microsecondes) {
        somme += microsecondes;
        if (microsecondes > pire) pire = microsecondes;
        ++nombre;
        if (microsecondes > 16667) ++auDela16ms;
        if (microsecondes > 33333) ++auDela33ms;
    }
    long long Moyenne() const { return nombre ? somme / nombre : 0; }
    void Effacer() { *this = MesureImage{}; }
};

} // namespace ecran
