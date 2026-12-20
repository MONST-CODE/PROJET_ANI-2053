// ecran/Chargement.cpp : voir Chargement.h (membre B, S4).
#include "Chargement.h"

#include "NKTime/NkChrono.h"
#include "NKLogger/NkLog.h"

namespace ecran {

void Chargement::Lancer(const NkString &racine, son::Son &son) {
    Attendre();
    mEtapes.Store(0, NkMemoryOrder::NK_RELEASE);
    mFini.Store(false, NkMemoryOrder::NK_RELEASE);
    const NkString planches = racine + "/ressources/planches/";
    const NkString sons = racine + "/ressources/sons";
    son::Son *leSon = &son;
    mFil.Start([this, planches, sons, leSon](void *) {
        NkChrono chrono;
        for (i32 i = 0; i < (i32)Planche::Nombre; ++i) {
            const NkString chemin = planches + FichierPlanche((Planche)i);
            if (!mImages[i].Load(chemin.CStr(), 4)) logger.Error("[Chargement] {0} illisible", chemin.CStr());
            mEtapes.FetchAdd(1, NkMemoryOrder::NK_ACQREL);
        }
        mSons = leSon->Charger(sons.CStr());
        mEtapes.FetchAdd(1, NkMemoryOrder::NK_ACQREL);
        mDureeMs = chrono.Elapsed().ToMilliseconds();
        mFini.Store(true, NkMemoryOrder::NK_RELEASE);
    });
}

bool Chargement::ToutCharge() const {
    for (i32 i = 0; i < (i32)Planche::Nombre; ++i) if (!mImages[i].IsValid()) return false;
    return mSons == (i32)son::Bruitage::Nombre + 2;
}

} // namespace ecran
