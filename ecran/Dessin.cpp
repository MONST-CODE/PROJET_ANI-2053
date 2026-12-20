// ecran/Dessin.cpp : voir Dessin.h (membre B, S2-S3).
#include "Dessin.h"

#include "NKFont/Embedded/NkFontEmbedded.h"
#include "NKLogger/NkLog.h"

namespace ecran {

const char *FichierPlanche(Planche p) {
    static const char *const noms[(i32)Planche::Nombre] = {
        "footballeur_rouge.png", "footballeur_bleu.png", "gardien_rouge.png",
        "gardien_bleu.png", "arbitre.png", "ballon.png",
    };
    return ((i32)p >= 0 && p < Planche::Nombre) ? noms[(i32)p] : "";
}

NkColor2D CouleurEquipe(i32 equipe) {
    return equipe == 0 ? NkColor2D(214, 64, 52, 255) : NkColor2D(58, 118, 230, 255);
}

const char *NomEquipe(i32 equipe) { return equipe == 0 ? "Équipe Rouge" : "Équipe Bleue"; }

bool Dessin::Initialiser(NkIRenderer2D &moteur, const NkImage images[(i32)Planche::Nombre]) {
    bool ok = true;
    for (i32 i = 0; i < (i32)Planche::Nombre; ++i) {
        if (!images[i].IsValid() || !mPlanches[i].LoadFromImage(moteur, images[i])) {
            logger.Error("[Ecran] Planche manquante : {0}", FichierPlanche((Planche)i));
            ok = false;
            continue;
        }
        // Des images de 32 pixels agrandies : le filtre lisse garde les bords propres.
        mPlanches[i].SetFilter(NkTextureFilter::NK_LINEAR);
    }
    if (!mPolice.IsValid()) ok = ChargerPolice(moteur) && ok;
    return ok;
}

bool Dessin::ChargerPolice(NkIRenderer2D &moteur) {
    // Inter (licence OFL), embarquée dans NKFont : accents et tirets compris.
    if (!mPolice.LoadEmbedded(moteur, NkEmbeddedFontId::Inter)) {
        logger.Error("[Ecran] La police Inter ne se charge pas.");
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Le terrain du quartier : herbe tondue en bandes, terre usée devant les buts et au centre,
// lignes blanches, buts avec leurs filets, grillage, trottoir et quelques spectateurs.
// ---------------------------------------------------------------------------------------------
void Dessin::Terrain(NkRenderer2D &r, const Vue &v) const {
    const float32 L = (float32)match::DEMI_LONGUEUR, l = (float32)match::DEMI_LARGEUR;
    auto rect = [&](float32 x0, float32 y0, float32 x1, float32 y1, const NkColor2D &c) {
        const NkVec2f a = v.Ecran(x0, y0), b = v.Ecran(x1, y1);
        r.DrawFilledRect(NkRect2f(a.x, a.y, b.x - a.x, b.y - a.y), c);
    };
    auto ligne = [&](float32 x0, float32 y0, float32 x1, float32 y1, const NkColor2D &c, float32 ep) {
        r.DrawLine(v.Ecran(x0, y0), v.Ecran(x1, y1), c, ep);
    };

    // Le trottoir, puis la bande de terre battue autour de la pelouse.
    rect(-L - 2600.f, -l - 2600.f, L + 2600.f, l + 2600.f, NkColor2D(150, 142, 126, 255));
    rect(-L - 1500.f, -l - 1500.f, L + 1500.f, l + 1500.f, NkColor2D(124, 104, 76, 255));

    // La pelouse : dix bandes de 4 m, deux verts.
    for (i32 b = 0; b < 10; ++b) {
        const float32 x0 = -L - 1000.f + b * 4200.f;
        const float32 x1 = b == 9 ? L + 1000.f : x0 + 4200.f;
        rect(x0, -l - 1000.f, x1, l + 1000.f, (b % 2) ? NkColor2D(70, 146, 62, 255) : NkColor2D(78, 158, 68, 255));
    }

    // La terre usée : là où l'on joue le plus, devant les buts et au rond central.
    const NkColor2D usure(150, 128, 88, 110);
    r.DrawFilledCircle(v.Ecran(-L + 1800.f, 0.f), v.Pixels(2600.f), usure);
    r.DrawFilledCircle(v.Ecran(L - 1800.f, 0.f), v.Pixels(2600.f), usure);
    r.DrawFilledCircle(v.Ecran(0.f, 0.f), v.Pixels(1500.f), usure);
    r.DrawFilledCircle(v.Ecran(-L + 900.f, 1200.f), v.Pixels(1300.f), usure);
    r.DrawFilledCircle(v.Ecran(L - 900.f, -1100.f), v.Pixels(1300.f), usure);

    // Les lignes.
    const NkColor2D blanc(240, 240, 232, 230);
    const float32 ep = 2.f;
    ligne(-L, -l, L, -l, blanc, ep); ligne(-L, l, L, l, blanc, ep);
    ligne(-L, -l, -L, l, blanc, ep); ligne(L, -l, L, l, blanc, ep);
    ligne(0.f, -l, 0.f, l, blanc, ep);
    r.DrawCircleOutline(v.Ecran(0.f, 0.f), v.Pixels(3000.f), blanc, ep, 48);
    r.DrawFilledCircle(v.Ecran(0.f, 0.f), 3.f, blanc);
    for (i32 cote = -1; cote <= 1; cote += 2) {
        const float32 s = (float32)cote;
        // Surface de réparation (5 m x 12 m) et petite surface (2 m x 7 m).
        ligne(s * L, -6000.f, s * (L - 5000.f), -6000.f, blanc, ep);
        ligne(s * L, 6000.f, s * (L - 5000.f), 6000.f, blanc, ep);
        ligne(s * (L - 5000.f), -6000.f, s * (L - 5000.f), 6000.f, blanc, ep);
        ligne(s * L, -3500.f, s * (L - 2000.f), -3500.f, blanc, ep);
        ligne(s * L, 3500.f, s * (L - 2000.f), 3500.f, blanc, ep);
        ligne(s * (L - 2000.f), -3500.f, s * (L - 2000.f), 3500.f, blanc, ep);
        r.DrawFilledCircle(v.Ecran(s * (L - 4000.f), 0.f), 2.5f, blanc);

        // Le but : 5 m de large, 1,2 m de profondeur, derrière la ligne. Le filet en grille.
        const float32 B = (float32)match::DEMI_BUT, fond = s * (L + 1200.f);
        rect(s > 0 ? L : -L - 1200.f, -B, s > 0 ? L + 1200.f : -L, B, NkColor2D(230, 230, 230, 60));
        for (float32 y = -B; y <= B; y += 500.f) ligne(s * L, y, fond, y, NkColor2D(235, 235, 235, 110), 1.f);
        for (float32 x = 0.f; x <= 1200.f; x += 400.f) ligne(s * (L + x), -B, s * (L + x), B, NkColor2D(235, 235, 235, 110), 1.f);
        ligne(s * L, -B, fond, -B, NkColor2D(250, 250, 250, 255), 3.f);
        ligne(s * L, B, fond, B, NkColor2D(250, 250, 250, 255), 3.f);
        ligne(fond, -B, fond, B, NkColor2D(250, 250, 250, 255), 3.f);
        r.DrawFilledCircle(v.Ecran(s * L, -B), 3.5f, NkColor2D(255, 255, 255, 255));   // les poteaux
        r.DrawFilledCircle(v.Ecran(s * L, B), 3.5f, NkColor2D(255, 255, 255, 255));
    }

    // Le grillage du quartier, avec ses poteaux tous les 2,5 m.
    const NkColor2D grillage(46, 62, 54, 255);
    const float32 gx = L + 1500.f, gy = l + 1500.f;
    ligne(-gx, -gy, gx, -gy, grillage, 3.f); ligne(-gx, gy, gx, gy, grillage, 3.f);
    ligne(-gx, -gy, -gx, gy, grillage, 3.f); ligne(gx, -gy, gx, gy, grillage, 3.f);
    for (float32 x = -gx; x <= gx + 1.f; x += 2500.f) {
        r.DrawFilledCircle(v.Ecran(x, -gy), 2.5f, grillage);
        r.DrawFilledCircle(v.Ecran(x, gy), 2.5f, grillage);
    }

    // Les spectateurs sur le trottoir, à gauche et à droite : des têtes et des épaules colorées.
    // Placés par le hasard maison avec une graine fixe : la foule est la même à chaque image.
    match::Hasard h; h.Graine(2053u);
    static const NkColor2D habits[6] = {NkColor2D(214, 64, 52, 255), NkColor2D(58, 118, 230, 255), NkColor2D(240, 200, 60, 255),
                                        NkColor2D(235, 235, 235, 255), NkColor2D(60, 160, 90, 255), NkColor2D(120, 70, 160, 255)};
    for (i32 i = 0; i < 70; ++i) {
        const i32 cote = (i % 2) ? 1 : -1;
        const float32 x = cote * (gx + 350.f + (float32)(h.Suivant() >> 16) / 65536.f * 650.f);
        const float32 y = -gy + (float32)(h.Suivant() >> 16) / 65536.f * 2.f * gy;
        const NkVec2f p = v.Ecran(x, y);
        r.DrawFilledCircle(NkVec2f{p.x + 1.f, p.y + 2.f}, 6.5f, NkColor2D(0, 0, 0, 60));
        r.DrawFilledCircle(p, 6.f, habits[(h.Suivant() >> 16) % 6]);
        // La tête, vue d'en haut : cheveux foncés ou clairs.
        r.DrawFilledCircle(p, 3.4f, (i % 3) ? NkColor2D(52, 36, 28, 255) : NkColor2D(120, 84, 52, 255));
    }
}

void Dessin::UnCorps(NkRenderer2D &r, const Vue &v, const CorpsAffiche &c) const {
    const NkTexture &t = mPlanches[(i32)c.planche];
    const NkVec2f p = v.Ecran(c.x, c.y);
    constexpr float32 AGRANDI = 1.6f;   // une image de 32 px devient 51 px : lisible de loin

    if (c.marque >= 0) {
        // Le footballeur commandé : un anneau à ses pieds et une flèche au-dessus de sa tête.
        const NkColor2D coul = CouleurEquipe(c.marque);
        r.DrawCircleOutline(p, 23.f, NkColor2D(255, 255, 255, 200), 3.f, 32);
        r.DrawCircleOutline(p, 23.f, coul, 1.5f, 32);
        r.DrawFilledTriangle(NkVec2f{p.x - 7.f, p.y - 40.f}, NkVec2f{p.x + 7.f, p.y - 40.f}, NkVec2f{p.x, p.y - 31.f}, coul);
    }
    NkSprite s(t, NkRect2i(c.image.colonne * TAILLE_IMAGE, c.image.ligne * TAILLE_IMAGE, TAILLE_IMAGE, TAILLE_IMAGE));
    s.SetOrigin(TAILLE_IMAGE * .5f, TAILLE_IMAGE * .5f);
    s.SetPosition(p.x, p.y);
    s.SetScale(AGRANDI, AGRANDI);
    s.SetFlipX(c.image.miroir);   // la gauche est la droite retournée
    r.Draw(s);
}

void Dessin::LeBallon(NkRenderer2D &r, const Vue &v, const BallonAffiche &b) const {
    const NkVec2f sol = v.Ecran(b.x, b.y);
    // La hauteur est exagérée 4 fois à l'écran : un tir levé se voit, l'ombre reste au sol.
    const float32 leve = v.Pixels(b.z) * 4.f;
    r.DrawFilledCircle(NkVec2f{sol.x + 1.5f, sol.y + 2.f}, 5.f - (leve > 12.f ? 1.5f : 0.f), NkColor2D(0, 0, 0, 90));
    // L'image du ballon tourne avec la distance parcourue : il roule.
    const i32 image = (i32)((b.x < 0 ? -b.x : b.x) + (b.y < 0 ? -b.y : b.y)) / 220 % 4;
    NkSprite s(mPlanches[(i32)Planche::Ballon], NkRect2i(image * 16, 0, 16, 16));
    s.SetOrigin(8.f, 8.f);
    s.SetPosition(sol.x, sol.y - leve);
    const float32 taille = .85f + (leve > 0.f ? leve / 80.f : 0.f);   // plus haut, plus gros
    s.SetScale(taille, taille);
    r.Draw(s);
}

void Dessin::Corps(NkRenderer2D &r, const Vue &v, CorpsAffiche *corps, i32 nombre, const BallonAffiche &ballon) const {
    // Tri par insertion sur y : onze corps, c'est le plus simple et le plus rapide.
    for (i32 i = 1; i < nombre; ++i) {
        const CorpsAffiche c = corps[i];
        i32 j = i - 1;
        while (j >= 0 && corps[j].y > c.y) { corps[j + 1] = corps[j]; --j; }
        corps[j + 1] = c;
    }
    bool ballonDessine = false;
    for (i32 i = 0; i < nombre; ++i) {
        if (!ballonDessine && ballon.y < corps[i].y) { LeBallon(r, v, ballon); ballonDessine = true; }
        UnCorps(r, v, corps[i]);
    }
    if (!ballonDessine) LeBallon(r, v, ballon);
}

// ---------------------------------------------------------------------------------------------
// Le texte, par la police Inter et NkText.
// ---------------------------------------------------------------------------------------------
float32 Dessin::Largeur(const char *texte, uint32 taille) const {
    if (!mPolice.IsValid() || !texte) return 0.f;
    NkText t(mPolice, texte, taille);
    return t.GetLocalBounds().width;
}

float32 Dessin::Texte(NkRenderer2D &r, const char *texte, float32 x, float32 y, uint32 taille,
                      const NkColor2D &couleur, bool contour) const {
    if (!mPolice.IsValid() || !texte) return 0.f;
    NkText t(mPolice, texte, taille);
    t.SetFillColor(couleur);
    if (contour) {
        t.SetOutlineColor(NkColor2D(0, 0, 0, 200));
        t.SetOutlineThickness(2.f);
    }
    // NkText place sa ligne de base en (x, y). On veut `y` en haut du texte : on descend d'un
    // em, ce qui laisse la place aux accents des majuscules (« É »).
    t.SetPosition(x, y + (float32)taille);
    r.Draw(t);
    return t.GetLocalBounds().width;
}

void Dessin::TexteCentre(NkRenderer2D &r, const char *texte, float32 cx, float32 y, uint32 taille,
                         const NkColor2D &couleur, bool contour) const {
    Texte(r, texte, cx - Largeur(texte, taille) * .5f, y, taille, couleur, contour);
}

void Dessin::TexteADroite(NkRenderer2D &r, const char *texte, float32 droite, float32 y, uint32 taille,
                          const NkColor2D &couleur) const {
    Texte(r, texte, droite - Largeur(texte, taille), y, taille, couleur);
}

} // namespace ecran
