// ecran/Effets.h : poussière, confettis et traînée du ballon (membre B, S5).
// Rien ici ne touche au match : ce sont des images, avec leur propre hasard. Positions en mm.
#pragma once

#include "../regles/Regles.h"

namespace ecran {

using i32 = match::i32;

struct Particule {
    float x = 0.f, y = 0.f, vx = 0.f, vy = 0.f;
    float reste = 0.f, duree = 1.f, taille = 100.f;
    i32 couleur = 0;             // 0 : poussière ; 1 et plus : confettis
};

struct Effets {
    static constexpr i32 MAX = 220, TRAINEE = 14;
    Particule p[MAX];
    i32 suivante = 0;
    float tx[TRAINEE] = {}, ty[TRAINEE] = {}, tz[TRAINEE] = {};
    i32 nTrainee = 0;
    match::Hasard hasard;

    float Alea(float a, float b) { return a + (b - a) * (float)(hasard.Suivant() >> 16) / 65535.f; }

    void Emettre(float x, float y, float vitesse, float duree, float taille, i32 couleur) {
        Particule &q = p[suivante];
        suivante = (suivante + 1) % MAX;
        q.x = x; q.y = y;
        q.vx = Alea(-vitesse, vitesse); q.vy = Alea(-vitesse, vitesse);
        q.reste = q.duree = Alea(duree * .6f, duree);
        q.taille = taille; q.couleur = couleur;
    }
    void Poussiere(float x, float y, i32 combien) { for (i32 i = 0; i < combien; ++i) Emettre(x, y, 1700.f, .45f, 210.f, 0); }
    void Confettis(float x, float y) { for (i32 i = 0; i < 130; ++i) Emettre(x, y, 6500.f, 2.2f, 170.f, 1 + i % 5); }

    void Avancer(float dt) {
        for (Particule &q : p) {
            if (q.reste <= 0.f) continue;
            q.reste -= dt;
            q.x += q.vx * dt; q.y += q.vy * dt;
            const float f = 1.f - 1.6f * dt;     // l'air les freine
            q.vx *= f; q.vy *= f;
        }
    }

    // Une place par pas de logique ; le ballon arrêté ou remis en jeu ailleurs efface la traînée.
    void Trainee(const match::Ballon &b) {
        const bool vite = b.vx * b.vx + b.vy * b.vy > 90 * 90;
        const float dx = nTrainee ? tx[0] - (float)b.x : 0.f, dy = nTrainee ? ty[0] - (float)b.y : 0.f;
        if (dx * dx + dy * dy > 2500.f * 2500.f) nTrainee = 0;
        if (!vite) { if (nTrainee > 0) --nTrainee; return; }
        if (nTrainee < TRAINEE) ++nTrainee;
        for (i32 i = nTrainee - 1; i > 0; --i) { tx[i] = tx[i - 1]; ty[i] = ty[i - 1]; tz[i] = tz[i - 1]; }
        tx[0] = (float)b.x; ty[0] = (float)b.y; tz[0] = (float)b.z;
    }
};

} // namespace ecran
