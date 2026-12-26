// manettes/Manettes.cpp : voir Manettes.h.
#include "Manettes.h"

#include "NKFileSystem/NkFile.h"
#include "NKLogger/NkLog.h"
#include "NKTime/NkChrono.h"
#include "NKWindow/Core/NkWESystem.h"

namespace manettes {

using namespace nkentseu;

namespace {
constexpr i32 PREMIERE_AUTRE = 4;                 // le moteur range les manettes Xbox avant
// Après ses propres boutons et axes, le moteur donne ceux de la manette dans leur ordre à elle.
constexpr uint32 BOUTONS_BRUTS = (uint32)NkGamepadButton::NK_GAMEPAD_BUTTON_MAX;
constexpr uint32 AXES_BRUTS = (uint32)NkGamepadAxis::NK_GAMEPAD_AXIS_MAX;

const NkGamepadButton ORDRE_XBOX[NB_BOUTONS] = {
    NkGamepadButton::NK_GP_SOUTH, NkGamepadButton::NK_GP_EAST, NkGamepadButton::NK_GP_WEST, NkGamepadButton::NK_GP_NORTH,
    NkGamepadButton::NK_GP_LB, NkGamepadButton::NK_GP_RB, NkGamepadButton::NK_GP_LT_DIGITAL, NkGamepadButton::NK_GP_RT_DIGITAL,
    NkGamepadButton::NK_GP_LSTICK, NkGamepadButton::NK_GP_RSTICK, NkGamepadButton::NK_GP_BACK, NkGamepadButton::NK_GP_START};
const NkGamepadButton CROIX[4] = {NkGamepadButton::NK_GP_DPAD_UP, NkGamepadButton::NK_GP_DPAD_RIGHT,
                                  NkGamepadButton::NK_GP_DPAD_DOWN, NkGamepadButton::NK_GP_DPAD_LEFT};

Brut DepuisLeMoteur(const NkGamepadSnapshot &s, i32 place) {
    Brut e;
    e.branchee = s.connected;
    if (!s.connected) return e;
    e.xinput = place < PREMIERE_AUTRE;
    // XInput ne dit pas le modèle : toutes les manettes Xbox partagent un réglage.
    e.vid = e.xinput ? (u16)0x045E : s.info.vendorId;
    e.pid = e.xinput ? (u16)0 : s.info.productId;
    e.nbBoutons = (i32)s.info.numButtons; e.nbAxes = (i32)s.info.numAxes;
    texte::Sortie(e.nom, (i32)sizeof(e.nom)).T(s.info.name);
    i32 fin = 0;
    while (e.nom[fin]) ++fin;
    while (fin > 0 && e.nom[fin - 1] == ' ') e.nom[--fin] = 0;       // « USB Joystick          »
    if (!e.xinput && DoubleDeXbox(e.nom)) return Brut{};
    RemettreNumeros(e);
    for (i32 k = 0; k < 4; ++k) if (s.buttons[(uint32)CROIX[k]]) e.chapeau = (u8)(e.chapeau | (1 << k));
    if (e.xinput) {
        for (i32 k = 0; k < NB_BOUTONS; ++k) e.b[k] = s.buttons[(uint32)ORDRE_XBOX[k]];
        e.a[0] = s.axes[(uint32)NkGamepadAxis::NK_GP_AXIS_LX];
        e.a[1] = -s.axes[(uint32)NkGamepadAxis::NK_GP_AXIS_LY];      // Xbox compte y vers le haut
        return e;
    }
    for (i32 k = 0; k < Brut::BOUTONS; ++k) e.b[k] = s.buttons[BOUTONS_BRUTS + (uint32)k];
    for (i32 k = 0; k < Brut::AXES; ++k) e.a[k] = s.axes[AXES_BRUTS + (uint32)k];
    return e;
}
} // namespace

// Une manette jouée depuis un texte. NKEvent accepte qu'on lui en fournisse une (« tests, mocking ») :
// elle remplit exactement ce que remplirait le lecteur du moteur, tout le reste du chemin est le vrai.
class FausseManette final : public NkIGamepad {
public:
    explicit FausseManette(const char *scenario) : mScenario(scenario) {}
    i32 image = 0;

    bool Init() override { return true; }
    void Shutdown() override {}
    uint32 GetConnectedCount() const override { return mCliche.connected ? 1u : 0u; }
    const NkGamepadSnapshot &GetSnapshot(uint32 i) const override { return (i32)i == mPlace ? mCliche : mVide; }
    void Rumble(uint32, float32 g, float32 a, float32, float32, uint32) override { logger.Info("[Manettes] Essai : vibration {0} {1}", g, a); }
    const char *GetName() const noexcept override { return "Manette d'essai"; }

