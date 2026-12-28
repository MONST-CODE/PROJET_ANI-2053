// reseau/Codec.h : l'instantané « delta », qui n'envoie que ce qui a changé (membre A, S5).
//
// Le point difficile du sujet J08 : « onze corps vingt fois par seconde, en n'envoyant que ce qui a
// changé ». L'instantané complet de Messages.h fait 139 octets ; ici, l'hôte compare l'état à envoyer
// à un état que l'invité a DÉJÀ reçu (sa « référence acquittée » : MessageEntrees::instantaneRecu) et
// n'écrit que les champs qui ont bougé, chacun en différence.
//
// Pas de perte possible : l'invité retrouve exactement l'état de l'hôte (même Empreinte()).
// Un instantané perdu ne casse rien : le suivant part de la dernière référence que l'invité a
// acquittée, pas du message perdu. Sans référence commune (début du match, invité très en retard),
// l'hôte envoie l'instantané complet de Messages.h.
//
// Comme Messages.h : PUR (ni NKNetwork ni bibliothèque standard), testé par tests/test_codec.cpp.
// DECISIONS.md, D23.
#pragma once

#include "Messages.h"

namespace reseau {

// ---------------------------------------------------------------------------------------------
// L'état du match vu comme une suite de nombres : 6 par footballeur, 2 pour l'arbitre, 6 pour le
// ballon, 8 pour le reste. Le delta compare deux suites, champ par champ.
// ---------------------------------------------------------------------------------------------
constexpr i32 CHAMPS_PAR_FOOTBALLEUR = 6;
constexpr i32 NB_CHAMPS = match::NB_FOOTBALLEURS * CHAMPS_PAR_FOOTBALLEUR + 2 + 6 + 8;   // 76
constexpr i32 OCTETS_MASQUE = (NB_CHAMPS + 7) / 8;                                       // 10

inline void VersChamps(const match::Match &m, i32 c[NB_CHAMPS]) {
    i32 k = 0;
    for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
        const match::Footballeur &f = m.joueurs[i];
        c[k++] = f.x; c[k++] = f.y; c[k++] = f.vx; c[k++] = f.vy;
        c[k++] = f.direction; c[k++] = (i32)f.action;
    }
    c[k++] = m.arbitre.x; c[k++] = m.arbitre.y;
    c[k++] = m.ballon.x; c[k++] = m.ballon.y; c[k++] = m.ballon.z;
    c[k++] = m.ballon.vx; c[k++] = m.ballon.vy; c[k++] = m.ballon.vz;
    c[k++] = m.score[0]; c[k++] = m.score[1]; c[k++] = m.pas;
    c[k++] = m.actif[0]; c[k++] = m.actif[1];
    c[k++] = (i32)m.periode; c[k++] = m.dernierTouche;
    c[k++] = (i32)m.hasard.etat;
}

// Rend faux si une valeur sort de ce que la logique permet (message abîmé) ; `m` reste alors intact.
inline bool DepuisChamps(const i32 c[NB_CHAMPS], match::Match &m) {
    match::Match lu = m;
    i32 k = 0;
    for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
        match::Footballeur &f = lu.joueurs[i];
        f.equipe = i / match::JOUEURS_PAR_EQUIPE;
        f.x = c[k++]; f.y = c[k++]; f.vx = c[k++]; f.vy = c[k++];
        const i32 direction = c[k++], action = c[k++];
        if (direction < 0 || direction > 15 || action < 0 || action > (i32)match::Action::Chute) return false;
        f.direction = direction; f.action = (match::Action)action;
    }
    lu.arbitre.x = c[k++]; lu.arbitre.y = c[k++];
    lu.ballon.x = c[k++]; lu.ballon.y = c[k++]; lu.ballon.z = c[k++];
    lu.ballon.vx = c[k++]; lu.ballon.vy = c[k++]; lu.ballon.vz = c[k++];
    lu.score[0] = c[k++]; lu.score[1] = c[k++]; lu.pas = c[k++];
    lu.actif[0] = c[k++]; lu.actif[1] = c[k++];
    const i32 periode = c[k++];
    lu.dernierTouche = c[k++];
    lu.hasard.etat = (u32)c[k++];
    if (lu.score[0] < 0 || lu.score[1] < 0 || lu.pas < 0) return false;
    if (lu.actif[0] < 0 || lu.actif[0] >= match::JOUEURS_PAR_EQUIPE) return false;
    if (lu.actif[1] < match::JOUEURS_PAR_EQUIPE || lu.actif[1] >= match::NB_FOOTBALLEURS) return false;
    if (periode < 0 || periode > (i32)match::Periode::Termine) return false;
    if (lu.dernierTouche < -1 || lu.dernierTouche > 1) return false;
    lu.periode = (match::Periode)periode;
    lu.nbEvenements = 0;
    m = lu;
    return true;
}

// ---------------------------------------------------------------------------------------------
// Une différence s'écrit en « zigzag » (0, -1, 1, -2, 2... -> 0, 1, 2, 3, 4...) puis par paquets
// de 7 bits : une différence entre -64 et 63, le cas courant d'un pas à l'autre, tient en 1 octet.
// ---------------------------------------------------------------------------------------------
inline void EcrireDifference(Ecrivain &w, i32 d) {
    u32 z = ((u32)d << 1) ^ (u32)(d >> 31);
    while (z >= 0x80u) { w.Octet((z & 0x7Fu) | 0x80u); z >>= 7; }
    w.Octet(z);
}

