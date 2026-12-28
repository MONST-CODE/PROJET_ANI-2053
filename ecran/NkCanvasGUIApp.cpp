// ecran/NkCanvasGUIApp.cpp : CALCIO, la fenêtre du jeu (membre B, « la tribune »).
//
// S2 : la première fenêtre (13/12) devient le jeu : on hérite de NkCanvasApp, qui fournit la
//      fenêtre, la boucle et les événements ; on remplit OnUpdate, OnRender et OnEvent.
// S3 : le son sur les événements de la logique, le réseau (hôte / invité), les gestes animés.
// S4 : le chargement dans un fil, la prédiction de l'invité, les réglages du son enregistrés.
// S5 : de vrais joueurs : l'adresse de l'hôte à l'écran, « Comment jouer » (F1), la fiche de séance.
//
//      Puis la mise en scène : la caméra qui suit, le radar, le ralenti des buts, les statistiques,
//      la pause. Et notre touche, dans effet/ : physique, jauge, noms, plan de jeu, partenaires.
//
// UNE SEULE BOUCLE (plan J08, § 3) :
//   lire les entrées -> faire avancer la logique d'autant de pas fixes (1/60 s) que le temps
//   écoulé le demande -> envoyer / recevoir -> dessiner en interpolant -> jouer les sons.
// La logique ne voit jamais le temps d'image : elle avance par pas entiers.
//
// Trois façons de jouer :
//   Seul   : l'humain commande l'équipe Rouge ; la Bleue est tenue par l'ordinateur (ia/, cinq
//            niveaux), ou ne bouge pas (entraînement).
//   Hôte   : cette machine calcule tout ; l'invité commande l'équipe Bleue à distance.
//   Invité : cette machine affiche ce que l'hôte envoie et ne prédit que son footballeur.
//
// Ligne de commande (pour lancer vite, et pour les mesures de MESURES.md) :
//   JeuMeme                         le menu
//   JeuMeme seul | hote | invite 192.168.1.12
//   JeuMeme machine 3               contre l'ordinateur, niveau 1 à 5
//   ... --taille 1920x1080          taille de la fenêtre au départ (captures)
//   ... --mesure 1800               joue seul 1 800 images puis écrit les mesures et quitte
//   ... --auto                      un joueur automatique tient le clavier (pour les mesures)
//   ... --capture fichier.png       capture l'écran à la fin de la mesure
//   ... --avance 10700          seul : joue d'abord 10 700 pas d'un coup (voir la mi-temps, la fin)
//   ... --large                 le terrain entier au lieu de la caméra qui suit
//   ... --f3                        affiche le panneau des mesures dès le départ
//   ... --penalty 0                 commence par un penalty pour les Rouges (1 : pour les Bleus)
//   ... --manette "054c:0ce6/60 b1/64 -"   une fausse manette, sans matériel (manettes/Manettes.h)
//   JeuMeme menu --mesure 60        reste au menu (pour en capturer l'image)
//   JeuMeme menu --aide --mesure 60 la même chose, avec « Comment jouer » ouvert
#include "NKWindow/NKMain.h"
#include "NKCanvas/App/NkCanvasApp.h"
#include "NKEvent/NkKeyboardEvent.h"
#include "NKEvent/NkEventSystem.h"
#include "NKFileSystem/NkDirectory.h"
#include "NKFileSystem/NkFile.h"
#include "NKTime/NkChrono.h"
#include "NKTime/NkDate.h"
#include "NKTime/NkTimes.h"
#include "NKLogger/NkLog.h"

#include "../regles/Regles.h"
#include "../regles/Sauvegarde.h"
#include "../ia/Adversaire.h"
#include "../effet/Affichage.h"
#include "../effet/Guidage.h"
#include "../effet/Prediction.h"
#include "../effet/Reseau.h"
#include "../manettes/EcranManettes.h"
#include "../son/Son.h"
#include "../reseau/Transport.h"
#include "../reseau/Messages.h"
#include "../reseau/Codec.h"
#include "Animation.h"
#include "Dessin.h"
#include "Chargement.h"
#include "Seance.h"
#include "Statistiques.h"
#include "Ralenti.h"
#include "Camera.h"

NKENTSEU_DEFINE_APP_DATA(([]() {
    nkentseu::NkAppData d{};
    d.appName = "CALCIO";
    d.appVersion = "0.5.0";
    return d;
})());

using namespace nkentseu;
using namespace nkentseu::renderer;

namespace {

using match::i32;
using match::u32;

constexpr float64 DUREE_PAS = 1.0 / match::PAS_PAR_SECONDE;
constexpr i32 PAS_MAX_PAR_IMAGE = 5;           // si l'image a pris du retard, on ne rattrape pas plus
constexpr float32 DUREE_INSTANTANE = (float32)reseau::PAS_PAR_INSTANTANE / match::PAS_PAR_SECONDE;
constexpr float64 DELAI_CONNEXION_S = 10.0;
// NKNetwork ne déclare un pair perdu qu'après 10 s sans nouvelles (kNkTimeoutMs) : mesuré à
// 12 s en S4 (MESURES.md). En match, l'autre machine envoie 20 à 60 messages par seconde : trois
// secondes de silence, c'est qu'elle est tombée. On n'attend pas le moteur.
constexpr float32 DELAI_SILENCE_S = 3.f;
// S4 : seul ou hôte, la partie en cours est écrite toutes les 5 s de jeu (D21, FORMAT.md).
constexpr i32 PAS_ENTRE_SAUVEGARDES = 5 * match::PAS_PAR_SECONDE;

enum class Ecran { Chargement, Menu, Niveau, Adresse, Attente, Match, Fin };
enum class Mode { Seul, Hote, Invite };

// La plus petite fenêtre permise, bords compris : 854 x 480 pixels de jeu, les deux tiers de la
// taille normale. En dessous, le chrono et l'aide du bas ne se lisent plus.
constexpr uint32 LARGEUR_MIN = 870;
constexpr uint32 HAUTEUR_MIN = 519;

// Après un but, seul : on fête (la dernière image reste), puis on revoit le but.
enum class PhaseBut { Aucune, Fete, Ralenti };
constexpr float32 DUREE_FETE_S = 1.5f;
constexpr float32 ZOOM_JEU = 1.45f, ZOOM_RALENTI = 1.9f;
// Jusqu'où le décor existe, en millimètres : la caméra ne montre jamais plus loin.
constexpr float32 BORD_X = 22600.f, BORD_Y = 12600.f;

// Ce que le clavier demande. Déplacements, sprint, tir et passes : la touche est tenue ou non (la jauge
// se charge tant qu'on tient). Tacle et changer sont retenus jusqu'au pas suivant et ne jouent qu'une
// fois. `vu` : une pression brève entre deux pas n'est jamais perdue.
struct Clavier {
    effet::Clavier8 fleches;                  // deux touches ensemble : la diagonale (effet/Guidage.h)
    bool sprint = false;
    bool tir = false, passe = false, lob = false, tacle = false, changer = false;
    bool vuTir = false, vuPasse = false, vuLob = false;

    effet::Commande Lire() {
        effet::Commande e;
        const effet::Sens8 sens = fleches.Lire();
        e.dx = (signed char)sens.dx; e.dy = (signed char)sens.dy;
        e.tir = tir || vuTir; e.passe = passe || vuPasse; e.lob = lob || vuLob;
        e.tacle = tacle; e.changer = changer; e.sprint = sprint;
        vuTir = vuPasse = vuLob = tacle = changer = false;
        return e;
    }
    void Lacher() { *this = Clavier{}; }
    // Pendant une pause : une touche de geste ne doit pas partir à la reprise, mais une flèche tenue
    // reste tenue (le clavier ne la renverra pas).
    void OublierGestes() { vuTir = vuPasse = vuLob = tir = passe = lob = tacle = changer = false; }
};

// Un message à l'écran (« But ! », « Touche »...) qui s'efface au bout de quelques secondes.
struct Annonce {
    const char *texte = nullptr;
    NkString detail;
    float32 reste = 0.f;
    NkColor2D couleur = NkColor2D(255, 255, 255, 255);
};

// L'aller-retour mesuré par les pings de l'invité.
struct Latence {
    float64 somme = 0.0, pire = 0.0, derniere = -1.0;
    i32 nombre = 0;
    void Ajouter(float64 ms) { somme += ms; if (ms > pire) pire = ms; derniere = ms; ++nombre; }
    float64 Moyenne() const { return nombre ? somme / nombre : 0.0; }
};

// Interpolation entre deux positions entières de la logique.
float32 Entre(i32 a, i32 b, float32 t) { return (float32)a + (float32)(b - a) * t; }

class Calcio : public NkCanvasApp {
public:
    Calcio() {
        Config().title = "CALCIO — Le match du quartier";
        Config().width = (uint32)ecran::LARGEUR_ECRAN;
        Config().height = (uint32)ecran::HAUTEUR_ECRAN;
        Config().resizable = true;
        Config().clearColor = NkColor2D(30, 34, 38, 255);
        // DX11 par défaut sous Windows : c'est le moteur de rendu dont NKCanvas sait capturer
        // l'écran (--capture). La ligne de commande peut toujours en choisir un autre.
        Config().backend = NkGraphicsApi::NK_GFX_API_DX11;
    }

protected:
    // -----------------------------------------------------------------------------------------
    // Démarrage
    // -----------------------------------------------------------------------------------------
    NkOptional<int> OnCommandLine(const NkVector<NkString> &args) override {
        for (usize i = 1; i < args.Size(); ++i) {
            const NkString &a = args[i];
            if (a == "seul") { mDemande = 1; mModeDemande = Mode::Seul; }
            else if (a == "machine") {
                mDemande = 1; mModeDemande = Mode::Seul; mNiveau = 3;
                if (i + 1 < args.Size() && args[i + 1].CStr()[0] >= '1' && args[i + 1].CStr()[0] <= '5') mNiveau = args[++i].CStr()[0] - '0';
            }
            else if (a == "--taille" && i + 1 < args.Size()) {
                const char *t = args[++i].CStr();
                i32 *n = &mLargeurDepart;
                for (; *t; ++t) {
                    if (*t == 'x') n = &mHauteurDepart;
                    else if (*t >= '0' && *t <= '9' && *n < 10000) *n = *n * 10 + (*t - '0');
                }
            }
            else if (a == "hote") { mDemande = 1; mModeDemande = Mode::Hote; }
            else if (a == "invite") {
                mDemande = 1; mModeDemande = Mode::Invite;
                if (i + 1 < args.Size() && args[i + 1].CStr()[0] != '-') mAdresse = args[++i];
            }
            else if (a == "--mesure" && i + 1 < args.Size()) mImagesAMesurer = (i32)args[++i].ToInt32();
            else if (a == "menu") mDemande = 2;               // rester au menu (captures)
            else if (a == "--auto") mAuto = true;
            else if (a == "--penalty" && i + 1 < args.Size()) mPenaltyDEssai = (i32)args[++i].ToInt32();
            else if (a == "--manette" && i + 1 < args.Size()) { mManettes.Simuler(args[++i]); mTempsFixe = true; }
            else if (a == "--large") mVueLarge = true;
            else if (a == "--avance" && i + 1 < args.Size()) mAvance = (i32)args[++i].ToInt32();
            else if (a == "--f3") mAfficherMesures = true;
            else if (a == "--aide") mAide = true;             // ouvre « Comment jouer » (captures)
            else if (a == "--capture" && i + 1 < args.Size()) mCapture = args[++i];
        }
        if (mImagesAMesurer > 0 && !mDemande) { mDemande = 1; mModeDemande = Mode::Seul; }
        return NkOptional<int>();
    }

    bool OnInit() override {
        PreparerFenetre();
        mRacine = TrouverRacine();
        logger.Info("[CALCIO] Ressources lues depuis : {0}", mRacine.CStr());
        // La police d'abord (elle est dans le programme, c'est immédiat) : l'écran de chargement
        // peut écrire « Chargement… » pendant que le fil lit le reste.
        mDessin.ChargerPolice(*Target().GetRenderer());
        mSon.ChargerReglages((mRacine + "/reglages_son.txt").CStr());
        mSon.Demarrer();
        mManettes.Demarrer(mRacine);
        mChargement.Lancer(mRacine, mSon);
        mEcran = Ecran::Chargement;
        return true;
    }

    // Le jeu est dessiné pour 1280 x 720. Quand la fenêtre change, NKCanvas agrandit TOUT le jeu
    // sans le déformer, et complète par des bandes si les proportions diffèrent. Sans cela, le jeu
    // restait à sa taille de départ dans un coin de la grande fenêtre.
    void PreparerFenetre() {
        Target().GetRenderer2D().SetResizePolicy(NkResizePolicy::NK_FIT_LETTERBOX,
                                                 NkVec2f{ecran::LARGEUR_ECRAN, ecran::HAUTEUR_ECRAN});
        Window().ConfigData().minWidth = LARGEUR_MIN;      // lu par WM_GETMINMAXINFO
        Window().ConfigData().minHeight = HAUTEUR_MIN;
        if (mLargeurDepart > 0 && mHauteurDepart > 0) Window().SetSize((uint32)mLargeurDepart, (uint32)mHauteurDepart);
        // Pendant qu'on tire un bord de la fenêtre, Windows garde la main et la boucle du jeu
        // s'arrête. Le moteur rappelle cette fonction pendant ce temps : le jeu continue, et en
        // réseau l'autre joueur ne nous croit pas partis (DELAI_SILENCE_S).
        NkEvents().SetSizeMoveFrameCallback([](void *moi) { ((Calcio *)moi)->ImagePendantGlissement(); }, this);
    }

    void ImagePendantGlissement() {
        if (mDansGlissement) return;
        mDansGlissement = true;
        const math::NkVec2u t = Target().GetSize();
        if (t.x > 0 && t.y > 0) {
            if (t.x != mGlissement.x || t.y != mGlissement.y) { Target().OnResize(t.x, t.y); mGlissement = t; }
            float32 dt = (float32)(mChronoImage.Elapsed().ToMicroseconds() / 1000000.0);
            if (dt > .1f) dt = .1f;
            OnUpdate(dt);
            Target().Clear(Config().clearColor);
            OnRender(Target());
            Target().Display();
        }
        mDansGlissement = false;
    }

    // F11. Le moteur oublie la taille et la place d'avant en passant en plein écran : on les garde.
    void BasculerPleinEcran() {
        mPleinEcran = !mPleinEcran;
        if (mPleinEcran) {
            mTailleAvant = Window().GetSize();
            mPlaceAvant = Window().GetPosition();
            Window().SetFullscreen(true);
        } else {
            Window().SetFullscreen(false);
            Window().SetSize(mTailleAvant);
            Window().SetPosition(mPlaceAvant);
        }
    }

    void OnShutdown() override {
        NkEvents().SetSizeMoveFrameCallback(nullptr, nullptr);
        EcrireSeance();   // la fenêtre fermée en plein match : la fiche n'est pas perdue
        mTransport.Arreter();
        mChargement.Attendre();
        mSon.Arreter();
    }

