// tests/test_effet.cpp : la physique, la jauge et le plan de jeu de effet/ (membre B, S5).
// Le code de sortie donne le numéro du contrôle qui a échoué. `test_effet detail` écrit les mesures.
#include "../ia/Adversaire.h"
#include "../effet/Prediction.h"
#include "../effet/Reseau.h"
#include <stdio.h>

using namespace match;
using namespace effet;

static bool detail = false;

// Un match entier entre deux ordinateurs. `Voir` est appelé après chaque pas.
template <class Voir>
static void UnMatch(Match &m, Jeu &j, i32 niveau, u32 graine, i32 pas, Voir voir) {
    m = Match{};
    m.Initialiser(graine);
    j.qualite[0] = j.qualite[1] = (float)ia::LeNiveau(niveau).qualite / 100.f;
    j.Preparer(m, graine * 31u + 7u);
    ia::Adversaire a, b;
    a.Preparer(ia::LeNiveau(niveau), 0, graine * 7u + 1u);
    b.Preparer(ia::LeNiveau(niveau), 1, graine * 13u + 5u);
    Commande c[2];
    for (i32 k = 0; k < pas && m.periode != Periode::Termine; ++k) {
        c[0] = a.Jouer(m, j); c[1] = b.Jouer(m, j);
        j.Pas(m, c);
        voir(k);
    }
}

// Aucun corps ne se téléporte, ne sort, ne court trop vite, ne change de vitesse d'un coup, ni n'en traverse un autre.
static i32 ControlerPhysique() {
    i32 code = 0;
    float pireVitesse = 0.f, pireTrou = 1e9f;
    for (u32 g = 1; g <= 3; ++g) {
        Match m; Jeu j;
        i32 x[NB_FOOTBALLEURS], y[NB_FOOTBALLEURS], etat[NB_FOOTBALLEURS] = {};
        Vec v[NB_FOOTBALLEURS];
        bool suivi = false;
        UnMatch(m, j, 4, g, 2 * PAS_PAR_MI_TEMPS, [&](i32) {
            const bool mi = m.Compter(TypeEvenement::MiTemps) > 0;       // les équipes changent de camp : replacées
            const bool arret = j.reprise.equipe >= 0;
            for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) {
                const Footballeur &f = m.joueurs[i];
                if (f.x < -DEMI_LONGUEUR || f.x > DEMI_LONGUEUR || f.y < -DEMI_LARGEUR || f.y > DEMI_LARGEUR) code = 1;
                const float vit = Norme(j.corps[i].v);
                if (vit > pireVitesse) pireVitesse = vit;
                if (vit > 260.f) code = 2;
                const i32 e = j.corps[i].chute ? 1 : j.corps[i].glisse ? 2 : j.corps[i].recup ? 3 : 0;
                if (suivi && !mi && !arret) {
                    const float d = Norme({(float)(f.x - x[i]), (float)(f.y - y[i])});
                    if (d > 520.f) code = 3;                              // 180 mm de course + la séparation d'un choc
                    // Hors choc et hors glissade, l'élan est borné.
                    bool pres = false;
                    for (i32 k = 0; k < NB_FOOTBALLEURS; ++k) if (k != i && Norme(Ou(m.joueurs[k]) - Ou(f)) < 900.f) pres = true;
                    const bool poteau = Abs((float)f.x) > 18000.f;
                    if (!pres && !poteau && e == 0 && etat[i] == 0 && Norme(j.corps[i].v - v[i]) > FREIN + .1f) code = 4;
                }
                x[i] = f.x; y[i] = f.y; v[i] = j.corps[i].v; etat[i] = e;
            }
            for (i32 a = 0; a < NB_FOOTBALLEURS; ++a)
                for (i32 b = a + 1; b < NB_FOOTBALLEURS; ++b)
                    if (!j.corps[a].chute && !j.corps[b].chute) {
                        const float d = Norme(Ou(m.joueurs[a]) - Ou(m.joueurs[b]));
                        if (d < pireTrou) pireTrou = d;
                        if (d < RAYON_CORPS) code = 5;                    // la moitié de la distance de contact : jamais
                    }
            suivi = true;
        });
        if (m.periode != Periode::Termine) return 6;
        if (code) return code;
    }
    if (detail) printf("vitesse max %.0f mm/pas, deux corps debout jamais a moins de %.0f mm (contact : %.0f)\n", pireVitesse, pireTrou, 2.f * RAYON_CORPS);
    return 0;
}

