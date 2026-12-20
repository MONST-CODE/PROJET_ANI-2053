// outils/fabrique_planches.cpp : dessine les planches d'images de CALCIO (membre B, S2-S3).
//
// Toutes les images du jeu sont faites ici, par du code : pas d'image empruntée, donc rien à
// déclarer d'autre que cet outil dans CREDITS.md. On dessine chaque image 4 fois plus grande
// puis on la réduit (moyenne de 4 x 4 pixels) : les bords sont lissés.
//
// Ce qui sort, dans ressources/planches/ (le format est décrit dans ecran/Animation.h) :
//   footballeur_rouge.png, footballeur_bleu.png, gardien_rouge.png, gardien_bleu.png,
//   arbitre.png : 4 colonnes x 12 lignes d'images de 32 x 32 (course, frappe, tacle, chute,
//                 vers la droite, le bas et le haut ; la gauche est la droite retournée) ;
//   ballon.png  : 4 images de 16 x 16, le ballon qui roule.
//
// Lancer depuis la racine du dépôt :   jenga run Outil_Planches
// (ou Build/Bin/Debug-Windows/Outil_Planches/Outil_Planches.exe [dossier de sortie])
#include "NKWindow/NKMain.h"
#include "NKImage/Core/NkImage.h"
#include "NKMath/NkFunctions.h"
#include "NKMath/NkColor.h"
#include "NKContainers/Sequential/NkVector.h"
#include "NKContainers/String/NkString.h"
#include "NKFileSystem/NkDirectory.h"
#include "NKLogger/NkLog.h"

#include "../ecran/Animation.h"

using namespace nkentseu;

namespace {

constexpr int32 SUR = 4;   // suréchantillonnage : on dessine 4 fois plus grand

struct Couleur { float32 r, g, b, a; };

constexpr Couleur Rgb(int32 r, int32 g, int32 b, float32 a = 1.f) {
    return Couleur{r / 255.f, g / 255.f, b / 255.f, a};
}

// Une toile en flottants, couleurs prémultipliées par l'alpha.
struct Toile {
    int32 largeur, hauteur;   // en pixels de la planche finale
    NkVector<float32> px;     // largeur*SUR x hauteur*SUR x 4

    Toile(int32 l, int32 h) : largeur(l), hauteur(h) {
        px.Resize((usize)l * SUR * h * SUR * 4);
        for (usize i = 0; i < px.Size(); ++i) px[i] = 0.f;
    }

    // Pose une couleur sur un sous-pixel, par-dessus ce qui y est déjà.
    void Poser(int32 x, int32 y, const Couleur &c, float32 couverture = 1.f) {
        if (x < 0 || y < 0 || x >= largeur * SUR || y >= hauteur * SUR) return;
        float32 *p = &px[((usize)y * largeur * SUR + (usize)x) * 4];
        const float32 a = c.a * couverture;
        p[0] = c.r * a + p[0] * (1.f - a);
        p[1] = c.g * a + p[1] * (1.f - a);
        p[2] = c.b * a + p[2] * (1.f - a);
        p[3] = a + p[3] * (1.f - a);
    }

    // Ellipse pleine : centre (cx, cy), demi-axe `ra` le long de (ux, uy), `rb` en travers.
    // Coordonnées en pixels de planche (des flottants).
    void Ellipse(float32 cx, float32 cy, float32 ux, float32 uy, float32 ra, float32 rb, const Couleur &c) {
        const float32 r = (ra > rb ? ra : rb) + 1.f;
        const int32 x0 = (int32)math::NkFloor((cx - r) * SUR), x1 = (int32)math::NkFloor((cx + r) * SUR);
        const int32 y0 = (int32)math::NkFloor((cy - r) * SUR), y1 = (int32)math::NkFloor((cy + r) * SUR);
        for (int32 y = y0; y <= y1; ++y)
            for (int32 x = x0; x <= x1; ++x) {
                const float32 dx = (x + .5f) / SUR - cx, dy = (y + .5f) / SUR - cy;
                const float32 a = (dx * ux + dy * uy) / ra, b = (-dx * uy + dy * ux) / rb;
                if (a * a + b * b <= 1.f) Poser(x, y, c);
            }
    }

