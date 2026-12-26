// ecran/NkCanvasGUIApp.cpp : CALCIO, la fenêtre du jeu (membre B, « la tribune »).
//
// S2 : la première fenêtre (13/12) devient le jeu : on hérite de NkCanvasApp, qui fournit la
//      fenêtre, la boucle et les événements ; on remplit OnUpdate, OnRender et OnEvent.
// S3 : le son sur les événements de la logique, le réseau (hôte / invité), les gestes animés.
// S4 : le chargement dans un fil, la prédiction de l'invité, les réglages du son enregistrés.
// S5 : de vrais joueurs : l'adresse de l'hôte à l'écran, « Comment jouer » (F1), la fiche de séance.
//
// UNE SEULE BOUCLE (plan J08, § 3) :
//   lire les entrées -> faire avancer la logique d'autant de pas fixes (1/60 s) que le temps
//   écoulé le demande -> envoyer / recevoir -> dessiner en interpolant -> jouer les sons.
// La logique ne voit jamais le temps d'image : elle avance par pas entiers.
//
// Trois façons de jouer :
//   Seul   : entraînement, l'humain commande l'équipe Rouge ; la Bleue ne bouge pas.
//   Hôte   : cette machine calcule tout ; l'invité commande l'équipe Bleue à distance.
//   Invité : cette machine affiche ce que l'hôte envoie et ne prédit que son footballeur.
//
// Ligne de commande (pour lancer vite, et pour les mesures de MESURES.md) :
//   JeuMeme                         le menu
//   JeuMeme seul | hote | invite 192.168.1.12
//   ... --mesure 1800               joue seul 1 800 images puis écrit les mesures et quitte
//   ... --auto                      un joueur automatique tient le clavier (pour les mesures)
//   ... --capture fichier.png       capture l'écran à la fin de la mesure
//   ... --f3                        affiche le panneau des mesures dès le départ
//   JeuMeme menu --mesure 60        reste au menu (pour en capturer l'image)
//   JeuMeme menu --aide --mesure 60 la même chose, avec « Comment jouer » ouvert
#include "NKWindow/NKMain.h"
#include "NKCanvas/App/NkCanvasApp.h"
#include "NKEvent/NkKeyboardEvent.h"
#include "NKFileSystem/NkDirectory.h"
#include "NKFileSystem/NkFile.h"
#include "NKTime/NkChrono.h"
#include "NKTime/NkDate.h"
#include "NKTime/NkTimes.h"
#include "NKLogger/NkLog.h"

#include "../regles/Regles.h"
#include "../son/Son.h"
#include "../reseau/Transport.h"
#include "../reseau/Messages.h"
#include "../reseau/Prediction.h"
#include "Animation.h"
#include "Dessin.h"
#include "Chargement.h"
#include "Seance.h"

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

enum class Ecran { Chargement, Menu, Adresse, Attente, Match, Fin };
enum class Mode { Seul, Hote, Invite };

// Ce que le clavier demande. Les déplacements se lisent tels quels à chaque pas ; les gestes
// (tir, passe, tacle, changer) sont retenus jusqu'au pas suivant : une pression brève entre deux
// pas n'est jamais perdue, et ne joue qu'une fois.
struct Clavier {
    bool gauche = false, droite = false, haut = false, bas = false;
    bool tir = false, passe = false, tacle = false, changer = false;