// Le choc : la quantité de mouvement est gardée, et le plus lourd recule moins.
static i32 ControlerChoc() {
    Footballeur a, b; Corps ca, cb;
    a.x = 0; b.x = 600;
    ca.v = {100.f, 0.f}; cb.v = {-100.f, 0.f};
    const float ma = 90.f, mb = 60.f, avant = ma * ca.v.x + mb * cb.v.x;
    if (Choquer(a, ca, ma, b, cb, mb) < 199.f) return 11;
    if (Abs(ma * ca.v.x + mb * cb.v.x - avant) > 1.f) return 12;
    if (b.x - a.x < (i32)(2.f * RAYON_CORPS) - 2) return 13;
    if (cb.v.x <= Abs(ca.v.x)) return 14;                   // le léger repart plus vite, en arrière
    if (b.x - 600 <= -a.x) return 15;                       // et il est plus repoussé
    // Le ballon revient d'un poteau, moins vite qu'il n'est arrivé.
    Ballon p; p.x = 19000; p.y = DEMI_BUT; p.vx = 400;
    if (!Rebondir(p, {(float)DEMI_LONGUEUR, (float)DEMI_BUT}, RAYON_POTEAU + RAYON_BALLON, .62f) && p.vx > 0) {
        p.x = 19700;
        if (!Rebondir(p, {(float)DEMI_LONGUEUR, (float)DEMI_BUT}, RAYON_POTEAU + RAYON_BALLON, .62f)) return 16;
    }
    if (p.vx >= 0 || p.vx < -400) return 17;
    return 0;
}

// Un tir seul face au but, touche tenue `tenue` pas. Rend la vitesse de départ et la hauteur au but.
static void Tirer(i32 tenue, float &vitesse, i32 &hauteur, i32 &tirs) {
    Match m; m.Initialiser(1u);
    Jeu j; j.Preparer(m, 5u);
    j.reprise = Reprise{};
    for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) { m.joueurs[i].x = -19000 + i * 800; m.joueurs[i].y = 9500; }
    m.joueurs[0].x = 9000; m.joueurs[0].y = 0; m.joueurs[0].direction = 0;
    m.ballon.x = 9500; m.actif[0] = 0; j.porteur = 0; m.dernierTouche = 0;
    m.joueurs[9].x = -5000;                                 // pas de gardien
    vitesse = 0.f; hauteur = -1; tirs = 0;
    Commande c[2];
    for (i32 k = 0; k < tenue + 120; ++k) {
        c[0] = Commande{}; c[0].tir = k < tenue;
        const i32 avant = m.ballon.x;
        j.Pas(m, c);
        if (m.Compter(TypeEvenement::Frappe)) { ++tirs; vitesse = Norme({(float)m.ballon.vx, (float)m.ballon.vy}); }
        if (tirs && avant < 19000 && m.ballon.x >= 19000) hauteur = m.ballon.z;
        if (tirs && (m.Compter(TypeEvenement::But) || m.Compter(TypeEvenement::SortieDeBut))) break;
    }
}

static i32 ControlerJauge() {
    float v[4]; i32 h[4], n[4];
    const i32 tenue[4] = {4, 22, 44, 60};
    for (i32 k = 0; k < 4; ++k) {
        Tirer(tenue[k], v[k], h[k], n[k]);
        if (detail) printf("touche tenue %d pas : tir a %.0f mm/pas (%.0f km/h), %d mm de haut au but\n", tenue[k], v[k], v[k] * .216f, h[k]);
        if (n[k] != 1) return 21;                            // un appui, une frappe
        if (k && v[k] <= v[k - 1]) return 22;                // plus on charge, plus c'est fort
    }
    if (h[2] < 0 || h[2] > 2000) return 23;                  // bien dosée : cadrée
    if (h[3] <= 2000) return 24;                             // jauge pleine : au-dessus
    return 0;
}