    void Disque(float32 cx, float32 cy, float32 r, const Couleur &c) { Ellipse(cx, cy, 1.f, 0.f, r, r, c); }

    // Un segment épais aux bouts arrondis (une jambe, un bras).
    void Capsule(float32 ax, float32 ay, float32 bx, float32 by, float32 r, const Couleur &c) {
        const float32 minx = (ax < bx ? ax : bx) - r - 1.f, maxx = (ax > bx ? ax : bx) + r + 1.f;
        const float32 miny = (ay < by ? ay : by) - r - 1.f, maxy = (ay > by ? ay : by) + r + 1.f;
        const float32 vx = bx - ax, vy = by - ay;
        const float32 l2 = vx * vx + vy * vy;
        for (int32 y = (int32)(miny * SUR); y <= (int32)(maxy * SUR); ++y)
            for (int32 x = (int32)(minx * SUR); x <= (int32)(maxx * SUR); ++x) {
                const float32 px_ = (x + .5f) / SUR, py_ = (y + .5f) / SUR;
                float32 t = l2 > 0.f ? ((px_ - ax) * vx + (py_ - ay) * vy) / l2 : 0.f;
                t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
                const float32 dx = px_ - (ax + vx * t), dy = py_ - (ay + vy * t);
                if (dx * dx + dy * dy <= r * r) Poser(x, y, c);
            }
    }