    void Poll() override {
        const char *s = mScenario;
        i32 id[2] = {0, 0};
        for (i32 &v : id) { for (i32 h; (h = texte::DeHexa(*s)) >= 0; ++s) v = v * 16 + h; if (*s == ':') ++s; }
        const bool xbox = id[0] == 0x045E;
        mPlace = xbox ? 0 : PREMIERE_AUTRE;
        mCliche.Clear();
        mCliche.connected = true;
        mCliche.info.vendorId = (uint16)id[1]; mCliche.info.productId = (uint16)id[0];      // à l'envers, comme le vrai
        mCliche.info.numButtons = 14; mCliche.info.numAxes = 6;
        texte::Sortie(mCliche.info.name, 128).T("Manette d'essai");
        while (*s == '/') {
            ++s;
            if (texte::Nombre(s) > image) break;
            mCliche.connected = true;                 // chaque étape remplace la précédente
            for (bool &b : mCliche.buttons) b = false;
            for (float32 &a : mCliche.axes) a = 0.f;
            while (*s == ' ' || *s == ',') {
                const char genre = *++s;
                if (genre) ++s;
                if (genre == 'x') mCliche.connected = false;
                if (genre != 'b' && genre != 'c' && genre != 'a') continue;
                const i32 n = texte::Nombre(s);
                if (genre == 'b' && n < (xbox ? NB_BOUTONS : Brut::BOUTONS)) mCliche.buttons[xbox ? (uint32)ORDRE_XBOX[n] : BOUTONS_BRUTS + (uint32)n] = true;
                if (genre == 'c') for (i32 k = 0; k < 4; ++k) if (n & (1 << k)) mCliche.buttons[(uint32)CROIX[k]] = true;
                if (genre == 'a' && *s == '=') {
                    const bool moins = *++s == '-';
                    if (moins) ++s;
                    float32 v = (float32)texte::Nombre(s);
                    if (moins) v = -v;
                    if (n < Brut::AXES) mCliche.axes[(xbox ? 0u : AXES_BRUTS) + (uint32)n] = xbox && n == 1 ? -v : v;
                }
            }
            while (*s && *s != '/') ++s;
        }
    }

private:
    const char *mScenario;
    i32 mPlace = 0;
    NkGamepadSnapshot mCliche, mVide;
};

void Manettes::Demarrer(const NkString &racine) {
    mChemin = racine + "/reglages_manettes.txt";
    if (NkFile::Exists(mChemin.CStr())) { const NkString t = NkFile::ReadAllText(mChemin.CStr()); LireReglages(t.CStr(), mReglages); }
    if (mScenario.Empty()) return;
    memory::NkAllocator &a = memory::NkGetDefaultAllocator();
    mFausse = a.New<FausseManette>(mScenario.CStr());
    NkGamepads().Shutdown();
    NkGamepads().Init(memory::NkUniquePtr<NkIGamepad>(mFausse, memory::NkDefaultDelete<NkIGamepad>(&a)));
}

void Manettes::AvancerScenario() { if (mFausse) ++mFausse->image; }

void Manettes::Chercher() {
    NkIGamepad *lecteur = NkGamepads().GetBackend();
    if (!lecteur || mFausse) return;
    lecteur->Shutdown();
    lecteur->Init();
}

void Manettes::RelireFiche(i32 i) {
    const Reglage &r = LeReglage(i);
    mFiches[i] = r.apprise ? r.fiche : FicheDe(mBruts[i]);
}

void Manettes::Lire(float dt, bool devant) {
    mBranchee = mDebranchee = -1;
    mTouchee = false;
    mDepuisXbox += dt;
    devant = devant || mFausse;
    for (bool &b : mAppuis) b = false;

    for (i32 i = 0; i < MAX; ++i) {
        const Brut avant = mBruts[i];
        mBruts[i] = DepuisLeMoteur(NkGamepads().GetRawSnapshot((uint32)i), i);
        const Brut &brut = mBruts[i];
        const bool nouvelle = brut.branchee && (!avant.branchee || avant.vid != brut.vid || avant.pid != brut.pid);
        if (nouvelle) {
            RelireFiche(i);
            logger.Info("[Manettes] Place {0} : {1} ({2} boutons, {3} axes), {4}", i, brut.nom, brut.nbBoutons, brut.nbAxes,
                        mFiches[i].connue ? "reconnue" : "inconnue, disposition supposee");
        }
        if (nouvelle || brut.branchee != avant.branchee) {
            (brut.branchee ? mBranchee : mDebranchee) = i;
            for (bool &b : mArme[i]) b = false;
            mSticks[i] = effet::Stick8{};
        }
        // Le jeu n'est pas devant : la manette sert peut-être à autre chose, elle est au repos pour nous.
        Etat e;
        e.branchee = brut.branchee;
        if (devant) e = Traduire(brut, mFiches[i]);
        for (i32 k = 0; k < NB_BOUTONS; ++k) {
            if (!e.b[k]) mArme[i][k] = true;
            else if (!mArme[i][k]) e.b[k] = false;
        }
        const effet::Sens8 stick = mSticks[i].Lire(e.x, e.y);
        if (!e.dx && !e.dy) { e.dx = (signed char)stick.dx; e.dy = (signed char)stick.dy; }      // la croix passe avant
        bool touche = (e.dx || e.dy) && !mAvant[i].dx && !mAvant[i].dy;
        for (i32 k = 0; k < NB_BOUTONS; ++k) touche = touche || (e.b[k] && !mAvant[i].b[k]);
        // Certaines copies de Xbox apparaissent deux fois, la seconde avec d'autres numéros : on l'ignore.
        if (touche && i < PREMIERE_AUTRE) mDepuisXbox = 0.f;
        else if (touche && mDepuisXbox < .5f) touche = false;
        if (touche) {
            mActive = i;
            mTouchee = true;
            for (i32 k = 0; k < NB_BOUTONS; ++k) mAppuis[k] = e.b[k] && !mAvant[i].b[k];
        }
        mAvant[i] = e;
    }
    if (mActive < 0 || !mAvant[mActive].branchee) {
        mActive = -1;
        for (i32 i = 0; i < MAX && mActive < 0; ++i) if (mAvant[i].branchee) mActive = i;
    }
    const bool une = mActive >= 0;
    if (une) for (i32 k = 0; k < NB_ACTIONS; ++k) mDe[k] = LeReglage(mActive).de[k];
    for (i32 k = 0; k < NB_BOUTONS; ++k) mTenus[k] = une && mAvant[mActive].b[k];
    mDx = une ? mAvant[mActive].dx : 0;
    mDy = une ? mAvant[mActive].dy : 0;

    if (mResteVibration > 0.f && (mResteVibration -= dt) <= 0.f && mVibre >= 0) NkGamepads().RumbleStop((uint32)mVibre);
}

Bouton Manettes::PremierAppui() const {
    for (i32 k = 0; k < NB_BOUTONS; ++k) if (mAppuis[k]) return (Bouton)k;
    return Bouton::Aucun;
}

Famille Manettes::LesSymboles(i32 i) {
    const Famille f = LeReglage(i).symboles;
    return f == Famille::Auto ? LaFamille(mBruts[i], mFiches[i]) : f;
}

NkString Manettes::NomDe(Bouton b) {
    if (mActive < 0) return "";
    char t[32];
    NomBouton(LesSymboles(mActive), b, mFiches[mActive], t, 32);
    return t;
}

NkString Manettes::NomManette(i32 i) const { return mFiches[i].nom[0] ? mFiches[i].nom : mBruts[i].nom[0] ? mBruts[i].nom : "Manette"; }

void Manettes::Vibrer(float graves, float aigus, float duree) {
    if (mActive < 0 || mActive >= PREMIERE_AUTRE || !LeReglage(mActive).vibration) return;
    NkGamepads().Rumble((uint32)mActive, graves, aigus, 0.f, 0.f, (uint32)(duree * 1000.f));
    mResteVibration = duree;
    mVibre = mActive;
}

// Comme les réglages du son : un fichier temporaire d'abord, l'ancien n'est remplacé qu'une fois l'autre écrit.
void Manettes::Enregistrer() {
    static char t[16000];
    if (!EcrireReglages(mReglages, t, (i32)sizeof(t))) { logger.Warn("[Manettes] Reglages trop longs, pas enregistres."); return; }
    const NkString temporaire = mChemin + ".tmp";
    if (!NkFile::WriteAllText(temporaire.CStr(), t)) { logger.Warn("[Manettes] Reglages impossibles a ecrire."); return; }
    if (NkFile::Exists(mChemin.CStr())) NkFile::Delete(mChemin.CStr());
    NkFile::Move(temporaire.CStr(), mChemin.CStr());
}

} // namespace manettes
