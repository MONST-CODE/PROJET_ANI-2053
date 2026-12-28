// reseau/Messages.h : ce que l'hôte et l'invité s'envoient, mis en octets (membre B, S3).
//
// Ce fichier est PUR : ni NKNetwork, ni fenêtre, ni bibliothèque standard. Le transport
// (reseau/Transport.cpp) ne fait que porter ces octets ; c'est ici qu'on décide de leur forme,
// et c'est ici que les tests (tests/test_messages_reseau.cpp) vérifient l'aller-retour.
//
// Le modèle imposé par le sujet (plan J08, § 4.1) :
//   - l'hôte fait tourner la logique complète ; il est l'autorité ;
//   - l'invité envoie ses entrées à chaque pas (les 4 dernières, pour survivre à une perte) ;
//   - l'hôte envoie un instantané tous les 3 pas (20 par seconde) ;
//   - les événements (sifflet, but...) partent sur le canal fiable, pour que le son de
//     l'invité ne rate jamais un but.
//
// L'instantané d'ici est COMPLET (tout l'état, sans perte). Le codec delta du membre A
// (reseau/codec.h) viendra se brancher à la place de EcrireInstantane / LireInstantane :
// la forme des autres messages ne bouge pas. Voir DECISIONS.md, D7.
//
// Tous les nombres sont écrits octet par octet, poids faible d'abord : le même message se lit
// pareil sur toutes les machines.
#pragma once

#include "../regles/Regles.h"

namespace reseau {

using i32 = match::i32;
using u32 = match::u32;
using u8  = unsigned char;

// Change dès que la forme d'un message change : un invité d'une autre version est refusé.
// 2 (S5) : un octet de plus par entrée (sprint, passe en l'air), et les messages Plan et Etat (effet/).
// 3 (S5) : l'instantané delta (Codec.h, D23).
constexpr u8 VERSION_PROTOCOLE = 3;

// Plus petit que la charge utile d'un paquet NKNetwork (kNkMaxPayloadSize = 1380 octets).
constexpr i32 TAILLE_MAX_MESSAGE = 1200;

// L'invité répète ses 4 dernières entrées dans chaque message : il en faut 4 perdus d'affilée
// pour perdre une entrée.
constexpr i32 ENTREES_PAR_MESSAGE = 4;

// Un instantané tous les 3 pas de logique : 60 / 3 = 20 par seconde.
constexpr i32 PAS_PAR_INSTANTANE = 3;

enum class TypeMessage : u8 {
    Bienvenue  = 1,   // hôte -> invité, une fois : version, équipe de l'invité
    Entrees    = 2,   // invité -> hôte, chaque pas, canal non fiable
    Instantane = 3,   // hôte -> invité, tous les 3 pas, canal non fiable
    Evenements = 4,   // hôte -> invité, quand il y en a, canal fiable
    Ping       = 5,   // invité -> hôte : mesure de la latence
    Pong       = 6,   // hôte -> invité : le ping renvoyé tel quel
    AuRevoir   = 7,   // l'un ou l'autre quitte la partie
    Plan       = 8,   // invité -> hôte, canal fiable : son plan de jeu (effet/Reseau.h)
    Etat       = 9,   // hôte -> invité, tous les 6 pas : endurance, porteur... (effet/Reseau.h)
    InstantaneDelta = 10,  // hôte -> invité, à la place d'Instantane quand une référence est acquittée (Codec.h)
};

// ---------------------------------------------------------------------------------------------
// Écriture et lecture d'octets, sans dépassement possible : une écriture qui déborde ou une
// lecture trop courte met `ok` à faux, et le message entier est refusé.
// ---------------------------------------------------------------------------------------------
struct Ecrivain {
    u8 *octets;
    i32 capacite;
    i32 taille = 0;
    bool ok = true;

    Ecrivain(u8 *sortie, i32 cap) : octets(sortie), capacite(cap) {}