// Les consignes changent vraiment le jeu : on mesure la place des quatre joueurs de champ rouges.
struct Place { double avance = 0, large = 0, auBallon = 0, pointe = 0; i32 n = 0, nb = 0; };
static Place MesurerPlan(Plan p, bool avecBallon) {
    Place s;
    for (u32 g = 1; g <= 12; ++g) {
        Match m; Jeu j;
        j.plans[0] = p;
        UnMatch(m, j, 3, g, 2 * PAS_PAR_MI_TEMPS, [&](i32) {
            if (j.reprise.equipe >= 0 || j.porteur < 0 || (j.porteur < 5) != avecBallon) return;
            float deuxieme = 1e9f, premier = 1e9f, pointe = -1e9f;
            for (i32 i = 0; i < 4; ++i) {
                s.avance += m.joueurs[i].x * m.Sens(0); s.large += Abs((float)m.joueurs[i].y); ++s.n;
                const float d = Norme(Ou(m.joueurs[i]) - Ou(m.ballon)), devant = (float)((m.joueurs[i].x - m.ballon.x) * m.Sens(0));
                if (devant > pointe) pointe = devant;
                if (d < premier) { deuxieme = premier; premier = d; } else if (d < deuxieme) deuxieme = d;
            }
            s.auBallon += deuxieme; s.pointe += pointe; ++s.nb;
        });
    }
    s.avance /= s.n; s.large /= s.n; s.auBallon /= s.nb; s.pointe /= s.nb;
    return s;
}

static i32 ControlerPlan() {
    Place d[3], a[3];
    for (i32 k = 0; k < 3; ++k) {
        Plan p; p.defense = (Defense)k;
        d[k] = MesurerPlan(p, false);
        Plan q; q.attaque = (Attaque)k;
        a[k] = MesurerPlan(q, true);
        if (detail) {
            printf("defense %-14s : equipe a %6.0f mm du centre, 2e joueur a %5.0f mm du ballon\n", Nom((Defense)k), d[k].avance, d[k].auBallon);
            printf("attaque %-14s : equipe a %6.0f mm du centre, ecartee de %5.0f mm, 2e joueur a %5.0f mm du ballon, pointe %5.0f mm devant\n",
                   Nom((Attaque)k), a[k].avance, a[k].large, a[k].auBallon, a[k].pointe);
        }
    }
    if (d[0].avance < d[1].avance + 800 || d[1].avance < d[2].avance + 800) return 31;     // pressing > équilibre > bloc bas
    if (d[0].auBallon > d[2].auBallon - 500) return 32;                                    // on est deux sur le ballon
    if (a[2].large < a[0].large + 800) return 33;                                          // par les ailes : plus large
    if (a[1].pointe < a[0].pointe + 800) return 34;                                        // direct : un joueur loin devant le ballon
    if (a[0].auBallon > a[2].auBallon) return 35;                                          // possession : plus près du ballon
    // Le dispositif se voit au coup d'envoi : quatre places différentes, chacun dans son camp.
    for (i32 k = 0; k < (i32)Dispositif::Nombre; ++k) {
        Match m; m.Initialiser(1u);
        Jeu j; j.plans[0].dispositif = (Dispositif)k; j.Preparer(m, 1u);
        for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) if (m.joueurs[i].x * m.Sens(i / 5) > 0) return 36;
    }
    return 0;
}

// Les gardiens arrêtent des tirs, mais pas tous.
static i32 ControlerGardiens() {
    i32 buts = 0, arrets = 0, tirs = 0;
    for (u32 g = 1; g <= 6; ++g) {
        Match m; Jeu j;
        UnMatch(m, j, 3, g, 2 * PAS_PAR_MI_TEMPS, [&](i32) { tirs += m.Compter(TypeEvenement::Frappe); });
        buts += m.score[0] + m.score[1]; arrets += j.arrets[0] + j.arrets[1];
    }
    if (detail) printf("6 matchs niveau 3 : %d tirs, %d buts, %d arrets\n", tirs, buts, arrets);
    return buts > 6 && arrets > buts / 2 && buts < 72 ? 0 : 41;
}

// La même graine donne le même match, au pas près.
static i32 ControlerRejeu() {
    u32 e[2];
    for (i32 k = 0; k < 2; ++k) { Match m; Jeu j; UnMatch(m, j, 5, 2053u, 8000, [](i32) {}); e[k] = m.Empreinte(); }
    return e[0] == e[1] ? 0 : 51;
}

