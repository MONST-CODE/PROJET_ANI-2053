// tests/test_codec.cpp : l'instantané delta (reseau/Codec.h, membre A, S5).
// Un match entier entre un hôte et un invité, à travers un canal qui perd et mélange les messages :
// chaque instantané que l'invité accepte doit être exactement l'état de l'hôte, et le delta doit
// coûter bien moins que l'instantané complet. Le code de sortie donne le contrôle qui a échoué.
#include "../reseau/Codec.h"

using namespace match;
using reseau::u8;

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

// Le canal : chaque message a `pertes` chances sur 100 d'être perdu, et arrive avec 0, 1 ou 2
// instantanés de retard (donc parfois dans le désordre). L'accusé de l'invité revient à l'hôte
// avec 2 instantanés de retard.
struct Envoi { u8 octets[reseau::TAILLE_MAX_MESSAGE]; i32 taille = 0; i32 arrivee = -1; u32 numero = 0; };

static i32 JouerAvecPertes(u32 pertes, long long &octetsDelta, i32 &nbDelta, i32 &nbComplets, i32 &acceptes) {
    Match hote; hote.Initialiser(2053u);
    Hasard h; h.Graine(25921u);
    Hasard canal; canal.Graine(77u + pertes);
    reseau::Historique envoyes, recus;
    Match invite; invite.Initialiser(2053u);
    u32 dernierRecu = 0;                         // ce que l'invité acquitte
    u32 accuses[3] = {0, 0, 0};                  // l'accusé met 2 instantanés à revenir
    Envoi enVol[4];
    Match etatsHote[reseau::Historique::PLACES]; u32 numerosHote[reseau::Historique::PLACES] = {};
    u32 numero = 0;
    octetsDelta = 0; nbDelta = nbComplets = acceptes = 0;

    // Un tic par instantané. Après le coup de sifflet final, encore 3 tics sans rien envoyer :
    // les messages encore en route arrivent.
    for (i32 tic = 1, finDepuis = 0; finDepuis < 4; ++tic) {
        if (hote.periode == Periode::Termine) ++finDepuis;
        for (i32 k = 0; k < reseau::PAS_PAR_INSTANTANE && hote.periode != Periode::Termine; ++k) {
            const Entree entrees[2] = {EntreeAuHasard(h), EntreeAuHasard(h)};
            hote.Pas(entrees);
        }
        if (finDepuis <= 1) {
            // L'hôte envoie.
            ++numero;
            Envoi e;
            e.taille = reseau::EcrireInstantaneAuMieux(hote, numero, 0u, accuses[0], envoyes, e.octets, reseau::TAILLE_MAX_MESSAGE);
            if (e.taille <= 0) return 1;
            if (e.octets[0] == (u8)reseau::TypeMessage::InstantaneDelta) { ++nbDelta; octetsDelta += e.taille; }
            else ++nbComplets;
            etatsHote[numero % reseau::Historique::PLACES] = hote; numerosHote[numero % reseau::Historique::PLACES] = numero;
            e.numero = numero;
            const u32 r = canal.Suivant() >> 16;
            if (r % 100 >= pertes) {
                e.arrivee = tic + (i32)((r / 100) % 3);
                for (Envoi &place : enVol) if (place.arrivee < 0) { place = e; break; }
            }
        }

        // L'invité reçoit ce qui arrive maintenant (dans l'ordre des places : parfois désordonné).
        for (Envoi &m : enVol) {
            if (m.arrivee < 0 || m.arrivee > tic) continue;
            m.arrivee = -1;
            Match lu = invite; u32 n = 0, appliquee = 0;
            if (!reseau::LireInstantaneAuMieux(m.octets, m.taille, recus, lu, n, appliquee)) continue;
            if (n != m.numero) return 2;
            const Match &vrai = etatsHote[n % reseau::Historique::PLACES];
            if (numerosHote[n % reseau::Historique::PLACES] != n || lu.Empreinte() != vrai.Empreinte()) return 3;
            ++acceptes;
            if (n > dernierRecu) { dernierRecu = n; invite = lu; }
        }
        accuses[0] = accuses[1]; accuses[1] = accuses[2]; accuses[2] = dernierRecu;
    }
    if (invite.periode != Periode::Termine && pertes == 0) return 4;
    return 0;
}

