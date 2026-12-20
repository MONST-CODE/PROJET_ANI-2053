// son/Son.cpp : voir Son.h (membre B, S3-S4).
#include "Son.h"

#include "NKFileSystem/NkFile.h"
#include "NKLogger/NkLog.h"

namespace son {

namespace {
    audio::AudioEngine &Moteur() { return audio::AudioEngine::Instance(); }
}

bool Son::Demarrer() {
    if (mMoteur) return true;
    audio::AudioEngineConfig config;
    config.maxVoices = 64;          // sept bruitages, la foule et la musique : large
    config.enableDoppler = false;   // un terrain vu de dessus n'en a pas besoin
    mMoteur = Moteur().Initialize(config);
    if (!mMoteur) logger.Warn("[Son] Aucune sortie audio : le jeu continue sans le son.");
    AppliquerVolume();
    return mMoteur;
}

void Son::Arreter() {
    if (mMoteur) {
        Moteur().StopAll();
        Moteur().Shutdown();
        mMoteur = false;
    }
    for (i32 i = 0; i < (i32)Bruitage::Nombre; ++i) audio::AudioLoader::Free(mBruitages[i]);
    audio::AudioLoader::Free(mFoule);
    audio::AudioLoader::Free(mMusique);
    mVoixFoule = audio::AUDIO_HANDLE_INVALID;
    mVoixMusique = audio::AUDIO_HANDLE_INVALID;
    mPret.Store(false, NkMemoryOrder::NK_RELEASE);
}

int32 Son::Charger(const char *dossier) {
    int32 charges = 0;
    auto charger = [&](audio::AudioSample &s, const char *nom) {
        const NkString chemin = NkString(dossier) + "/" + nom;
        s = audio::AudioLoader::Load(chemin.CStr());
        if (s.IsValid()) ++charges;
        else logger.Warn("[Son] Son introuvable : {0}", chemin.CStr());
    };
    for (i32 i = 0; i < (i32)Bruitage::Nombre; ++i) charger(mBruitages[i], FichierBruitage((Bruitage)i));
    charger(mFoule, "foule.wav");
    charger(mMusique, "musique_menu.wav");
    return charges;
}

void Son::Jouer(Bruitage b, float32 volume) {
    if (!mMoteur || !Pret() || mReglages.muet) return;
    const audio::AudioSample &s = mBruitages[(i32)b];
    if (!s.IsValid()) return;
    audio::VoiceParams p;
    p.volume = volume;
    p.bus = "SFX";
    (void)Moteur().Play(s, p);
}

void Son::JouerEvenements(const match::Evenement *evenements, i32 nombre) {
    for (i32 i = 0; i < nombre; ++i) {
        Bruitage b[3];
        const i32 n = BruitagesDe(evenements[i].type, b);
        for (i32 k = 0; k < n; ++k) Jouer(b[k], b[k] == Bruitage::Passe ? .7f : 1.f);
    }
}

void Son::Foule(bool enMatch, i32 ballonX, i32 ballonY) {
    if (!mMoteur || !Pret() || !mFoule.IsValid()) return;
    if (!enMatch) {
        if (mVoixFoule.IsValid()) { Moteur().Stop(mVoixFoule, .5f); mVoixFoule = audio::AUDIO_HANDLE_INVALID; }
        mVolumeFoule = 0.f;
        return;
    }
    if (!mVoixFoule.IsValid() || !Moteur().IsPlaying(mVoixFoule)) {
        audio::VoiceParams p;
        p.looping = true;
        p.volume = 0.f;
        p.fadeInTime = .5f;
        p.bus = "SFX";
        mVoixFoule = Moteur().Play(mFoule, p);
    }
    // Le volume visé vient de VolumeFoule (en millièmes) ; on s'en approche de 5 % par image
    // pour que la foule « monte » au lieu de sauter.
    const float32 vise = (float32)VolumeFoule(ballonX, ballonY) / 1000.f * .8f;
    mVolumeFoule += (vise - mVolumeFoule) * .05f;
    Moteur().SetVolume(mVoixFoule, mVolumeFoule);
}

void Son::Musique(bool jouer) {
    if (!mMoteur || !Pret() || !mMusique.IsValid()) return;
    const bool joue = mVoixMusique.IsValid() && Moteur().IsPlaying(mVoixMusique);
    if (jouer && !joue) {
        audio::VoiceParams p;
        p.looping = true;
        p.volume = .6f;
        p.fadeInTime = 1.f;
        p.bus = "Music";
        mVoixMusique = Moteur().Play(mMusique, p);
    } else if (!jouer && joue) {
        Moteur().Stop(mVoixMusique, .6f);
        mVoixMusique = audio::AUDIO_HANDLE_INVALID;
    }
}

void Son::AppliquerVolume() {
    if (mMoteur) Moteur().SetMasterVolume((float32)mReglages.Gain() / 1000.f);
}

void Son::ChangerVolume(i32 pas) {
    i32 v = mReglages.volume + pas;
    mReglages.volume = v < 0 ? 0 : (v > VOLUME_MAX ? VOLUME_MAX : v);
    if (pas > 0) mReglages.muet = false;   // monter le son le rallume
    AppliquerVolume();
    if (!mCheminReglages.Empty()) EnregistrerReglages(mCheminReglages.CStr());
}

void Son::BasculerMuet() {
    mReglages.muet = !mReglages.muet;
    AppliquerVolume();
    if (!mCheminReglages.Empty()) EnregistrerReglages(mCheminReglages.CStr());
}

bool Son::ChargerReglages(const char *chemin) {
    mCheminReglages = chemin;
    bool lu = false;
    if (NkFile::Exists(chemin)) {
        const NkString texte = NkFile::ReadAllText(chemin);
        lu = LireReglages(texte.CStr(), mReglages);
    }
    if (lu) logger.Info("[Son] Reglages relus : volume {0}/10, muet {1}.", mReglages.volume, mReglages.muet ? 1 : 0);
    else logger.Info("[Son] Pas de reglages enregistres : volume {0}/10 par defaut.", mReglages.volume);
    AppliquerVolume();
    return lu;
}

// Écrit d'abord dans un fichier temporaire, puis le met à la place de l'ancien : une coupure
// de courant pendant l'écriture laisse l'ancien fichier intact, jamais un fichier à moitié écrit.
bool Son::EnregistrerReglages(const char *chemin) const {
    char texte[256];
    if (EcrireReglages(mReglages, texte, 256) == 0) return false;
    const NkString temporaire = NkString(chemin) + ".tmp";
    if (!NkFile::WriteAllText(temporaire.CStr(), texte)) return false;
    if (NkFile::Exists(chemin)) NkFile::Delete(chemin);
    return NkFile::Move(temporaire.CStr(), chemin);
}

} // namespace son