inline i32 LireDifference(Lecteur &r) {
    u32 z = 0;
    for (i32 decalage = 0; decalage < 35; decalage += 7) {
        const u32 b = r.Octet();
        z |= (b & 0x7Fu) << decalage;
        if (!(b & 0x80u)) return (i32)(z >> 1) ^ -(i32)(z & 1u);
    }
    r.ok = false;   // plus de 5 octets : message abîmé
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Les états envoyés (côté hôte) ou reçus (côté invité), rangés par numéro d'instantané.
// 32 places : à 20 instantanés par seconde, l'hôte se souvient de 1,6 s ; au-delà, l'invité est
// trop en retard et reçoit un instantané complet.
// ---------------------------------------------------------------------------------------------
struct Historique {
    static constexpr i32 PLACES = 32;
    u32 numeros[PLACES] = {};
    match::Match etats[PLACES];

    void Vider() { for (u32 &n : numeros) n = 0; }
    void Noter(u32 numero, const match::Match &m) {
        const i32 i = (i32)(numero % PLACES);
        numeros[i] = numero;
        etats[i] = m;
    }
    const match::Match *Trouver(u32 numero) const {
        if (numero == 0) return nullptr;
        const i32 i = (i32)(numero % PLACES);
        return numeros[i] == numero ? &etats[i] : nullptr;
    }
};

// ---------------------------------------------------------------------------------------------
// Le message InstantaneDelta :
//   type (1) | numéro (4) | entrée appliquée (4) | numéro de la référence (4)
//   | masque des champs changés (10) | une différence par champ changé (1 octet le plus souvent).
// Un état immobile coûte 23 octets ; un pas de jeu ordinaire, une quarantaine (D23, MESURES.md).
// ---------------------------------------------------------------------------------------------
inline i32 EcrireInstantaneDelta(const match::Match &m, const match::Match &reference, u32 numeroReference,
                                 u32 numero, u32 entreeAppliquee, u8 *sortie, i32 capacite) {
    i32 a[NB_CHAMPS], b[NB_CHAMPS];
    VersChamps(reference, a);
    VersChamps(m, b);
    u8 masque[OCTETS_MASQUE] = {};
    for (i32 k = 0; k < NB_CHAMPS; ++k) if (a[k] != b[k]) masque[k / 8] |= (u8)(1u << (k % 8));

    Ecrivain w(sortie, capacite);
    w.Octet((u32)TypeMessage::InstantaneDelta);
    w.Mot32(numero);
    w.Mot32(entreeAppliquee);
    w.Mot32(numeroReference);
    for (i32 o = 0; o < OCTETS_MASQUE; ++o) w.Octet(masque[o]);
    for (i32 k = 0; k < NB_CHAMPS; ++k)
        if (a[k] != b[k]) EcrireDifference(w, (i32)((u32)b[k] - (u32)a[k]));   // en u32 : pas de dépassement
    return w.ok ? w.taille : 0;
}

// L'hôte choisit : un delta depuis la référence acquittée s'il l'a encore, sinon l'instantané
// complet. Il note toujours l'état envoyé, pour s'en servir de référence plus tard.
inline i32 EcrireInstantaneAuMieux(const match::Match &m, u32 numero, u32 entreeAppliquee, u32 referenceAcquittee,
                                   Historique &envoyes, u8 *sortie, i32 capacite) {
    const match::Match *reference = envoyes.Trouver(referenceAcquittee);
    const i32 n = reference ? EcrireInstantaneDelta(m, *reference, referenceAcquittee, numero, entreeAppliquee, sortie, capacite)
                            : EcrireInstantane(m, numero, entreeAppliquee, sortie, capacite);
    if (n > 0) envoyes.Noter(numero, m);
    return n;
}

// L'invité lit un instantané, complet ou delta. Rend faux (et ne touche à rien) si le message est
// abîmé ou si sa référence n'est plus dans `recus`. Note l'état lu dans `recus`.
inline bool LireInstantaneAuMieux(const u8 *octets, i32 taille, Historique &recus, match::Match &m,
                                  u32 &numero, u32 &entreeAppliquee) {
    const u32 type = TypeDe(octets, taille);
    if (type == (u32)TypeMessage::Instantane) {
        if (!LireInstantane(octets, taille, m, numero, entreeAppliquee)) return false;
        recus.Noter(numero, m);
        return true;
    }
    if (type != (u32)TypeMessage::InstantaneDelta) return false;
    Lecteur r(octets, taille);
    r.Octet();
    const u32 n = r.Mot32(), appliquee = r.Mot32(), numeroReference = r.Mot32();
    const match::Match *reference = recus.Trouver(numeroReference);
    if (!r.ok || !reference) return false;
    u8 masque[OCTETS_MASQUE];
    for (i32 o = 0; o < OCTETS_MASQUE; ++o) masque[o] = (u8)r.Octet();
    if (masque[OCTETS_MASQUE - 1] >> (NB_CHAMPS % 8)) return false;   // bits au-delà du dernier champ
    i32 c[NB_CHAMPS];
    VersChamps(*reference, c);
    for (i32 k = 0; k < NB_CHAMPS; ++k)
        if (masque[k / 8] & (1u << (k % 8))) c[k] = (i32)((u32)c[k] + (u32)LireDifference(r));
    if (!r.Fini()) return false;
    match::Match lu = m;
    if (!DepuisChamps(c, lu)) return false;
    m = lu;
    numero = n;
    entreeAppliquee = appliquee;
    recus.Noter(numero, m);
    return true;
}

} // namespace reseau
