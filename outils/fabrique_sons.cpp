// outils/fabrique_sons.cpp : fabrique les sons de CALCIO (membre B, S3).
//
// Comme pour les planches, aucun son n'est emprunté : chacun est calculé ici, échantillon par
// échantillon, puis écrit en WAV 16 bits par NKAudio (AudioLoader::SaveWAV). Le bruit vient du
// générateur maison de la logique (match::Hasard) : relancer l'outil redonne les mêmes fichiers,
// à l'octet près.
//
// Ce qui sort, dans ressources/sons/ (22 050 Hz, mono) :
//   sifflet.wav, sifflet_long.wav, frappe.wav, passe.wav, tacle.wav, chute.wav, but.wav
//   (un par Bruitage de son/Ambiance.h), foule.wav (boucle de 4 s), musique_menu.wav (boucle).
//
// Lancer depuis la racine du dépôt :   jenga run Outil_Sons
#include "NKWindow/NKMain.h"
#include "NKAudio/NkAudio.h"
#include "NKMath/NkFunctions.h"
#include "NKContainers/Sequential/NkVector.h"
#include "NKContainers/String/NkString.h"
#include "NKFileSystem/NkDirectory.h"
#include "NKLogger/NkLog.h"

#include "../regles/Regles.h"
#include "../son/Ambiance.h"

using namespace nkentseu;

