// tests/test_messages_reseau.cpp : les messages entre l'hôte et l'invité (membre B, S3).
// Même principe que les autres tests : le code de sortie donne le numéro du contrôle qui a échoué.
// Aucun réseau ici : on vérifie que ce qui part en octets revient à l'identique, que les
// messages abîmés sont refusés, et que la file de l'hôte survit aux pertes et aux doublons.
#include "../reseau/Messages.h"

using namespace match;
using namespace reseau;

// Entrées pseudo-aléatoires mais rejouables (même idée que test_match_complet).
static Entree EntreeAuHasard(Hasard &h) {
    const u32 r = h.Suivant() >> 16;
    Entree e;
    e.dx = (signed char)((i32)(r % 3) - 1);
    e.dy = (signed char)((i32)((r / 3) % 3) - 1);
    e.tir = (r & 0x700) == 0x100;
    e.passe = (r & 0x700) == 0x200;
    e.tacle = (r & 0x700) == 0x300;
    e.changer = (r & 0xF000) == 0x1000;
    return e;
}

static bool Pareilles(const Entree &a, const Entree &b) {
    return a.dx == b.dx && a.dy == b.dy && a.tir == b.tir && a.passe == b.passe &&
           a.changer == b.changer && a.tacle == b.tacle;
}

// Les 81 x 16 combinaisons d'une entrée tiennent dans un octet et reviennent intactes.
static i32 ControlerEntreeSurUnOctet() {
    for (i32 dx = -1; dx <= 1; ++dx)
        for (i32 dy = -1; dy <= 1; ++dy)
            for (i32 boutons = 0; boutons < 16; ++boutons) {
                Entree e;
                e.dx = (signed char)dx; e.dy = (signed char)dy;
                e.tir = boutons & 1; e.passe = boutons & 2; e.changer = boutons & 4; e.tacle = boutons & 8;
                if (!Pareilles(DecoderEntree(CoderEntree(e)), e)) return 1;
            }
    // Un octet abîmé (dx = 3) ne fait pas courir plus vite.
    if (DecoderEntree(0x03u).dx != 0) return 2;
    return 0;
}

// Tout un match : à chaque pas, l'instantané relu redonne exactement l'état de l'hôte.
static i32 ControlerInstantanesDuMatchEntier() {
    Match hote; hote.Initialiser(2053u);
    Match invite; invite.Initialiser(1u);   // l'invité part d'un état quelconque
    Hasard h; h.Graine(25937u);
    u8 octets[TAILLE_MAX_MESSAGE];
    for (i32 i = 0; i < 2 * PAS_PAR_MI_TEMPS; ++i) {
        const Entree entrees[2] = {EntreeAuHasard(h), EntreeAuHasard(h)};
        hote.Pas(entrees);
        const i32 n = EcrireInstantane(hote, (u32)i + 1, (u32)i, octets, TAILLE_MAX_MESSAGE);
        if (n != TAILLE_INSTANTANE) return 11;          // toujours 139 octets : pas de débordement
        u32 numero = 0, appliquee = 0;
        if (!LireInstantane(octets, n, invite, numero, appliquee)) return 12;
        if (numero != (u32)i + 1 || appliquee != (u32)i) return 13;
        if (invite.Empreinte() != hote.Empreinte()) return 14;
    }
    return 0;
}

// Un instantané tronqué ou abîmé est refusé, et l'état de l'invité n'est pas touché.
static i32 ControlerInstantaneAbime() {
    Match hote; hote.Initialiser(2053u);
    Match invite; invite.Initialiser(7u);
    const u32 avant = invite.Empreinte();
    u8 octets[TAILLE_MAX_MESSAGE];
    const i32 n = EcrireInstantane(hote, 1, 0, octets, TAILLE_MAX_MESSAGE);
    u32 numero, appliquee;
    for (i32 coupe = 0; coupe < n; ++coupe)               // chaque longueur trop courte
        if (LireInstantane(octets, coupe, invite, numero, appliquee)) return 21;
    if (LireInstantane(octets, n + 0, invite, numero, appliquee) == false) return 22;
    invite.Initialiser(7u);
    octets[9 + 9] = 200;                                  // action du footballeur 0 : 200 n'existe pas
    if (LireInstantane(octets, n, invite, numero, appliquee)) return 23;
    if (invite.Empreinte() != avant) return 24;
    // Pas de place pour écrire : rien n'est écrit.
    if (EcrireInstantane(hote, 1, 0, octets, TAILLE_INSTANTANE - 1) != 0) return 25;
    return 0;
}

