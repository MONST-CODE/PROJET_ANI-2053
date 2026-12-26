// tests/test_sauvegarde.cpp : la partie sauvegardée est relue à l'identique (S4).
// Même principe que les autres tests : le code de sortie donne le numéro du contrôle qui a échoué.
#include "../regles/Sauvegarde.h"

using namespace match;

static const Entree RIEN[2] = {};

// Les mêmes entrées rejouables que test_match_complet : le générateur maison.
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

static void Jouer(Match &m, Hasard &h, i32 nombreDePas) {
    for (i32 i = 0; i < nombreDePas; ++i) {
        const Entree entrees[2] = {EntreeAuHasard(h), EntreeAuHasard(h)};
        m.Pas(entrees);
    }
}

// Écrire en pleine seconde mi-temps, relire, puis jouer la suite : la partie relue doit rester
// identique, pas après pas, à celle qui n'a jamais été interrompue.
static i32 ControlerRelueALIdentique() {
    Match original; original.Initialiser(2053u);
    Hasard h; h.Graine(25921u);
    Jouer(original, h, PAS_PAR_MI_TEMPS + 1234);
    if (original.periode != Periode::SecondeMiTemps) return 1;

    char texte[TAILLE_SAUVEGARDE];
    if (EcrireSauvegarde(original, texte, TAILLE_SAUVEGARDE) == 0) return 2;
    Match relu; relu.Initialiser(7u);
    if (!LireSauvegarde(texte, relu)) return 3;
    if (relu.Empreinte() != original.Empreinte()) return 4;
    for (i32 i = 0; i < NB_FOOTBALLEURS; ++i)
        if (relu.joueurs[i].equipe != original.joueurs[i].equipe) return 5;

    Hasard h2 = h;
    for (i32 i = 0; i < PAS_PAR_MI_TEMPS; ++i) {
        const Entree entrees[2] = {EntreeAuHasard(h), EntreeAuHasard(h)};
        original.Pas(entrees);
        const Entree memes[2] = {EntreeAuHasard(h2), EntreeAuHasard(h2)};
        relu.Pas(memes);
        if (relu.Empreinte() != original.Empreinte()) return 6;
    }
    if (relu.periode != Periode::Termine || relu.score[0] != original.score[0] || relu.score[1] != original.score[1]) return 7;
    return 0;
}

// Écrire deux fois le même état donne deux fois le même texte (rien d'aléatoire, rien de daté).
static i32 ControlerTexteStable() {
    Match m; m.Initialiser(2053u);
    Hasard h; h.Graine(1u);
    Jouer(m, h, 600);
    char a[TAILLE_SAUVEGARDE], b[TAILLE_SAUVEGARDE];
    const i32 na = EcrireSauvegarde(m, a, TAILLE_SAUVEGARDE);
    Match relu;
    if (!LireSauvegarde(a, relu)) return 11;
    const i32 nb = EcrireSauvegarde(relu, b, TAILLE_SAUVEGARDE);
    if (na == 0 || na != nb) return 12;
    for (i32 i = 0; i < na; ++i) if (a[i] != b[i]) return 13;
    return 0;
}

// Ce qui doit être refusé, sans toucher à la partie : autre version, fichier coupé,
// un chiffre changé, tampon trop petit, texte vide.
static i32 ControlerRefus() {
    Match m; m.Initialiser(2053u);
    Hasard h; h.Graine(3u);
    Jouer(m, h, 900);
    char texte[TAILLE_SAUVEGARDE];
    const i32 n = EcrireSauvegarde(m, texte, TAILLE_SAUVEGARDE);
    if (n == 0) return 21;

    Match temoin; temoin.Initialiser(99u);
    const u32 avant = temoin.Empreinte();

    char copie[TAILLE_SAUVEGARDE];
    for (i32 i = 0; i <= n; ++i) copie[i] = texte[i];
    for (i32 i = 0; copie[i]; ++i)                               // version=1 -> version=2
        if (sauvegarde::Commence(copie + i, "version=")) { copie[i + 8] = '2'; break; }
    if (LireSauvegarde(copie, temoin)) return 22;

    for (i32 i = 0; i <= n; ++i) copie[i] = texte[i];
    copie[n / 2] = '\0';                                         // coupé au milieu (fermeture brutale)
    if (LireSauvegarde(copie, temoin)) return 23;

    for (i32 i = 0; i <= n; ++i) copie[i] = texte[i];
    for (i32 i = 0; copie[i]; ++i)                               // un chiffre du score changé
        if (sauvegarde::Commence(copie + i, "score=")) { copie[i + 6] = copie[i + 6] == '9' ? '8' : (char)(copie[i + 6] + 1); break; }
    if (LireSauvegarde(copie, temoin)) return 24;

    if (EcrireSauvegarde(m, copie, 100) != 0) return 25;        // pas la place : rien d'écrit
    if (LireSauvegarde("", temoin) || LireSauvegarde(nullptr, temoin)) return 26;
    if (temoin.Empreinte() != avant) return 27;
    return 0;
}

// Le fichier se corrige à la main : une ligne de commentaire ou une clé inconnue ne le casse pas,
// et les fins de ligne Windows (\r\n) sont acceptées.
static i32 ControlerTexteTolerant() {
    Match m; m.Initialiser(2053u);
    m.Pas(RIEN);
    char texte[TAILLE_SAUVEGARDE];
    const i32 n = EcrireSauvegarde(m, texte, TAILLE_SAUVEGARDE);
    char windows[2 * TAILLE_SAUVEGARDE];
    i32 k = 0;
    const char *ajout = "# note ajoutee a la main\r\ncouleur=bleu\r\n";
    while (*ajout) windows[k++] = *ajout++;
    for (i32 i = 0; i < n; ++i) { if (texte[i] == '\n') windows[k++] = '\r'; windows[k++] = texte[i]; }
    windows[k] = '\0';
    Match relu;
    if (!LireSauvegarde(windows, relu)) return 31;
    if (relu.Empreinte() != m.Empreinte()) return 32;
    return 0;
}

int main() {
    if (i32 r = ControlerRelueALIdentique()) return r;
    if (i32 r = ControlerTexteStable()) return r;
    if (i32 r = ControlerRefus()) return r;
    if (i32 r = ControlerTexteTolerant()) return r;
    return 0;
}