    void Octet(u32 v) {
        if (taille >= capacite) { ok = false; return; }
        octets[taille++] = (u8)(v & 0xFFu);
    }
    void Mot16(i32 v) {
        // Un mot de 16 bits signé : la logique garde ses positions entre -32768 et 32767 mm.
        if (v < -32768 || v > 32767) ok = false;
        const u32 u = (u32)v;
        Octet(u); Octet(u >> 8);
    }
    void Mot32(u32 v) { Octet(v); Octet(v >> 8); Octet(v >> 16); Octet(v >> 24); }
};

struct Lecteur {
    const u8 *octets;
    i32 taille;
    i32 position = 0;
    bool ok = true;

    Lecteur(const u8 *entree, i32 n) : octets(entree), taille(n) {}

    u32 Octet() {
        if (position >= taille) { ok = false; return 0; }
        return octets[position++];
    }
    i32 Mot16() {
        const u32 bas = Octet(), haut = Octet();
        const u32 u = bas | (haut << 8);
        return (u & 0x8000u) ? (i32)u - 65536 : (i32)u;
    }
    u32 Mot32() {
        const u32 a = Octet(), b = Octet(), c = Octet(), d = Octet();
        return a | (b << 8) | (c << 16) | (d << 24);
    }
    bool Fini() const { return ok && position == taille; }
};

// Le type d'un message reçu, lu sur son premier octet (0 si le message est vide).
inline u32 TypeDe(const u8 *octets, i32 taille) { return taille > 0 ? octets[0] : 0u; }

// ---------------------------------------------------------------------------------------------
// Une entrée de joueur tient dans un octet :
//   bits 0-1 : dx + 1 (0, 1 ou 2)    bits 2-3 : dy + 1
//   bit 4 : tir    bit 5 : passe    bit 6 : changer    bit 7 : tacle
// ---------------------------------------------------------------------------------------------
inline u8 CoderEntree(const match::Entree &e) {
    u32 b = (u32)(e.dx + 1) | ((u32)(e.dy + 1) << 2);
    if (e.tir) b |= 1u << 4;
    if (e.passe) b |= 1u << 5;
    if (e.changer) b |= 1u << 6;
    if (e.tacle) b |= 1u << 7;
    return (u8)b;
}

inline match::Entree DecoderEntree(u32 b) {
    match::Entree e;
    i32 dx = (i32)(b & 3u) - 1, dy = (i32)((b >> 2) & 3u) - 1;
    // 3 n'est pas une valeur permise : un octet abîmé ne fait pas courir plus vite.
    if (dx > 1) dx = 0;
    if (dy > 1) dy = 0;
    e.dx = (signed char)dx;
    e.dy = (signed char)dy;
    e.tir = (b >> 4) & 1u;
    e.passe = (b >> 5) & 1u;
    e.changer = (b >> 6) & 1u;
    e.tacle = (b >> 7) & 1u;
    return e;
}

// ---------------------------------------------------------------------------------------------
// Bienvenue : l'hôte accepte l'invité et lui dit quelle équipe il commande.
// ---------------------------------------------------------------------------------------------
struct MessageBienvenue {
    u32 version = VERSION_PROTOCOLE;
    i32 equipe = 1;
};

inline i32 EcrireBienvenue(const MessageBienvenue &m, u8 *sortie, i32 capacite) {
    Ecrivain w(sortie, capacite);
    w.Octet((u32)TypeMessage::Bienvenue);
    w.Octet(m.version);
    w.Octet((u32)m.equipe);
    return w.ok ? w.taille : 0;
}

inline bool LireBienvenue(const u8 *octets, i32 taille, MessageBienvenue &m) {
    Lecteur r(octets, taille);
    if (r.Octet() != (u32)TypeMessage::Bienvenue) return false;
    m.version = r.Octet();
    m.equipe = (i32)r.Octet();
    return r.Fini() && (m.equipe == 0 || m.equipe == 1);
}

// ---------------------------------------------------------------------------------------------
// Entrées de l'invité. entrees[0] est la plus récente (numéro `dernierNumero`), entrees[1] la
// précédente, etc. `instantaneRecu` dit à l'hôte quel instantané l'invité a reçu en dernier :
// c'est la « référence acquittée » dont le codec delta du membre A aura besoin.
// Les numéros commencent à 1 ; 0 veut dire « rien encore ».
// ---------------------------------------------------------------------------------------------
struct MessageEntrees {
    u32 dernierNumero = 0;
    u32 instantaneRecu = 0;
    i32 nombre = 0;
    match::Entree entrees[ENTREES_PAR_MESSAGE];
    u8 plus[ENTREES_PAR_MESSAGE] = {};      // bit 0 : sprint, bit 1 : passe en l'air
};

inline i32 EcrireEntrees(const MessageEntrees &m, u8 *sortie, i32 capacite) {
    if (m.nombre < 0 || m.nombre > ENTREES_PAR_MESSAGE) return 0;
    Ecrivain w(sortie, capacite);
    w.Octet((u32)TypeMessage::Entrees);
    w.Mot32(m.dernierNumero);
    w.Mot32(m.instantaneRecu);
    w.Octet((u32)m.nombre);
    for (i32 i = 0; i < m.nombre; ++i) { w.Octet(CoderEntree(m.entrees[i])); w.Octet(m.plus[i]); }
    return w.ok ? w.taille : 0;
}

inline bool LireEntrees(const u8 *octets, i32 taille, MessageEntrees &m) {
    Lecteur r(octets, taille);
    if (r.Octet() != (u32)TypeMessage::Entrees) return false;
    m.dernierNumero = r.Mot32();
    m.instantaneRecu = r.Mot32();
    m.nombre = (i32)r.Octet();
    if (m.nombre > ENTREES_PAR_MESSAGE) return false;
    // On ne peut pas avoir plus d'entrées que de numéros déjà donnés.
    if ((u32)m.nombre > m.dernierNumero) return false;
    for (i32 i = 0; i < m.nombre; ++i) { m.entrees[i] = DecoderEntree(r.Octet()); m.plus[i] = (u8)(r.Octet() & 3u); }
    return r.Fini();
}

// ---------------------------------------------------------------------------------------------
// Instantané complet de l'état du match, sans perte : positions et vitesses en millimètres
// sur 16 bits (le terrain fait ±20 m), le reste sur un octet. L'invité qui le lit retrouve
// exactement l'état de l'hôte (même Empreinte()), donc il n'a rien à deviner.
//
// `entreeAppliquee` : le numéro de la dernière entrée de l'invité que l'hôte a jouée. L'invité
// rejoue par-dessus celles qui ne sont pas encore arrivées : c'est la prédiction (Prediction.h).
//
// Taille : 1 + 4 + 4 + 10 x 10 + 2 x 2 + 6 x 2 + 2 + 4 + 2 + 1 + 1 + 4 = 139 octets.
// ---------------------------------------------------------------------------------------------
constexpr i32 TAILLE_INSTANTANE = 139;

inline i32 EcrireInstantane(const match::Match &m, u32 numero, u32 entreeAppliquee, u8 *sortie, i32 capacite) {
    Ecrivain w(sortie, capacite);
    w.Octet((u32)TypeMessage::Instantane);
    w.Mot32(numero);
    w.Mot32(entreeAppliquee);
    for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
        const match::Footballeur &f = m.joueurs[i];
        w.Mot16(f.x); w.Mot16(f.y);
        w.Mot16(f.vx); w.Mot16(f.vy);
        w.Octet((u32)f.direction);
        w.Octet((u32)f.action);
    }
    w.Mot16(m.arbitre.x); w.Mot16(m.arbitre.y);
    w.Mot16(m.ballon.x); w.Mot16(m.ballon.y); w.Mot16(m.ballon.z);
    w.Mot16(m.ballon.vx); w.Mot16(m.ballon.vy); w.Mot16(m.ballon.vz);
    w.Octet((u32)m.score[0]); w.Octet((u32)m.score[1]);
    w.Mot32((u32)m.pas);
    w.Octet((u32)m.actif[0]); w.Octet((u32)m.actif[1]);
    w.Octet((u32)m.periode);
    w.Octet((u32)(m.dernierTouche + 1));   // -1, 0 ou 1 -> 0, 1 ou 2
    w.Mot32(m.hasard.etat);
    return w.ok ? w.taille : 0;
}