    // Réduit la toile en une image RGBA 8 bits (moyenne des SUR x SUR sous-pixels).
    NkImage EnImage() const {
        NkImage image = NkImage::Create((uint32)largeur, (uint32)hauteur, 4, 0u);
        for (int32 y = 0; y < hauteur; ++y)
            for (int32 x = 0; x < largeur; ++x) {
                float32 s[4] = {0.f, 0.f, 0.f, 0.f};
                for (int32 j = 0; j < SUR; ++j)
                    for (int32 i = 0; i < SUR; ++i) {
                        const float32 *p = &px[(((usize)y * SUR + j) * largeur * SUR + (usize)x * SUR + i) * 4];
                        for (int32 k = 0; k < 4; ++k) s[k] += p[k];
                    }
                const float32 n = (float32)(SUR * SUR);
                const float32 a = s[3] / n;
                // On repasse des couleurs prémultipliées aux couleurs droites que la PNG attend.
                const float32 r = a > 0.f ? s[0] / n / a : 0.f, g = a > 0.f ? s[1] / n / a : 0.f, b = a > 0.f ? s[2] / n / a : 0.f;
                auto octet = [](float32 v) { return (uint8)(v <= 0.f ? 0 : v >= 1.f ? 255 : (int32)(v * 255.f + .5f)); };
                image.SetPixel(x, y, math::NkColor(octet(r), octet(g), octet(b), octet(a)));
            }
        return image;
    }
};

// Les couleurs d'un footballeur.
struct Tenue {
    Couleur maillot, maillotSombre, culotte, chaussettes, peau, cheveux, chaussures;
};

// Une pose : où sont les pieds, les mains et le corps, en pixels, le long de la direction.
struct Pose {
    float32 piedGauche = 0.f, piedDroit = 0.f;   // avance du pied le long de la direction
    float32 brasGauche = 0.f, brasDroit = 0.f;   // avance de la main
    float32 corps = 0.f;                          // décalage du corps le long de la direction
    float32 ecartBras = 7.f;                      // écart des mains de chaque côté
    bool couche = false;                          // au sol (fin de chute)
    int32 poussiere = 0;                          // nuages de poussière derrière (tacle, chute)
};

Pose PoseDe(ecran::Geste geste, int32 image) {
    Pose p;
    using ecran::Geste;
    switch (geste) {
        case Geste::Course: {
            static const float32 foulee[4] = {0.f, 5.f, 0.f, -5.f};
            p.piedGauche = foulee[image];
            p.piedDroit = -foulee[image];
            p.brasGauche = -foulee[image] * .6f;   // le bras va à l'opposé de la jambe
            p.brasDroit = foulee[image] * .6f;
            break;
        }
        case Geste::Frappe: {
            static const float32 droit[4] = {-6.f, 3.f, 10.f, 5.f};
            static const float32 corps[4] = {-1.f, 0.f, 1.5f, .5f};
            p.piedDroit = droit[image];
            p.piedGauche = 1.5f;
            p.corps = corps[image];
            p.brasGauche = droit[image] * .4f;
            p.brasDroit = -droit[image] * .4f;
            p.ecartBras = image == 2 ? 9.f : 7.5f;
            break;
        }
        case Geste::Tacle: {
            static const float32 droit[4] = {4.f, 11.f, 12.f, 6.f};
            static const float32 gauche[4] = {-2.f, 3.f, 3.f, 1.f};
            static const float32 corps[4] = {0.f, -2.f, -3.f, -1.f};
            p.piedDroit = droit[image];
            p.piedGauche = gauche[image];
            p.corps = corps[image];
            p.brasGauche = p.brasDroit = -3.f;
            p.ecartBras = 9.f;
            p.poussiere = image == 0 ? 0 : (image == 3 ? 1 : 2 + image);
            break;
        }
        case Geste::Chute: {
            static const float32 corps[4] = {2.f, 5.f, 6.f, 6.f};
            p.corps = corps[image];
            p.piedGauche = -4.f; p.piedDroit = -6.f;
            p.brasGauche = p.brasDroit = 4.f + image;
            p.ecartBras = 8.f + image;
            p.couche = image >= 2;
            p.poussiere = image >= 2 ? 3 : 0;
            break;
        }
    }
    return p;
}

// Dessine un footballeur vu de dessus dans la case (ox, oy) de 32 x 32 pixels.
void DessinerFootballeur(Toile &t, float32 ox, float32 oy, float32 fx, float32 fy, const Pose &p, const Tenue &tenue) {
    const float32 px = -fy, py = fx;                // la perpendiculaire (côté gauche du coureur)
    const float32 cx = ox + 16.f + fx * p.corps, cy = oy + 16.f + fy * p.corps;
    const Couleur ombre = Rgb(0, 0, 0, .28f);
    const Couleur poussiere = Rgb(196, 170, 120, .55f);

    for (int32 i = 0; i < p.poussiere; ++i) {
        const float32 d = 6.f + i * 3.5f;
        t.Disque(cx - fx * d + px * ((i % 2) ? 2.5f : -2.5f), cy - fy * d + py * ((i % 2) ? 2.5f : -2.5f),
                 2.2f + i * .4f, poussiere);
    }

    if (p.couche) {
        // Au sol : le corps s'allonge dans la direction de la chute, la tête devant.
        t.Ellipse(cx + 1.5f, cy + 2.f, fx, fy, 10.f, 5.f, ombre);
        t.Capsule(cx - fx * 4 + px * 2, cy - fy * 4 + py * 2, cx - fx * 11 + px * 3, cy - fy * 11 + py * 3, 1.9f, tenue.chaussettes);
        t.Capsule(cx - fx * 4 - px * 2, cy - fy * 4 - py * 2, cx - fx * 10 - px * 4, cy - fy * 10 - py * 4, 1.9f, tenue.chaussettes);
        t.Disque(cx - fx * 11 + px * 3, cy - fy * 11 + py * 3, 1.8f, tenue.chaussures);
        t.Disque(cx - fx * 10 - px * 4, cy - fy * 10 - py * 4, 1.8f, tenue.chaussures);
        t.Ellipse(cx - fx * 3, cy - fy * 3, fx, fy, 3.f, 4.2f, tenue.culotte);
        t.Ellipse(cx + fx * 1.5f, cy + fy * 1.5f, fx, fy, 5.5f, 5.f, tenue.maillot);
        t.Capsule(cx + px * 4, cy + py * 4, cx + fx * 3 + px * p.ecartBras, cy + fy * 3 + py * p.ecartBras, 1.6f, tenue.peau);
        t.Capsule(cx - px * 4, cy - py * 4, cx + fx * 3 - px * p.ecartBras, cy + fy * 3 - py * p.ecartBras, 1.6f, tenue.peau);
        t.Disque(cx + fx * 8.f, cy + fy * 8.f, 4.f, tenue.cheveux);
        return;
    }

    // L'ombre, décalée vers le bas à droite : la lumière vient d'en haut à gauche.
    t.Ellipse(cx + 1.5f, cy + 2.5f, 1.f, 0.f, 8.f, 6.5f, ombre);

    // Les jambes partent des hanches et vont jusqu'aux pieds.
    const float32 hgx = cx + px * 3.f, hgy = cy + py * 3.f, hdx = cx - px * 3.f, hdy = cy - py * 3.f;
    const float32 pgx = hgx + fx * p.piedGauche, pgy = hgy + fy * p.piedGauche;
    const float32 pdx = hdx + fx * p.piedDroit, pdy = hdy + fy * p.piedDroit;
    t.Capsule(hgx, hgy, pgx, pgy, 2.f, tenue.chaussettes);
    t.Capsule(hdx, hdy, pdx, pdy, 2.f, tenue.chaussettes);
    t.Disque(pgx + fx * 1.2f, pgy + fy * 1.2f, 2.f, tenue.chaussures);
    t.Disque(pdx + fx * 1.2f, pdy + fy * 1.2f, 2.f, tenue.chaussures);
    t.Ellipse(cx, cy, fx, fy, 3.2f, 5.2f, tenue.culotte);

    // Le maillot : large aux épaules, avec une bande plus sombre au dos.
    t.Ellipse(cx, cy, fx, fy, 4.6f, 7.4f, tenue.maillot);
    t.Ellipse(cx - fx * 1.8f, cy - fy * 1.8f, fx, fy, 1.6f, 6.f, tenue.maillotSombre);

    // Les bras, de l'épaule à la main.
    const float32 egx = cx + px * 6.f, egy = cy + py * 6.f, edx = cx - px * 6.f, edy = cy - py * 6.f;
    t.Capsule(egx, egy, cx + px * p.ecartBras + fx * p.brasGauche, cy + py * p.ecartBras + fy * p.brasGauche, 1.6f, tenue.peau);
    t.Capsule(edx, edy, cx - px * p.ecartBras + fx * p.brasDroit, cy - py * p.ecartBras + fy * p.brasDroit, 1.6f, tenue.peau);
    t.Disque(egx, egy, 2.2f, tenue.maillot);
    t.Disque(edx, edy, 2.2f, tenue.maillot);

    // La tête : les cheveux, et le visage tourné vers où il court.
    t.Disque(cx + fx * .5f, cy + fy * .5f, 4.2f, tenue.cheveux);
    t.Ellipse(cx + fx * 2.2f, cy + fy * 2.2f, fx, fy, 2.f, 3.2f, tenue.peau);
}

bool FabriquerPlanche(const char *chemin, const Tenue &tenue) {
    using namespace ecran;
    Toile t(IMAGES_PAR_ACTION * TAILLE_IMAGE, LIGNES_PLANCHE * TAILLE_IMAGE);
    static const float32 sens[DIRECTIONS_DESSINEES][2] = {{1.f, 0.f}, {0.f, 1.f}, {0.f, -1.f}};   // droite, bas, haut
    for (int32 geste = 0; geste < 4; ++geste)
        for (int32 s = 0; s < DIRECTIONS_DESSINEES; ++s)
            for (int32 image = 0; image < IMAGES_PAR_ACTION; ++image) {
                const int32 ligne = geste * DIRECTIONS_DESSINEES + s;
                DessinerFootballeur(t, (float32)(image * TAILLE_IMAGE), (float32)(ligne * TAILLE_IMAGE),
                                    sens[s][0], sens[s][1], PoseDe((Geste)geste, image), tenue);
            }
    const NkImage image = t.EnImage();
    if (!image.SavePNG(chemin)) {
        logger.Error("Impossible d'ecrire {0}", chemin);
        return false;
    }
    logger.Info("Planche ecrite : {0}", chemin);
    return true;
}

// Le ballon : blanc, avec des taches sombres qui tournent pour qu'on le voie rouler.
bool FabriquerBallon(const char *chemin) {
    constexpr int32 T = 16;
    Toile t(4 * T, T);
    for (int32 image = 0; image < 4; ++image) {
        const float32 cx = image * T + 8.f, cy = 8.f;
        t.Disque(cx, cy, 6.f, Rgb(40, 40, 40));
        t.Disque(cx, cy, 5.3f, Rgb(250, 250, 245));
        const float32 angle = image * (math::constants::kPiF / 2.f) / 2.f;   // un huitième de tour par image
        for (int32 k = 0; k < 5; ++k) {
            const float32 a = angle + k * 2.f * math::constants::kPiF / 5.f;
            t.Disque(cx + math::NkCos(a) * 3.2f, cy + math::NkSin(a) * 3.2f, 1.3f, Rgb(45, 45, 50));
        }
        t.Disque(cx, cy, 1.5f, Rgb(45, 45, 50));
        t.Disque(cx - 2.f, cy - 2.f, 1.4f, Rgb(255, 255, 255, .8f));   // le reflet
    }
    const NkImage image = t.EnImage();
    if (!image.SavePNG(chemin)) { logger.Error("Impossible d'ecrire {0}", chemin); return false; }
    logger.Info("Planche ecrite : {0}", chemin);
    return true;
}

} // namespace

