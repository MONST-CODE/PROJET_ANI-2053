// manettes/Manettes.h : ce que le jeu demande aux manettes (membre B, S5).
//
// Tout passe par NkGamepads(), le système de manettes de Nkentseu. On prend ses valeurs BRUTES (les
// boutons tels que la manette les numérote) et on leur donne leur nom avec nos fiches (Manette.h).
// Toutes les manettes branchées marchent en même temps : la dernière touchée commande.
#pragma once

#include "NKContainers/String/NkString.h"
#include "NKEvent/NkGamepadSystem.h"
#include "../effet/Guidage.h"
#include "Manette.h"

namespace manettes {

class FausseManette;      // pour essayer le jeu sans matériel (Manettes.cpp)

class Manettes {
public:
    static constexpr i32 MAX = (i32)nkentseu::NK_MAX_GAMEPADS;     // 0 à 3 : Xbox (XInput) ; 4 à 7 : les autres

    void Demarrer(const nkentseu::NkString &racine);
    // Le moteur ne cherche les manettes qu'au lancement (sauf Xbox). Ceci recommence : 14 à 34 ms, donc
    // dans un menu ou en pause, jamais en plein jeu.
    void Chercher();
    // Une fois par image, après les événements du moteur. `devant` : la fenêtre du jeu a le focus.
    void Lire(float dt, bool devant);

    // Ce qui a changé pendant cette image : la place de la manette, -1 si rien.
    i32 Branchee() const { return mBranchee; }
    i32 Debranchee() const { return mDebranchee; }
    bool Touchee() const { return mTouchee; }          // un bouton ou une direction vient d'être pressé

    i32 Active() const { return mActive; }             // la dernière touchée, ou la première branchée ; -1 : aucune
    bool Appuie(Bouton b) const { return b < Bouton::Nombre && mAppuis[(i32)b]; }
    bool Tient(Bouton b) const { return b < Bouton::Nombre && mTenus[(i32)b]; }
    bool Appuie(Action a) const { return Appuie(mDe[(i32)a]); }
    bool Tient(Action a) const { return Tient(mDe[(i32)a]); }
    i32 Dx() const { return mDx; }
    i32 Dy() const { return mDy; }
    Bouton PremierAppui() const;                       // le premier bouton pressé à cette image

    Reglage &LeReglage(i32 i) { return mReglages.De(mBruts[i].vid, mBruts[i].pid); }
    const Brut &LeBrut(i32 i) const { return mBruts[i]; }
    const Fiche &LaFiche(i32 i) const { return mFiches[i]; }
    Famille LesSymboles(i32 i);
    Bouton Le(Action a) const { return mDe[(i32)a]; }
    nkentseu::NkString NomDe(Bouton b);                // « Croix », « A », « Bouton 3 » selon la manette active
    nkentseu::NkString NomManette(i32 i) const;        // « PS5 »

    void Vibrer(float graves, float aigus, float duree);      // Xbox seulement : le moteur ne sait pas pour les autres
    void Enregistrer();                                // après un changement de réglage
    void RelireFiche(i32 i);                           // après un apprentissage

    // Une fausse manette PS5 : « 054c:0ce6/60 b1/64 -/90 a0=1,c1 ». À l'image 60 son bouton 1 est tenu, à
    // 64 tout est lâché... `x` : débranchée.
    void Simuler(const nkentseu::NkString &scenario) { mScenario = scenario; }
    void AvancerScenario();

private:
    nkentseu::NkString mChemin, mScenario;
    FausseManette *mFausse = nullptr;                  // appartient à NKEvent
    Reglages mReglages;
    Brut mBruts[MAX];
    Fiche mFiches[MAX];
    Etat mAvant[MAX];
    effet::Stick8 mSticks[MAX];
    bool mArme[MAX][NB_BOUTONS] = {};                  // un bouton ne compte qu'après avoir été vu lâché
    bool mAppuis[NB_BOUTONS] = {}, mTenus[NB_BOUTONS] = {};
    Bouton mDe[NB_ACTIONS] = {};
    i32 mDx = 0, mDy = 0, mActive = -1, mBranchee = -1, mDebranchee = -1, mVibre = -1;
    bool mTouchee = false;
    float mResteVibration = 0.f, mDepuisXbox = 10.f;
};

} // namespace manettes
