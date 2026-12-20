// tests/test_son.cpp : les décisions du son, sans jouer un son (membre B, S3-S4).
// Le code de sortie donne le numéro du contrôle qui a échoué.
#include "../son/Ambiance.h"

using namespace match;
using namespace son;

static bool Contient(const Bruitage *b, i32 n, Bruitage voulu) {
    for (i32 i = 0; i < n; ++i) if (b[i] == voulu) return true;
    return false;
}

// Chaque événement qui doit s'entendre a son bruitage ; au moins cinq bruitages différents.
static i32 ControlerBruitages() {
    Bruitage b[3];
    if (BruitagesDe(TypeEvenement::Frappe, b) != 1 || b[0] != Bruitage::Frappe) return 1;
    if (BruitagesDe(TypeEvenement::Tacle, b) != 1 || b[0] != Bruitage::Tacle) return 2;
    i32 n = BruitagesDe(TypeEvenement::Faute, b);
    if (!Contient(b, n, Bruitage::Chute) || !Contient(b, n, Bruitage::Sifflet)) return 3;
    n = BruitagesDe(TypeEvenement::But, b);
    if (!Contient(b, n, Bruitage::But)) return 4;
    if (BruitagesDe(TypeEvenement::Touche, b) != 1 || b[0] != Bruitage::Sifflet) return 5;
    if (BruitagesDe(TypeEvenement::FinDuMatch, b) != 1 || b[0] != Bruitage::SiffletLong) return 6;
    if (BruitagesDe(TypeEvenement::Changement, b) != 0) return 7;
    // Un nom de fichier pour chaque bruitage, et que des noms différents.
    for (i32 i = 0; i < (i32)Bruitage::Nombre; ++i) {
        const char *a = FichierBruitage((Bruitage)i);
        if (!a[0]) return 8;
        for (i32 j = i + 1; j < (i32)Bruitage::Nombre; ++j) {
            const char *c = FichierBruitage((Bruitage)j);
            i32 k = 0;
            while (a[k] && a[k] == c[k]) ++k;
            if (a[k] == c[k]) return 9;
        }
    }
    if ((i32)Bruitage::Nombre < 5) return 10;
    return 0;
}

// La foule monte quand le ballon approche d'un but, des deux côtés, et jamais ne redescend en
// s'en approchant.
static i32 ControlerFoule() {
    if (VolumeFoule(0, 0) != FOULE_MIN) return 21;                       // rond central
    if (VolumeFoule(DEMI_LONGUEUR, 0) != FOULE_MAX) return 22;           // sur la ligne de but
    if (VolumeFoule(-DEMI_LONGUEUR + 1000, 500) != FOULE_MAX) return 23; // l'autre but aussi
    i32 avant = 0;
    for (i32 x = 0; x <= DEMI_LONGUEUR; x += 250) {
        const i32 v = VolumeFoule(x, 0);
        if (v < avant) return 24;
        if (v < FOULE_MIN || v > FOULE_MAX) return 25;
        avant = v;
    }
    // Symétrique : le même volume à gauche et à droite, en haut et en bas.
    if (VolumeFoule(12000, 4000) != VolumeFoule(-12000, -4000)) return 26;
    // Un coin, loin de l'axe du but, n'est pas aussi bruyant que devant le but.
    if (VolumeFoule(DEMI_LONGUEUR - 500, DEMI_LARGEUR) >= VolumeFoule(DEMI_LONGUEUR - 500, 0)) return 27;
    return 0;
}

// Les réglages font l'aller-retour, et un fichier abîmé ne casse rien.
static i32 ControlerReglages() {
    char texte[256];
    Reglages r; r.volume = 3; r.muet = true;
    if (EcrireReglages(r, texte, 256) == 0) return 31;
    Reglages lu;
    if (!LireReglages(texte, lu) || lu.volume != 3 || !lu.muet) return 32;
    if (lu.Gain() != 0) return 33;
    lu.muet = false;
    if (lu.Gain() != 300) return 34;

    Reglages d;
    if (LireReglages("n'importe quoi\nvolume=\n", d)) return 35;        // rien de reconnu
    if (d.volume != 8 || d.muet) return 36;                              // valeurs par défaut gardées
    if (!LireReglages("volume=999\r\nmuet=0", d) || d.volume != VOLUME_MAX) return 37;   // ramené dans les bornes
    if (LireReglages(nullptr, d)) return 38;
    if (EcrireReglages(r, texte, 10) != 0) return 39;                    // pas la place : rien écrit
    return 0;
}

int main() {
    if (i32 r = ControlerBruitages()) return r;
    if (i32 r = ControlerFoule()) return r;
    if (i32 r = ControlerReglages()) return r;
    return 0;
}
