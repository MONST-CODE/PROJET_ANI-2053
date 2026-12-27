// effet/Tactique.h : le plan de jeu et ses consignes (membre B). Fichier PUR.
//
// Un plan = un dispositif + une consigne en attaque + une consigne en défense. Ce ne sont pas des
// étiquettes : Placement() rend l'endroit où chaque footballeur sans ballon doit courir, et
// NombreAuPressing() combien d'entre eux vont chercher le ballon. tests/test_effet.cpp mesure que
// chaque consigne change vraiment la position de l'équipe.
#pragma once

#include "Outils.h"

namespace effet {

enum class Dispositif : unsigned char { Losange, Carre, Mur, Offensif, Nombre };
enum class Attaque : unsigned char { Possession, Direct, Ailes, Nombre };
enum class Defense : unsigned char { Pressing, Equilibre, BlocBas, Nombre };

struct Plan {
    Dispositif dispositif = Dispositif::Losange;
    Attaque attaque = Attaque::Possession;
    Defense defense = Defense::Equilibre;
};

inline const char *Nom(Dispositif d) {
    static const char *const n[] = {"1-2-1 Losange", "2-2 Carré", "3-1 Mur", "1-1-2 Offensif"};
    return n[(i32)d];
}
inline const char *Nom(Attaque a) {
    static const char *const n[] = {"Possession", "Jeu direct", "Par les ailes"};
    return n[(i32)a];
}
inline const char *Nom(Defense d) {
    static const char *const n[] = {"Pressing haut", "Équilibre", "Bloc bas"};
    return n[(i32)d];
}
inline const char *Effet(Attaque a) {
    static const char *const n[] = {"les partenaires viennent près du ballon", "les attaquants partent dans le dos de la défense",
                                    "on écarte le jeu vers les touches"};
    return n[(i32)a];
}
inline const char *Effet(Defense d) {
    static const char *const n[] = {"deux joueurs chassent le ballon, l'équipe monte", "un joueur sort, les autres marquent",
                                    "tout le monde défend dans son camp"};
    return n[(i32)d];
}

// `avance` : -1 sur notre ligne de but, +1 sur celle d'en face. `large` : -1 en haut, +1 en bas.
struct Poste { float avance, large; };

inline Poste LePoste(Dispositif d, i32 rang) {
    static const Poste postes[4][4] = {
        {{.45f, 0.f}, {.08f, -.6f}, {.02f, .6f}, {-.5f, 0.f}},
        {{.4f, -.4f}, {.4f, .4f}, {-.42f, .38f}, {-.45f, -.38f}},
        {{.42f, 0.f}, {-.32f, -.6f}, {-.32f, .6f}, {-.5f, 0.f}},
        {{.55f, .42f}, {.55f, -.42f}, {.08f, 0.f}, {-.48f, 0.f}},
    };
    return postes[(i32)d][rang < 0 ? 0 : (rang > 3 ? 3 : rang)];
}

// Où court le footballeur de champ `rang`, en millimètres. `sens` : +1 si l'équipe attaque vers +x.
inline Vec Placement(const Plan &p, i32 rang, i32 sens, Vec ballon, bool nousAvons) {
    const Poste poste = LePoste(p.dispositif, rang);
    const float L = (float)match::DEMI_LONGUEUR, l = (float)match::DEMI_LARGEUR;
    const float bu = ballon.x * (float)sens / L, bv = ballon.y / l;
    float u, v;
    if (nousAvons) {
        u = poste.avance + .22f + bu * .5f;
        v = poste.large + bv * .15f;
        if (p.attaque == Attaque::Possession) {              // des solutions courtes autour du ballon
            u += (bu - u) * .3f;
            v = v * .8f + (bv - v * .8f) * .22f;
        } else if (p.attaque == Attaque::Direct) {           // les attaquants filent, les autres couvrent
            u += poste.avance > .2f ? .32f : (poste.avance > -.2f ? .08f : -.08f);
        } else if (Abs(poste.large) > .2f) {                 // les ailiers collent la touche
            v = poste.large > 0.f ? .86f : -.86f;
            u += .06f;
        }
    } else {
        u = poste.avance * .75f - .12f + bu * .45f;
        v = poste.large * .7f + bv * .3f;
        if (p.defense == Defense::Pressing) u += .2f;
        if (p.defense == Defense::BlocBas) { u = u * .55f - .4f; v *= .8f; if (u > -.12f) u = -.12f; }
    }
    return {Borne(u, -.9f, .9f) * L * (float)sens, Borne(v, -.9f, .9f) * l};
}

// Combien de partenaires, en plus du footballeur commandé, vont chercher le ballon.
inline i32 NombreAuPressing(const Plan &p, float ballonU) {
    if (p.defense == Defense::Pressing) return ballonU > -.55f ? 2 : 1;
    if (p.defense == Defense::BlocBas) return ballonU < -.35f ? 1 : 0;
    return ballonU < .25f ? 1 : 0;
}

// La place au coup d'envoi : chacun dans son camp.
inline Vec PlaceEngagement(const Plan &p, i32 rang, i32 sens, bool engage) {
    const float L = (float)match::DEMI_LONGUEUR, l = (float)match::DEMI_LARGEUR;
    if (rang == 4) return {-(L - 900.f) * (float)sens, 0.f};
    if (rang == 0 && engage) return {-520.f * (float)sens, 0.f};
    const Poste poste = LePoste(p.dispositif, rang);
    float u = poste.avance * .5f - .36f;
    if (u > -.2f) u = -.2f;
    return {u * L * (float)sens, poste.large * l * .85f};
}

} // namespace effet