inline bool LireInstantane(const u8 *octets, i32 taille, match::Match &m, u32 &numero, u32 &entreeAppliquee) {
    Lecteur r(octets, taille);
    if (r.Octet() != (u32)TypeMessage::Instantane) return false;
    // On lit dans une copie : un message abîmé ne touche pas à l'état affiché.
    match::Match lu = m;
    numero = r.Mot32();
    entreeAppliquee = r.Mot32();
    for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
        match::Footballeur &f = lu.joueurs[i];
        f.equipe = i / match::JOUEURS_PAR_EQUIPE;
        f.x = r.Mot16(); f.y = r.Mot16();
        f.vx = r.Mot16(); f.vy = r.Mot16();
        f.direction = (i32)r.Octet() & 15;
        const u32 action = r.Octet();
        if (action > (u32)match::Action::Chute) return false;
        f.action = (match::Action)action;
    }
    lu.arbitre.x = r.Mot16(); lu.arbitre.y = r.Mot16();
    lu.ballon.x = r.Mot16(); lu.ballon.y = r.Mot16(); lu.ballon.z = r.Mot16();
    lu.ballon.vx = r.Mot16(); lu.ballon.vy = r.Mot16(); lu.ballon.vz = r.Mot16();
    lu.score[0] = (i32)r.Octet(); lu.score[1] = (i32)r.Octet();
    lu.pas = (i32)r.Mot32();
    lu.actif[0] = (i32)r.Octet(); lu.actif[1] = (i32)r.Octet();
    if (lu.actif[0] >= match::JOUEURS_PAR_EQUIPE) return false;
    if (lu.actif[1] < match::JOUEURS_PAR_EQUIPE || lu.actif[1] >= match::NB_FOOTBALLEURS) return false;
    const u32 periode = r.Octet();
    if (periode > (u32)match::Periode::Termine) return false;
    lu.periode = (match::Periode)periode;
    lu.dernierTouche = (i32)r.Octet() - 1;
    if (lu.dernierTouche > 1) return false;
    lu.hasard.etat = r.Mot32();
    if (!r.Fini()) return false;
    lu.nbEvenements = 0;   // les événements arrivent par leur propre message
    m = lu;
    return true;
}