// Changer de footballeur se signale une fois par appui réussi, jamais quand le jeu change tout seul : la fiche
// de séance s'en sert pour compter les appuis sans effet.
static i32 ControlerChanger() {
    Match m; m.Initialiser(9u);
    Jeu j; j.Preparer(m, 9u);
    ia::Adversaire b; b.Preparer(ia::LeNiveau(3), 1, 9u);
    Commande c[2];
    i32 essais = 0;
    for (i32 k = 0; k < 6000 && m.periode != Periode::Termine; ++k) {
        const bool aEux = j.porteur >= 5 && j.receveur < 0 && j.reprise.equipe < 0 && !j.corps[m.actif[0]].glisse;
        c[0].changer = aEux && k % 40 == 0;
        c[1] = b.Jouer(m, j);
        const i32 avant = m.actif[0];
        j.Pas(m, c);
        i32 signales = 0;
        for (i32 i = 0; i < m.nbEvenements; ++i) if (m.evenements[i].type == TypeEvenement::Changement && m.evenements[i].equipe == 0) ++signales;
        if (signales != (c[0].changer ? 1 : 0)) return 54;
        if (c[0].changer) { ++essais; if (m.actif[0] == avant) return 55; }
    }
    return essais >= 5 ? 0 : 56;
}

// Le penalty : sifflé seulement dans la surface, tout le monde dehors sauf deux, et ni toujours but ni jamais.
static i32 ControlerPenalty() {
    {
        Match m; m.Initialiser(1u);
        const i32 s = m.Sens(0);
        if (!Jeu::EstPenalty(m, 0, s * 16000, 5900) || Jeu::EstPenalty(m, 0, s * 14900, 0)) return 80;
        if (Jeu::EstPenalty(m, 0, s * 16000, 6100) || Jeu::EstPenalty(m, 0, -s * 16000, 0)) return 81;
    }
    // Trois façons de défendre : le gardien parie seul, on choisit le bon côté, on choisit le mauvais.
    i32 buts[3] = {0, 0, 0}, dehors = 0, machine = 0;
    const i32 ESSAIS = 200;
    for (i32 mode = 0; mode < 4; ++mode)
        for (i32 g = 0; g < ESSAIS; ++g) {
            const i32 eq = g & 1;
            Match m; m.Initialiser((u32)g + 1u);
            Jeu j; j.Preparer(m, (u32)g * 17u + 3u);
            j.AccorderPenalty(m, eq);
            ia::Adversaire a; a.Preparer(ia::LeNiveau(3), eq, (u32)g * 5u + 1u);
            Commande c[2];
            i32 k = 0, tirs = 0, tenu = 0, apres = 0;
            for (; k < 900 && apres < 60; ++k) {
                c[0] = c[1] = Commande{};
                if (mode == 3) c[eq] = a.Jouer(m, j);
                else if (!tirs && j.reprise.pret && tenu < 28) { c[eq].tir = true; ++tenu; }
                if (mode < 3 && !tirs) c[eq].dy = (signed char)(g & 2 ? 1 : -1);
                if (mode == 1 || mode == 2) c[1 - eq].dy = (signed char)(mode == 1 ? c[eq].dy : -c[eq].dy);
                if (j.reprise.pret && !tirs)
                    for (i32 i = 0; i < NB_FOOTBALLEURS; ++i)
                        if (i != j.reprise.tireur && i != LeGardien(1 - eq) && Jeu::EstPenalty(m, eq, m.joueurs[i].x, m.joueurs[i].y)) return 82;
                if (tirs) ++apres;
                j.Pas(m, c);
                tirs += m.Compter(TypeEvenement::Frappe);
                if (m.Compter(TypeEvenement::But)) { ++(mode == 3 ? machine : buts[mode]); break; }
                if (m.Compter(TypeEvenement::SortieDeBut) + m.Compter(TypeEvenement::Corner)) { ++dehors; break; }
            }
            if (!tirs) return 83;                                     // jamais bloqué
        }
    if (detail) printf("penalty, %d essais : %d buts si le gardien parie, %d du bon cote, %d du mauvais, %d tires par la machine ; %d dehors sur %d\n",
                       ESSAIS, buts[0], buts[1], buts[2], machine, dehors, 4 * ESSAIS);
    if (buts[0] < ESSAIS * 55 / 100 || buts[0] > ESSAIS * 90 / 100) return 84;
    if (buts[1] > buts[0] - ESSAIS / 10 || buts[2] < buts[0]) return 85;   // bien choisir son côté aide vraiment
    // Dans de vrais matchs, il doit rester rare.
    i32 siffles = 0;
    for (u32 g = 1; g <= 20; ++g) {
        Match m; Jeu j;
        bool avant = false;
        UnMatch(m, j, 3, g, 2 * PAS_PAR_MI_TEMPS, [&](i32) { const bool p = j.reprise.type == Arret::Penalty; siffles += p && !avant; avant = p; });
        if (m.periode != Periode::Termine) return 86;
    }
    if (detail) printf("20 matchs niveau 3 : %d penaltys\n", siffles);
    return siffles <= 20 ? 0 : 87;
}

