// ecran/Chargement.h : charger les planches et les sons dans un fil (membre B, S4).
//
// Décoder six PNG et neuf WAV prend du temps ; fait dans la boucle du jeu, la fenêtre resterait
// figée au démarrage (plan J08, § 2.8). Le fil de chargement décode tout, pendant que la boucle
// dessine l'écran « Chargement… » avec sa barre. Ce qui doit rester dans le fil du jeu y reste :
// l'envoi des images à la carte graphique (Dessin::Initialiser) se fait une fois le fil fini.
#pragma once

#include "NKImage/Core/NkImage.h"
#include "NKThreading/NkThread.h"
#include "NKCore/NkAtomic.h"
#include "NKContainers/String/NkString.h"

#include "Dessin.h"
#include "../son/Son.h"

namespace ecran {

class Chargement {
public:
    static constexpr i32 ETAPES = (i32)Planche::Nombre + 1;   // six planches, puis les sons

    ~Chargement() { Attendre(); }

    // Lance le fil. `racine` : le dossier qui contient ressources/.
    void Lancer(const NkString &racine, son::Son &son);
    bool Fini() const { return mFini.Load(NkMemoryOrder::NK_ACQUIRE); }
    // Entre 0 et 1, pour la barre.
    float32 Avancement() const { return (float32)mEtapes.Load(NkMemoryOrder::NK_ACQUIRE) / (float32)ETAPES; }
    void Attendre() { if (mFil.Joinable()) mFil.Join(); }

    const NkImage *Images() const { return mImages; }
    int32 SonsCharges() const { return mSons; }
    float64 DureeMs() const { return mDureeMs; }   // mesuré dans le fil, pour MESURES.md
    bool ToutCharge() const;

private:
    threading::NkThread mFil;
    NkImage mImages[(i32)Planche::Nombre];
    NkAtomic<int32> mEtapes{0};
    NkAtomic<bool> mFini{false};
    int32 mSons = 0;
    float64 mDureeMs = 0.0;
};

} // namespace ecran