// ---------------------------------------------------------------------------------------------
// Événements d'un pas (canal fiable) : 6 octets chacun.
// ---------------------------------------------------------------------------------------------
inline i32 EcrireEvenements(u32 pas, const match::Evenement *ev, i32 nombre, u8 *sortie, i32 capacite) {
    if (nombre < 0 || nombre > match::MAX_EVENEMENTS) return 0;
    Ecrivain w(sortie, capacite);
    w.Octet((u32)TypeMessage::Evenements);
    w.Mot32(pas);
    w.Octet((u32)nombre);
    for (i32 i = 0; i < nombre; ++i) {
        w.Octet((u32)ev[i].type);
        w.Octet((u32)(ev[i].equipe + 1));
        w.Mot16(ev[i].x);
        w.Mot16(ev[i].y);
    }
    return w.ok ? w.taille : 0;
}

inline bool LireEvenements(const u8 *octets, i32 taille, u32 &pas, match::Evenement *ev, i32 &nombre) {
    Lecteur r(octets, taille);
    if (r.Octet() != (u32)TypeMessage::Evenements) return false;
    pas = r.Mot32();
    nombre = (i32)r.Octet();
    if (nombre > match::MAX_EVENEMENTS) return false;
    for (i32 i = 0; i < nombre; ++i) {
        const u32 type = r.Octet();
        if (type > (u32)match::TypeEvenement::FinDuMatch) return false;
        ev[i].type = (match::TypeEvenement)type;
        ev[i].equipe = (i32)r.Octet() - 1;
        ev[i].x = r.Mot16();
        ev[i].y = r.Mot16();
    }
    return r.Fini();
}