    match::Entree Lire() {
        match::Entree e;
        e.dx = (signed char)((droite ? 1 : 0) - (gauche ? 1 : 0));
        e.dy = (signed char)((bas ? 1 : 0) - (haut ? 1 : 0));
        e.tir = tir; e.passe = passe; e.tacle = tacle; e.changer = changer;
        tir = passe = tacle = changer = false;
        return e;
    }
    void Lacher() { *this = Clavier{}; }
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
        Config().resizable = false;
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
            else if (a == "hote") { mDemande = 1; mModeDemande = Mode::Hote; }
            else if (a == "invite") {
                mDemande = 1; mModeDemande = Mode::Invite;
                if (i + 1 < args.Size() && args[i + 1].CStr()[0] != '-') mAdresse = args[++i];
            }
            else if (a == "--mesure" && i + 1 < args.Size()) mImagesAMesurer = (i32)args[++i].ToInt32();
            else if (a == "menu") mDemande = 2;               // rester au menu (captures)
            else if (a == "--auto") mAuto = true;
            else if (a == "--f3") mAfficherMesures = true;
            else if (a == "--aide") mAide = true;             // ouvre « Comment jouer » (captures)
            else if (a == "--capture" && i + 1 < args.Size()) mCapture = args[++i];
        }
        if (mImagesAMesurer > 0 && !mDemande) { mDemande = 1; mModeDemande = Mode::Seul; }
        return NkOptional<int>();
    }

    bool OnInit() override {
        mRacine = TrouverRacine();
        logger.Info("[CALCIO] Ressources lues depuis : {0}", mRacine.CStr());
        // La police d'abord (elle est dans le programme, c'est immédiat) : l'écran de chargement
        // peut écrire « Chargement… » pendant que le fil lit le reste.
        mDessin.ChargerPolice(*Target().GetRenderer());
        mSon.ChargerReglages((mRacine + "/reglages_son.txt").CStr());
        mSon.Demarrer();
        mChargement.Lancer(mRacine, mSon);
        mEcran = Ecran::Chargement;
        return true;
    }

    void OnShutdown() override {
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

        switch (mEcran) {
            case Ecran::Chargement: MettreAJourChargement(); break;
            case Ecran::Menu:       mSon.Musique(true); mSon.Foule(false, 0, 0); break;
            case Ecran::Adresse:    break;
            case Ecran::Attente:    MettreAJourAttente(dt); break;
            case Ecran::Match:      MettreAJourMatch(dt); break;
            case Ecran::Fin:        MettreAJourMatch(dt); break;
        }
        if (mAnnonce.reste > 0.f) mAnnonce.reste -= dt;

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
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) mAnim[i] = ecran::Animateur{};
        mAccumulateur = 0.0;
        mFile = reseau::FileEntrees{};
        mPredicteur = reseau::Predicteur{};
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
        Annoncer("Coup d'envoi", NkColor2D(255, 255, 255, 255));
        mSon.Jouer(son::Bruitage::Sifflet);
    }

    void RetourMenu(const char *pourquoi) {
        EcrireSeance();
        mAide = false;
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
        if (mAide && mMode == Mode::Seul) { mAccumulateur = 0.0; mClavier.Lacher(); return; }

        // Les pas fixes : autant que le temps écoulé le demande, jamais plus de cinq d'un coup.
        mAccumulateur += dt;
        i32 pas = 0;
        while (mAccumulateur >= DUREE_PAS && pas < PAS_MAX_PAR_IMAGE) {
            if (mAuto) JoueurAutomatique();
            if (mMode == Mode::Invite) PasInvite(); else PasHote();
            mAccumulateur -= DUREE_PAS;
            ++pas;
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

    // Seul ou hôte : cette machine fait avancer la logique.
    void PasHote() {
        mAvant = mMatch;
        match::Entree entrees[2];
        entrees[0] = mClavier.Lire();
        if (mSeanceOuverte) mSeance.Entree(entrees[0]);
        if (mMode == Mode::Hote) entrees[1] = mFile.Prendre();
        mMatch.Pas(entrees);
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) mAnim[i].Pas(mMatch.joueurs[i].action);
        ApresEvenements(mMatch.evenements, mMatch.nbEvenements);

        if (mMode == Mode::Hote) {
            u8 octets[reseau::TAILLE_MAX_MESSAGE];
            if (mMatch.nbEvenements > 0) {
                const i32 n = reseau::EcrireEvenements((u32)mMatch.pas, mMatch.evenements, mMatch.nbEvenements,
                                                       octets, reseau::TAILLE_MAX_MESSAGE);
                mTransport.Envoyer(octets, n, true);
            }
            if (mMatch.pas % reseau::PAS_PAR_INSTANTANE == 0) {
                const i32 n = reseau::EcrireInstantane(mMatch, ++mNumeroInstantane, mFile.dernierApplique,
                                                       octets, reseau::TAILLE_MAX_MESSAGE);
                mTransport.Envoyer(octets, n, false);
            }
        }
    }

    // Invité : il envoie son entrée et la prédit ; l'état, lui, vient de l'hôte.
    void PasInvite() {
        const match::Entree e = mClavier.Lire();
        if (mSeanceOuverte) mSeance.Entree(e);
        ++mNumeroEntree;
        mPredicteur.Noter(mNumeroEntree, e);
        for (i32 k = reseau::ENTREES_PAR_MESSAGE - 1; k > 0; --k) mDernieres[k] = mDernieres[k - 1];
        mDernieres[0] = e;

        reseau::MessageEntrees m;
        m.dernierNumero = mNumeroEntree;
        m.instantaneRecu = mDernierInstantane;
        m.nombre = (i32)(mNumeroEntree < (u32)reseau::ENTREES_PAR_MESSAGE ? mNumeroEntree : (u32)reseau::ENTREES_PAR_MESSAGE);
        for (i32 k = 0; k < m.nombre; ++k) m.entrees[k] = mDernieres[k];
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
                if (type == (u32)reseau::TypeMessage::Entrees) {
                    reseau::MessageEntrees m;
                    if (reseau::LireEntrees(p.octets, p.taille, m)) mFile.Recevoir(m);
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
            } else if (type == (u32)reseau::TypeMessage::Instantane && mEcran != Ecran::Attente) {
                RecevoirInstantane(p);
            } else if (type == (u32)reseau::TypeMessage::Evenements && mEcran != Ecran::Attente) {
                match::Evenement ev[match::MAX_EVENEMENTS];
                i32 nombre = 0; u32 pasEv = 0;
                if (reseau::LireEvenements(p.octets, p.taille, pasEv, ev, nombre)) {
                    ApresEvenements(ev, nombre);
                    LancerGestes(ev, nombre);
                }
            } else if (type == (u32)reseau::TypeMessage::Pong) {
                u32 numero, heure;
                if (reseau::LirePing(p.octets, p.taille, reseau::TypeMessage::Pong, numero, heure)) {
                    const u32 maintenant = (u32)(mHorloge.Elapsed().ToMicroseconds());
                    mLatence.Ajouter((float64)(maintenant - heure) / 1000.0);
                }
            }
        }
    }

    void RecevoirInstantane(const reseau::Paquet &p) {
        match::Match recu = mMatch;
        u32 numero = 0, appliquee = 0;
        if (!reseau::LireInstantane(p.octets, p.taille, recu, numero, appliquee)) return;
        if (numero <= mDernierInstantane) return;   // en retard ou en double : déjà dépassé
        ++mInstantanesRecus;

        // Ce que l'invité voyait de son footballeur juste avant, pour adoucir la correction.
        const i32 moi = mMatch.actif[1];
        const match::Footballeur avant = mPredicteur.Predire(mMatch.joueurs[moi], mEntreeAppliquee);

        // Les animations avancent d'autant de pas que l'hôte en a joué depuis l'instantané d'avant.
        i32 pas = recu.pas - mMatch.pas;
        if (pas < 0) pas = 0;
        if (pas > 30) pas = 30;
        for (i32 k = 0; k < pas; ++k)
            for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) mAnim[i].Pas(recu.joueurs[i].action);

        mAvant = mMatch;
        mMatch = recu;
        mDernierInstantane = numero;
        mEntreeAppliquee = appliquee;
        mDepuisInstantane = 0.f;

        if (recu.actif[1] == moi) {
            const match::Footballeur apres = mPredicteur.Predire(mMatch.joueurs[moi], mEntreeAppliquee);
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
        mSon.JouerEvenements(ev, nombre);
        if (mSeanceOuverte) mSeance.Evenements(ev, nombre, mMode == Mode::Invite ? 1 : 0);
        for (i32 i = 0; i < nombre; ++i) {
            const match::Evenement &e = ev[i];
            const NkColor2D c = e.equipe >= 0 ? ecran::CouleurEquipe(e.equipe) : NkColor2D(255, 255, 255, 255);
            switch (e.type) {
                case match::TypeEvenement::But:         Annoncer("But !", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::Faute:       Annoncer("Coup franc", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::Touche:      Annoncer("Touche", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::Corner:      Annoncer("Corner", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::SortieDeBut: Annoncer("Sortie de but", c, ecran::NomEquipe(e.equipe)); break;
                case match::TypeEvenement::MiTemps:     Annoncer("Mi-temps", NkColor2D(255, 255, 255, 255), "changement de côté"); break;
                case match::TypeEvenement::FinDuMatch:  Annoncer("Fin du match", NkColor2D(255, 255, 255, 255)); break;
                default: break;
            }
        }
    }

    void Annoncer(const char *texte, const NkColor2D &c, const char *detail = nullptr) {
        mAnnonce.texte = texte;
        mAnnonce.detail = detail ? detail : "";
        mAnnonce.couleur = c;
        mAnnonce.reste = 2.5f;
    }

    // Le joueur automatique des mesures : il court en rond autour du ballon, tire de temps en
    // temps, et change de footballeur. Sans hasard de la machine : la même partie à chaque fois.
    void JoueurAutomatique() {
        const i32 moi = mMode == Mode::Invite ? mMatch.actif[1] : mMatch.actif[0];
        const match::Footballeur &f = mMatch.joueurs[moi];
        const i32 dx = mMatch.ballon.x - f.x, dy = mMatch.ballon.y - f.y;
        mClavier.Lacher();
        mClavier.droite = dx > 300; mClavier.gauche = dx < -300;
        mClavier.bas = dy > 300; mClavier.haut = dy < -300;
        ++mPasAuto;
        if (mPasAuto % 47 == 0) mClavier.tir = true;
        if (mPasAuto % 131 == 0) mClavier.passe = true;
        if (mPasAuto % 173 == 0) mClavier.tacle = true;
        if (mPasAuto % 307 == 0) mClavier.changer = true;
    }

    // -----------------------------------------------------------------------------------------
    // Les entrées
    // -----------------------------------------------------------------------------------------
    bool OnEvent(const NkEvent &event) override {
        if (const NkKeyPressEvent *k = event.As<NkKeyPressEvent>()) { Touche(k->GetKey(), true); return true; }
        if (const NkKeyReleaseEvent *k = event.As<NkKeyReleaseEvent>()) { Touche(k->GetKey(), false); return true; }
        if (const NkTextInputEvent *t = event.As<NkTextInputEvent>()) {
            if (mEcran == Ecran::Adresse) {
                const uint32 c = t->GetCodepoint();
                const bool permis = (c >= '0' && c <= '9') || c == '.' || c == '-' ||
                                    (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
                if (permis && mAdresse.Length() < 40) mAdresse += (char)c;
            }
            return true;
        }
        return false;
    }

    void Touche(NkKey touche, bool appuyee) {
        // Les déplacements : les flèches, ou ZQSD (WASD en QWERTY : NKEvent donne la POSITION).
        switch (touche) {
            case NkKey::NK_LEFT:  case NkKey::NK_A: mClavier.gauche = appuyee; return;
            case NkKey::NK_RIGHT: case NkKey::NK_D: mClavier.droite = appuyee; return;
            case NkKey::NK_UP:    case NkKey::NK_W: mClavier.haut = appuyee; return;
            case NkKey::NK_DOWN:  case NkKey::NK_S: mClavier.bas = appuyee; return;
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
                if (touche == NkKey::NK_NUM1 || touche == NkKey::NK_NUMPAD_1) Lancer(Mode::Seul);
                else if (touche == NkKey::NK_NUM2 || touche == NkKey::NK_NUMPAD_2) Lancer(Mode::Hote);
                else if (touche == NkKey::NK_NUM3 || touche == NkKey::NK_NUMPAD_3) {
                    if (mAdresse.Empty()) mAdresse = "127.0.0.1";
                    mEcran = Ecran::Adresse;
                }
                else if (touche == NkKey::NK_NUM4 || touche == NkKey::NK_NUMPAD_4) OuvrirAide();
                else if (touche == NkKey::NK_ESCAPE) Quit();
                break;
            case Ecran::Adresse:
                if (touche == NkKey::NK_BACK && !mAdresse.Empty()) mAdresse = NkString(mAdresse.CStr(), mAdresse.Length() - 1);
                else if ((touche == NkKey::NK_ENTER || touche == NkKey::NK_NUMPAD_ENTER) && !mAdresse.Empty()) Rejoindre();
                else if (touche == NkKey::NK_ESCAPE) mEcran = Ecran::Menu;
                break;
            case Ecran::Attente:
                if (touche == NkKey::NK_ESCAPE) RetourMenu(nullptr);
                break;
            case Ecran::Match:
                if (touche == NkKey::NK_K || touche == NkKey::NK_SPACE) mClavier.tir = true;
                else if (touche == NkKey::NK_J) mClavier.passe = true;
                else if (touche == NkKey::NK_L) mClavier.tacle = true;
                else if (touche == NkKey::NK_H || touche == NkKey::NK_LSHIFT) mClavier.changer = true;
                else if (touche == NkKey::NK_ESCAPE) RetourMenu(nullptr);
                break;
            case Ecran::Fin:
                if (touche == NkKey::NK_ENTER || touche == NkKey::NK_ESCAPE || touche == NkKey::NK_NUMPAD_ENTER) RetourMenu(nullptr);
                break;
            case Ecran::Chargement:
                break;
        }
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
            case Ecran::Adresse:    DessinerAdresse(r); break;
            case Ecran::Attente:    DessinerAttente(r); break;
            case Ecran::Match:
            case Ecran::Fin:        DessinerMatch(r); break;
        }
        if (mAide) DessinerAide(r);
        else if (mAnnonce.reste > 0.f && mAnnonce.texte) DessinerAnnonce(r);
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
        if (mDessinPret) mDessin.Terrain(r, mVue);
        r.DrawFilledRect(NkRect2f(0.f, 0.f, ecran::LARGEUR_ECRAN, ecran::HAUTEUR_ECRAN), NkColor2D(10, 14, 18, voile));
    }

    void DessinerMenu(NkRenderer2D &r) {
        FondTerrain(r, 170);
        const float32 cx = ecran::LARGEUR_ECRAN * .5f;
        const NkColor2D blanc(255, 255, 255, 255), gris(190, 196, 200, 255);
        mDessin.TexteCentre(r, "CALCIO", cx, 110.f, 96, blanc, true);
        mDessin.TexteCentre(r, "Le match du quartier, en réseau", cx, 230.f, 26, NkColor2D(240, 200, 60, 255));
        const char *choix[4] = {"1   Jouer seul (entraînement)", "2   Accueillir une partie (hôte)",
                                "3   Rejoindre une partie (invité)", "4   Comment jouer"};
        for (i32 i = 0; i < 4; ++i) mDessin.Texte(r, choix[i], cx - 210.f, 300.f + i * 50.f, 28, blanc);
        mDessin.Texte(r, "Échap   Quitter", cx - 210.f, 300.f + 4 * 50.f, 28, gris);
        DessinerSon(r, cx, 560.f);
        mDessin.TexteCentre(r, "Deux mi-temps de 3 minutes. L'Équipe Rouge contre l'Équipe Bleue.", cx, 650.f, 18, gris);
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
        mDessin.TexteCentre(r, "Entrée pour rejoindre · Échap pour revenir", cx, 420.f, 20, NkColor2D(190, 196, 200, 255));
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
        mDessin.TexteCentre(r, "Échap pour annuler", cx, 520.f, 20, NkColor2D(190, 196, 200, 255));
    }

    void DessinerMatch(NkRenderer2D &r) {
        if (!mDessinPret) return;
        mDessin.Terrain(r, mVue);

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
            if (mMatch.actif[1] == i && mMode != Mode::Seul) c.marque = 1;
            // L'invité voit son footballeur où il le prédit, pas où l'hôte l'a vu il y a 50 ms.
            if (mMode == Mode::Invite && i == mMatch.actif[1]) {
                const match::Footballeur p = mPredicteur.Predire(b, mEntreeAppliquee);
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
        mDessin.Corps(r, mVue, corps, match::NB_FOOTBALLEURS + 1, ballon);

        DessinerBandeau(r);
        DessinerTouches(r);
        if (mEcran == Ecran::Fin) DessinerFin(r);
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
        if (mMode == Mode::Seul) lien = "Entraînement";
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
        static const char *const lignes[][2] = {
            {"Flèches ou ZQSD", "courir"},
            {"J", "passer au coéquipier le plus proche"},
            {"K ou Espace", "tirer vers le but adverse"},
            {"L", "tacler"},
            {"H", "prendre le footballeur le plus proche du ballon"},
        };
        float32 y = 130.f;
        for (const auto &l : lignes) {
            mDessin.Texte(r, l[0], g, y, 24, jaune);
            mDessin.Texte(r, l[1], g + 240.f, y, 24, blanc);
            y += 40.f;
        }
        y += 16.f;
        static const char *const regles[] = {
            "Ton footballeur porte un anneau et une flèche au-dessus de la tête.",
            "Pour tirer ou passer, il faut être tout près du ballon.",
            "Un tacle prend le ballon. S'il touche l'adversaire sans le ballon : faute, coup franc.",
            "Le ballon sort : touche, corner ou sortie de but, pour l'autre équipe.",
            "Deux mi-temps de 3 minutes ; on change de côté à la mi-temps.",
        };
        for (const char *t : regles) { mDessin.Texte(r, t, g, y, 20, gris); y += 34.f; }
        const bool pause = mEcran == Ecran::Match && mMode == Mode::Seul;
        const bool continu = mEcran == Ecran::Match && mMode != Mode::Seul;
        mDessin.TexteCentre(r, pause ? "Le match est en pause.  Entrée ou F1 : reprendre"
                             : continu ? "Attention : le match continue !  Entrée ou F1 : fermer"
                                       : "Entrée ou F1 : fermer", cx, 640.f, 22, continu ? NkColor2D(255, 150, 110, 255) : jaune);
    }

    void DessinerTouches(NkRenderer2D &r) {
        r.DrawFilledRect(NkRect2f(0.f, ecran::HAUTEUR_ECRAN - 24.f, ecran::LARGEUR_ECRAN, 24.f), NkColor2D(16, 20, 24, 200));
        mDessin.TexteCentre(r, "Flèches ou ZQSD : courir   J : passe   K ou Espace : tir   L : tacle   H : changer   F1 : comment jouer   Échap : menu",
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
        r.DrawFilledRect(NkRect2f(cx - 330.f, 250.f, 660.f, 220.f), NkColor2D(16, 20, 24, 225));
        r.DrawRectOutline(NkRect2f(cx - 330.f, 250.f, 660.f, 220.f), NkColor2D(240, 200, 60, 255), 2.f);
        mDessin.TexteCentre(r, "Mi-temps terminée, match terminé", cx, 270.f, 22, NkColor2D(200, 200, 200, 255));
        const i32 v = mMatch.Vainqueur();
        if (v < 0) mDessin.TexteCentre(r, "Match nul", cx, 315.f, 48, NkColor2D(255, 255, 255, 255), true);
        else {
            const NkString texte = NkString::Format("Victoire de l'%s", v == 0 ? "Équipe Rouge" : "Équipe Bleue");
            mDessin.TexteCentre(r, texte.CStr(), cx, 315.f, 44, ecran::CouleurEquipe(v), true);
        }
        const NkString score = NkString::Format("%d - %d", mMatch.score[0], mMatch.score[1]);
        mDessin.TexteCentre(r, score.CStr(), cx, 375.f, 30, NkColor2D(255, 255, 255, 255));
        mDessin.TexteCentre(r, "Entrée : revenir au menu", cx, 428.f, 18, NkColor2D(190, 196, 200, 255));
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
        NkString t = NkString::Format("# CALCIO : fiche de seance (docs/TESTS.md)\nversion=1\nquand=%s\nmode=%s\njoueur=%s\n",
                                      quand.CStr(), mode, mAuto ? "automatique" : "humain");
        t += NkString::Format("duree_s=%d.%d\nmatch_fini=%d\nscore_rouge=%d\nscore_bleu=%d\n", d / 10, d % 10,
                              mMatch.periode == match::Periode::Termine ? 1 : 0, mMatch.score[0], mMatch.score[1]);
        t += "premier_mouvement_s=" + Instant(mSeance.premierMouvement) + "\n";
        static const char *const noms[ecran::Seance::NB] = {"tir", "passe", "tacle", "changer"};
        for (i32 k = 0; k < ecran::Seance::NB; ++k)
            t += NkString::Format("%s : pressions=%d sans_effet=%d premier_essai_s=%s\n", noms[k], mSeance.pressions[k],
                                  mSeance.SansEffet((ecran::Commande)k), Instant(mSeance.premierPas[k]).CStr());
        t += NkString::Format("fautes_commises=%d\nplus_longue_immobilite_s=%d.%d\naide_ouverte=%d\n",
                              mSeance.fautesCommises, im / 10, im % 10, mSeance.aides);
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
    NkString mAdresse;
    NkString mRacine = ".";

    match::Match mMatch;   // seul / hôte : la logique ; invité : le dernier instantané reçu
    match::Match mAvant;   // l'état d'avant, pour interpoler
    ecran::Animateur mAnim[match::NB_FOOTBALLEURS];
    float64 mAccumulateur = 0.0;
    Clavier mClavier;
    Annonce mAnnonce;
    bool mAide = false;                 // l'écran « Comment jouer » est ouvert
    ecran::Seance mSeance;
    bool mSeanceOuverte = false;        // une partie est en cours et sa fiche pas encore écrite
    float32 mFinDepuis = 0.f;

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
    reseau::Predicteur mPredicteur;     // invité : ses entrées pas encore jouées
    match::Entree mDernieres[reseau::ENTREES_PAR_MESSAGE];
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
    i32 mRangPire = -1;
    i32 mImagesAMesurer = 0;
    bool mAuto = false;
    i32 mPasAuto = 0;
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
