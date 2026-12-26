// effet/Affichage.cpp : la jauge, les noms et le plan de jeu (membre B).
#include "Affichage.h"

namespace effet {

namespace {

const NkColor2D BLANC(255, 255, 255, 255), GRIS(190, 196, 200, 255), JAUNE(240, 200, 60, 255), FOND(12, 18, 22, 205);

// Vert, puis jaune, puis rouge quand la frappe va s'envoler.
NkColor2D CouleurJauge(float t) {
    if (t > ZONE_ROUGE) return NkColor2D(226, 60, 50, 255);
    if (t > .6f) return NkColor2D(240, 200, 60, 255);
    return NkColor2D(90, 200, 110, 255);
}

} // namespace

void DessinerCarte(NkRenderer2D &r, const ecran::Dessin &d, i32 joueur, float endurance, const Jauge *jauge) {
    const i32 equipe = joueur / match::JOUEURS_PAR_EQUIPE;
    const Fiche &f = LaFiche(joueur);
    constexpr float L = 268.f, H = 78.f;
    const float x = equipe == 0 ? 20.f : ecran::LARGEUR_ECRAN - 20.f - L, y = ecran::HAUTEUR_ECRAN - 24.f - 12.f - H;
    r.DrawFilledRect(NkRect2f(x, y, L, H), FOND);
    r.DrawFilledRect(NkRect2f(equipe == 0 ? x : x + L - 5.f, y, 5.f, H), ecran::CouleurEquipe(equipe));

    // La jauge : vingt segments, la zone rouge marquée d'avance.
    const float jx = x + 16.f, jl = L - 32.f, pas = jl / 20.f;
    if (jauge) {
        for (i32 i = 0; i < 20; ++i) {
            const float t = ((float)i + .5f) / 20.f;
            NkColor2D c = CouleurJauge(t);
            if (t > jauge->force || jauge->frappe == Frappe::Aucune) c.a = 45;
            r.DrawFilledRect(NkRect2f(jx + (float)i * pas, y + 9.f, pas - 2.f, 13.f), c);
        }
        if (jauge->frappe != Frappe::Aucune) {
            const char *nom = jauge->frappe == Frappe::Tir ? "TIR" : jauge->frappe == Frappe::Passe ? "PASSE" : "EN L'AIR";
            d.TexteADroite(r, nom, x + L - 14.f, y + 31.f, 16, jauge->arme ? JAUNE : BLANC);
        }
    }
    // Dessous : le numéro et le nom.
    const NkString numero = NkString::Format("%d", f.numero);
    r.DrawFilledRect(NkRect2f(jx, y + 29.f, 34.f, 27.f), ecran::CouleurEquipe(equipe));
    d.TexteCentre(r, numero.CStr(), jx + 17.f, y + 30.f, 20, BLANC);
    d.Texte(r, f.nom, jx + 44.f, y + 29.f, 22, BLANC);
    // L'endurance.
    r.DrawFilledRect(NkRect2f(jx, y + H - 13.f, jl, 5.f), NkColor2D(255, 255, 255, 45));
    r.DrawFilledRect(NkRect2f(jx, y + H - 13.f, jl * Borne(endurance, 0.f, 1.f), 5.f),
                     endurance > .3f ? NkColor2D(120, 200, 240, 255) : NkColor2D(226, 130, 50, 255));
}

void DessinerNom(NkRenderer2D &r, const ecran::Dessin &d, const ecran::Vue &v, float x, float y, i32 joueur, bool grand) {
    const NkVec2f p = v.Ecran(x, y);
    const Fiche &f = LaFiche(joueur);
    const uint32 taille = grand ? 18 : 15;
    const NkString texte = NkString::Format("%d  %s", f.numero, f.nom);
    const float l = d.Largeur(texte.CStr(), taille) + 12.f, h = grand ? 23.f : 19.f;
    const float haut = p.y - 46.f * v.Zoom() - h - 2.f;
    NkColor2D fond = ecran::CouleurEquipe(joueur / match::JOUEURS_PAR_EQUIPE);
    fond.a = grand ? 215 : 150;
    r.DrawFilledRect(NkRect2f(p.x - l * .5f, haut, l, h), fond);
    d.TexteCentre(r, texte.CStr(), p.x, haut + 1.f, taille, BLANC);
}

void DessinerJaugeAuxPieds(NkRenderer2D &r, const ecran::Vue &v, float x, float y, const Jauge &jauge) {
    if (jauge.frappe == Frappe::Aucune) return;
    const NkVec2f p = v.Ecran(x, y);
    const float l = 64.f, haut = p.y + 30.f * v.Zoom();
    r.DrawFilledRect(NkRect2f(p.x - l * .5f - 2.f, haut - 2.f, l + 4.f, 11.f), NkColor2D(10, 14, 18, 210));
    r.DrawFilledRect(NkRect2f(p.x - l * .5f, haut, l * jauge.force, 7.f), CouleurJauge(jauge.force));
    r.DrawFilledRect(NkRect2f(p.x - l * .5f + l * ZONE_ROUGE, haut - 2.f, 2.f, 11.f), BLANC);
}

void DessinerPlan(NkRenderer2D &r, const ecran::Dessin &d, const Plan &plan, i32 ligne, i32 equipe, const char *bas, const char *valider) {
    const float cx = ecran::LARGEUR_ECRAN * .5f;
    r.DrawFilledRect(NkRect2f(0.f, 0.f, ecran::LARGEUR_ECRAN, ecran::HAUTEUR_ECRAN), NkColor2D(10, 14, 18, 215));
    d.TexteCentre(r, "Plan de jeu", cx, 60.f, 48, BLANC);

    const char *const titres[3] = {"Dispositif", "En attaque", "En défense"};
    const char *const valeurs[3] = {Nom(plan.dispositif), Nom(plan.attaque), Nom(plan.defense)};
    const char *const effets[3] = {"la place de chacun, dessinée à droite", Effet(plan.attaque), Effet(plan.defense)};
    for (i32 i = 0; i < 3; ++i) {
        const float y = 165.f + (float)i * 125.f;
        if (i == ligne) {
            r.DrawFilledRect(NkRect2f(90.f, y - 12.f, 560.f, 108.f), NkColor2D(255, 255, 255, 22));
            r.DrawFilledRect(NkRect2f(90.f, y - 12.f, 5.f, 108.f), JAUNE);
        }
        d.Texte(r, titres[i], 115.f, y - 4.f, 20, i == ligne ? JAUNE : GRIS);
        const NkString valeur = i == ligne ? NkString("<  ") + valeurs[i] + "  >" : NkString(valeurs[i]);
        d.Texte(r, valeur.CStr(), 115.f, y + 20.f, 34, BLANC);
        d.Texte(r, effets[i], 115.f, y + 64.f, 18, GRIS);
    }

    // Le terrain : les mêmes places que celles où courent les footballeurs (Placement), ballon au centre.
    const float tx = 700.f, ty = 165.f, tl = 500.f, th = 250.f, e = tl / (2.f * (float)match::DEMI_LONGUEUR);
    auto dessiner = [&](float haut, bool nousAvons, const char *titre) {
        r.DrawFilledRect(NkRect2f(tx, haut, tl, th * .7f), NkColor2D(60, 130, 58, 255));
        r.DrawRectOutline(NkRect2f(tx, haut, tl, th * .7f), NkColor2D(255, 255, 255, 200), 2.f);
        r.DrawLine(NkVec2f{tx + tl * .5f, haut}, NkVec2f{tx + tl * .5f, haut + th * .7f}, NkColor2D(255, 255, 255, 160), 1.5f);
        d.Texte(r, titre, tx + 8.f, haut - 26.f, 18, GRIS);
        for (i32 k = 0; k < match::JOUEURS_PAR_EQUIPE; ++k) {
            const Vec p = k == RANG_DU_GARDIEN ? Vec{-18900.f, 0.f} : Placement(plan, k, 1, {0.f, 0.f}, nousAvons);
            const NkVec2f s{tx + tl * .5f + p.x * e, haut + th * .35f + p.y * e * .7f};
            r.DrawFilledCircle(s, 13.f, BLANC);
            r.DrawFilledCircle(s, 11.5f, ecran::CouleurEquipe(equipe));
            d.TexteCentre(r, NkString::Format("%d", LaFiche(equipe * 5 + k).numero).CStr(), s.x, s.y - 10.f, 16, BLANC);
        }
        r.DrawFilledCircle(NkVec2f{tx + tl * .5f, haut + th * .35f}, 4.f, NkColor2D(255, 240, 120, 255));
    };
    dessiner(ty + 10.f, true, "Quand on a le ballon  (on attaque vers la droite)");
    dessiner(ty + 235.f, false, "Quand on ne l'a pas");

    d.TexteCentre(r, (NkString("Haut et bas : choisir la ligne     Gauche et droite : changer     ") + valider + " : valider").CStr(), cx, 625.f, 20, JAUNE);
    if (bas) d.TexteCentre(r, bas, cx, 662.f, 18, GRIS);
}

} // namespace effet