// ---------------------------------------------------------------------------------------------
// Ping / Pong : l'invité met son heure (en microsecondes, sur 32 bits) ; l'hôte renvoie le même
// message avec le type Pong. L'aller-retour se mesure sans que les deux horloges s'accordent.
// ---------------------------------------------------------------------------------------------
inline i32 EcrirePing(TypeMessage type, u32 numero, u32 heure, u8 *sortie, i32 capacite) {
    Ecrivain w(sortie, capacite);
    w.Octet((u32)type);
    w.Mot32(numero);
    w.Mot32(heure);
    return w.ok ? w.taille : 0;
}

inline bool LirePing(const u8 *octets, i32 taille, TypeMessage attendu, u32 &numero, u32 &heure) {
    Lecteur r(octets, taille);
    if (r.Octet() != (u32)attendu) return false;
    numero = r.Mot32();
    heure = r.Mot32();
    return r.Fini();
}

// ---------------------------------------------------------------------------------------------
// La file des entrées de l'invité, côté hôte.
//
// Les messages se répètent (4 entrées chacun) et peuvent arriver en double, en retard ou dans
// le désordre : Recevoir() ne garde que les numéros jamais vus, dans l'ordre. L'hôte en prend
// UNE par pas. S'il n'y en a pas (message en retard), il garde la direction tenue mais jamais
// un bouton : un tir n'est pas joué deux fois.
// Si l'invité prend de l'avance (file trop longue), on saute les plus vieilles entrées pour ne
// pas accumuler de retard, en gardant leurs boutons : un tir n'est jamais perdu non plus.
// ---------------------------------------------------------------------------------------------
struct FileEntrees {
    static constexpr i32 CAPACITE = 64;
    static constexpr i32 RETARD_MAX = 6;    // au-delà de 6 pas d'avance (100 ms), on rattrape

    match::Entree file[CAPACITE];
    u32 numeros[CAPACITE] = {};
    i32 debut = 0, nombre = 0;
    u32 dernierRecu = 0;       // plus grand numéro reçu
    u32 dernierApplique = 0;   // numéro de la dernière entrée jouée par l'hôte
    match::Entree tenue;       // la direction qu'on garde quand rien n'est arrivé
    u8 plus[CAPACITE] = {};    // sprint et passe en l'air de chaque entrée
    u8 plusPris = 0;           // ceux de l'entrée que Prendre() vient de rendre
    bool manque = false;       // Prendre() n'avait rien : l'entrée rendue est devinée

    void Recevoir(const MessageEntrees &m) {
        for (i32 k = m.nombre - 1; k >= 0; --k) {           // de la plus ancienne à la plus récente
            const u32 numero = m.dernierNumero - (u32)k;
            if (numero == 0 || numero <= dernierRecu) continue;
            if (nombre == CAPACITE) Retirer();               // file pleine : la plus vieille part
            const i32 i = (debut + nombre) % CAPACITE;
            file[i] = m.entrees[k];
            plus[i] = m.plus[k];
            numeros[i] = numero;
            ++nombre;
            dernierRecu = numero;
        }
        while (nombre > RETARD_MAX) Fusionner();
    }

    match::Entree Prendre() {
        manque = nombre == 0;
        if (manque) {
            match::Entree e;
            e.dx = tenue.dx; e.dy = tenue.dy;
            return e;
        }
        const match::Entree e = file[debut];
        plusPris = plus[debut];
        dernierApplique = numeros[debut];
        Retirer();
        tenue = e;
        return e;
    }

private:
    void Retirer() { debut = (debut + 1) % CAPACITE; --nombre; }

    // La plus vieille entrée est sautée, mais ses boutons passent à la suivante.
    void Fusionner() {
        const match::Entree vieille = file[debut];
        const u8 vieuxPlus = plus[debut];
        dernierApplique = numeros[debut];
        Retirer();
        match::Entree &suivante = file[debut];
        suivante.tir = suivante.tir || vieille.tir;
        suivante.passe = suivante.passe || vieille.passe;
        suivante.changer = suivante.changer || vieille.changer;
        suivante.tacle = suivante.tacle || vieille.tacle;
        plus[debut] = (u8)(plus[debut] | vieuxPlus);
    }
};

} // namespace reseau
