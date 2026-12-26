// effet/Reseau.h : ce que effet/ ajoute au réseau (membre B). Fichier PUR, comme reseau/Messages.h.
//
//   Entrées de l'invité : un octet de plus par entrée (sprint, lob), voir reseau/Messages.h.
//   Plan (invité -> hôte, fiable)  : son plan de jeu, quand il le change.
//   Etat (hôte -> invité, 10 fois par seconde) : endurance, porteur, plans, arrêts, coup de pied arrêté.
#pragma once

#include "Jeu.h"
#include "../reseau/Messages.h"

namespace effet {

using reseau::u8;

constexpr i32 PAS_PAR_ETAT = 6;

inline u32 CoderPlan(const Plan &p) { return (u32)p.dispositif | ((u32)p.attaque << 2) | ((u32)p.defense << 4); }
inline bool DecoderPlan(u32 b, Plan &p) {
    const u32 d = b & 3u, a = (b >> 2) & 3u, f = b >> 4;
    if (d >= (u32)Dispositif::Nombre || a >= (u32)Attaque::Nombre || f >= (u32)Defense::Nombre) return false;
    p.dispositif = (Dispositif)d; p.attaque = (Attaque)a; p.defense = (Defense)f;
    return true;
}

inline i32 EcrirePlan(const Plan &p, u8 *sortie, i32 capacite) {
    reseau::Ecrivain w(sortie, capacite);
    w.Octet((u32)reseau::TypeMessage::Plan);
    w.Octet(CoderPlan(p));
    return w.ok ? w.taille : 0;
}
inline bool LirePlan(const u8 *octets, i32 taille, Plan &p) {
    reseau::Lecteur r(octets, taille);
    if (r.Octet() != (u32)reseau::TypeMessage::Plan) return false;
    Plan lu;
    if (!DecoderPlan(r.Octet(), lu) || !r.Fini()) return false;
    p = lu;
    return true;
}

inline i32 EcrireEtat(const Jeu &j, u8 *sortie, i32 capacite) {
    reseau::Ecrivain w(sortie, capacite);
    w.Octet((u32)reseau::TypeMessage::Etat);
    for (const Corps &k : j.corps) w.Octet((u32)Arrondi(k.endurance * 255.f));
    w.Octet((u32)(j.porteur + 1));
    w.Octet(CoderPlan(j.plans[0])); w.Octet(CoderPlan(j.plans[1]));
    w.Octet((u32)(j.arrets[0] & 255)); w.Octet((u32)(j.arrets[1] & 255));
    w.Octet((u32)j.reprise.type); w.Octet((u32)(j.reprise.equipe + 1)); w.Octet(j.reprise.pret ? 1u : 0u);
    return w.ok ? w.taille : 0;
}
inline bool LireEtat(const u8 *octets, i32 taille, Jeu &j) {
    reseau::Lecteur r(octets, taille);
    if (r.Octet() != (u32)reseau::TypeMessage::Etat) return false;
    float endurance[match::NB_FOOTBALLEURS];
    for (float &e : endurance) e = (float)r.Octet() / 255.f;
    const i32 porteur = (i32)r.Octet() - 1;
    Plan p[2];
    const u32 b0 = r.Octet(), b1 = r.Octet();
    const bool plans = DecoderPlan(b0, p[0]) && DecoderPlan(b1, p[1]);
    const i32 a0 = (i32)r.Octet(), a1 = (i32)r.Octet();
    const u32 type = r.Octet();
    const i32 equipe = (i32)r.Octet() - 1;
    const u32 pret = r.Octet();
    if (!r.Fini() || !plans || porteur >= match::NB_FOOTBALLEURS || type > (u32)Arret::CoupFranc || equipe > 1 || pret > 1) return false;
    for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) j.corps[i].endurance = endurance[i];
    j.porteur = porteur;
    j.plans[0] = p[0]; j.plans[1] = p[1];
    j.arrets[0] = a0; j.arrets[1] = a1;
    j.reprise.type = (Arret)type; j.reprise.equipe = equipe; j.reprise.pret = pret != 0;
    j.reprise.pretDepuis = pret ? j.reprise.pretDepuis + PAS_PAR_ETAT : 0;
    return true;
}

} // namespace effet