static i32 ControlerSansPerte() {
    long long octets; i32 deltas, complets, acceptes;
    if (i32 r = JouerAvecPertes(0, octets, deltas, complets, acceptes)) return r;
    if (complets > 3) return 11;                              // juste au début, avant le premier accusé
    if (deltas < 7000) return 12;
    if (octets / deltas >= reseau::TAILLE_INSTANTANE / 2) return 13;   // au moins deux fois plus petit
    if (acceptes != deltas + complets) return 14;             // sans perte, tout est accepté
    return 0;
}

static i32 ControlerAvecPertes() {
    long long octets; i32 deltas, complets, acceptes;
    if (i32 r = JouerAvecPertes(25, octets, deltas, complets, acceptes)) return r + 20;
    if (acceptes < (deltas + complets) * 6 / 10) return 25;  // un quart perdu, le reste lu
    return 0;
}

// Messages abîmés : référence inconnue, coupé, champ hors bornes, bits de masque en trop.
static i32 ControlerRefus() {
    Match a; a.Initialiser(2053u);
    Match b = a;
    const Entree avance[2] = {Entree{1, 0}, Entree{}};
    for (i32 i = 0; i < 3; ++i) b.Pas(avance);
    reseau::Historique recus;
    recus.Noter(5, a);
    u8 o[reseau::TAILLE_MAX_MESSAGE];
    const i32 n = reseau::EcrireInstantaneDelta(b, a, 5, 6, 0, o, reseau::TAILLE_MAX_MESSAGE);
    if (n <= 0) return 31;
    Match lu = a; u32 num = 0, app = 0;
    if (!reseau::LireInstantaneAuMieux(o, n, recus, lu, num, app) || lu.Empreinte() != b.Empreinte()) return 32;

    reseau::Historique vide;
    Match temoin = a;
    if (reseau::LireInstantaneAuMieux(o, n, vide, temoin, num, app)) return 33;          // référence inconnue
    if (reseau::LireInstantaneAuMieux(o, n - 1, recus, temoin, num, app)) return 34;     // coupé
    u8 c[reseau::TAILLE_MAX_MESSAGE];
    for (i32 i = 0; i < n; ++i) c[i] = o[i];
    c[13 + reseau::OCTETS_MASQUE - 1] |= 0x80;                                           // champ 79 : n'existe pas
    if (reseau::LireInstantaneAuMieux(c, n, recus, temoin, num, app)) return 35;
    // Une action hors bornes : footballeur 0 passe de Arret (0) à 9.
    Match faux = a; faux.joueurs[0].action = (Action)9;
    const i32 m = reseau::EcrireInstantaneDelta(faux, a, 5, 7, 0, c, reseau::TAILLE_MAX_MESSAGE);
    if (m <= 0 || reseau::LireInstantaneAuMieux(c, m, recus, temoin, num, app)) return 36;
    if (temoin.Empreinte() != a.Empreinte()) return 37;                                  // rien n'a bougé
    return 0;
}

// Un état qui ne bouge pas coûte le minimum : en-tête et masque, plus le pas.
static i32 ControlerEtatImmobile() {
    Match a; a.Initialiser(2053u);
    Match b = a; b.pas = 3;
    u8 o[reseau::TAILLE_MAX_MESSAGE];
    const i32 n = reseau::EcrireInstantaneDelta(b, a, 1, 2, 0, o, reseau::TAILLE_MAX_MESSAGE);
    if (n != 1 + 4 + 4 + 4 + reseau::OCTETS_MASQUE + 1) return 41;
    // Une grande différence (le ballon remis au centre après un but) passe aussi.
    b.ballon.x = -19999; b.hasard.etat = 0xFFFFFFFFu;
    const i32 g = reseau::EcrireInstantaneDelta(b, a, 1, 2, 0, o, reseau::TAILLE_MAX_MESSAGE);
    reseau::Historique recus; recus.Noter(1, a);
    Match lu = a; u32 num, app;
    if (g <= 0 || !reseau::LireInstantaneAuMieux(o, g, recus, lu, num, app) || lu.Empreinte() != b.Empreinte()) return 42;
    return 0;
}

int main() {
    if (i32 r = ControlerSansPerte()) return r;
    if (i32 r = ControlerAvecPertes()) return r;
    if (i32 r = ControlerRefus()) return r;
    if (i32 r = ControlerEtatImmobile()) return r;
    return 0;
}