// Sans rien toucher, la passe d'engagement part seule : le match n'est jamais bloqué.
static i32 ControlerJamaisBloque() {
    Match m; m.Initialiser(3u);
    Jeu j; j.Preparer(m, 3u);
    Commande c[2];
    // Même en tenant la touche plus de 6 s à l'engagement : la jauge reste pleine, et part au lâcher.
    c[0].passe = true;
    for (i32 k = 0; k < 420; ++k) j.Pas(m, c);
    if (j.jauges[0].force < 1.f || j.reprise.equipe != 0) return 62;
    c[0].passe = false;
    j.Pas(m, c);
    if (m.Compter(TypeEvenement::Passe) != 1) return 63;
    i32 arret = 0;
    while (m.periode != Periode::Termine) {
        j.Pas(m, c);
        arret = j.reprise.equipe >= 0 ? arret + 1 : 0;
        if (arret > 700) return 61;
    }
    return 0;
}

// Ce qui passe par le réseau revient identique, un message abîmé est refusé, et l'invité prédit juste.
static i32 ControlerReseau() {
    reseau::u8 o[64];
    for (u32 b = 0; b < 64; ++b) {
        Plan p, q;
        if (!DecoderPlan(b, p)) continue;
        const i32 n = EcrirePlan(p, o, 64);
        if (!LirePlan(o, n, q) || CoderPlan(q) != b || LirePlan(o, n - 1, q)) return 71;
    }
    Jeu j, k;
    j.porteur = 7; j.corps[3].endurance = .4f; j.arrets[1] = 5; j.plans[1].defense = Defense::BlocBas;
    j.reprise.type = Arret::Corner; j.reprise.equipe = 1;
    const i32 n = EcrireEtat(j, o, 64);
    if (!LireEtat(o, n, k) || k.porteur != 7 || Abs(k.corps[3].endurance - .4f) > .01f || k.arrets[1] != 5 ||
        k.plans[1].defense != Defense::BlocBas || k.reprise.type != Arret::Corner || k.reprise.equipe != 1) return 72;
    if (LireEtat(o, n - 1, k)) return 73;

    // Un footballeur court en zigzag, loin de tout ; l'invité a 10 pas de retard sur l'hôte.
    Match m; m.Initialiser(1u);
    Jeu h; h.aide[1] = false; h.Preparer(m, 1u);
    h.reprise = Reprise{};
    m.ballon.x = -19000; m.ballon.y = -9000;
    for (i32 i = 0; i < NB_FOOTBALLEURS; ++i) { m.joueurs[i].x = -18000; m.joueurs[i].y = -9000 + i * 900; }
    m.actif[1] = 5; m.joueurs[5].x = 8000; m.joueurs[5].y = 0;
    Predicteur pred;
    Footballeur vu[200];
    Commande c[2];
    float pire = 0.f;
    for (i32 t = 1; t < 200; ++t) {
        c[1] = Commande{};
        c[1].dx = (signed char)((t / 40) % 3 - 1); c[1].dy = (signed char)((t / 25) % 3 - 1); c[1].sprint = t > 80;
        pred.Noter((u32)t, c[1]);
        m.actif[1] = 5;
        h.Pas(m, c);
        vu[t] = m.joueurs[5];
        if (t > 20) {
            const Footballeur p = pred.Predire(vu[t - 10], 5, (u32)(t - 10), h.corps[5].endurance, false, false);
            const float d = Norme(Ou(p) - Ou(vu[t]));
            if (d > pire) pire = d;
        }
    }
    if (detail) printf("prediction de l'invite, 10 pas de retard : ecart au pire %.0f mm\n", pire);
    return pire < 60.f ? 0 : 74;
}

int main(int argc, char **) {
    detail = argc > 1;
    if (i32 r = ControlerPhysique()) return r;
    if (i32 r = ControlerChoc()) return r;
    if (i32 r = ControlerJauge()) return r;
    if (i32 r = ControlerPlan()) return r;
    if (i32 r = ControlerGardiens()) return r;
    if (i32 r = ControlerRejeu()) return r;
    if (i32 r = ControlerChanger()) return r;
    if (i32 r = ControlerPenalty()) return r;
    if (i32 r = ControlerJamaisBloque()) return r;
    if (i32 r = ControlerReseau()) return r;
    return 0;
}