// Les entrées de l'invité et les événements font l'aller-retour.
static i32 ControlerEntreesEtEvenements() {
    MessageEntrees m;
    m.dernierNumero = 1000; m.instantaneRecu = 333; m.nombre = ENTREES_PAR_MESSAGE;
    Hasard h; h.Graine(5u);
    for (i32 i = 0; i < m.nombre; ++i) { m.entrees[i] = EntreeAuHasard(h); m.plus[i] = (u8)(i & 3); }
    u8 octets[64];
    const i32 n = EcrireEntrees(m, octets, 64);
    if (n != 1 + 4 + 4 + 1 + 2 * ENTREES_PAR_MESSAGE) return 31;   // 18 octets par pas
    MessageEntrees lu;
    if (!LireEntrees(octets, n, lu)) return 32;
    if (lu.dernierNumero != 1000 || lu.instantaneRecu != 333 || lu.nombre != m.nombre) return 33;
    for (i32 i = 0; i < m.nombre; ++i) if (!Pareilles(lu.entrees[i], m.entrees[i]) || lu.plus[i] != m.plus[i]) return 34;
    if (LireEntrees(octets, n - 1, lu)) return 35;

    Evenement ev[3] = {{TypeEvenement::But, 0, 20100, -300},
                       {TypeEvenement::Faute, 1, -1500, 9999},
                       {TypeEvenement::MiTemps, -1, 0, 0}};
    u8 tampon[128];
    const i32 ne = EcrireEvenements(4242, ev, 3, tampon, 128);
    if (ne != 1 + 4 + 1 + 3 * 6) return 36;
    Evenement relu[MAX_EVENEMENTS]; i32 nombre = 0; u32 pas = 0;
    if (!LireEvenements(tampon, ne, pas, relu, nombre)) return 37;
    if (pas != 4242 || nombre != 3) return 38;
    for (i32 i = 0; i < 3; ++i)
        if (relu[i].type != ev[i].type || relu[i].equipe != ev[i].equipe || relu[i].x != ev[i].x || relu[i].y != ev[i].y)
            return 39;

    u32 num = 0, heure = 0;
    const i32 np = EcrirePing(TypeMessage::Ping, 17, 0xDEADBEEFu, tampon, 128);
    if (!LirePing(tampon, np, TypeMessage::Ping, num, heure) || num != 17 || heure != 0xDEADBEEFu) return 40;
    if (LirePing(tampon, np, TypeMessage::Pong, num, heure)) return 41;   // un ping n'est pas un pong

    MessageBienvenue b; b.equipe = 1;
    const i32 nb = EcrireBienvenue(b, tampon, 128);
    MessageBienvenue lb;
    if (!LireBienvenue(tampon, nb, lb) || lb.equipe != 1 || lb.version != VERSION_PROTOCOLE) return 42;
    return 0;
}

// Le réseau perd 10 % des messages d'entrées, en double et en retard pour d'autres : la file de
// l'hôte joue quand même chaque entrée une fois, dans l'ordre, tant qu'il en manque moins de 4
// d'affilée. On compare au match où l'hôte aurait reçu toutes les entrées sans perte.
static i32 ControlerFileAvecPertes() {
    const i32 PAS = 3000;
    static Entree joue[PAS + 1];
    Hasard h; h.Graine(937u);
    for (i32 i = 1; i <= PAS; ++i) joue[i] = EntreeAuHasard(h);

    FileEntrees file;
    Hasard perte; perte.Graine(10u);
    i32 perdus = 0, pris = 0;
    for (i32 numero = 1; numero <= PAS; ++numero) {
        MessageEntrees m;
        m.dernierNumero = (u32)numero;
        m.nombre = numero < ENTREES_PAR_MESSAGE ? numero : ENTREES_PAR_MESSAGE;
        for (i32 k = 0; k < m.nombre; ++k) m.entrees[k] = joue[numero - k];
        const bool perdu = (perte.Suivant() >> 16) % 10 == 0;  // 1 message sur 10
        if (perdu && perdus < 3) { ++perdus; }                 // au plus 3 pertes de suite
        else { perdus = 0; file.Recevoir(m); file.Recevoir(m); }  // et chaque message arrive en double
        // L'hôte joue un pas toutes les deux arrivées : la file se remplit puis se vide.
        if (numero % 2 == 0 || numero == PAS) {
            while (file.nombre > 0) {
                const u32 attendu = file.dernierApplique + 1;
                const Entree e = file.Prendre();
                if (file.dernierApplique != attendu) return 51;  // rien de sauté, rien de répété
                if (!Pareilles(e, joue[attendu])) return 52;
                ++pris;
            }
        }
    }
    if (pris != PAS) return 53;

    // File vide : on garde la direction, jamais un bouton.
    Entree e = file.Prendre();
    if (e.dx != joue[PAS].dx || e.dy != joue[PAS].dy || e.tir || e.passe || e.tacle || e.changer) return 54;
    return 0;
}

// Un invité qui prend de l'avance : l'hôte rattrape (6 entrées d'attente au plus), sans perdre
// un seul tir.
static i32 ControlerRattrapage() {
    FileEntrees file;
    for (i32 numero = 1; numero <= 40; ++numero) {
        MessageEntrees m; m.dernierNumero = (u32)numero; m.nombre = 1;
        m.entrees[0].tir = numero == 5;                     // un seul tir, au début
        file.Recevoir(m);
    }
    if (file.nombre > FileEntrees::RETARD_MAX) return 61;
    i32 tirs = 0;
    while (file.nombre > 0) tirs += file.Prendre().tir ? 1 : 0;
    if (tirs != 1) return 62;
    if (file.dernierApplique != 40) return 63;
    return 0;
}

int main() {
    if (i32 r = ControlerEntreeSurUnOctet()) return r;
    if (i32 r = ControlerInstantanesDuMatchEntier()) return r;
    if (i32 r = ControlerInstantaneAbime()) return r;
    if (i32 r = ControlerEntreesEtEvenements()) return r;
    if (i32 r = ControlerFileAvecPertes()) return r;
    if (i32 r = ControlerRattrapage()) return r;
    return 0;
}
