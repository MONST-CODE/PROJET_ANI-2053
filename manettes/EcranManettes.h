// manettes/EcranManettes.h : l'écran « Manettes » (membre B, S5) : voir sa manette, essayer ses boutons,
// changer qui fait quoi, et la montrer au jeu s'il ne la connaît pas.
#pragma once

#include "../ecran/Dessin.h"
#include "Manettes.h"

namespace manettes {

using nkentseu::renderer::NkRenderer2D;

// L'image d'un bouton : les formes de PlayStation, les lettres de Xbox, un numéro sinon. Rend sa largeur.
float DessinerBouton(NkRenderer2D &r, const ecran::Dessin &d, Manettes &m, Bouton b, float x, float cy, bool allume = false);

class EcranManettes {
public:
    enum class Geste { Haut, Bas, Gauche, Droite, Valider, Retour };

    bool Ouvert() const { return mOuvert; }
    void Ouvrir() { *this = EcranManettes{}; mOuvert = true; }
    void Clavier(Geste g, Manettes &m);              // depuis le clavier : marche toujours
    void Avancer(float dt, Manettes &m);             // une fois par image : lit la manette elle-même
    void Dessiner(NkRenderer2D &r, const ecran::Dessin &d, Manettes &m) const;

private:
    enum class Etape { Liste, Attend, Repos, Apprend };
    void Faire(Geste g, Manettes &m);
    void Apprendre(Manettes &m);
    void Finir(Manettes &m);

    bool mOuvert = false;
    Etape mEtape = Etape::Liste;
    i32 mLigne = 0, mPlace = -1;
    float mAttente = 0.f, mRepetition = 0.f, mReste = 0.f;
    const char *mMessage = nullptr;
    Apprentissage mLecon;
};

} // namespace manettes
