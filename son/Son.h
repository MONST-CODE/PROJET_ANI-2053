// son/Son.h : le son de CALCIO par NKAudio (membre B, S3-S4).
//
// La logique émet des événements (regles/Regles.h) ; le son les lit après chaque pas et joue
// les bruitages qui vont avec (son/Ambiance.h dit lesquels). La logique ne connaît pas NKAudio.
//
//   - sept bruitages : sifflet, sifflet long, frappe, passe, tacle, chute, but ;
//   - la foule, en boucle, dont le volume suit la distance du ballon au but le plus proche ;
//   - la musique du menu, en boucle ;
//   - les réglages (volume, coupure), enregistrés dans reglages_son.txt et relus au démarrage.
//
// Les sons se chargent dans le fil de chargement (ecran/Chargement.cpp) : Charger() ne touche
// qu'aux échantillons, jamais au moteur audio. Le moteur ne les joue qu'une fois Pret().
#pragma once

#include "NKAudio/NkAudio.h"
#include "NKCore/NkAtomic.h"
#include "NKContainers/String/NkString.h"

#include "Ambiance.h"

namespace son {

using namespace nkentseu;

class Son {
public:
    Son() = default;
    ~Son() { Arreter(); }
    Son(const Son &) = delete;
    Son &operator=(const Son &) = delete;

    // Ouvre la sortie audio de la machine. Faux si aucune sortie : le jeu continue, muet.
    bool Demarrer();
    void Arreter();

    // Fil de chargement : lit les WAV du dossier. Rend le nombre de sons chargés.
    int32 Charger(const char *dossier);
    // Fil du jeu : les sons sont chargés, on peut jouer.
    void MarquerPret() { mPret.Store(true, NkMemoryOrder::NK_RELEASE); }
    bool Pret() const { return mPret.Load(NkMemoryOrder::NK_ACQUIRE); }

    // Les événements d'un pas de logique.
    void JouerEvenements(const match::Evenement *evenements, i32 nombre);
    void Jouer(Bruitage b, float32 volume = 1.f);

    // La foule : appelée à chaque image pendant le match, coupée hors du match.
    void Foule(bool enMatch, i32 ballonX, i32 ballonY);
    // La musique du menu.
    void Musique(bool jouer);

    // Réglages : volume 0..10 et coupure, appliqués tout de suite et enregistrés.
    const Reglages &LesReglages() const { return mReglages; }
    void ChangerVolume(i32 pas);
    void BasculerMuet();
    bool ChargerReglages(const char *chemin);
    bool EnregistrerReglages(const char *chemin) const;

private:
    void AppliquerVolume();

    audio::AudioSample mBruitages[(i32)Bruitage::Nombre];
    audio::AudioSample mFoule;
    audio::AudioSample mMusique;
    audio::AudioHandle mVoixFoule;
    audio::AudioHandle mVoixMusique;
    float32 mVolumeFoule = 0.f;   // lissé : la foule monte et descend sans à-coups
    Reglages mReglages;
    bool mMoteur = false;         // la sortie audio est ouverte
    NkAtomic<bool> mPret{false};
    NkString mCheminReglages;
};

} // namespace son