int nkmain(const NkEntryState &state) {
    NkString dossier = "ressources/planches";
    if (state.args.Size() >= 2) dossier = state.args[1];
    NkDirectory::CreateRecursive(dossier.CStr());

    // Les deux équipes du quartier : les Rouges et les Bleus. Les gardiens se distinguent par
    // un maillot jaune (Rouges) ou vert (Bleus), l'arbitre est en noir.
    const Couleur peau = Rgb(141, 85, 54), peauClaire = Rgb(198, 134, 92), cheveux = Rgb(28, 22, 20);
    const Tenue rouge  {Rgb(204, 52, 45), Rgb(150, 30, 28), Rgb(245, 245, 240), Rgb(204, 52, 45), peau, cheveux, Rgb(25, 25, 25)};
    const Tenue bleu   {Rgb(40, 96, 210), Rgb(24, 60, 150), Rgb(25, 35, 70), Rgb(245, 245, 240), peauClaire, cheveux, Rgb(25, 25, 25)};
    const Tenue jaune  {Rgb(240, 200, 40), Rgb(190, 150, 20), Rgb(40, 40, 40), Rgb(240, 200, 40), peau, cheveux, Rgb(25, 25, 25)};
    const Tenue vert   {Rgb(60, 180, 90), Rgb(35, 125, 60), Rgb(40, 40, 40), Rgb(60, 180, 90), peauClaire, cheveux, Rgb(25, 25, 25)};
    const Tenue arbitre{Rgb(30, 30, 34), Rgb(10, 10, 12), Rgb(30, 30, 34), Rgb(30, 30, 34), peau, cheveux, Rgb(10, 10, 10)};

    bool ok = true;
    ok &= FabriquerPlanche((dossier + "/footballeur_rouge.png").CStr(), rouge);
    ok &= FabriquerPlanche((dossier + "/footballeur_bleu.png").CStr(), bleu);
    ok &= FabriquerPlanche((dossier + "/gardien_rouge.png").CStr(), jaune);
    ok &= FabriquerPlanche((dossier + "/gardien_bleu.png").CStr(), vert);
    ok &= FabriquerPlanche((dossier + "/arbitre.png").CStr(), arbitre);
    ok &= FabriquerBallon((dossier + "/ballon.png").CStr());
    return ok ? 0 : 1;
}
