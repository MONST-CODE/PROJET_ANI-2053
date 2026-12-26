// manettes/EcranManettes.cpp : voir EcranManettes.h.
#include "EcranManettes.h"

namespace manettes {

using namespace nkentseu;
using namespace nkentseu::renderer;

namespace {
const NkColor2D BLANC(255, 255, 255, 255), GRIS(190, 196, 200, 255), JAUNE(240, 200, 60, 255), NOIR(18, 22, 26, 255);
enum Ligne : i32 { VIBRATION = NB_ACTIONS, SYMBOLES, ORIGINE, MONTRER, CHERCHER, NB_LIGNES };
constexpr float DUREE_ATTENTE = 6.f;
}

float DessinerBouton(NkRenderer2D &r, const ecran::Dessin &d, Manettes &m, Bouton b, float x, float cy, bool allume) {
    const i32 i = m.Active();
    if (i < 0) return 0.f;
    const Famille f = m.LesSymboles(i);
    if (b > Bouton::Haut) {                                   // une étiquette
        const NkString nom = m.NomDe(b);
        const float l = d.Largeur(nom.CStr(), 15) + 14.f;
        r.DrawFilledRect(NkRect2f(x, cy - 10.f, l, 20.f), allume ? JAUNE : NkColor2D(225, 228, 232, 255));
        d.TexteCentre(r, nom.CStr(), x + l * .5f, cy - 10.f, 15, NOIR);
        return l;
    }
    const NkVec2f c{x + 11.f, cy};
    r.DrawFilledCircle(c, 11.f, allume ? JAUNE : NOIR);
    r.DrawCircleOutline(c, 11.f, NkColor2D(255, 255, 255, 120), 1.f);
    if (f == Famille::PlayStation) {
        static const NkColor2D teintes[4] = {NkColor2D(120, 170, 240, 255), NkColor2D(240, 100, 100, 255), NkColor2D(230, 140, 200, 255), NkColor2D(90, 210, 170, 255)};
        const NkColor2D t = allume ? NOIR : teintes[(i32)b];
        if (b == Bouton::Bas) {
            r.DrawLine(NkVec2f{c.x - 5.f, cy - 5.f}, NkVec2f{c.x + 5.f, cy + 5.f}, t, 2.f);
            r.DrawLine(NkVec2f{c.x - 5.f, cy + 5.f}, NkVec2f{c.x + 5.f, cy - 5.f}, t, 2.f);
        } else if (b == Bouton::Droite) r.DrawCircleOutline(c, 6.f, t, 2.f);
        else if (b == Bouton::Gauche) r.DrawRectOutline(NkRect2f(c.x - 5.f, cy - 5.f, 10.f, 10.f), t, 2.f);
        else {
            const NkVec2f h{c.x, cy - 6.5f}, g{c.x - 6.f, cy + 4.f}, k{c.x + 6.f, cy + 4.f};
            r.DrawLine(h, g, t, 2.f); r.DrawLine(g, k, t, 2.f); r.DrawLine(k, h, t, 2.f);
        }
        return 22.f;
    }
    char nom[32];
    NomBouton(f, b, m.LaFiche(i), nom, 32);
    const char *court = nom;                                  // « Bouton 3 » : le numéro suffit dans le rond
    if (f == Famille::Generique) for (const char *s = nom; *s; ++s) if (*s == ' ') court = s + 1;
    d.TexteCentre(r, court, c.x, cy - 10.f, 15, allume ? NOIR : BLANC);
    return 22.f;
}

void EcranManettes::Clavier(Geste g, Manettes &m) {
    if (mEtape == Etape::Liste) { Faire(g, m); return; }
    if (g == Geste::Retour) { mMessage = "Rien n'a changé"; mReste = 3.f; mEtape = Etape::Liste; }
    else if (g == Geste::Valider && mEtape == Etape::Apprend) { mLecon.Passer(); if (mLecon.Fini()) Finir(m); }
}

void EcranManettes::Faire(Geste g, Manettes &m) {
    const i32 i = m.Active();
    if (g == Geste::Retour) { mOuvert = false; return; }
    if (g == Geste::Haut || g == Geste::Bas) { mLigne = (mLigne + (g == Geste::Bas ? 1 : NB_LIGNES - 1)) % NB_LIGNES; mMessage = nullptr; return; }
    if (mLigne == CHERCHER) {
        if (g != Geste::Valider) return;
        m.Chercher();
        mMessage = "Recherche faite"; mReste = 2.f;
        return;
    }
    if (i < 0) return;
    Reglage &r = m.LeReglage(i);
    if (mLigne == VIBRATION) { r.vibration = !r.vibration; m.Vibrer(.6f, .4f, .25f); m.Enregistrer(); }
    else if (mLigne == SYMBOLES) {
        const i32 n = (i32)Famille::Nombre;
        r.symboles = (Famille)(((i32)r.symboles + (g == Geste::Gauche ? n - 1 : 1)) % n);
        m.Enregistrer();
    }
    else if (g != Geste::Valider) return;
    else if (mLigne < NB_ACTIONS) { mEtape = Etape::Attend; mAttente = DUREE_ATTENTE; mPlace = i; }
    else if (mLigne == ORIGINE) {
        r.Origine(); r.apprise = false; r.symboles = Famille::Auto; r.vibration = true;
        m.RelireFiche(i); m.Enregistrer();
        mMessage = "Boutons d'origine remis"; mReste = 3.f;
    }
    else if (mLigne == MONTRER) { mEtape = Etape::Repos; mAttente = 0.f; mPlace = i; }
}

void EcranManettes::Finir(Manettes &m) {
    mEtape = Etape::Liste;
    mRepetition = .4f;                    // la dernière direction montrée est encore tenue : elle ne déplace pas la ligne
    mReste = 4.f;
    if (!mLecon.Utilisable()) { mMessage = "Il manque des boutons : rien n'a changé"; return; }
    Reglage &r = m.LeReglage(mPlace);
    r.fiche = mLecon.fiche;
    r.fiche.connue = true;
    texte::Sortie(r.fiche.nom, (i32)sizeof(r.fiche.nom)).T(m.LeBrut(mPlace).nom);
    r.apprise = true;
    m.RelireFiche(mPlace);
    m.Enregistrer();
    mMessage = "Manette apprise et enregistrée";
}

void EcranManettes::Avancer(float dt, Manettes &m) {
    if (mReste > 0.f && (mReste -= dt) <= 0.f) mMessage = nullptr;
    if (mEtape != Etape::Liste && !m.LeBrut(mPlace).branchee) { mEtape = Etape::Liste; mMessage = "Manette débranchée"; mReste = 3.f; return; }

    if (mEtape == Etape::Attend) {
        const Bouton b = m.PremierAppui();
        if (b != Bouton::Aucun && m.Active() == mPlace) {
            m.LeReglage(mPlace).Attribuer((Action)mLigne, b);
            m.Enregistrer();
            mEtape = Etape::Liste;
        } else if ((mAttente -= dt) <= 0.f) mEtape = Etape::Liste;
        return;
    }
    if (mEtape == Etape::Repos) {                             // attendre que tout soit lâché pour connaître le repos
        bool tenu = m.LeBrut(mPlace).chapeau != 0;
        for (bool b : m.LeBrut(mPlace).b) tenu = tenu || b;
        mAttente = tenu ? 0.f : mAttente + dt;
        if (mAttente > .4f) { mLecon.Commencer(m.LeBrut(mPlace)); mEtape = Etape::Apprend; }
        return;
    }
    if (mEtape == Etape::Apprend) { if (mLecon.Observer(m.LeBrut(mPlace)) && mLecon.Fini()) Finir(m); return; }

    // La manette dans la liste : une direction tenue se répète.
    const i32 y = m.Dy(), x = y ? 0 : m.Dx();
    if (!x && !y) mRepetition = 0.f;
    else if (mRepetition <= 0.f || (mRepetition -= dt) <= 0.f) {
        mRepetition = mRepetition == 0.f ? .4f : .13f;
        Faire(y < 0 ? Geste::Haut : y > 0 ? Geste::Bas : x < 0 ? Geste::Gauche : Geste::Droite, m);
    }
    if (m.Appuie(Bouton::Bas)) Faire(Geste::Valider, m);
    else if (m.Appuie(Bouton::Droite) || m.Appuie(Bouton::Start)) Faire(Geste::Retour, m);
}

void EcranManettes::Dessiner(NkRenderer2D &r, const ecran::Dessin &d, Manettes &m) const {
    const float L = ecran::LARGEUR_ECRAN, cx = L * .5f;
    r.DrawFilledRect(NkRect2f(0.f, 0.f, L, ecran::HAUTEUR_ECRAN), NkColor2D(10, 14, 18, 252));
    d.TexteCentre(r, "Manettes", cx, 26.f, 44, BLANC);
    const i32 i = m.Active();

    // À gauche : une ligne par action.
    static const char *const suite[NB_LIGNES - NB_ACTIONS] = {"Vibrations", "Dessin des boutons", "Remettre les boutons d'origine",
                                                               "Montrer mes boutons au jeu", "Chercher une manette"};
    static const char *const familles[(i32)Famille::Nombre] = {"automatique", "PlayStation", "Xbox", "Nintendo", "numéros"};
    for (i32 k = 0; k < NB_LIGNES; ++k) {
        const float y = 92.f + (float)k * 33.f + (k >= NB_ACTIONS ? 10.f : 0.f);
        const bool ici = k == mLigne;
        if (ici) {
            r.DrawFilledRect(NkRect2f(60.f, y - 3.f, 600.f, 31.f), NkColor2D(255, 255, 255, 26));
            r.DrawFilledRect(NkRect2f(60.f, y - 3.f, 5.f, 31.f), JAUNE);
        }
        const bool actif = i >= 0 || k == CHERCHER;
        d.Texte(r, k < NB_ACTIONS ? Nom((Action)k) : suite[k - NB_ACTIONS], 80.f, y, 20, !actif ? NkColor2D(110, 116, 120, 255) : ici ? JAUNE : BLANC);
        if (i < 0) continue;
        if (k < NB_ACTIONS) {
            if (ici && mEtape == Etape::Attend) d.Texte(r, "appuie sur un bouton...", 440.f, y, 20, JAUNE);
            else {
                const Bouton b = m.Le((Action)k);
                const float l = DessinerBouton(r, d, m, b, 440.f, y + 12.f, m.Tient(b));
                d.Texte(r, b <= Bouton::Haut ? m.NomDe(b).CStr() : "", 440.f + l + 10.f, y, 20, GRIS);
            }
        } else if (k == VIBRATION) d.Texte(r, i >= 4 ? "manettes Xbox seulement" : m.LeReglage(i).vibration ? "oui" : "non", 440.f, y, 20, GRIS);
        else if (k == SYMBOLES) d.Texte(r, (NkString("<  ") + familles[(i32)m.LeReglage(i).symboles] + "  >").CStr(), 440.f, y, 20, GRIS);
    }

    // À droite : la manette, qui s'allume quand on appuie.
    const float mx = 960.f, my = 330.f;
    if (i < 0) {
        d.TexteCentre(r, "Aucune manette", mx, 210.f, 34, BLANC);
        d.TexteCentre(r, "Branche-la (câble, adaptateur USB ou Bluetooth) :", mx, 270.f, 20, GRIS);
        d.TexteCentre(r, "le jeu la cherche tout seul.", mx, 298.f, 20, GRIS);
        d.TexteCentre(r, "De la PS1 à la PS5, Xbox, et manettes USB.", mx, 340.f, 20, GRIS);
    } else {
        d.TexteCentre(r, m.NomManette(i).CStr(), mx, 112.f, 30, BLANC);
        const bool connue = m.LaFiche(i).connue;
        d.TexteCentre(r, m.LeReglage(i).apprise ? "Tu lui as montré ses boutons" : connue ? "Reconnue, réglée toute seule" : "Modèle inconnu : essaie tes boutons.", mx, 154.f, 20, connue ? NkColor2D(110, 210, 120, 255) : JAUNE);
        if (!connue) d.TexteCentre(r, "S'ils sont faux : « Montrer mes boutons au jeu »", mx, 180.f, 18, JAUNE);
        const NkColor2D coque(70, 76, 84, 255);
        r.DrawFilledCircle(NkVec2f{mx - 120.f, my + 40.f}, 78.f, coque);
        r.DrawFilledCircle(NkVec2f{mx + 120.f, my + 40.f}, 78.f, coque);
        r.DrawFilledRect(NkRect2f(mx - 130.f, my - 50.f, 260.f, 115.f), coque);
        r.DrawFilledCircle(NkVec2f{mx - 130.f, my + 2.f}, 52.f, coque);
        r.DrawFilledCircle(NkVec2f{mx + 130.f, my + 2.f}, 52.f, coque);
        auto bouton = [&](Bouton b, float dx, float dy) { DessinerBouton(r, d, m, b, mx + dx, my + dy, m.Tient(b)); };
        bouton(Bouton::Haut, 119.f, -30.f); bouton(Bouton::Bas, 119.f, 34.f); bouton(Bouton::Gauche, 87.f, 2.f); bouton(Bouton::Droite, 151.f, 2.f);
        bouton(Bouton::L2, -165.f, -92.f); bouton(Bouton::L1, -165.f, -66.f);
        bouton(Bouton::R2, 125.f, -92.f);  bouton(Bouton::R1, 125.f, -66.f);
        bouton(Bouton::Select, -66.f, -26.f); bouton(Bouton::Start, 14.f, -26.f);
        for (i32 k = 0; k < 4; ++k) {                          // la croix
            static const float dx[4] = {0.f, 0.f, -20.f, 20.f}, dy[4] = {-20.f, 20.f, 0.f, 0.f};
            r.DrawFilledRect(NkRect2f(mx - 130.f + dx[k] - 10.f, my + 2.f + dy[k] - 10.f, 20.f, 20.f), Enfonce(m.LeBrut(i), m.LaFiche(i).croix[k]) ? JAUNE : NOIR);
        }
        const Etat e = Traduire(m.LeBrut(i), m.LaFiche(i));
        r.DrawFilledCircle(NkVec2f{mx - 60.f, my + 55.f}, 27.f, NOIR);
        r.DrawFilledCircle(NkVec2f{mx + 60.f, my + 55.f}, 27.f, NOIR);
        r.DrawFilledCircle(NkVec2f{mx - 60.f + e.x * 12.f, my + 55.f + e.y * 12.f}, 17.f, m.Tient(Bouton::L3) ? JAUNE : GRIS);
        r.DrawFilledCircle(NkVec2f{mx + 60.f, my + 55.f}, 17.f, m.Tient(Bouton::R3) ? JAUNE : GRIS);
        d.TexteCentre(r, "Le stick de gauche et la croix font courir.", mx, 478.f, 18, GRIS);
        if (i >= 4) {
            d.TexteCentre(r, "Pour courir en diagonale : le stick.", mx, 502.f, 18, GRIS);
            d.TexteCentre(r, "S'il ne répond pas : bouton ANALOG ou MODE de la manette.", mx, 526.f, 18, GRIS);
        }
    }

    if (mEtape == Etape::Repos || mEtape == Etape::Apprend) {
        r.DrawFilledRect(NkRect2f(cx - 400.f, 250.f, 800.f, 200.f), NkColor2D(16, 20, 24, 250));
        r.DrawFilledRect(NkRect2f(cx - 400.f, 250.f, 800.f, 4.f), JAUNE);
        if (mEtape == Etape::Repos) d.TexteCentre(r, "Lâche tous les boutons...", cx, 325.f, 30, BLANC);
        else {
            d.TexteCentre(r, NkString::Format("Appuie sur : %d / %d", mLecon.etape + 1, Apprentissage::ETAPES).CStr(), cx, 275.f, 20, GRIS);
            d.TexteCentre(r, mLecon.Demande(), cx, 312.f, 30, BLANC);
            d.TexteCentre(r, "Au clavier   Entrée : je n'ai pas ce bouton     Échap : arrêter", cx, 390.f, 18, JAUNE);
        }
    }
    if (mMessage) d.TexteCentre(r, mMessage, mx, 560.f, 22, JAUNE);
    const NkString aide = i >= 0 ? NkString("Haut et bas : choisir     ") + m.NomDe(Bouton::Bas) + " ou Entrée : changer     " + m.NomDe(Bouton::Droite) + " ou Échap : fermer"
                                 : NkString("Haut et bas : choisir     Entrée : changer     Échap : fermer");
    d.TexteCentre(r, aide.CStr(), cx, 672.f, 20, JAUNE);
}

} // namespace manettes