namespace {

constexpr int32 FREQUENCE = 22050;
constexpr float32 PI2 = 2.f * math::constants::kPiF;

// Un son en cours de fabrication.
struct Piste {
    NkVector<float32> e;   // échantillons entre -1 et 1
    explicit Piste(float32 secondes) {
        e.Resize((usize)(secondes * FREQUENCE));
        for (usize i = 0; i < e.Size(); ++i) e[i] = 0.f;
    }
    int32 Taille() const { return (int32)e.Size(); }
};

// Bruit blanc reproductible, entre -1 et 1.
struct Bruit {
    match::Hasard h;
    explicit Bruit(match::u32 graine) { h.Graine(graine); }
    float32 Suivant() { return (float32)(h.Suivant() >> 8) / 8388608.f - 1.f; }
};

// Filtre passe-bas d'ordre 1 : `a` proche de 0 = très sourd, proche de 1 = laisse tout passer.
struct PasseBas {
    float32 a, y = 0.f;
    explicit PasseBas(float32 coef) : a(coef) {}
    float32 operator()(float32 x) { y += a * (x - y); return y; }
};

// Enveloppe : montée en `attaque` secondes puis descente exponentielle de constante `chute`.
float32 Enveloppe(float32 t, float32 attaque, float32 chute) {
    if (t < attaque) return t / attaque;
    return math::NkExp(-(t - attaque) / chute);
}

// Ramène le son pour que son pic touche `crete`.
void Normaliser(Piste &p, float32 crete) {
    float32 m = 0.f;
    for (int32 i = 0; i < p.Taille(); ++i) { const float32 v = math::NkFabs(p.e[i]); if (v > m) m = v; }
    if (m > 0.f) for (int32 i = 0; i < p.Taille(); ++i) p.e[i] *= crete / m;
}

bool Ecrire(const NkString &dossier, const char *nom, Piste &p, float32 crete) {
    Normaliser(p, crete);
    audio::AudioSample s;
    s.data = p.e.Data();
    s.frameCount = (usize)p.Taille();
    s.sampleRate = FREQUENCE;
    s.channels = 1;
    s.format = audio::AudioFormat::WAV;
    const NkString chemin = dossier + "/" + nom;
    const bool ok = audio::AudioLoader::SaveWAV(chemin.CStr(), s);
    s.data = nullptr;   // les échantillons appartiennent à la piste, pas à l'AudioSample
    if (ok) logger.Info("Son ecrit : {0} ({1} s)", chemin.CStr(), (float32)p.Taille() / FREQUENCE);
    else logger.Error("Impossible d'ecrire {0}", chemin.CStr());
    return ok;
}

// Un coup de sifflet à roulette : une note aiguë que la bille fait trembler (30 fois par seconde).
void Siffler(Piste &p, float32 debut, float32 duree, match::u32 graine) {
    Bruit b(graine);
    PasseBas souffle(.25f);
    float32 phase = 0.f;
    const int32 i0 = (int32)(debut * FREQUENCE), n = (int32)(duree * FREQUENCE);
    for (int32 i = 0; i < n && i0 + i < p.Taille(); ++i) {
        const float32 t = (float32)i / FREQUENCE;
        const float32 roulette = .5f + .5f * math::NkSin(PI2 * 31.f * t);
        const float32 f = 2650.f + 180.f * roulette;
        phase += PI2 * f / FREQUENCE;
        const float32 env = (t < .02f ? t / .02f : 1.f) * (t > duree - .05f ? (duree - t) / .05f : 1.f);
        const float32 ton = math::NkSin(phase) * (.65f + .35f * roulette) + .3f * math::NkSin(2.f * phase);
        p.e[i0 + i] += env * (ton + .25f * souffle(b.Suivant()));
    }
}

// Un choc sourd : une note grave qui glisse vers le bas (le ballon), et un claquement bref.
void Choc(Piste &p, float32 fHaut, float32 fBas, float32 duree, float32 clic, match::u32 graine) {
    Bruit b(graine);
    PasseBas pb(.35f);
    float32 phase = 0.f;
    for (int32 i = 0; i < p.Taille(); ++i) {
        const float32 t = (float32)i / FREQUENCE;
        const float32 f = fBas + (fHaut - fBas) * math::NkExp(-t / (duree * .25f));
        phase += PI2 * f / FREQUENCE;
        p.e[i] += math::NkSin(phase) * Enveloppe(t, .002f, duree * .3f);
        p.e[i] += clic * pb(b.Suivant()) * Enveloppe(t, .0005f, .012f);
    }
}

// La foule : beaucoup de voix mêlées. Du bruit filtré dans la bande des voix (300 à 2 000 Hz),
// dont le volume ondule lentement, plus des « oh » tenus.
void Foule(Piste &p, float32 debut, float32 force, float32 montee, match::u32 graine) {
    Bruit b(graine);
    PasseBas haut(.45f), bas(.06f);
    Bruit lente(graine + 7u);
    float32 houle = 0.f;
    float32 phases[5] = {0.f, 0.f, 0.f, 0.f, 0.f};
    const float32 voix[5] = {196.f, 233.f, 262.f, 311.f, 349.f};
    for (int32 i = (int32)(debut * FREQUENCE); i < p.Taille(); ++i) {
        const float32 t = (float32)i / FREQUENCE - debut;
        const float32 x = b.Suivant();
        const float32 bande = haut(x) - bas(x);               // passe-bande grossier
        houle += .0004f * (lente.Suivant() - houle * .02f);    // ondulation lente et bornée
        float32 oh = 0.f;
        for (int32 k = 0; k < 5; ++k) {
            phases[k] += PI2 * voix[k] * (1.f + .01f * math::NkSin(PI2 * (.7f + k * .13f) * t)) / FREQUENCE;
            oh += math::NkSin(phases[k]) * (.5f + .5f * math::NkSin(PI2 * (.3f + k * .07f) * t + k));
        }
        const float32 env = montee > 0.f ? (t < montee ? t / montee : 1.f) : 1.f;
        p.e[i] += force * env * (bande * (1.f + 2.f * houle) + .05f * oh);
    }
}

// Une note pincée (corde) : fondamentale et deux harmoniques qui s'éteignent vite.
void Note(Piste &p, float32 debut, float32 f, float32 duree, float32 force) {
    const int32 i0 = (int32)(debut * FREQUENCE), n = (int32)(duree * FREQUENCE);
    for (int32 i = 0; i < n && i0 + i < p.Taille(); ++i) {
        const float32 t = (float32)i / FREQUENCE;
        const float32 env = Enveloppe(t, .004f, duree * .35f);
        p.e[i0 + i] += force * env * (math::NkSin(PI2 * f * t) + .4f * math::NkSin(2.f * PI2 * f * t) * math::NkExp(-t * 8.f) +
                                      .15f * math::NkSin(3.f * PI2 * f * t) * math::NkExp(-t * 14.f));
    }
}

// Fait se rejoindre la fin et le début : la boucle ne claque pas au raccord.
void Boucler(Piste &p, float32 fondu) {
    const int32 n = (int32)(fondu * FREQUENCE), total = p.Taille();
    for (int32 i = 0; i < n; ++i) {
        const float32 a = (float32)i / n;
        p.e[i] = p.e[i] * a + p.e[total - n + i] * (1.f - a);
    }
    p.e.Resize((usize)(total - n));
}

} // namespace