    // -----------------------------------------------------------------------------------------
    // La boucle
    // -----------------------------------------------------------------------------------------
    void OnUpdate(float32 dt) override {
        // La mesure du temps d'image : la durée entre deux images, prise ici, à chaque image.
        const float64 periode = mChronoImage.Reset().ToMicroseconds();
        if (mImages > 0) {
            if (periode > (float64)mMesureImage.pire) mRangPire = mMesureImage.nombre;   // l'image n° (depuis le coup d'envoi)
            mMesureImage.Ajouter((long long)periode);
        }
        ++mImages;
        if (mTempsFixe) dt = 1.f / 60.f;      // un essai rejoue toujours pareil, même écran verrouillé
        if (mEcran != Ecran::Chargement) LireManettes(dt);

        switch (mEcran) {
            case Ecran::Chargement: MettreAJourChargement(); break;
            case Ecran::Menu:       mSon.Musique(true); mSon.Foule(false, 0, 0); break;
            case Ecran::Niveau:     break;
            case Ecran::Adresse:    break;
            case Ecran::Attente:    MettreAJourAttente(dt); break;
            case Ecran::Match:      MettreAJourMatch(dt); break;
            case Ecran::Fin:        MettreAJourMatch(dt); break;
        }
        if (mAnnonce.reste > 0.f) mAnnonce.reste -= dt;
        mTemps += dt;
        if (mJoie > 0.f) mJoie -= dt / 4.f;
        if (!Arrete() || mPhaseBut != PhaseBut::Aucune) mEffets.Avancer(dt);

        // Le débit, recalculé chaque seconde.
        mDepuisDebit += dt;
        if (mDepuisDebit >= 1.f) {
            const uint64 env = mTransport.OctetsEnvoyes(), rec = mTransport.OctetsRecus();
            mDebitEnvoi = (float32)(env - mEnvoyesAvant) / mDepuisDebit;
            mDebitRecu = (float32)(rec - mRecusAvant) / mDepuisDebit;
            mEnvoyesAvant = env; mRecusAvant = rec; mDepuisDebit = 0.f;
            if (mEcran == Ecran::Match && mMode != Mode::Seul && mDebitEnvoi > 0.f) {
                mSommeDebitEnvoi += mDebitEnvoi; mSommeDebitRecu += mDebitRecu; ++mSecondesDebit;
            }
        }

        // Mesure automatique : on écrit et on s'en va (la capture prend l'image présentée).
        if (mImagesAMesurer > 0 && mImages >= mImagesAMesurer && mEcran != Ecran::Chargement) {
            if (!mCapture.Empty()) Target().Capture(mCapture.CStr());
            EcrireMesures();
            Quit();
        }
    }

    void MettreAJourChargement() {
        // Le chargement fini, le jeu commence à l'image SUIVANTE : la longue image du
        // chargement ne compte pas dans les temps d'image du match.
        if (mChargementTermine) {
            if (mDemande == 1) Lancer(mModeDemande);
            else mEcran = Ecran::Menu;
            return;
        }
        if (!mChargement.Fini()) return;
        mChargement.Attendre();
        NkChrono envoi;
        mDessinPret = mDessin.Initialiser(*Target().GetRenderer(), mChargement.Images());
        // La police fabrique ses glyphes à la première demande de chaque taille : mesuré en S4,
        // la première image du match prenait 165 à 183 ms à cause de cela. On les fabrique ici,
        // pendant le chargement, pour toutes les tailles que le jeu emploie.
        static const uint32 tailles[] = {15, 16, 18, 20, 22, 24, 26, 28, 30, 34, 44, 48, 52, 72, 96};
        for (uint32 t : tailles)
            (void)mDessin.Largeur("ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz 0123456789 "
                                  "éèêëàâäîïôöùûüçÉÈÊÀÇ'·:;,.!?()/|+-%", t);
        mSon.MarquerPret();
        mManettes.Chercher();             // la fenêtre est ouverte : le moteur peut s'y attacher
        mDureeEnvoiMs = envoi.Elapsed().ToMilliseconds();
        logger.Info("[CALCIO] Chargement : {0} ms dans le fil, {1} ms d'envoi a la carte graphique, {2} sons.",
                    mChargement.DureeMs(), mDureeEnvoiMs, mChargement.SonsCharges());
        if (!mChargement.ToutCharge())
            Annoncer("Ressources incomplètes", NkColor2D(255, 120, 90, 255), "voir le journal");
        mChargementTermine = true;
    }

    void Lancer(Mode mode) {
        mMode = mode;
        mClavier.Lacher();
        mPad.Lacher();
        mCurseurPause = 0;
        mSon.Musique(false);
        if (mode == Mode::Seul) { DemarrerMatch(); return; }
        mDepuisAttente = 0.0;
        mEcran = Ecran::Attente;
        const bool ok = mode == Mode::Hote ? mTransport.Accueillir(reseau::PORT_CALCIO)
                                           : mTransport.Rejoindre(mAdresse.CStr(), reseau::PORT_CALCIO);
        //Le cas le plus courant chez l'hôte : le jeu est déjà ouvert une autre fois sur la machine
        if (!ok) RetourMenu(mode == Mode::Hote ? "Port déjà pris : le jeu est-il ouvert deux fois ?" : "Le réseau ne démarre pas");
    }

    void DemarrerMatch() {
        mMatch.Initialiser(2053u);
        mAvant = mMatch;
        const u32 graine = 2053u + (u32)mParties++;
        if (ContreMachine()) mAdversaire.Preparer(ia::LeNiveau(mNiveau), 1, graine);
        mPilote.Preparer(ia::LeNiveau(3), MonEquipe(), graine + 1u);       // --auto
        // Contre la machine, ses partenaires et son gardien suivent son niveau ; sinon, les deux équipes
        // ont exactement les mêmes.
        mJeu.qualite[0] = mJeu.qualite[1] = .75f;
        if (ContreMachine()) { mJeu.qualite[1] = (float32)ia::LeNiveau(mNiveau).qualite / 100.f; mJeu.plans[1] = ia::LePlan(mNiveau); }
        mJeu.dort[1] = mMode == Mode::Seul && mNiveau == 0;
        mJeu.aide[0] = mAideAuxCommandes; mJeu.aide[1] = true;
        mJeu.plans[MonEquipe()] = mPlan;
        mJeu.Preparer(mMatch, graine);
        // Un match laissé en plein milieu (fenêtre fermée, processus tué) reprend où il en était.
        // L'invité, lui, reçoit l'état de l'hôte. Les lancements de mesure et d'essai partent de zéro.
        const bool repris = mMode != Mode::Invite && mImagesAMesurer == 0 && mPenaltyDEssai < 0 && ReprendrePartie();
        if (mPenaltyDEssai == 0 || mPenaltyDEssai == 1) mJeu.AccorderPenalty(mMatch, mPenaltyDEssai);
        mAvant = mMatch;
        mDerniereInvite = mDerniereTouche = effet::Commande{};
        mJaugeInvite = effet::Jauge{};
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) mAnim[i] = ecran::Animateur{};
        mStats = ecran::Statistiques{};
        mRalenti.Vider();
        mEffets = ecran::Effets{};
        mPhaseBut = PhaseBut::Aucune;
        mPause = mMiTemps = mPlanOuvert = false;
        mJoie = 0.f;
        mTireur = -1;
        mAccumulateur = 0.0;
        mFile = reseau::FileEntrees{};
        mEnvoyes.Vider(); mRecusParNumero.Vider();   // Codec.h : les numéros repartent de 1
        mAccuse = 0;
        mPredicteur = effet::Predicteur{};
        mNumeroEntree = mNumeroInstantane = mDernierInstantane = mEntreeAppliquee = 0;
        mInstantanesRecus = 0;
        mDepuisInstantane = 0.f;
        mDepuisPing = 0.f;
        mDepuisMessage = 0.f;
        mLatence = Latence{};
        mFinDepuis = 0.f;
        mSeance = ecran::Seance{};
        mSeanceOuverte = true;
        mAide = false;
        // Les temps d'image se mesurent pendant le match : la création de la fenêtre et le
        // chargement ont leur propre mesure (chargement_fil_ms, envoi_gpu_ms).
        mMesureImage.Effacer();
        mEcran = Ecran::Match;
        Annoncer(repris ? "Partie reprise" : "Coup d'envoi", NkColor2D(255, 255, 255, 255));
        mSon.Jouer(son::Bruitage::Sifflet);
        if (mMode == Mode::Invite) EnvoyerPlan();
    }

    // -----------------------------------------------------------------------------------------
    // La partie en cours (S4, membre A) : le texte vient de regles/Sauvegarde.h, ici on ne fait
    // que le poser sur le disque. Écriture dans .tmp puis remplacement, comme les réglages du son :
    // un processus tué pendant l'écriture laisse l'ancienne partie, jamais un fichier à moitié écrit.
    // -----------------------------------------------------------------------------------------
    NkString CheminPartie() const { return mRacine + "/partie_en_cours.txt"; }

    void EnregistrerPartie() {
        char texte[match::TAILLE_SAUVEGARDE];
        if (match::EcrireSauvegarde(mMatch, texte, match::TAILLE_SAUVEGARDE) == 0) return;
        const NkString chemin = CheminPartie();
        const NkString temporaire = chemin + ".tmp";
        if (!NkFile::WriteAllText(temporaire.CStr(), texte)) {
            logger.Error("[Sauvegarde] Ecriture impossible : {0}", temporaire.CStr());
            return;
        }
        if (NkFile::Exists(chemin.CStr())) NkFile::Delete(chemin.CStr());
        NkFile::Move(temporaire.CStr(), chemin.CStr());
    }

    // Rend vrai si une partie inachevée a été relue dans mMatch. Si le processus a été tué entre
    // l'effacement de l'ancien fichier et le renommage, seul le .tmp existe : on le prend, l'empreinte
    // dit s'il est complet. Seul regles/ est sauvegardé : effet/ repart de corps arrêtés et d'un ballon
    // libre, le jeu continue là où il était, sans engagement (FORMAT.md).
    bool ReprendrePartie() {
        const NkString chemin = CheminPartie();
        const NkString temporaire = chemin + ".tmp";
        const char *source = NkFile::Exists(chemin.CStr()) ? chemin.CStr()
                           : NkFile::Exists(temporaire.CStr()) ? temporaire.CStr() : nullptr;
        if (!source) return false;
        const NkString texte = NkFile::ReadAllText(source);
        match::Match lu;
        if (!match::LireSauvegarde(texte.CStr(), lu) || lu.periode == match::Periode::Termine) {
            logger.Info("[Sauvegarde] {0} illisible ou match fini : nouveau match.", source);
            return false;
        }
        mMatch = lu;
        mJeu.reprise = effet::Reprise{};
        mJeu.porteur = mJeu.receveur = -1;
        mJeu.dansLesMains = false;
        logger.Info("[Sauvegarde] Partie reprise au pas {0}, score {1}-{2}.", mMatch.pas, mMatch.score[0], mMatch.score[1]);
        return true;
    }

    void EffacerPartie() {
        const NkString chemin = CheminPartie();
        const NkString temporaire = chemin + ".tmp";
        if (NkFile::Exists(chemin.CStr())) NkFile::Delete(chemin.CStr());
        if (NkFile::Exists(temporaire.CStr())) NkFile::Delete(temporaire.CStr());
    }

    void RetourMenu(const char *pourquoi) {
        EcrireSeance();
        mAide = mPause = mMiTemps = mPlanOuvert = false;
        mPhaseBut = PhaseBut::Aucune;
        mTransport.Arreter();
        mEcran = Ecran::Menu;
        mSon.Foule(false, 0, 0);
        if (pourquoi) Annoncer(pourquoi, NkColor2D(255, 150, 110, 255));
        if (mImagesAMesurer > 0) { EcrireMesures(); Quit(); }
    }

    void MettreAJourAttente(float32 dt) {
        mDepuisAttente += dt;
        const reseau::EtatLien etat = mTransport.Etat();
        if (etat == reseau::EtatLien::Echec || etat == reseau::EtatLien::Perdu) {
            RetourMenu(mMode == Mode::Hote ? "Impossible d'ouvrir la partie" : "Hôte introuvable");
            return;
        }
        if (mMode == Mode::Hote && etat == reseau::EtatLien::Connecte) {
            reseau::MessageBienvenue b;
            u8 octets[16];
            const i32 n = reseau::EcrireBienvenue(b, octets, 16);
            mTransport.Envoyer(octets, n, true);
            DemarrerMatch();
            return;
        }
        if (mMode == Mode::Invite) {
            // On attend le message de bienvenue de l'hôte avant de jouer.
            TraiterMessages();
            if (mEcran != Ecran::Attente) return;
            if (mDepuisAttente > DELAI_CONNEXION_S) RetourMenu("Hôte introuvable");
        }
    }

    // -----------------------------------------------------------------------------------------
    // Le match
    // -----------------------------------------------------------------------------------------
    void MettreAJourMatch(float32 dt) {
        if (mMode != Mode::Seul) {
            const reseau::EtatLien etat = mTransport.Etat();
            if (etat == reseau::EtatLien::Perdu || etat == reseau::EtatLien::Echec) {
                RetourMenu(mMode == Mode::Hote ? "L'invité est parti" : "L'hôte est parti");
                return;
            }
            // Le temps s'ajoute AVANT la lecture : si la fenêtre a gelé (on la déplace), les
            // messages arrivés pendant ce temps remettent le compteur à zéro.
            mDepuisMessage += dt;
            TraiterMessages();
            if (mEcran == Ecran::Menu) return;
            if (mDepuisMessage > DELAI_SILENCE_S) {
                RetourMenu(mMode == Mode::Hote ? "L'invité ne répond plus" : "L'hôte ne répond plus");
                return;
            }
        }

        // Seul, « Comment jouer » arrête le jeu le temps de lire. À deux, non : l'autre joue.
        if (Arrete()) {
            mAccumulateur = 0.0;
            mClavier.OublierGestes();
            if (!mAide && !mPause && !mPlanOuvert) AvancerMiseEnScene(dt);
            return;
        }

        // --avance : le joueur automatique joue le début du match sans rien montrer.
        for (; mAvance > 0 && mMode == Mode::Seul; --mAvance) {
            PasHote();
            if (mPhaseBut != PhaseBut::Aucune) { mJeu.Placer(mMatch); mPhaseBut = PhaseBut::Aucune; }
            mMiTemps = false;
            mAnnonce.reste = 0.f;
        }

        // Les pas fixes : autant que le temps écoulé le demande, jamais plus de cinq d'un coup.
        mAccumulateur += dt;
        i32 pas = 0;
        while (mAccumulateur >= DUREE_PAS && pas < PAS_MAX_PAR_IMAGE) {
            if (mMode == Mode::Invite) PasInvite(); else PasHote();
            mAccumulateur -= DUREE_PAS;
            ++pas;
            if (Arrete()) { mAccumulateur = 0.0; break; }     // but ou mi-temps : la scène commence
        }
        if (pas == PAS_MAX_PAR_IMAGE) mAccumulateur = 0.0;   // l'image a calé : on ne court pas après

        if (mMode == Mode::Invite) {
            mDepuisInstantane += dt;
            // La correction de la prédiction s'efface en douceur (un tiers par image à 60 Hz).
            mCorrectionX *= .7f; mCorrectionY *= .7f;
            mDepuisPing += dt;
            if (mDepuisPing >= 1.f) { EnvoyerPing(); mDepuisPing = 0.f; }
        }

        mSon.Foule(mEcran == Ecran::Match, mMatch.ballon.x, mMatch.ballon.y);
        if (mMatch.periode == match::Periode::Termine) {
            mEcran = Ecran::Fin;
            EcrireSeance();
            mFinDepuis += dt;
        }
    }

