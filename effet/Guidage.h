#pragma once
// effet/Guidage.h : d'un clavier, d'un stick ou d'une croix à l'une des huit directions du jeu.
// Pur : ni moteur ni fenêtre (tests/test_guidage.cpp). y est vers le BAS de l'écran, comme dans regles/.
// La vitesse ne dépend pas de la direction : effet/Jeu.h ramène toujours (dx, dy) à la longueur 1.
#include "Outils.h"

namespace effet {

struct Sens8 {
    i32 dx = 0, dy = 0;            // -1, 0 ou 1
    bool Nul() const { return dx == 0 && dy == 0; }
    bool Diagonale() const { return dx != 0 && dy != 0; }
    bool operator==(const Sens8 &o) const { return dx == o.dx && dy == o.dy; }
};

// Les huit directions, dans le sens des aiguilles d'une montre depuis le haut (comme une croix de manette).
inline Sens8 LeSens(i32 k) {
    static const Sens8 s[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
    return s[k & 7];
}

// Le clavier : quatre touches tenues ou non.
//  - deux touches opposées : la dernière enfoncée gagne (on ne s'arrête plus en changeant de côté) ;
//  - deux doigts ne se lèvent jamais ensemble : la diagonale reste PAS_GARDES pas après la première
//    touche lâchée. Sans cela, le footballeur finirait toujours tourné tout droit.
struct Clavier8 {
    static constexpr i32 PAS_GARDES = 4;       // 67 ms

    void Touche(Sens8 cote, bool appuyee) {
        if (cote.dx) { tenue[cote.dx > 0] = appuyee; if (appuyee) dernierX = cote.dx; }
        else { tenue[2 + (cote.dy > 0)] = appuyee; if (appuyee) dernierY = cote.dy; }
    }
    // Une fois par pas de jeu.
    Sens8 Lire() {
        const Sens8 brut{Un(tenue[0], tenue[1], dernierX), Un(tenue[2], tenue[3], dernierY)};
        if (brut.Diagonale()) { garde = brut; reste = PAS_GARDES; return brut; }
        const bool moitie = !brut.Nul() && (brut.dx == garde.dx || brut.dy == garde.dy);
        if (reste > 0 && moitie) { --reste; return garde; }
        reste = 0;
        return brut;
    }

private:
    static i32 Un(bool moins, bool plus, i32 dernier) { return moins && plus ? dernier : (plus ? 1 : 0) - (moins ? 1 : 0); }
    bool tenue[4] = {false, false, false, false};     // gauche, droite, haut, bas
    i32 dernierX = 0, dernierY = 0, reste = 0;
    Sens8 garde;
};

// Le stick : x vers la droite, y vers le bas, de -1 à 1.
//  - zone morte RONDE (carrée, elle avale les diagonales) ; on en sort à 0,35 et on y rentre à 0,25 ;
//  - la direction la plus proche parmi huit ; on n'en change que 6 degrés après la limite, sinon le
//    footballeur tremble entre deux directions.
struct Stick8 {
    Sens8 Lire(float x, float y) {
        const Vec v{x, y};
        if (Norme(v) < (k < 0 ? .35f : .25f)) { k = -1; return Sens8{}; }
        const Vec u = Unite(v);
        i32 mieux = 0;
        for (i32 i = 1; i < 8; ++i) if (Accord(u, i) > Accord(u, mieux)) mieux = i;
        if (k < 0 || Accord(u, mieux) > Accord(u, k) + .08f) k = mieux;
        return LeSens(k);
    }

private:
    static float Accord(Vec u, i32 i) { const Sens8 s = LeSens(i); return Point(u, Unite({(float)s.dx, (float)s.dy})); }
    i32 k = -1;
};

// La croix d'une manette DirectInput (PlayStation, USB) : un angle en centièmes de degré, 0 en haut,
// 4500 en haut à droite... et 65535 au repos. Le moteur n'en garde que quatre directions : il faut
// partir de l'angle lui-même. (Manette Xbox : quatre boutons, donc Clavier8.)
inline Sens8 DeLaCroix(u32 angle) {
    if ((angle & 0xFFFFu) == 0xFFFFu || angle >= 36000u) return Sens8{};
    return LeSens((i32)((angle + 2250u) / 4500u));
}

}  // namespace effet
