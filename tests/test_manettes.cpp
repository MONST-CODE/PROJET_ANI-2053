// tests/test_manettes.cpp : reconnaître et régler les manettes (membre B, S5), sans aucune manette.
#include "../manettes/Manette.h"
#include <stdio.h>

using namespace manettes;

static Brut Neuve(u16 vid, u16 pid) { Brut e; e.branchee = true; e.vid = vid; e.pid = pid; return e; }

// Le bouton nommé quand la manette envoie son bouton n° `n` ; -1 : aucun, -2 : plusieurs.
static i32 Nomme(const Brut &repos, const Fiche &f, i32 n) {
    Brut e = repos; e.b[n] = true;
    const Etat s = Traduire(e, f);
    i32 r = -1;
    for (i32 i = 0; i < NB_BOUTONS; ++i) if (s.b[i]) r = r == -1 ? i : -2;
    return r;
}

int main(int argc, char **) {
    const bool detail = argc > 1;
    // 1. De la PS1 à la PS5 : le numéro que chaque modèle donne à Croix, Rond, Carré, Triangle, L1, R1, Start.
    const struct { u16 vid, pid; i32 n[7]; } modeles[] = {
        {0x0810, 0x0001, {2, 1, 3, 0, 6, 7, 9}},      // PS1 sur adaptateur USB
        {0x0810, 0x0003, {2, 1, 3, 0, 6, 7, 9}},      // PS2 sur adaptateur USB
        {0x054C, 0x0268, {2, 1, 3, 0, 6, 7, 8}},      // PS3
        {0x054C, 0x05C4, {1, 2, 0, 3, 4, 5, 9}},      // PS4, première version
        {0x054C, 0x09CC, {1, 2, 0, 3, 4, 5, 9}},      // PS4, deuxième version
        {0x054C, 0x0CE6, {1, 2, 0, 3, 4, 5, 9}},      // PS5
        {0x054C, 0x0DF2, {1, 2, 0, 3, 4, 5, 9}},      // PS5 Edge
    };
    const Bouton places[7] = {Bouton::Bas, Bouton::Droite, Bouton::Gauche, Bouton::Haut, Bouton::L1, Bouton::R1, Bouton::Start};
    for (const auto &m : modeles) {
        const Brut e = Neuve(m.vid, m.pid);
        const Fiche f = FicheDe(e);
        if (!f.connue) return 10;
        if (LaFamille(e, f) != Famille::PlayStation) return 11;
        for (i32 k = 0; k < 7; ++k) if (Nomme(e, f, m.n[k]) != (i32)places[k]) return 12;
        // La croix, diagonales comprises, et le stick.
        Brut c = e; c.chapeau = 1 | 2;
        Etat s = Traduire(c, f);
        if (s.dx != 1 || s.dy != -1) return 13;
        c = e; c.a[0] = -1.f; c.a[1] = .1f;
        s = Traduire(c, f);
        if (s.x > -.99f || s.y > .11f || s.y < .09f || s.dx || s.dy) return 14;
        // Juste branchée, avant son premier message : rien ne doit être enfoncé.
        s = Traduire(e, f);
        for (i32 i = 0; i < NB_BOUTONS; ++i) if (s.b[i]) return 15;
        if (s.dx || s.dy || s.x != 0.f || s.y != 0.f) return 16;
    }

    // 2. Une manette PS1 sans stick : sa croix arrive comme deux axes.
    {
        Fiche f;
        LireFiche("bas:b2,droite:b1,croixbas:+a1,croixgauche:-a0,croixdroite:+a0,croixhaut:-a1", f);
        Brut e = Neuve(1, 1); e.a[0] = 1.f; e.a[1] = 1.f;
        const Etat s = Traduire(e, f);
        if (s.dx != 1 || s.dy != 1) return 20;
    }

    // 3. Toute la table : douze boutons différents par modèle, aucun modèle en double, et une fiche écrite
    // puis relue redonne la même.
    i32 nombre = 0;
    const Modele *table = LaTable(nombre);
    if (detail) printf("table : %d modeles\n", nombre);
    for (i32 i = 0; i < nombre; ++i) {
        for (i32 k = 0; k < i; ++k) if (table[k].vid == table[i].vid && table[k].pid == table[i].pid) return 30;
        const Brut e = Neuve(table[i].vid, table[i].pid);
        const Fiche f = FicheDe(e);
        bool vu[NB_BOUTONS] = {};
        for (i32 n = 0; n < NB_BOUTONS; ++n) { const i32 b = Nomme(e, f, n); if (b < 0 || vu[b]) return 31; vu[b] = true; }
        char a[640], c[640];
        Fiche g;
        if (!EcrireFiche(f, a, 640) || LireFiche(a, g) != NB_BOUTONS + 8 || !EcrireFiche(g, c, 640)) return 32;
        if (!texte::Commence(a, c) || !texte::Commence(c, a)) return 33;
    }

    // 4. Xbox, et une manette absente de la table.
    {
        Brut e = Neuve(0x045E, 0); e.xinput = true;
        const Fiche f = FicheDe(e);
        for (i32 i = 0; i < NB_BOUTONS; ++i) if (Nomme(e, f, i) != i) return 40;
        char nom[24];
        NomBouton(LaFamille(e, f), Bouton::Bas, f, nom, 24);
        if (!texte::Pareil(nom, 1, "A")) return 42;
        const Fiche g = FicheDe(Neuve(0xFFFE, 0xFFFE));
        if (g.connue || LaFamille(Neuve(0xFFFE, 0xFFFE), g) != Famille::Generique) return 44;
        NomBouton(Famille::Generique, Bouton::Bas, g, nom, 24);
        if (!texte::Pareil(nom, 8, "Bouton 2")) return 45;
        // Le moteur donne la marque et le modèle à l'envers : on les remet, et une seule fois.
        Brut u = Neuve(0x0006, 0x0079), ps5 = Neuve(0x0CE6, 0x054C), autre = Neuve(2, 1);
        RemettreNumeros(u); RemettreNumeros(ps5); RemettreNumeros(autre);
        if (!FicheDe(u).connue || !FicheDe(ps5).connue || autre.vid != 1 || autre.pid != 2) return 46;
        RemettreNumeros(u);
        if (u.vid != 0x0079) return 47;
        if (!DoubleDeXbox("Controller (XBOX 360 For Windows)") || !DoubleDeXbox("Bluetooth XINPUT compatible input device")) return 48;
        if (DoubleDeXbox("Wireless Controller") || DoubleDeXbox("USB Joystick") || DoubleDeXbox("")) return 49;
    }

    // 5. Changer un bouton échange les deux actions ; les réglages survivent à l'écriture et à un fichier abîmé.
    {
        Reglages g;
        Reglage &r = g.De(0x054C, 0x0CE6);
        r.Attribuer(Action::Tir, Bouton::Droite);
        if (r.de[(i32)Action::Tir] != Bouton::Droite || r.de[(i32)Action::PasseHaute] != Bouton::Gauche) return 60;
        r.Attribuer(Action::Sprint, Bouton::L3);          // un bouton libre : rien à échanger
        if (r.de[(i32)Action::Sprint] != Bouton::L3) return 61;
        r.vibration = false; r.symboles = Famille::Xbox;
        r.apprise = true; r.fiche = FicheDe(Neuve(0xFFFE, 0xFFFE));
        g.De(0x0079, 0x0006);
        char t[16000];
        if (!EcrireReglages(g, t, 16000)) return 62;
        Reglages lu;
        LireReglages(t, lu);
        if (lu.nombre != 2) return 63;
        const Reglage &q = lu.De(0x054C, 0x0CE6);
        for (i32 i = 0; i < NB_ACTIONS; ++i) if (q.de[i] != g.r[0].de[i]) return 64;
        if (q.vibration || q.symboles != Famille::Xbox || !q.apprise || q.fiche.bouton[0].numero != 1) return 65;
        LireReglages("manette=054c:0ce6\nactions=1,1,1\nsymboles=9\nfiche=x\nmanette=zz\nactions=3\n", lu);
        if (lu.nombre != 1 || lu.r[0].de[0] != Bouton::Bas || lu.r[0].apprise || lu.r[0].symboles != Famille::Auto) return 66;
        for (i32 i = 0; i < 40; ++i) g.De((u16)(i + 1), 1);   // plus de modèles que de places
        if (g.nombre != Reglages::MAX || g.De(40, 1).vid != 40) return 67;
        if (EcrireReglages(g, t, 50)) return 68;              // place insuffisante : on le dit
    }

    // 6. Apprendre une manette : on lui montre ses boutons, y compris une gâchette analogique et un stick.
    {
        Brut repos = Neuve(7, 7);
        repos.a[2] = -1.f;
        Apprentissage a;
        a.Commencer(repos);
        for (i32 k = 0; k < Apprentissage::ETAPES; ++k) {
            Brut e = repos;
            if (k == 6) e.a[2] = 1.f;                                    // L2
            else if (k < NB_BOUTONS) e.b[20 - k] = true;
            else if (k < NB_BOUTONS + 4) { static const u8 d[4] = {1, 4, 8, 2}; e.chapeau = d[k - NB_BOUTONS]; }
            else e.a[k == NB_BOUTONS + 4 ? 0 : 1] = 1.f;
            if (!a.Observer(e)) return 70;
            if (a.Observer(e)) return 71;                                // tenu : ne compte qu'une fois
            a.Observer(repos);
        }
        if (!a.Fini() || !a.Utilisable()) return 72;
        if (Nomme(repos, a.fiche, 20) != (i32)Bouton::Bas || Nomme(repos, a.fiche, 13) != (i32)Bouton::R2) return 73;
        Brut e = repos; e.a[2] = 1.f;
        if (!Traduire(e, a.fiche).b[(i32)Bouton::L2] || Traduire(repos, a.fiche).b[(i32)Bouton::L2]) return 74;
        e = repos; e.a[0] = -1.f;
        if (Traduire(e, a.fiche).x > -.99f) return 75;
    }
    return 0;
}