int nkmain(const NkEntryState &state) {
    NkString dossier = "ressources/sons";
    if (state.args.Size() >= 2) dossier = state.args[1];
    NkDirectory::CreateRecursive(dossier.CStr());
    bool ok = true;
    using son::Bruitage;
    using son::FichierBruitage;

    { Piste p(.45f); Siffler(p, 0.f, .42f, 11u); ok &= Ecrire(dossier, FichierBruitage(Bruitage::Sifflet), p, .7f); }
    {   // la fin : court, court, long
        Piste p(1.75f);
        Siffler(p, 0.f, .25f, 12u); Siffler(p, .35f, .25f, 13u); Siffler(p, .72f, 1.f, 14u);
        ok &= Ecrire(dossier, FichierBruitage(Bruitage::SiffletLong), p, .7f);
    }
    { Piste p(.25f); Choc(p, 190.f, 55.f, .22f, 1.2f, 21u); ok &= Ecrire(dossier, FichierBruitage(Bruitage::Frappe), p, .95f); }
    { Piste p(.18f); Choc(p, 260.f, 110.f, .15f, .6f, 22u); ok &= Ecrire(dossier, FichierBruitage(Bruitage::Passe), p, .6f); }
    {   // le tacle : un frottement sur l'herbe qui enfle puis s'arrête
        Piste p(.45f);
        Bruit b(31u); PasseBas pb(.18f);
        for (int32 i = 0; i < p.Taille(); ++i) {
            const float32 t = (float32)i / FREQUENCE;
            const float32 env = t < .12f ? t / .12f : math::NkExp(-(t - .12f) / .1f);
            p.e[i] = pb(b.Suivant()) * env * (1.f + .3f * math::NkSin(PI2 * 23.f * t));
        }
        ok &= Ecrire(dossier, FichierBruitage(Bruitage::Tacle), p, .75f);
    }
    {   // la chute : un corps qui touche le sol, puis un petit rebond
        Piste p(.45f);
        Choc(p, 110.f, 38.f, .3f, .9f, 41u);
        Piste rebond(.3f); Choc(rebond, 90.f, 40.f, .15f, .4f, 42u);
        for (int32 i = 0; i < rebond.Taille() && i + 2800 < p.Taille(); ++i) p.e[i + 2800] += .45f * rebond.e[i];
        ok &= Ecrire(dossier, FichierBruitage(Bruitage::Chute), p, .9f);
    }
    {   // le but : la foule explose, tient, puis retombe
        Piste p(2.6f);
        Foule(p, 0.f, 1.f, .25f, 51u);
        for (int32 i = 0; i < p.Taille(); ++i) {
            const float32 t = (float32)i / FREQUENCE;
            p.e[i] *= t > 1.8f ? math::NkExp(-(t - 1.8f) / .3f) : 1.f;
        }
        ok &= Ecrire(dossier, FichierBruitage(Bruitage::But), p, .9f);
    }
    {   // la foule de fond : 4 s qui se répètent sans raccord audible
        Piste p(4.5f);
        Foule(p, 0.f, 1.f, 0.f, 61u);
        Boucler(p, .5f);
        ok &= Ecrire(dossier, "foule.wav", p, .6f);
    }
    {   // la musique du menu : do - la mineur - fa - sol, 4 temps chacun, à 112 battements par minute
        const float32 temps = 60.f / 112.f;
        Piste p(16.f * temps + .6f);
        const float32 accords[4][3] = {{261.6f, 329.6f, 392.0f}, {220.0f, 261.6f, 329.6f},
                                       {174.6f, 220.0f, 261.6f}, {196.0f, 246.9f, 293.7f}};
        const float32 basses[4] = {65.4f, 55.0f, 43.7f, 49.0f};
        for (int32 mesure = 0; mesure < 4; ++mesure)
            for (int32 croche = 0; croche < 8; ++croche) {
                const float32 t = (mesure * 4 + croche * .5f) * temps;
                static const int32 motif[8] = {0, 1, 2, 1, 0, 2, 1, 2};
                Note(p, t, accords[mesure][motif[croche]] * (croche == 6 ? 2.f : 1.f), .5f, .35f);
                if (croche % 2 == 0) Note(p, t, basses[mesure] * 2.f, temps * 1.6f, croche == 0 ? .6f : .35f);
            }
        Boucler(p, .6f);
        ok &= Ecrire(dossier, "musique_menu.wav", p, .55f);
    }
    return ok ? 0 : 1;
}