    // Seul, on peut arrêter le temps : pause, mi-temps, but à revoir. À deux, jamais : l'autre joue.
    bool Arrete() const {
        return mMode == Mode::Seul && (mAide || mPause || mPlanOuvert || mMiTemps || mPhaseBut != PhaseBut::Aucune);
    }

    void AvancerMiseEnScene(float32 dt) {
        mDepuisScene += dt;
        if (mPhaseBut == PhaseBut::Fete) {
            if (mDepuisScene >= DUREE_FETE_S) { mPhaseBut = PhaseBut::Ralenti; mRalenti.Rembobiner(); mDepuisScene = 0.f; }
        } else if (mPhaseBut == PhaseBut::Ralenti) {
            if (!mRalenti.Avancer(dt)) FinDuRalenti();
        } else if (mMiTemps && mAuto && mDepuisScene > 3.f) mMiTemps = false;
    }
    void FinDuRalenti() {
        mPhaseBut = PhaseBut::Aucune;
        mDepuisScene = 0.f;
        mJeu.Placer(mMatch);          // pendant le ralenti, tout le monde est revenu dans son camp
        mAvant = mMatch;
        mRalenti.Vider();
        mAnnonce.reste = 0.f;
    }

    // Ce que l'écran garde d'un pas : le cliché du ralenti, la traînée, les statistiques. `but` : il y a
    // eu but à ce pas ; la logique a déjà remis le ballon au centre, on le garde dans le but.
    void ApresPas(const match::Match &m, const match::Evenement *but) {
        ecran::Cliche c;
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            c.x[i] = m.joueurs[i].x; c.y[i] = m.joueurs[i].y;
            c.image[i] = mAnim[i].ImageCourante(m.joueurs[i].direction);
        }
        c.bx = but ? but->x : m.ballon.x; c.by = but ? but->y : m.ballon.y; c.bz = but ? 0 : m.ballon.z;
        mRalenti.Noter(c);
        mEffets.Trainee(m.ballon);
        mStats.Relever(m);
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {        // la poussière de ceux qui sprintent ou glissent
            const match::Footballeur &f = m.joueurs[i];
            const bool vite = f.vx * f.vx + f.vy * f.vy > 112 * 112;
            if (vite && (m.pas + i * 3) % (f.action == match::Action::Tacle ? 3 : 9) == 0) mEffets.Emettre((float32)f.x, (float32)f.y + 300.f, 500.f, .35f, 150.f, 0);
        }
    }

    // Ce que demande le joueur de cette machine (ou le pilote des mesures, avec --auto).
    effet::Commande MaCommande() {
        effet::Commande c = mClavier.Lire();
        const effet::Commande p = mPad.Lire();             // clavier et manette ensemble
        if (p.dx || p.dy) { c.dx = p.dx; c.dy = p.dy; }
        c.tir |= p.tir; c.passe |= p.passe; c.lob |= p.lob; c.tacle |= p.tacle; c.changer |= p.changer; c.sprint |= p.sprint;
        if (mAuto) c = mPilote.Jouer(mMatch, mJeu);
        if (mSeanceOuverte) {        // la fiche compte les pressions, pas les pas où la touche est tenue
            match::Entree e = c;
            e.tir = c.tir && !mDerniereTouche.tir;
            e.passe = (c.passe && !mDerniereTouche.passe) || (c.lob && !mDerniereTouche.lob);
            mSeance.Entree(e);
        }
        mDerniereTouche = c;
        return c;
    }

    // L'entrée de l'invité. Un message en retard ne veut pas dire qu'il a lâché la touche de tir.
    effet::Commande CommandeInvite() {
        effet::Commande c = mFile.Prendre();
        if (mFile.manque) { c = mDerniereInvite; c.tacle = c.changer = false; }
        else { c.sprint = mFile.plusPris & 1; c.lob = (mFile.plusPris & 2) != 0; }
        mDerniereInvite = c;
        return c;
    }

    // Les bruits que regles/ ne signale pas : poteau, arrêt, choc, contrôle.
    void EcouterJeu(i32 porteurAvant) {
        if (mAvance > 0) return;
        if (mDepuisChoc < 1000) ++mDepuisChoc;
        if (mJeu.poteau) { mManettes.Vibrer(.8f, .5f, .3f); mSon.Jouer(son::Bruitage::Frappe, .9f); Annoncer("Poteau !", NkColor2D(255, 255, 255, 255)); }
        if (mJeu.arret) { mSon.Jouer(son::Bruitage::Passe, .9f); Annoncer("Arrêt !", NkColor2D(240, 200, 60, 255), effet::LaFiche(effet::LeGardien(mMatch.dernierTouche == 1 ? 1 : 0)).nom); }
        if (mJeu.choc && mDepuisChoc > 25) {
            mSon.Jouer(son::Bruitage::Tacle, .3f);
            mEffets.Poussiere(mJeu.lieuChoc.x, mJeu.lieuChoc.y, 5);
            mDepuisChoc = 0;
            mManettes.Vibrer(.3f, .1f, .12f);
        }
        if (mJeu.porteur >= 0 && porteurAvant != mJeu.porteur) mSon.Jouer(son::Bruitage::Passe, .25f);
    }

    void EnvoyerPlan() {
        u8 octets[8];
        const i32 n = effet::EcrirePlan(mPlan, octets, 8);
        mTransport.Envoyer(octets, n, true);
    }

    // Seul ou hôte : cette machine fait avancer la logique.
    void PasHote() {
        const bool fini = mMatch.periode == match::Periode::Termine;
        mAvant = mMatch;
        effet::Commande commandes[2];
        commandes[0] = MaCommande();
        if (mMode == Mode::Hote) commandes[1] = CommandeInvite();
        else if (ContreMachine()) commandes[1] = mAdversaire.Jouer(mMatch, mJeu);
        const i32 porteurAvant = mJeu.porteur;
        mJeu.Pas(mMatch, commandes);
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) mAnim[i].Pas(mMatch.joueurs[i].action);
        if (!fini) EcouterJeu(porteurAvant);
        if (!fini) {
            const match::Evenement *but = nullptr;
            for (i32 i = 0; i < mMatch.nbEvenements; ++i) if (mMatch.evenements[i].type == match::TypeEvenement::But) but = &mMatch.evenements[i];
            ApresPas(mMatch, but);
        }
        ApresEvenements(mMatch.evenements, mMatch.nbEvenements);
        if (mImagesAMesurer == 0 && mPenaltyDEssai < 0) {
            if (mMatch.periode == match::Periode::Termine) {
                if (!fini) EffacerPartie();                       // match fini : rien à reprendre
            } else if (mMatch.pas % PAS_ENTRE_SAUVEGARDES == 0) {
                EnregistrerPartie();
            }
        }

        if (mMode == Mode::Hote) {
            u8 octets[reseau::TAILLE_MAX_MESSAGE];
            if (mMatch.nbEvenements > 0) {
                const i32 n = reseau::EcrireEvenements((u32)mMatch.pas, mMatch.evenements, mMatch.nbEvenements,
                                                       octets, reseau::TAILLE_MAX_MESSAGE);
                mTransport.Envoyer(octets, n, true);
            }
            if (mMatch.pas % effet::PAS_PAR_ETAT == 0) {
                const i32 n = effet::EcrireEtat(mJeu, octets, reseau::TAILLE_MAX_MESSAGE);
                mTransport.Envoyer(octets, n, false);
            }
            if (mMatch.pas % reseau::PAS_PAR_INSTANTANE == 0) {
                // Delta depuis le dernier instantané que l'invité a acquitté, ou complet s'il n'y en a pas (D23).
                const i32 n = reseau::EcrireInstantaneAuMieux(mMatch, ++mNumeroInstantane, mFile.dernierApplique, mAccuse,
                                                              mEnvoyes, octets, reseau::TAILLE_MAX_MESSAGE);
                mTransport.Envoyer(octets, n, false);
            }
        }
    }

    // Invité : il envoie son entrée et la prédit ; l'état, lui, vient de l'hôte.
    void PasInvite() {
        const effet::Commande e = MaCommande();
        // Sa jauge se charge ici aussi, pour l'afficher sans attendre l'hôte (qui, lui, décide).
        const effet::Frappe f = e.tir ? effet::Frappe::Tir : e.lob ? effet::Frappe::Lob : e.passe ? effet::Frappe::Passe : effet::Frappe::Aucune;
        if (f == effet::Frappe::Aucune || f != mJaugeInvite.frappe) mJaugeInvite = effet::Jauge{};
        mJaugeInvite.frappe = f;
        if (f != effet::Frappe::Aucune) mJaugeInvite.force = effet::Borne(mJaugeInvite.force + (f == effet::Frappe::Tir ? 1.f / 54.f : 1.f / 44.f), 0.f, 1.f);
        ++mNumeroEntree;
        mPredicteur.Noter(mNumeroEntree, e);
        for (i32 k = reseau::ENTREES_PAR_MESSAGE - 1; k > 0; --k) mDernieres[k] = mDernieres[k - 1];
        mDernieres[0] = e;

        reseau::MessageEntrees m;
        m.dernierNumero = mNumeroEntree;
        m.instantaneRecu = mDernierInstantane;
        m.nombre = (i32)(mNumeroEntree < (u32)reseau::ENTREES_PAR_MESSAGE ? mNumeroEntree : (u32)reseau::ENTREES_PAR_MESSAGE);
        for (i32 k = 0; k < m.nombre; ++k) {
            m.entrees[k] = mDernieres[k];
            m.plus[k] = (u8)((mDernieres[k].sprint ? 1 : 0) | (mDernieres[k].lob ? 2 : 0));
        }
        u8 octets[64];
        const i32 n = reseau::EcrireEntrees(m, octets, 64);
        mTransport.Envoyer(octets, n, false);
    }

    void EnvoyerPing() {
        u8 octets[16];
        const u32 heure = (u32)(mHorloge.Elapsed().ToMicroseconds());
        const i32 n = reseau::EcrirePing(reseau::TypeMessage::Ping, ++mNumeroPing, heure, octets, 16);
        mTransport.Envoyer(octets, n, false);
    }

    void TraiterMessages() {
        mTransport.Recevoir(mRecus);
        if (!mRecus.Empty()) mDepuisMessage = 0.f;
        for (usize i = 0; i < mRecus.Size(); ++i) {
            const reseau::Paquet &p = mRecus[i];
            const u32 type = reseau::TypeDe(p.octets, p.taille);
            if (mMode == Mode::Hote) {
                if (type == (u32)reseau::TypeMessage::Plan) {
                    effet::LirePlan(p.octets, p.taille, mJeu.plans[1]);
                } else if (type == (u32)reseau::TypeMessage::Entrees) {
                    reseau::MessageEntrees m;
                    if (reseau::LireEntrees(p.octets, p.taille, m)) {
                        mFile.Recevoir(m);
                        if (m.instantaneRecu > mAccuse && m.instantaneRecu <= mNumeroInstantane) mAccuse = m.instantaneRecu;   // la référence du delta
                    }
                } else if (type == (u32)reseau::TypeMessage::Ping) {
                    // On renvoie le ping tel quel, en pong : l'invité mesure seul l'aller-retour.
                    u32 numero, heure;
                    if (reseau::LirePing(p.octets, p.taille, reseau::TypeMessage::Ping, numero, heure)) {
                        u8 octets[16];
                        const i32 n = reseau::EcrirePing(reseau::TypeMessage::Pong, numero, heure, octets, 16);
                        mTransport.Envoyer(octets, n, false);
                    }
                }
                continue;
            }
            // Invité.
            if (type == (u32)reseau::TypeMessage::Bienvenue) {
                reseau::MessageBienvenue b;
                if (!reseau::LireBienvenue(p.octets, p.taille, b) || b.version != reseau::VERSION_PROTOCOLE) {
                    RetourMenu("Versions différentes : mettez le jeu à jour");
                    return;
                }
                if (mEcran == Ecran::Attente) DemarrerMatch();
            } else if ((type == (u32)reseau::TypeMessage::Instantane || type == (u32)reseau::TypeMessage::InstantaneDelta)
                       && mEcran != Ecran::Attente) {
                RecevoirInstantane(p);
            } else if (type == (u32)reseau::TypeMessage::Evenements && mEcran != Ecran::Attente) {
                match::Evenement ev[match::MAX_EVENEMENTS];
                i32 nombre = 0; u32 pasEv = 0;
                if (reseau::LireEvenements(p.octets, p.taille, pasEv, ev, nombre)) {
                    LancerGestes(ev, nombre);
                    ApresEvenements(ev, nombre);
                }
            } else if (type == (u32)reseau::TypeMessage::Etat && mEcran != Ecran::Attente) {
                const i32 a0 = mJeu.arrets[0], a1 = mJeu.arrets[1];
                if (effet::LireEtat(p.octets, p.taille, mJeu) && (mJeu.arrets[0] != a0 || mJeu.arrets[1] != a1))
                    Annoncer("Arrêt !", NkColor2D(240, 200, 60, 255), effet::LaFiche(effet::LeGardien(mJeu.arrets[1] != a1 ? 1 : 0)).nom);
            } else if (type == (u32)reseau::TypeMessage::Pong) {
                u32 numero, heure;
                if (reseau::LirePing(p.octets, p.taille, reseau::TypeMessage::Pong, numero, heure)) {
                    const u32 maintenant = (u32)(mHorloge.Elapsed().ToMicroseconds());
                    mLatence.Ajouter((float64)(maintenant - heure) / 1000.0);
                }
            }
        }
    }

    match::Footballeur Predit(const match::Footballeur &f, i32 i) const {
        return mPredicteur.Predire(f, i, mEntreeAppliquee, mJeu.corps[i].endurance, mJeu.porteur == i, mJeu.reprise.equipe == 1);
    }

    void RecevoirInstantane(const reseau::Paquet &p) {
        match::Match recu = mMatch;
        u32 numero = 0, appliquee = 0;
        if (!reseau::LireInstantaneAuMieux(p.octets, p.taille, mRecusParNumero, recu, numero, appliquee)) return;
        if (numero <= mDernierInstantane) return;   // en retard ou en double : déjà dépassé
        ++mInstantanesRecus;

        // Ce que l'invité voyait de son footballeur juste avant, pour adoucir la correction.
        const i32 moi = mMatch.actif[1];
        const match::Footballeur avant = Predit(mMatch.joueurs[moi], moi);

        // Les animations avancent d'autant de pas que l'hôte en a joué depuis l'instantané d'avant.
        i32 pas = recu.pas - mMatch.pas;
        if (pas < 0) pas = 0;
        if (pas > 30) pas = 30;
        for (i32 k = 0; k < pas; ++k)
            for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) mAnim[i].Pas(recu.joueurs[i].action);

        const bool fini = recu.periode == match::Periode::Termine;
        mAvant = mMatch;
        mMatch = recu;
        if (!fini) ApresPas(mMatch, nullptr);
        mDernierInstantane = numero;
        mEntreeAppliquee = appliquee;
        mDepuisInstantane = 0.f;

        if (recu.actif[1] == moi) {
            const match::Footballeur apres = Predit(mMatch.joueurs[moi], moi);
            mCorrectionX += (float32)(avant.x - apres.x);
            mCorrectionY += (float32)(avant.y - apres.y);
            // Un grand saut (touche, coup franc) se prend tout de suite : glisser serait faux.
            if (mCorrectionX * mCorrectionX + mCorrectionY * mCorrectionY > 1500.f * 1500.f) mCorrectionX = mCorrectionY = 0.f;
        } else {
            mCorrectionX = mCorrectionY = 0.f;
        }
    }

    // L'invité ne voit qu'un instantané sur trois pas : une frappe d'un seul pas peut tomber
    // entre deux. Les événements, eux, arrivent tous (canal fiable) : on lance le geste du
    // footballeur qui se trouve à l'endroit de l'événement.
    void LancerGestes(const match::Evenement *ev, i32 nombre) {
        for (i32 k = 0; k < nombre; ++k) {
            ecran::Geste g;
            match::Action a;
            switch (ev[k].type) {
                case match::TypeEvenement::Frappe:
                case match::TypeEvenement::Passe: g = ecran::Geste::Frappe; a = match::Action::Frappe; break;
                case match::TypeEvenement::Tacle: g = ecran::Geste::Tacle; a = match::Action::Tacle; break;
                case match::TypeEvenement::Faute: g = ecran::Geste::Chute; a = match::Action::Chute; break;
                default: continue;
            }
            i32 meilleur = -1; long long dmin = 0;
            for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
                if (mMatch.joueurs[i].equipe != ev[k].equipe) continue;
                const long long dx = mMatch.joueurs[i].x - ev[k].x, dy = mMatch.joueurs[i].y - ev[k].y;
                const long long d = dx * dx + dy * dy;
                if (meilleur < 0 || d < dmin) { meilleur = i; dmin = d; }
            }
            if (meilleur >= 0) mAnim[meilleur].Lancer(g, a);
        }
    }

    // Ce qui suit les événements d'un pas, sur toutes les machines : les sons et les annonces.
    void ApresEvenements(const match::Evenement *ev, i32 nombre) {
        if (mAvance == 0) mSon.JouerEvenements(ev, nombre);
        if (mSeanceOuverte) mSeance.Evenements(ev, nombre, mMode == Mode::Invite ? 1 : 0);
        for (i32 i = 0; i < nombre; ++i) {
            const match::Evenement &e = ev[i];
            mStats.Evenement(e);
            MettreEnScene(e);
            const NkColor2D c = e.equipe >= 0 ? ecran::CouleurEquipe(e.equipe) : NkColor2D(255, 255, 255, 255);
            switch (e.type) {
                case match::TypeEvenement::But:         Annoncer("BUT !", c, DetailBut(e.equipe).CStr()); break;
                case match::TypeEvenement::Faute:
                    Annoncer(effet::Jeu::EstPenalty(mMatch, e.equipe, e.x, e.y) && !mJeu.dort[e.equipe] ? "Penalty !" : "Coup franc", c, ecran::NomEquipe(e.equipe));
                    break;
                case match::TypeEvenement::Touche:      Annoncer("Touche", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::Corner:      Annoncer("Corner", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::SortieDeBut: Annoncer("Sortie de but", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::MiTemps:     Annoncer("Mi-temps", NkColor2D(255, 255, 255, 255), "changement de côté"); break;
                case match::TypeEvenement::FinDuMatch:  Annoncer("Fin du match", NkColor2D(255, 255, 255, 255)); break;
                default: break;
            }
        }
    }

    void MettreEnScene(const match::Evenement &e) {
        const float32 x = (float32)e.x, y = (float32)e.y;
        switch (e.type) {
            case match::TypeEvenement::Frappe:
                mEffets.Poussiere(x, y, 7);
                if (e.equipe == MonEquipe() && mAvance == 0) mManettes.Vibrer(.35f, .3f, .12f);
                mTireur = mMatch.actif[e.equipe];
                break;
            case match::TypeEvenement::Passe: mTireur = mMatch.actif[e.equipe]; break;
            case match::TypeEvenement::Tacle: mEffets.Poussiere(x, y, 12); break;
            case match::TypeEvenement::Faute: mEffets.Poussiere(x, y, 16); break;
            case match::TypeEvenement::But:
                mEffets.Confettis(x * .93f, y);
                mJoie = 1.f;
                if (mAvance == 0) mManettes.Vibrer(1.f, .7f, .6f);
                logger.Info("[CALCIO] But, image {0}, score {1} - {2}", mImages, mMatch.score[0], mMatch.score[1]);
                if (mMode == Mode::Seul && mMatch.periode != match::Periode::Termine) { mPhaseBut = PhaseBut::Fete; mDepuisScene = 0.f; }
                break;
            case match::TypeEvenement::MiTemps:
                if (mPhaseBut == PhaseBut::Aucune) mRalenti.Vider();
                if (mMode == Mode::Seul) { mMiTemps = true; mDepuisScene = 0.f; }
                break;
            default: break;
        }
    }

    // Le nom du buteur : celui qui a joué le ballon en dernier.
    NkString DetailBut(i32 equipe) const {
        if (mTireur < 0) return ecran::NomEquipe(equipe);
        const effet::Fiche &f = effet::LaFiche(mTireur);
        if (mTireur / match::JOUEURS_PAR_EQUIPE != equipe) return NkString::Format("contre son camp : %d  %s", f.numero, f.nom);
        return NkString::Format("%d  %s", f.numero, f.nom);
    }

    void Annoncer(const char *texte, const NkColor2D &c, const char *detail = nullptr) {
        mAnnonce.texte = texte;
        mAnnonce.detail = detail ? detail : "";
        mAnnonce.couleur = c;
        mAnnonce.reste = 2.5f;
    }

    // -----------------------------------------------------------------------------------------
    // Les entrées
    // -----------------------------------------------------------------------------------------
    bool OnEvent(const NkEvent &event) override {
        if (const NkKeyPressEvent *k = event.As<NkKeyPressEvent>()) { mAvecManette = false; Touche(k->GetKey(), true); return true; }
        if (const NkKeyReleaseEvent *k = event.As<NkKeyReleaseEvent>()) { Touche(k->GetKey(), false); return true; }
        if (const NkTextInputEvent *t = event.As<NkTextInputEvent>()) {
            // Le « 3 » qui ouvre cet écran arrive aussi comme texte : sans ce délai, il s'ajoutait
            // à l'adresse (127.0.0.1 devenait 127.0.0.13).
            if (mEcran == Ecran::Adresse && mImages - mOuvertureAdresse > 2) {
                const uint32 c = t->GetCodepoint();
                const bool permis = (c >= '0' && c <= '9') || c == '.' || c == '-' ||
                                    (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
                if (permis && mAdresse.Length() < 40) mAdresse += (char)c;
            }
            return true;
        }
        return false;
    }

    bool ContreMachine() const { return mMode == Mode::Seul && mNiveau > 0; }

    // -----------------------------------------------------------------------------------------
    // Les manettes (manettes/) : en jeu elles commandent, ailleurs elles font Entrée, Échap et les flèches.
    // -----------------------------------------------------------------------------------------
    void OnPause() override { mDevant = false; }
    void OnResume() override { mDevant = true; }

    bool EnJeu() const { return mEcran == Ecran::Match && !mAide && !mPause && !mPlanOuvert && !mMiTemps && mPhaseBut == PhaseBut::Aucune; }
    // Un écran où les flèches choisissent.
    bool EnMenu() const {
        return !mAide && !mPlanOuvert && (mEcran == Ecran::Menu || mEcran == Ecran::Niveau || mEcran == Ecran::Adresse || (mEcran == Ecran::Match && mPause));
    }

    void LireManettes(float32 dt) {
        mManettes.AvancerScenario();
        mManettes.Lire(dt, mDevant);
        if (mManettes.Touchee()) mAvecManette = true;
        if (mManettes.Branchee() >= 0) {
            mManettePerdue = false;
            Annoncer("Manette branchée", NkColor2D(110, 210, 120, 255), mManettes.NomManette(mManettes.Branchee()).CStr());
        }
        if (mManettes.Debranchee() >= 0 && mManettes.Active() < 0) {
            Annoncer("Manette débranchée", NkColor2D(255, 150, 110, 255));
            if (mAvecManette && mEcran == Ecran::Match) { mManettePerdue = true; if (mMode == Mode::Seul) { mPause = true; mCurseurPause = 0; } }
            mAvecManette = false;
        }
        // Aucune manette : on en cherche une toutes les deux secondes, mais jamais pendant que ça joue.
        const bool calme = mEcran == Ecran::Menu || mEcran == Ecran::Niveau || (mEcran == Ecran::Match && mPause && mMode == Mode::Seul);
        if (mManettes.Active() < 0 && calme && mDevant && (mDepuisRecherche += dt) > 2.f) { mManettes.Chercher(); mDepuisRecherche = 0.f; }

        if (mEcranManettes.Ouvert()) { mPad.Lacher(); mEcranManettes.Avancer(dt, mManettes); }
        else if (EnJeu()) ManetteEnJeu();
        else { mPad.Lacher(); ManetteAuMenu(dt); }
    }

    void ManetteEnJeu() {
        using manettes::Action;
        const i32 dx = mManettes.Dx(), dy = mManettes.Dy();
        mPad.fleches.Touche({-1, 0}, dx < 0); mPad.fleches.Touche({1, 0}, dx > 0);
        mPad.fleches.Touche({0, -1}, dy < 0); mPad.fleches.Touche({0, 1}, dy > 0);
        mPad.sprint = mManettes.Tient(Action::Sprint);
        auto frappe = [&](Action a, bool &tenue, bool &vue) {
            if (mManettes.Appuie(a)) tenue = vue = true;
            else if (!mManettes.Tient(a)) tenue = false;
        };
        frappe(Action::Tir, mPad.tir, mPad.vuTir);
        frappe(Action::Passe, mPad.passe, mPad.vuPasse);
        // Rond : centre quand on attaque, tacle quand l'autre équipe a le ballon.
        const bool ilsOntLeBallon = mJeu.porteur >= 0 && mJeu.porteur / match::JOUEURS_PAR_EQUIPE != MonEquipe();
        if (mManettes.Appuie(Action::PasseHaute) && ilsOntLeBallon) mPad.tacle = true;
        else frappe(Action::PasseHaute, mPad.lob, mPad.vuLob);
        if (mManettes.Appuie(Action::Tacle)) mPad.tacle = true;
        if (mManettes.Appuie(Action::Changer)) mPad.changer = true;
        if (mManettes.Appuie(Action::Camera)) mVueLarge = !mVueLarge;
        if (mManettes.Appuie(Action::Attaque)) ConsigneRapide(1);
        if (mManettes.Appuie(Action::Defense)) ConsigneRapide(2);
        if (mManettes.Appuie(Action::Plan)) OuvrirPlan();
        else if (mManettes.Appuie(Action::Pause)) { mPause = true; mCurseurPause = 0; }
    }

    void ManetteAuMenu(float32 dt) {
        using manettes::Bouton;
        const i32 y = mManettes.Dy(), x = y ? 0 : mManettes.Dx();
        if (!x && !y) mRepetition = 0.f;
        else if ((EnMenu() || mPlanOuvert) && (mRepetition <= 0.f || (mRepetition -= dt) <= 0.f)) {
            mRepetition = mRepetition == 0.f ? .4f : .13f;           // une direction tenue se répète
            Touche(y < 0 ? NkKey::NK_UP : y > 0 ? NkKey::NK_DOWN : x < 0 ? NkKey::NK_LEFT : NkKey::NK_RIGHT, true);
        }
        const bool match = mEcran == Ecran::Match, scene = match && !mPause && !mAide && !mPlanOuvert;      // but à revoir, mi-temps
        if (mManettes.Appuie(manettes::Action::Plan) && (mPlanOuvert || mEcran == Ecran::Niveau || match)) Touche(NkKey::NK_P, true);
        else if (mManettes.Appuie(Bouton::Bas)) Touche(NkKey::NK_ENTER, true);
        else if (mManettes.Appuie(Bouton::Start)) Touche(match || mAide || mPlanOuvert ? NkKey::NK_ESCAPE : NkKey::NK_ENTER, true);
        else if (mManettes.Appuie(Bouton::Droite)) {
            if (scene || mEcran == Ecran::Fin) Touche(NkKey::NK_ENTER, true);
            else if (mEcran != Ecran::Menu || mAide) Touche(NkKey::NK_ESCAPE, true);      // au menu, Rond ne ferme pas le jeu
        }
    }

    // Le nom du bouton pour valider ou revenir : celui de la manette si on joue avec.
    NkString Valider() { return mAvecManette ? mManettes.NomDe(manettes::Bouton::Bas) : NkString("Entrée"); }
    NkString Revenir() { return mAvecManette ? mManettes.NomDe(manettes::Bouton::Droite) : NkString("Échap"); }

    void OuvrirManettes() { mClavier.Lacher(); mEcranManettes.Ouvrir(); }

    // Les flèches et Entrée dans les menus. Vrai si la touche a servi.
    bool Naviguer(NkKey t) {
        const bool haut = t == NkKey::NK_UP, bas = t == NkKey::NK_DOWN, entree = t == NkKey::NK_ENTER || t == NkKey::NK_NUMPAD_ENTER;
        const i32 pas = bas ? 1 : -1;
        if (mEcran == Ecran::Adresse) {          // sans clavier : haut et bas changent le dernier signe, droite en ajoute un
            static const char signes[] = "0123456789.";
            const i32 n = (i32)mAdresse.Length();
            if (t == NkKey::NK_LEFT && n > 0) mAdresse = NkString(mAdresse.CStr(), (usize)n - 1);
            else if (t == NkKey::NK_RIGHT && n < 40) mAdresse += '0';
            else if ((haut || bas) && n > 0) {
                i32 k = 0;
                while (k < 10 && signes[k] != mAdresse.CStr()[n - 1]) ++k;
                mAdresse = NkString(mAdresse.CStr(), (usize)n - 1) + NkString(&signes[(k + (haut ? 1 : 10)) % 11], 1);
            }
            else return false;
            return true;
        }
        if (!haut && !bas && !entree) return t == NkKey::NK_LEFT || t == NkKey::NK_RIGHT;
        if (mEcran == Ecran::Menu) { if (entree) ChoisirMenu(mCurseur); else mCurseur = (mCurseur + pas + NB_MENU) % NB_MENU; }
        else if (mEcran == Ecran::Niveau) {
            if (entree) { mNiveau = mCurseurNiveau; Lancer(Mode::Seul); }
            else mCurseurNiveau = (mCurseurNiveau + pas + ia::NB_NIVEAUX + 1) % (ia::NB_NIVEAUX + 1);
        }
        else if (entree) ChoisirPause(mCurseurPause);
        else do mCurseurPause = (mCurseurPause + pas + NB_PAUSE) % NB_PAUSE; while (!PausePermise(mCurseurPause));
        return true;
    }

    static constexpr i32 NB_MENU = 6, NB_PAUSE = 7;
    void ChoisirMenu(i32 i) {
        if (i == 0) mEcran = Ecran::Niveau;
        else if (i == 1) Lancer(Mode::Hote);
        else if (i == 2) {
            if (mAdresse.Empty()) mAdresse = "127.0.0.1";
            mEcran = Ecran::Adresse;
            mOuvertureAdresse = mImages;
        }
        else if (i == 3) OuvrirAide();
        else if (i == 4) OuvrirManettes();
        else Quit();
    }
    // À deux, le même écran s'ouvre sans arrêter le match, et sans « recommencer » ni réglage de l'hôte.
    bool PausePermise(i32 i) const { return i == 1 ? mMode == Mode::Seul : i == 5 ? mMode != Mode::Invite : true; }
    void ChoisirPause(i32 i) {
        if (!PausePermise(i)) return;
        if (i == 0) mPause = mManettePerdue = false;
        else if (i == 1) { EcrireSeance(); DemarrerMatch(); }
        else if (i == 2) OuvrirPlan();
        else if (i == 3) OuvrirAide();
        else if (i == 4) OuvrirManettes();
        else if (i == 5) { mAideAuxCommandes = !mAideAuxCommandes; mJeu.aide[0] = mAideAuxCommandes; }
        else RetourMenu(nullptr);
    }

    void Touche(NkKey touche, bool appuyee) {
        if (touche == NkKey::NK_F11) { if (appuyee) BasculerPleinEcran(); return; }
        if (mEcranManettes.Ouvert()) {
            using G = manettes::EcranManettes::Geste;
            if (!appuyee) return;
            if (touche == NkKey::NK_UP) mEcranManettes.Clavier(G::Haut, mManettes);
            else if (touche == NkKey::NK_DOWN) mEcranManettes.Clavier(G::Bas, mManettes);
            else if (touche == NkKey::NK_LEFT) mEcranManettes.Clavier(G::Gauche, mManettes);
            else if (touche == NkKey::NK_RIGHT) mEcranManettes.Clavier(G::Droite, mManettes);
            else if (touche == NkKey::NK_ENTER || touche == NkKey::NK_NUMPAD_ENTER) mEcranManettes.Clavier(G::Valider, mManettes);
            else if (touche == NkKey::NK_ESCAPE) mEcranManettes.Clavier(G::Retour, mManettes);
            return;
        }
        if (appuyee && EnMenu() && Naviguer(touche)) return;
        if (mPlanOuvert) { if (appuyee) TouchePlan(touche); return; }
        // Les déplacements : les flèches, ou ZQSD (WASD en QWERTY : NKEvent donne la POSITION).
        switch (touche) {
            case NkKey::NK_LEFT:  case NkKey::NK_A: mClavier.fleches.Touche({-1, 0}, appuyee); return;
            case NkKey::NK_RIGHT: case NkKey::NK_D: mClavier.fleches.Touche({1, 0}, appuyee); return;
            case NkKey::NK_UP:    case NkKey::NK_W: mClavier.fleches.Touche({0, -1}, appuyee); return;
            case NkKey::NK_DOWN:  case NkKey::NK_S: mClavier.fleches.Touche({0, 1}, appuyee); return;
            case NkKey::NK_LSHIFT: case NkKey::NK_RSHIFT: mClavier.sprint = appuyee; return;
            // Lâcher une touche de frappe compte toujours : c'est ce qui la fait partir.
            case NkKey::NK_K: case NkKey::NK_SPACE: if (!appuyee) mClavier.tir = false; break;
            case NkKey::NK_J: if (!appuyee) mClavier.passe = false; break;
            case NkKey::NK_I: if (!appuyee) mClavier.lob = false; break;
            default: break;
        }
        if (!appuyee) return;

        // Les réglages du son, partout.
        if (touche == NkKey::NK_F5) { mSon.BasculerMuet(); return; }
        if (touche == NkKey::NK_F6 || touche == NkKey::NK_NUMPAD_SUB || touche == NkKey::NK_PAGE_DOWN) { mSon.ChangerVolume(-1); return; }
        if (touche == NkKey::NK_F7 || touche == NkKey::NK_NUMPAD_ADD || touche == NkKey::NK_PAGE_UP) { mSon.ChangerVolume(+1); return; }
        if (touche == NkKey::NK_F3) { mAfficherMesures = !mAfficherMesures; return; }

        // « Comment jouer », partout sauf pendant qu'on tape une adresse ou qu'on charge.
        if (mAide && (touche == NkKey::NK_ESCAPE || touche == NkKey::NK_F1 || touche == NkKey::NK_ENTER)) { mAide = false; return; }
        if (touche == NkKey::NK_F1 && mEcran != Ecran::Chargement && mEcran != Ecran::Adresse) { OuvrirAide(); return; }

        switch (mEcran) {
            case Ecran::Menu:
                if (touche == NkKey::NK_NUM1 || touche == NkKey::NK_NUMPAD_1) ChoisirMenu(0);
                else if (touche == NkKey::NK_NUM2 || touche == NkKey::NK_NUMPAD_2) ChoisirMenu(1);
                else if (touche == NkKey::NK_NUM3 || touche == NkKey::NK_NUMPAD_3) ChoisirMenu(2);
                else if (touche == NkKey::NK_NUM4 || touche == NkKey::NK_NUMPAD_4) ChoisirMenu(3);
                else if (touche == NkKey::NK_NUM5 || touche == NkKey::NK_NUMPAD_5) ChoisirMenu(4);
                else if (touche == NkKey::NK_ESCAPE) Quit();
                break;
            case Ecran::Niveau: {
                static const NkKey haut[6] = {NkKey::NK_NUM0, NkKey::NK_NUM1, NkKey::NK_NUM2, NkKey::NK_NUM3, NkKey::NK_NUM4, NkKey::NK_NUM5};
                static const NkKey pave[6] = {NkKey::NK_NUMPAD_0, NkKey::NK_NUMPAD_1, NkKey::NK_NUMPAD_2,
                                              NkKey::NK_NUMPAD_3, NkKey::NK_NUMPAD_4, NkKey::NK_NUMPAD_5};
                for (i32 n = 0; n <= ia::NB_NIVEAUX; ++n)
                    if (touche == haut[n] || touche == pave[n]) { mNiveau = n; Lancer(Mode::Seul); return; }
                if (touche == NkKey::NK_P) OuvrirPlan();
                if (touche == NkKey::NK_ESCAPE) mEcran = Ecran::Menu;
                break;
            }
            case Ecran::Adresse:
                if (touche == NkKey::NK_BACK && !mAdresse.Empty()) mAdresse = NkString(mAdresse.CStr(), mAdresse.Length() - 1);
                else if ((touche == NkKey::NK_ENTER || touche == NkKey::NK_NUMPAD_ENTER) && !mAdresse.Empty()) Rejoindre();
                else if (touche == NkKey::NK_ESCAPE) mEcran = Ecran::Menu;
                break;
            case Ecran::Attente:
                if (touche == NkKey::NK_ESCAPE) RetourMenu(nullptr);
                break;
            case Ecran::Match:
                if (mPause) { TouchePause(touche); break; }
                if (mPhaseBut != PhaseBut::Aucune || mMiTemps) {
                    const bool suite = touche == NkKey::NK_ENTER || touche == NkKey::NK_NUMPAD_ENTER;
                    if (touche == NkKey::NK_ESCAPE) { mPause = true; mCurseurPause = 0; }
                    else if (touche == NkKey::NK_P && mPhaseBut == PhaseBut::Aucune) OuvrirPlan();
                    else if (mMiTemps && mPhaseBut == PhaseBut::Aucune) { if (suite) mMiTemps = false; }
                    else if (suite || touche == NkKey::NK_SPACE) FinDuRalenti();
                    break;
                }
                if (touche == NkKey::NK_K || touche == NkKey::NK_SPACE) mClavier.tir = mClavier.vuTir = true;
                else if (touche == NkKey::NK_J) mClavier.passe = mClavier.vuPasse = true;
                else if (touche == NkKey::NK_I) mClavier.lob = mClavier.vuLob = true;
                else if (touche == NkKey::NK_P) OuvrirPlan();
                else if (touche == NkKey::NK_T) ConsigneRapide(1);
                else if (touche == NkKey::NK_G) ConsigneRapide(2);
                else if (touche == NkKey::NK_L) mClavier.tacle = true;
                else if (touche == NkKey::NK_H) mClavier.changer = true;
                else if (touche == NkKey::NK_C) mVueLarge = !mVueLarge;
                else if (touche == NkKey::NK_ESCAPE) { mPause = true; mCurseurPause = 0; }
                break;
            case Ecran::Fin:
                if (touche == NkKey::NK_ENTER || touche == NkKey::NK_ESCAPE || touche == NkKey::NK_NUMPAD_ENTER) RetourMenu(nullptr);
                break;
            case Ecran::Chargement:
                break;
        }
    }

    void TouchePause(NkKey t) {          // les flèches et Entrée : Naviguer
        static const NkKey haut[NB_PAUSE] = {NkKey::NK_NUM1, NkKey::NK_NUM2, NkKey::NK_NUM3, NkKey::NK_NUM4, NkKey::NK_NUM5, NkKey::NK_NUM6, NkKey::NK_NUM7};
        static const NkKey pave[NB_PAUSE] = {NkKey::NK_NUMPAD_1, NkKey::NK_NUMPAD_2, NkKey::NK_NUMPAD_3, NkKey::NK_NUMPAD_4,
                                             NkKey::NK_NUMPAD_5, NkKey::NK_NUMPAD_6, NkKey::NK_NUMPAD_7};
        if (t == NkKey::NK_ESCAPE) { ChoisirPause(0); return; }
        if (t == NkKey::NK_P) { ChoisirPause(2); return; }
        for (i32 i = 0; i < NB_PAUSE; ++i) if (t == haut[i] || t == pave[i]) { ChoisirPause(i); return; }
    }

    // Le plan de jeu : à deux, le match continue pendant qu'on le change.
    void OuvrirPlan() { mPlanOuvert = true; mClavier.Lacher(); }
    void TouchePlan(NkKey t) {
        if (t == NkKey::NK_ESCAPE || t == NkKey::NK_ENTER || t == NkKey::NK_NUMPAD_ENTER || t == NkKey::NK_P) { mPlanOuvert = false; return; }
        if (t == NkKey::NK_UP || t == NkKey::NK_W) mLignePlan = (mLignePlan + 2) % 3;
        else if (t == NkKey::NK_DOWN || t == NkKey::NK_S) mLignePlan = (mLignePlan + 1) % 3;
        else if (t == NkKey::NK_LEFT || t == NkKey::NK_A) ChangerPlan(mLignePlan, -1);
        else if (t == NkKey::NK_RIGHT || t == NkKey::NK_D) ChangerPlan(mLignePlan, +1);
    }
    void ChangerPlan(i32 ligne, i32 sens) {
        auto tourner = [sens](i32 v, i32 n) { return (v + sens + n) % n; };
        if (ligne == 0) mPlan.dispositif = (effet::Dispositif)tourner((i32)mPlan.dispositif, (i32)effet::Dispositif::Nombre);
        if (ligne == 1) mPlan.attaque = (effet::Attaque)tourner((i32)mPlan.attaque, (i32)effet::Attaque::Nombre);
        if (ligne == 2) mPlan.defense = (effet::Defense)tourner((i32)mPlan.defense, (i32)effet::Defense::Nombre);
        if (!mSeanceOuverte) return;             // au menu : pris au prochain coup d'envoi
        mJeu.plans[MonEquipe()] = mPlan;
        if (mMode == Mode::Invite) EnvoyerPlan();
    }
    // T et G changent une consigne sans quitter le jeu.
    void ConsigneRapide(i32 ligne) {
        ChangerPlan(ligne, +1);
        Annoncer(ligne == 1 ? effet::Nom(mPlan.attaque) : effet::Nom(mPlan.defense), NkColor2D(240, 200, 60, 255),
                 ligne == 1 ? effet::Effet(mPlan.attaque) : effet::Effet(mPlan.defense));
    }

    void OuvrirAide() {
        mAide = true;
        if (mSeanceOuverte) ++mSeance.aides;
    }

    // NKNetwork ne lit que des adresses IPv4 : une adresse mal tapée se dit tout de suite, au lieu
    // de revenir au menu avec « Le réseau ne démarre pas ».
    void Rejoindre() {
        reseau::AdresseIPv4 a;
        if (mAdresse == "localhost" || reseau::LireAdresse(mAdresse.CStr(), a)) { Lancer(Mode::Invite); return; }
        Annoncer("Adresse incomplète", NkColor2D(255, 150, 110, 255), "quatre nombres de 0 à 255, séparés par des points");
    }

    // -----------------------------------------------------------------------------------------
    // Le dessin
    // -----------------------------------------------------------------------------------------
    void OnRender(NkRenderWindow &cible) override {
        NkRenderer2D &r = cible.GetRenderer2D();
        cible.Clear(Config().clearColor);
        switch (mEcran) {
            case Ecran::Chargement: DessinerChargement(r); break;
            case Ecran::Menu:       DessinerMenu(r); break;
            case Ecran::Niveau:     DessinerNiveaux(r); break;
            case Ecran::Adresse:    DessinerAdresse(r); break;
            case Ecran::Attente:    DessinerAttente(r); break;
            case Ecran::Match:
            case Ecran::Fin:        DessinerMatch(r); break;
        }
        if (mEcranManettes.Ouvert()) mEcranManettes.Dessiner(r, mDessin, mManettes);
        else if (mAide) DessinerAide(r);
        else if (mPlanOuvert) effet::DessinerPlan(r, mDessin, mPlan, mLignePlan, MonEquipe(), mEcran == Ecran::Match && mMode != Mode::Seul ? "Attention : le match continue !" : nullptr, Valider().CStr());
        else if (mPause && mEcran == Ecran::Match) DessinerPause(r);
        else if (mMiTemps && mPhaseBut == PhaseBut::Aucune) DessinerMiTemps(r);
        else if (mAnnonce.reste > 0.f && mAnnonce.texte && mPhaseBut != PhaseBut::Ralenti && mEcran != Ecran::Fin) DessinerAnnonce(r);
        if (mAfficherMesures) DessinerMesures(r);
    }

    void DessinerChargement(NkRenderer2D &r) {
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        mDessin.TexteCentre(r, "CALCIO", cx, 250.f, 72, NkColor2D(255, 255, 255, 255));
        mDessin.TexteCentre(r, "Chargement des planches et des sons...", cx, 360.f, 22, NkColor2D(200, 200, 200, 255));
        r.DrawRectOutline(NkRect2f(cx - 200.f, 410.f, 400.f, 18.f), NkColor2D(200, 200, 200, 255), 2.f);
        r.DrawFilledRect(NkRect2f(cx - 197.f, 413.f, 394.f * mChargement.Avancement(), 12.f), NkColor2D(78, 158, 68, 255));
    }

    void FondTerrain(NkRenderer2D &r, uint8 voile) {
        if (mDessinPret) mDessin.Terrain(r, ecran::Vue{});
        r.DrawFilledRect(NkRect2f(0.f, 0.f, ecran::LARGEUR_ECRAN, ecran::HAUTEUR_ECRAN), NkColor2D(10, 14, 18, voile));
    }

    void DessinerMenu(NkRenderer2D &r) {
        FondTerrain(r, 170);
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        const NkColor2D blanc(255, 255, 255, 255), gris(190, 196, 200, 255);
        mDessin.TexteCentre(r, "CALCIO", cx, 110.f, 96, blanc, true);
        mDessin.TexteCentre(r, "Le match du quartier, en réseau", cx, 230.f, 26, NkColor2D(240, 200, 60, 255));
        const char *choix[NB_MENU] = {"1   Jouer contre la machine", "2   Accueillir une partie (hôte)", "3   Rejoindre une partie (invité)",
                                      "4   Comment jouer", "5   Manettes", "Échap   Quitter"};
        for (i32 i = 0; i < NB_MENU; ++i) {
            const float32 y = 286.f + i * 45.f;
            if (i == mCurseur) Surligner(r, cx - 230.f, y - 3.f, 470.f, 40.f);
            mDessin.Texte(r, choix[i], cx - 210.f, y, 28, i == NB_MENU - 1 ? gris : blanc);
        }
        DessinerSon(r, cx, 580.f);
        mDessin.TexteCentre(r, (mManettes.Active() >= 0 ? "Manette : " + mManettes.NomManette(mManettes.Active()) : NkString("Aucune manette : branche-la, le jeu la trouve")).CStr(),
                            cx, 610.f, 18, mManettes.Active() >= 0 ? NkColor2D(110, 210, 120, 255) : gris);
        mDessin.TexteCentre(r, "Deux mi-temps de 3 minutes. L'Équipe Rouge contre l'Équipe Bleue.", cx, 650.f, 18, gris);
    }

    static void Surligner(NkRenderer2D &r, float32 x, float32 y, float32 l, float32 h) {
        r.DrawFilledRect(NkRect2f(x, y, l, h), NkColor2D(255, 255, 255, 28));
        r.DrawFilledRect(NkRect2f(x, y, 5.f, h), NkColor2D(240, 200, 60, 255));
    }

    // Un niveau par ligne : son numéro (la touche), son nom, cinq carrés de difficulté.
    void DessinerNiveaux(NkRenderer2D &r) {
        FondTerrain(r, 195);
        const float32 cx = ecran::LARGEUR_ECRAN * .5f, g = 320.f;
        const NkColor2D blanc(255, 255, 255, 255), gris(190, 196, 200, 255), jaune(240, 200, 60, 255);
        mDessin.TexteCentre(r, "Contre la machine", cx, 80.f, 48, blanc, true);
        mDessin.TexteCentre(r, "Choisis son niveau", cx, 150.f, 22, jaune);
        for (i32 n = 1; n <= ia::NB_NIVEAUX; ++n) {
            const ia::Niveau &v = ia::LeNiveau(n);
            const float32 y = 150.f + n * 66.f;
            if (n == mCurseurNiveau) Surligner(r, g - 20.f, y - 6.f, 760.f, 50.f);
            mDessin.Texte(r, NkString::Format("%d", n).CStr(), g, y, 30, jaune);
            mDessin.Texte(r, v.nom, g + 50.f, y, 30, blanc);
            for (i32 k = 0; k < ia::NB_NIVEAUX; ++k) {
                const NkRect2f carre(g + 230.f + k * 24.f, y + 12.f, 17.f, 17.f);
                if (k < n) r.DrawFilledRect(carre, ecran::CouleurEquipe(1));
                else r.DrawRectOutline(carre, gris, 1.5f);
            }
            mDessin.Texte(r, v.description, g + 375.f, y + 6.f, 20, gris);
        }
        if (mCurseurNiveau == 0) Surligner(r, g - 20.f, 550.f, 760.f, 42.f);
        mDessin.Texte(r, "0", g, 556.f, 24, jaune);
        mDessin.Texte(r, "Entraînement, seul le gardien bleu joue", g + 50.f, 556.f, 24, gris);
        const NkString plan = mAvecManette ? mManettes.NomDe(mManettes.Le(manettes::Action::Plan)) : NkString("P");
        mDessin.TexteCentre(r, (Valider() + " : jouer     " + plan + " : mon plan de jeu     " + Revenir() + " : revenir au menu").CStr(), cx, 630.f, 18, gris);
    }

    void DessinerSon(NkRenderer2D &r, float32 cx, float32 y) {
        const son::Reglages &s = mSon.LesReglages();
        const NkString ligne = s.muet ? NkString("Son coupé  (F5 pour le remettre)")
                                      : NkString::Format("Volume %d / 10   (F6 moins, F7 plus, F5 couper)", s.volume);
        mDessin.TexteCentre(r, ligne.CStr(), cx, y, 18, NkColor2D(190, 196, 200, 255));
    }

    void DessinerAdresse(NkRenderer2D &r) {
        FondTerrain(r, 190);
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        mDessin.TexteCentre(r, "Rejoindre une partie", cx, 180.f, 44, NkColor2D(255, 255, 255, 255), true);
        mDessin.TexteCentre(r, "Adresse IP de l'hôte (elle s'affiche sur son écran) :", cx, 280.f, 22, NkColor2D(200, 200, 200, 255));
        r.DrawFilledRect(NkRect2f(cx - 220.f, 330.f, 440.f, 56.f), NkColor2D(20, 24, 28, 255));
        r.DrawRectOutline(NkRect2f(cx - 220.f, 330.f, 440.f, 56.f), NkColor2D(240, 200, 60, 255), 2.f);
        // Le curseur clignote deux fois par seconde.
        const bool curseur = ((i32)(Time() * 2.f)) % 2 == 0;
        const NkString texte = mAdresse + (curseur ? "|" : " ");
        mDessin.TexteCentre(r, texte.CStr(), cx, 342.f, 30, NkColor2D(255, 255, 255, 255));
        mDessin.TexteCentre(r, (Valider() + " pour rejoindre · " + Revenir() + " pour revenir").CStr(), cx, 420.f, 20, NkColor2D(190, 196, 200, 255));
        if (mAvecManette) mDessin.TexteCentre(r, "Haut et bas : changer le dernier signe     Droite : en ajouter un     Gauche : effacer", cx, 456.f, 18, NkColor2D(190, 196, 200, 255));
    }

    void DessinerAttente(NkRenderer2D &r) {
        FondTerrain(r, 190);
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        if (mMode == Mode::Hote) {
            mDessin.TexteCentre(r, "En attente d'un invité...", cx, 240.f, 44, NkColor2D(255, 255, 255, 255), true);
            // L'adresse à dicter à l'invité, en grand ; les autres cartes de la machine en petit.
            reseau::AdresseIPv4 a[reseau::Transport::MAX_ADRESSES];
            const i32 n = mTransport.AdressesLocales(a);
            if (n > 0) {
                mDessin.TexteCentre(r, "Sur l'autre machine : 3, puis cette adresse", cx, 310.f, 20, NkColor2D(190, 196, 200, 255));
                mDessin.TexteCentre(r, TexteAdresse(a[0]).CStr(), cx, 340.f, 48, NkColor2D(240, 200, 60, 255), true);
                if (n > 1) {
                    NkString autres = "Si elle ne marche pas : " + TexteAdresse(a[1]);
                    if (n > 2) autres += "  ou  " + TexteAdresse(a[2]);
                    mDessin.TexteCentre(r, autres.CStr(), cx, 402.f, 18, NkColor2D(190, 196, 200, 255));
                }
            } else {
                mDessin.TexteCentre(r, "L'invité tape l'adresse IP de cette machine (commande ipconfig).", cx, 340.f, 20, NkColor2D(190, 196, 200, 255));
            }
            const NkString port = NkString::Format("Port %d, à autoriser si le pare-feu le demande", (int)reseau::PORT_CALCIO);
            mDessin.TexteCentre(r, port.CStr(), cx, 480.f, 18, NkColor2D(190, 196, 200, 255));
        } else {
            const NkString texte = NkString::Format("Connexion à %s...", mAdresse.CStr());
            mDessin.TexteCentre(r, texte.CStr(), cx, 240.f, 44, NkColor2D(255, 255, 255, 255), true);
            const NkString reste = NkString::Format("Abandon dans %d s si l'hôte ne répond pas.", (int)(DELAI_CONNEXION_S - mDepuisAttente + .99));
            mDessin.TexteCentre(r, reste.CStr(), cx, 330.f, 22, NkColor2D(200, 200, 200, 255));
        }
        mDessin.TexteCentre(r, (Revenir() + " pour annuler").CStr(), cx, 520.f, 20, NkColor2D(190, 196, 200, 255));
    }

    void DessinerMatch(NkRenderer2D &r) {
        if (!mDessinPret) return;

        // L'interpolation : seul ou hôte, entre les deux derniers pas ; invité, entre les deux
        // derniers instantanés (un toutes les 50 ms).
        float32 t = mMode == Mode::Invite ? mDepuisInstantane / DUREE_INSTANTANE : (float32)(mAccumulateur / DUREE_PAS);
        if (t > 1.f) t = 1.f;
        if (t < 0.f) t = 0.f;

        ecran::CorpsAffiche corps[match::NB_FOOTBALLEURS + 1];
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            const match::Footballeur &a = mAvant.joueurs[i], &b = mMatch.joueurs[i];
            ecran::CorpsAffiche &c = corps[i];
            c.x = Entre(a.x, b.x, t);
            c.y = Entre(a.y, b.y, t);
            c.direction = b.direction;
            const i32 equipe = i / match::JOUEURS_PAR_EQUIPE, rang = i % match::JOUEURS_PAR_EQUIPE;
            c.planche = rang == ecran::RANG_GARDIEN ? (equipe == 0 ? ecran::Planche::GardienRouge : ecran::Planche::GardienBleu)
                                                    : (equipe == 0 ? ecran::Planche::FootballeurRouge : ecran::Planche::FootballeurBleu);
            if (mMatch.actif[0] == i && mMode != Mode::Invite) c.marque = 0;
            if (mMatch.actif[1] == i && (mMode != Mode::Seul || ContreMachine())) c.marque = 1;
            // L'invité voit son footballeur où il le prédit, pas où l'hôte l'a vu il y a 50 ms.
            if (mMode == Mode::Invite && i == mMatch.actif[1]) {
                const match::Footballeur p = Predit(b, i);
                c.x = (float32)p.x + mCorrectionX;
                c.y = (float32)p.y + mCorrectionY;
                c.direction = p.direction;
                c.image = mAnim[i].ImageCourante(p.direction);
                if (p.vx || p.vy) c.image = ecran::Image(ecran::Geste::Course, ecran::SensDepuisCran(p.direction),
                                                        mAnim[i].enGeste ? c.image.colonne : (i32)(Time() * 10.f) % 4);
            } else {
                c.image = mAnim[i].ImageCourante(c.direction);
            }
        }
        ecran::CorpsAffiche &arbitre = corps[match::NB_FOOTBALLEURS];
        arbitre.x = (float32)mMatch.arbitre.x; arbitre.y = (float32)mMatch.arbitre.y;
        arbitre.planche = ecran::Planche::Arbitre;
        arbitre.image = ecran::Image(ecran::Geste::Course, ecran::Sens4::Haut, 0);   // il regarde le jeu

        ecran::BallonAffiche ballon;
        ballon.x = Entre(mAvant.ballon.x, mMatch.ballon.x, t);
        ballon.y = Entre(mAvant.ballon.y, mMatch.ballon.y, t);
        ballon.z = Entre(mAvant.ballon.z, mMatch.ballon.z, t);

        const bool revoir = mPhaseBut != PhaseBut::Aucune;
        if (revoir) MontrerCliche(corps, ballon);
        else MontrerLaPasse(corps);
        ViserLaCamera(corps[mMatch.actif[MonEquipe()]], ballon, revoir);

        mDessin.Terrain(r, mVue, mJoie > 0.f ? mJoie : 0.f, mTemps);
        if (!revoir) mDessin.SousLesCorps(r, mVue, mEffets);
        // Corps() trie le tableau : on garde avant où sont les deux footballeurs commandés.
        const i32 moi = mMatch.actif[MonEquipe()], lui = mMatch.actif[1 - MonEquipe()];
        const ecran::CorpsAffiche cMoi = corps[moi], cLui = corps[lui];
        mDessin.Corps(r, mVue, corps, match::NB_FOOTBALLEURS + 1, ballon);
        const bool enJeu = !revoir && !mPause && !mMiTemps && !mPlanOuvert && mEcran == Ecran::Match;
        const effet::Jauge &jauge = mMode == Mode::Invite ? mJaugeInvite : mJeu.jauges[0];
        if (enJeu) {
            effet::DessinerNom(r, mDessin, mVue, cMoi.x, cMoi.y, moi, true);
            if (cLui.marque >= 0) effet::DessinerNom(r, mDessin, mVue, cLui.x, cLui.y, lui, false);
            effet::DessinerJaugeAuxPieds(r, mVue, cMoi.x, cMoi.y, jauge);
        }
        if (mPhaseBut != PhaseBut::Ralenti) mDessin.SurLesCorps(r, mVue, mEffets);

        if (mPhaseBut == PhaseBut::Ralenti) { DessinerCadreRalenti(r); return; }
        if (!mVueLarge && !revoir && !mPause && !mMiTemps && mEcran == Ecran::Match)
            mDessin.Radar(r, mVue, corps, match::NB_FOOTBALLEURS + 1, ballon, ecran::LARGEUR_ECRAN * .5f, ecran::HAUTEUR_ECRAN - 128.f);
        if (enJeu) {
            effet::DessinerCarte(r, mDessin, moi, mJeu.corps[moi].endurance, &jauge);
            if (cLui.marque >= 0 || mMode != Mode::Seul) effet::DessinerCarte(r, mDessin, lui, mJeu.corps[lui].endurance, nullptr);
        }
        if (enJeu && mAnnonce.reste <= 0.f && mJeu.reprise.type == effet::Arret::Penalty && mJeu.reprise.equipe >= 0)
            mDessin.TexteCentre(r, mJeu.reprise.equipe == MonEquipe() ? "Haut ou bas pendant la frappe : choisir son côté" : "Tiens haut ou bas : ton gardien plongera de ce côté",
                                ecran::LARGEUR_ECRAN * .5f, 74.f, 22, NkColor2D(255, 255, 255, 255), true);
        DessinerBandeau(r);
        DessinerTouches(r);
        if (mEcran == Ecran::Fin) DessinerFin(r);
    }

    i32 MonEquipe() const { return mMode == Mode::Invite ? 1 : 0; }

    // Pendant la fête et le ralenti, les corps viennent des clichés, pas de la logique.
    void MontrerCliche(ecran::CorpsAffiche *corps, ecran::BallonAffiche &ballon) const {
        const ecran::Cliche *a = &mRalenti.Age(0), *b = a;
        float32 t = 0.f;
        if (mPhaseBut == PhaseBut::Ralenti) mRalenti.Lire(a, b, t);
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            corps[i].x = Entre(a->x[i], b->x[i], t);
            corps[i].y = Entre(a->y[i], b->y[i], t);
            corps[i].image = a->image[i];
            corps[i].marque = -1;
        }
        ballon.x = Entre(a->bx, b->bx, t); ballon.y = Entre(a->by, b->by, t); ballon.z = Entre(a->bz, b->bz, t);
    }

    // L'anneau plein (il a le ballon) et celui qui recevrait la passe, dans la direction tenue.
    void MontrerLaPasse(ecran::CorpsAffiche *corps) const {
        const i32 e = MonEquipe(), moi = mMatch.actif[e];
        corps[moi].aPortee = mJeu.porteur == moi || (mJeu.reprise.equipe == e && mJeu.reprise.pret);
        if (!corps[moi].aPortee) return;
        const i32 cible = mJeu.Cible(mMatch, moi, effet::Jeu::Direction(mMatch, moi, mDerniereTouche));
        if (cible >= 0) corps[cible].cible = true;
    }

    // La caméra garde à l'écran le ballon ET le footballeur qu'on commande.
    void ViserLaCamera(const ecran::CorpsAffiche &moi, const ecran::BallonAffiche &b, bool revoir) {
        const ecran::Vue base;
        const float32 demiL = ecran::LARGEUR_ECRAN * .5f / base.echelle;
        const float32 demiH = (ecran::HAUTEUR_ECRAN - ecran::HAUTEUR_BANDEAU) * .5f / base.echelle;
        float32 zoom = 1.f, x = 0.f, y = 0.f;
        if (revoir) { zoom = mPhaseBut == PhaseBut::Ralenti ? ZOOM_RALENTI : ZOOM_JEU; x = b.x; y = b.y; }
        else if (!mVueLarge && mEcran == Ecran::Match) {
            const float32 ex = moi.x > b.x ? moi.x - b.x : b.x - moi.x, ey = moi.y > b.y ? moi.y - b.y : b.y - moi.y;
            x = b.x + (moi.x - b.x) * .45f; y = b.y + (moi.y - b.y) * .45f;
            const float32 zx = demiL / (ex * .55f + 3000.f), zy = demiH / (ey * .55f + 3000.f);
            zoom = zx < zy ? zx : zy;
            if (zoom > ZOOM_JEU) zoom = ZOOM_JEU;
            if (zoom < 1.f) zoom = 1.f;
        }
        // La caméra suit le temps réel, pas la logique : elle bouge aussi pendant une pause de but.
        const float32 dt = mTemps - mTempsCamera;
        mTempsCamera = mTemps;
        if (!mPause && !mAide && !mPlanOuvert) mCamera.Suivre(x, y, zoom, dt > .1f ? .1f : dt, demiL, demiH, BORD_X, BORD_Y);
        mVue.echelle = base.echelle * mCamera.zoom;
        mVue.cx = base.cx - mCamera.x * mVue.echelle;
        mVue.cy = base.cy - mCamera.y * mVue.echelle;
        if (mPhaseBut == PhaseBut::Fete && mDepuisScene < .45f) {       // le stade tremble
            const float32 f = (.45f - mDepuisScene) * 18.f;
            mVue.cx += math::NkSin(mTemps * 71.f) * f; mVue.cy += math::NkCos(mTemps * 93.f) * f;
        }
    }

    void DessinerCadreRalenti(NkRenderer2D &r) {
        const float32 L = ecran::LARGEUR_ECRAN, H = ecran::HAUTEUR_ECRAN;
        r.DrawFilledRect(NkRect2f(0.f, 0.f, L, 64.f), NkColor2D(8, 10, 12, 255));
        r.DrawFilledRect(NkRect2f(0.f, H - 64.f, L, 64.f), NkColor2D(8, 10, 12, 255));
        if ((i32)(mTemps * 2.f) % 2 == 0) r.DrawFilledCircle(NkVec2f{40.f, 33.f}, 8.f, NkColor2D(226, 60, 50, 255));
        mDessin.Texte(r, "RALENTI", 60.f, 17.f, 26, NkColor2D(255, 255, 255, 255));
        const NkString score = NkString::Format("%d  -  %d", mMatch.score[0], mMatch.score[1]);
        mDessin.TexteCentre(r, score.CStr(), L * .5f, 12.f, 34, NkColor2D(255, 255, 255, 255));
        mDessin.TexteCentre(r, (mAvecManette ? Valider() + " : passer" : NkString("Entrée ou Espace : passer")).CStr(), L * .5f, H - 45.f, 20, NkColor2D(190, 196, 200, 255));
    }

    // Une ligne par chiffre : la valeur de chaque équipe et une barre partagée entre les deux.
    void DessinerStatistiques(NkRenderer2D &r, float32 y) {
        const float32 cx = ecran::LARGEUR_ECRAN * .5f, demi = 250.f;
        const NkColor2D blanc(255, 255, 255, 255), gris(200, 204, 208, 255);
        const i32 possession[2] = {mStats.Possession(0), mStats.Possession(1)};
        const struct { const char *nom; const i32 *v; const char *unite; } lignes[] = {
            {"Possession", possession, " %"}, {"Tirs", mStats.tirs, ""}, {"Passes", mStats.passes, ""},
            {"Arrêts", mJeu.arrets, ""}, {"Tacles réussis", mStats.tacles, ""}, {"Fautes", mStats.fautes, ""}, {"Corners", mStats.corners, ""}};
        for (const auto &l : lignes) {
            const i32 total = l.v[0] + l.v[1];
            const float32 part = total ? (float32)l.v[0] / (float32)total : .5f;
            mDessin.Texte(r, (NkString::Format("%d", l.v[0]) + l.unite).CStr(), cx - demi, y, 20, blanc);
            mDessin.TexteCentre(r, l.nom, cx, y, 18, gris);
            mDessin.TexteADroite(r, (NkString::Format("%d", l.v[1]) + l.unite).CStr(), cx + demi, y, 20, blanc);
            r.DrawFilledRect(NkRect2f(cx - demi, y + 25.f, 2.f * demi * part - 2.f, 5.f), ecran::CouleurEquipe(0));
            r.DrawFilledRect(NkRect2f(cx - demi + 2.f * demi * part + 2.f, y + 25.f, 2.f * demi * (1.f - part) - 2.f, 5.f), ecran::CouleurEquipe(1));
            y += 40.f;
        }
    }

    void Panneau(NkRenderer2D &r, float32 y, float32 h) {
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        r.DrawFilledRect(NkRect2f(0.f, 0.f, ecran::LARGEUR_ECRAN, ecran::HAUTEUR_ECRAN), NkColor2D(8, 12, 16, 130));
        r.DrawFilledRect(NkRect2f(cx - 330.f, y, 660.f, h), NkColor2D(16, 20, 24, 235));
        r.DrawFilledRect(NkRect2f(cx - 330.f, y, 330.f, 4.f), ecran::CouleurEquipe(0));
        r.DrawFilledRect(NkRect2f(cx, y, 330.f, 4.f), ecran::CouleurEquipe(1));
    }

    void DessinerMiTemps(NkRenderer2D &r) {
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        Panneau(r, 110.f, 500.f);
        mDessin.TexteCentre(r, "Mi-temps", cx, 128.f, 44, NkColor2D(255, 255, 255, 255));
        const NkString score = NkString::Format("%d  -  %d", mMatch.score[0], mMatch.score[1]);
        mDessin.TexteCentre(r, score.CStr(), cx, 188.f, 44, NkColor2D(240, 200, 60, 255));
        DessinerStatistiques(r, 254.f);
        mDessin.TexteCentre(r, ("Les équipes changent de côté.  " + (mAvecManette ? mManettes.NomDe(mManettes.Le(manettes::Action::Plan)) : NkString("P")) + " : plan de jeu   " + Valider() + " : seconde mi-temps").CStr(), cx, 566.f, 20, NkColor2D(240, 200, 60, 255));
    }

    void DessinerPause(NkRenderer2D &r) {
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        const bool seul = mMode == Mode::Seul;
        const NkColor2D blanc(255, 255, 255, 255), gris(110, 116, 120, 255), jaune(240, 200, 60, 255);
        Panneau(r, 150.f, 420.f);
        mDessin.TexteCentre(r, seul ? "Pause" : "Menu du match", cx, 172.f, 44, blanc);
        if (!seul && !mManettePerdue) mDessin.TexteCentre(r, "Attention : le match continue !", cx, 226.f, 20, NkColor2D(255, 150, 110, 255));
        const NkString aide = NkString("Changement automatique : ") + (mMode == Mode::Invite ? "réglée par l'hôte" : mAideAuxCommandes ? "oui" : "non");
        if (mManettePerdue) mDessin.TexteCentre(r, "Manette débranchée : rebranche-la, ou continue au clavier", cx, 226.f, 20, NkColor2D(255, 150, 110, 255));
        const char *const noms[NB_PAUSE] = {"Reprendre", "Recommencer le match", "Plan de jeu", "Comment jouer", "Manettes", aide.CStr(), "Quitter vers le menu"};
        for (i32 i = 0; i < NB_PAUSE; ++i) {
            const float32 y = 254.f + i * 39.f;
            const bool permis = PausePermise(i);
            if (i == mCurseurPause) Surligner(r, cx - 250.f, y - 2.f, 500.f, 37.f);
            mDessin.Texte(r, NkString::Format("%d", i + 1).CStr(), cx - 230.f, y, 26, permis ? jaune : gris);
            mDessin.Texte(r, noms[i], cx - 185.f, y, 26, permis ? blanc : gris);
        }
        mDessin.TexteCentre(r, (Revenir() + " : reprendre").CStr(), cx, 535.f, 18, NkColor2D(190, 196, 200, 255));
    }

    void DessinerBandeau(NkRenderer2D &r) {
        const float32 L = ecran::LARGEUR_ECRAN, H = ecran::HAUTEUR_BANDEAU, cx = L * .5f;
        r.DrawFilledRect(NkRect2f(0.f, 0.f, L, H), NkColor2D(16, 20, 24, 235));
        r.DrawFilledRect(NkRect2f(0.f, H - 3.f, cx, 3.f), ecran::CouleurEquipe(0));
        r.DrawFilledRect(NkRect2f(cx, H - 3.f, cx, 3.f), ecran::CouleurEquipe(1));
        const NkColor2D blanc(255, 255, 255, 255);

        mDessin.Texte(r, ecran::NomEquipe(0), 24.f, 14.f, 24, blanc);
        mDessin.TexteADroite(r, ecran::NomEquipe(1), L - 24.f, 14.f, 24, blanc);
        const NkString score = NkString::Format("%d  -  %d", mMatch.score[0], mMatch.score[1]);
        mDessin.TexteCentre(r, score.CStr(), cx, 6.f, 34, blanc);

        // Le chrono, comme au vrai football : 0 à 3 minutes, puis 3 à 6.
        const i32 secondes = mMatch.pas / match::PAS_PAR_SECONDE;
        const char *periode = mMatch.periode == match::Periode::PremiereMiTemps ? "1re mi-temps"
                            : mMatch.periode == match::Periode::SecondeMiTemps ? "2e mi-temps" : "Terminé";
        const NkString chrono = NkString::Format("%s   %02d:%02d", periode, secondes / 60, secondes % 60);
        mDessin.TexteADroite(r, chrono.CStr(), cx - 90.f, 20.f, 18, NkColor2D(240, 200, 60, 255));

        NkString lien;
        if (ContreMachine()) lien = NkString("Machine · ") + ia::LeNiveau(mNiveau).nom;
        else if (mMode == Mode::Seul) lien = "Entraînement";
        else if (mMode == Mode::Hote) lien = "Hôte · invité connecté";
        else lien = mLatence.derniere >= 0.0 ? NkString::Format("Invité · %.0f ms", mLatence.derniere) : NkString("Invité");
        mDessin.Texte(r, lien.CStr(), cx + 90.f, 20.f, 18, NkColor2D(190, 196, 200, 255));
    }

    static NkString TexteAdresse(const reseau::AdresseIPv4 &a) {
        return NkString::Format("%d.%d.%d.%d", (int)a.o[0], (int)a.o[1], (int)a.o[2], (int)a.o[3]);
    }

    // « Comment jouer » : ce qu'il faut savoir pour un premier match, sur un seul écran.
    void DessinerAide(NkRenderer2D &r) {
        const float32 cx = ecran::LARGEUR_ECRAN * .5f, g = 300.f;
        const NkColor2D blanc(255, 255, 255, 255), gris(200, 204, 208, 255), jaune(240, 200, 60, 255);
        r.DrawFilledRect(NkRect2f(0.f, 0.f, ecran::LARGEUR_ECRAN, ecran::HAUTEUR_ECRAN), NkColor2D(10, 14, 18, 225));
        mDessin.TexteCentre(r, "Comment jouer", cx, 50.f, 44, blanc, true);
        using manettes::Action;
        auto le = [this](Action a) { return mManettes.NomDe(mManettes.Le(a)); };
        const bool pad = mAvecManette;
        const struct { NkString touche; const char *quoi; } lignes[] = {
            {pad ? "Stick ou croix" : "Flèches ou ZQSD", "courir"},
            {pad ? le(Action::Sprint) : NkString("Maj"), "sprinter (la barre bleue se vide)"},
            {pad ? le(Action::Passe) + "  /  " + le(Action::PasseHaute) : NkString("J  /  I"), "passe au sol  /  passe en l'air, vers le partenaire entouré de points"},
            {pad ? le(Action::Tir) : NkString("K ou Espace"), "tirer : tenir pour charger la jauge, lâcher pour frapper"},
            {pad ? le(Action::Tacle) + " ou " + le(Action::PasseHaute) : NkString("L"), pad ? "tacler en défense ; le premier annule aussi une frappe" : "tacler, ou annuler une frappe en préparation"},
            {pad ? le(Action::Changer) + "  /  " + le(Action::Camera) : NkString("H  /  C"), "changer de footballeur  /  changer de caméra"},
            {pad ? le(Action::Plan) + ", " + le(Action::Attaque) + ", " + le(Action::Defense) : NkString("P, T, G"), "plan de jeu, consigne en attaque, consigne en défense"},
        };
        float32 y = 118.f;
        for (const auto &l : lignes) {
            mDessin.Texte(r, l.touche.CStr(), g, y, 24, jaune);
            mDessin.Texte(r, l.quoi, g + 240.f, y, 24, blanc);
            y += 38.f;
        }
        y += 12.f;
        static const char *const regles[] = {
            "Dans le rouge, le tir s'envole. Haut ou bas en tirant : viser un côté du but.",
            "Tu peux charger avant d'avoir le ballon : la frappe part à son arrivée.",
            "Le jeu te donne le footballeur le mieux placé, et celui qui reçoit ta passe.",
            "Un tacle prend le ballon. S'il touche l'adversaire sans le ballon : coup franc, ou penalty dans la surface.",
            "Le ballon sort : touche, corner ou sortie de but, pour l'autre équipe.",
            "Deux mi-temps de 3 minutes ; on change de côté à la mi-temps.",
        };
        for (const char *t : regles) { mDessin.Texte(r, t, g, y, 20, gris); y += 33.f; }
        const bool pause = mEcran == Ecran::Match && mMode == Mode::Seul && !mPause;
        const bool continu = mEcran == Ecran::Match && mMode != Mode::Seul;
        const NkString fermer = pad ? Valider() : NkString("Entrée ou F1");
        mDessin.TexteCentre(r, ((pause ? "Le match est en pause.  " : continu ? "Attention : le match continue !  " : "") + fermer + (pause ? " : reprendre" : " : fermer")).CStr(),
                            cx, 640.f, 22, continu ? NkColor2D(255, 150, 110, 255) : jaune);
    }

    void DessinerTouches(NkRenderer2D &r) {
        r.DrawFilledRect(NkRect2f(0.f, ecran::HAUTEUR_ECRAN - 24.f, ecran::LARGEUR_ECRAN, 24.f), NkColor2D(16, 20, 24, 200));
        if (mAvecManette && mManettes.Active() >= 0) {        // les boutons de la manette en main
            using manettes::Action;
            static const struct { Action a; const char *quoi; } liste[] = {
                {Action::Sprint, "sprint"}, {Action::Passe, "passe"}, {Action::PasseHaute, "en l'air / tacle"}, {Action::Tir, "tir (tenir)"}, {Action::Tacle, "tacle"},
                {Action::Changer, "changer"}, {Action::Plan, "plan"}, {Action::Attaque, "attaque"}, {Action::Defense, "défense"}, {Action::Pause, "pause"}};
            const float32 cy = ecran::HAUTEUR_ECRAN - 12.f;
            float32 x = (ecran::LARGEUR_ECRAN - mLargeurTouches) * .5f;
            const float32 debut = x;
            for (const auto &l : liste) {
                x += manettes::DessinerBouton(r, mDessin, mManettes, mManettes.Le(l.a), x, cy, mManettes.Tient(l.a)) + 5.f;
                x += mDessin.Texte(r, l.quoi, x, cy - 10.f, 15, NkColor2D(210, 214, 218, 255)) + 16.f;
            }
            mLargeurTouches = x - debut - 16.f;               // sert à centrer l'image suivante
            return;
        }
        mDessin.TexteCentre(r, "Flèches : courir   Maj : sprint   J : passe   I : en l'air   K (tenir) : tir   L : tacle   H : changer   P : plan de jeu   T / G : consignes   F1 : aide   Échap : pause",
                            ecran::LARGEUR_ECRAN * .5f, ecran::HAUTEUR_ECRAN - 21.f, 15, NkColor2D(210, 214, 218, 255));
    }

    void DessinerAnnonce(NkRenderer2D &r) {
        // Elle s'efface pendant sa dernière demi-seconde.
        const float32 a = mAnnonce.reste < .5f ? mAnnonce.reste / .5f : 1.f;
        NkColor2D c = mAnnonce.couleur;
        c.a = (uint8)(255.f * a);
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        mDessin.TexteCentre(r, mAnnonce.texte, cx, 96.f, 52, c, true);
        if (!mAnnonce.detail.Empty())
            mDessin.TexteCentre(r, mAnnonce.detail.CStr(), cx, 162.f, 22, NkColor2D(255, 255, 255, (uint8)(230.f * a)), true);
    }

    void DessinerFin(NkRenderer2D &r) {
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        Panneau(r, 90.f, 540.f);
        mDessin.TexteCentre(r, "Fin du match", cx, 106.f, 24, NkColor2D(200, 200, 200, 255));
        const i32 v = mMatch.Vainqueur();
        if (v < 0) mDessin.TexteCentre(r, "Match nul", cx, 138.f, 48, NkColor2D(255, 255, 255, 255));
        else {
            const NkString texte = NkString::Format("Victoire de l'%s", v == 0 ? "Équipe Rouge" : "Équipe Bleue");
            mDessin.TexteCentre(r, texte.CStr(), cx, 138.f, 44, ecran::CouleurEquipe(v));
        }
        const NkString score = NkString::Format("%d  -  %d", mMatch.score[0], mMatch.score[1]);
        mDessin.TexteCentre(r, score.CStr(), cx, 200.f, 44, NkColor2D(240, 200, 60, 255));
        DessinerStatistiques(r, 272.f);
        mDessin.TexteCentre(r, (Valider() + " : revenir au menu").CStr(), cx, 584.f, 20, NkColor2D(240, 200, 60, 255));
    }

    void DessinerMesures(NkRenderer2D &r) {
        const NkColor2D c(230, 230, 230, 255);
        r.DrawFilledRect(NkRect2f(8.f, ecran::HAUTEUR_BANDEAU + 8.f, 430.f, 112.f), NkColor2D(0, 0, 0, 170));
        float32 y = ecran::HAUTEUR_BANDEAU + 14.f;
        const NkString l1 = NkString::Format("Temps d'image : moyenne %.2f ms, pire %.2f ms",
                                             mMesureImage.Moyenne() / 1000.0, mMesureImage.pire / 1000.0);
        const NkString l2 = NkString::Format("Images : %d (au-delà de 33 ms : %d)", mMesureImage.nombre, mMesureImage.auDela33ms);
        const NkString l3 = NkString::Format("Réseau : envoi %.0f o/s, réception %.0f o/s", mDebitEnvoi, mDebitRecu);
        const NkString l4 = mMode == Mode::Invite
            ? NkString::Format("Aller-retour : moyenne %.1f ms, pire %.1f ms (%d pings)", mLatence.Moyenne(), mLatence.pire, mLatence.nombre)
            : NkString::Format("Chargement : %.0f ms (fil) + %.0f ms (carte graphique)", mChargement.DureeMs(), mDureeEnvoiMs);
        mDessin.Texte(r, l1.CStr(), 16.f, y, 16, c); y += 24.f;
        mDessin.Texte(r, l2.CStr(), 16.f, y, 16, c); y += 24.f;
        mDessin.Texte(r, l3.CStr(), 16.f, y, 16, c); y += 24.f;
        mDessin.Texte(r, l4.CStr(), 16.f, y, 16, c);
    }

    // -----------------------------------------------------------------------------------------
    // Les mesures (MESURES.md) : écrites dans mesures/, une ligne par lancement.
    // -----------------------------------------------------------------------------------------
    void EcrireMesures() {
        const NkString dossier = mRacine + "/mesures";
        NkDirectory::CreateRecursive(dossier.CStr());
        const char *mode = mMode == Mode::Seul ? "seul" : (mMode == Mode::Hote ? "hote" : "invite");
        const float64 debitEnvoi = mSecondesDebit ? mSommeDebitEnvoi / mSecondesDebit : 0.0;
        const float64 debitRecu = mSecondesDebit ? mSommeDebitRecu / mSecondesDebit : 0.0;
        const NkString ligne = NkString::Format(
            "mode=%s images=%d moyenne_ms=%.3f pire_ms=%.3f au_dela_16ms=%d au_dela_33ms=%d "
            "chargement_fil_ms=%.1f envoi_gpu_ms=%.1f envoi_octets_s=%.0f reception_octets_s=%.0f "
            "aller_retour_moy_ms=%.2f aller_retour_pire_ms=%.2f pings=%d instantanes_recus=%u pas=%d rang_pire=%d",
            mode, mMesureImage.nombre, mMesureImage.Moyenne() / 1000.0, mMesureImage.pire / 1000.0,
            mMesureImage.auDela16ms, mMesureImage.auDela33ms, mChargement.DureeMs(), mDureeEnvoiMs,
            debitEnvoi, debitRecu, mLatence.Moyenne(), mLatence.pire, mLatence.nombre, mInstantanesRecus, mMatch.pas, mRangPire);
        const NkString chemin = dossier + "/mesures_" + mode + ".txt";
        NkFile f(chemin.CStr(), NkFileMode::NK_APPEND);
        if (f.IsOpen()) { f.WriteLine(ligne.CStr()); f.Flush(); }
        logger.Info("[Mesures] {0}", ligne.CStr());
    }

    // -----------------------------------------------------------------------------------------
    // La fiche de séance (docs/TESTS.md) : un fichier par partie dans seances/.
    // -----------------------------------------------------------------------------------------
    void EcrireSeance() {
        if (!mSeanceOuverte) return;
        mSeanceOuverte = false;
        if (mSeance.pas < 5 * match::PAS_PAR_SECONDE) return;   // partie quittée aussitôt : rien à dire
        const NkString dossier = mRacine + "/seances";
        NkDirectory::CreateRecursive(dossier.CStr());
        const char *mode = mMode == Mode::Seul ? "seul" : (mMode == Mode::Hote ? "hote" : "invite");
        const NkDate jour = NkDate::GetCurrent();
        const NkTime heure = NkTime::GetCurrent();
        const NkString quand = NkString::Format("%04d-%02d-%02d_%02dh%02dm%02d", jour.GetYear(), jour.GetMonth(), jour.GetDay(),
                                                heure.GetHour(), heure.GetMinute(), heure.GetSecond());
        const i32 d = ecran::Seance::Dixiemes(mSeance.pas), im = ecran::Seance::Dixiemes(mSeance.plusLongImmobile);
        NkString t = NkString::Format("# CALCIO : fiche de seance (docs/TESTS.md)\nversion=1\nquand=%s\nmode=%s\nniveau_machine=%d\njoueur=%s\n",
                                      quand.CStr(), mode, ContreMachine() ? mNiveau : 0, mAuto ? "automatique" : "humain");
        t += NkString("commandes=") + (mAvecManette ? "manette" : "clavier") + "\n";
        t += NkString::Format("duree_s=%d.%d\nmatch_fini=%d\nscore_rouge=%d\nscore_bleu=%d\n", d / 10, d % 10,
                              mMatch.periode == match::Periode::Termine ? 1 : 0, mMatch.score[0], mMatch.score[1]);
        t += "premier_mouvement_s=" + Instant(mSeance.premierMouvement) + "\n";
        static const char *const noms[ecran::Seance::NB] = {"tir", "passe", "tacle", "changer"};
        for (i32 k = 0; k < ecran::Seance::NB; ++k)
            t += NkString::Format("%s : pressions=%d sans_effet=%d premier_essai_s=%s\n", noms[k], mSeance.pressions[k],
                                  mSeance.SansEffet((ecran::Commande)k), Instant(mSeance.premierPas[k]).CStr());
        t += NkString::Format("fautes_commises=%d\nplus_longue_immobilite_s=%d.%d\naide_ouverte=%d\nchangement_auto=%d\n",
                              mSeance.fautesCommises, im / 10, im % 10, mSeance.aides, mAideAuxCommandes ? 1 : 0);
        const NkString chemin = dossier + "/seance_" + quand + "_" + mode + ".txt";
        if (NkFile::WriteAllText(chemin.CStr(), t)) logger.Info("[Seance] Fiche ecrite : {0}", chemin.CStr());
        else logger.Warn("[Seance] Fiche impossible a ecrire : {0}", chemin.CStr());
    }
    static NkString Instant(i32 pas) {
        if (pas < 0) return "jamais";
        const i32 d = ecran::Seance::Dixiemes(pas);
        return NkString::Format("%d.%d", d / 10, d % 10);
    }

    // Le dossier qui contient ressources/ : le dossier courant ou l'un de ses parents.
    static NkString TrouverRacine() {
        NkString chemin = ".";
        for (i32 i = 0; i < 6; ++i) {
            if (NkDirectory::Exists((chemin + "/ressources/planches").CStr())) return chemin;
            chemin = i == 0 ? NkString("..") : chemin + "/..";
        }
        return ".";
    }

private:
    Ecran mEcran = Ecran::Chargement;
    Mode mMode = Mode::Seul;
    i32 mDemande = 0;
    Mode mModeDemande = Mode::Seul;
    i32 mNiveau = 0;                    // seul : 0 entraînement, 1 à 5 contre l'ordinateur
    ia::Adversaire mAdversaire;
    i32 mParties = 0;                   // change la graine : deux matchs de suite ne se ressemblent pas
    i32 mLargeurDepart = 0, mHauteurDepart = 0;
    bool mPleinEcran = false, mDansGlissement = false;
    math::NkVec2u mTailleAvant{0, 0}, mPlaceAvant{0, 0}, mGlissement{0, 0};
    NkString mAdresse;
    NkString mRacine = ".";

    match::Match mMatch;   // seul / hôte : la logique ; invité : le dernier instantané reçu
    match::Match mAvant;   // l'état d'avant, pour interpoler
    ecran::Animateur mAnim[match::NB_FOOTBALLEURS];
    float64 mAccumulateur = 0.0;
    Clavier mClavier;
    Clavier mPad;                       // la manette, traduite en touches tenues ou pressées
    manettes::Manettes mManettes;
    manettes::EcranManettes mEcranManettes;
    bool mAvecManette = false;          // la dernière commande venait d'une manette : on écrit ses boutons à l'écran
    bool mManettePerdue = false, mDevant = true;
    float32 mDepuisRecherche = 0.f, mRepetition = 0.f, mLargeurTouches = 900.f;
    i32 mCurseur = 0, mCurseurNiveau = 1, mCurseurPause = 0;
    Annonce mAnnonce;
    bool mAide = false;                 // l'écran « Comment jouer » est ouvert
    ecran::Seance mSeance;
    bool mSeanceOuverte = false;        // une partie est en cours et sa fiche pas encore écrite
    float32 mFinDepuis = 0.f;

    // Notre touche (effet/). Seul et hôte : il joue le match ; invité : ce que l'hôte en dit.
    effet::Jeu mJeu;
    effet::Plan mPlan;                  // le plan du joueur de cette machine, gardé d'un match à l'autre
    bool mPlanOuvert = false;
    i32 mLignePlan = 0;
    ia::Adversaire mPilote;             // --auto : l'ordinateur tient aussi notre manette
    effet::Commande mDerniereTouche, mDerniereInvite;
    effet::Jauge mJaugeInvite;
    i32 mDepuisChoc = 1000;

    // La mise en scène : rien ici ne change le match.
    bool mAideAuxCommandes = true;
    ecran::Statistiques mStats;
    ecran::Ralenti mRalenti;
    ecran::Effets mEffets;
    ecran::Camera mCamera;
    PhaseBut mPhaseBut = PhaseBut::Aucune;
    bool mPause = false, mMiTemps = false, mVueLarge = false;
    float32 mDepuisScene = 0.f, mTemps = 0.f, mTempsCamera = 0.f, mJoie = 0.f;
    i32 mTireur = -1;                   // celui qui a joué le ballon en dernier

    ecran::Vue mVue;
    ecran::Dessin mDessin;
    bool mDessinPret = false;
    ecran::Chargement mChargement;
    float64 mDureeEnvoiMs = 0.0;
    bool mChargementTermine = false;
    son::Son mSon;

    reseau::Transport mTransport;
    NkVector<reseau::Paquet> mRecus;
    reseau::FileEntrees mFile;          // hôte : les entrées de l'invité
    reseau::Historique mEnvoyes;        // hôte : les instantanés envoyés, références possibles du delta
    reseau::Historique mRecusParNumero; // invité : les instantanés reçus, pour lire les deltas
    u32 mAccuse = 0;                    // hôte : le dernier instantané que l'invité dit avoir reçu
    effet::Predicteur mPredicteur;     // invité : ses entrées pas encore jouées
    effet::Commande mDernieres[reseau::ENTREES_PAR_MESSAGE];
    u32 mNumeroEntree = 0, mNumeroInstantane = 0, mDernierInstantane = 0, mEntreeAppliquee = 0;
    u32 mInstantanesRecus = 0, mNumeroPing = 0;
    float32 mDepuisInstantane = 0.f, mDepuisPing = 0.f, mDepuisMessage = 0.f;
    float32 mCorrectionX = 0.f, mCorrectionY = 0.f;
    float64 mDepuisAttente = 0.0;
    NkChrono mHorloge;
    Latence mLatence;

    // Mesures.
    NkChrono mChronoImage;
    ecran::MesureImage mMesureImage;
    i32 mImages = 0;
    i32 mOuvertureAdresse = 0;
    i32 mRangPire = -1;
    i32 mImagesAMesurer = 0;
    i32 mPenaltyDEssai = -1;
    bool mAuto = false, mTempsFixe = false;
    i32 mAvance = 0;
    NkString mCapture;
    bool mAfficherMesures = false;
    float32 mDepuisDebit = 0.f, mDebitEnvoi = 0.f, mDebitRecu = 0.f;
    uint64 mEnvoyesAvant = 0, mRecusAvant = 0;
    float64 mSommeDebitEnvoi = 0.0, mSommeDebitRecu = 0.0;
    i32 mSecondesDebit = 0;
};

} // namespace

int nkmain(const NkEntryState &state) {
    return NkCanvasApp::Run<Calcio>(state);
}
