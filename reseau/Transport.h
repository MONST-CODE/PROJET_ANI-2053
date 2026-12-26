// reseau/Transport.h : accueillir ou rejoindre une partie par NKNetwork, dans un fil (membre B, S3).
//
// Le transport porte des octets et rien d'autre : la forme des messages est dans Messages.h.
//
// Pourquoi un fil (plan J08, § 2.8) : recevoir et envoyer ne doit jamais retenir l'image. La
// boucle du jeu dépose ses messages dans une boîte de départ et prend ceux de la boîte
// d'arrivée ; ces deux gestes ne coûtent qu'un verrou très court. C'est le fil du transport qui
// parle à NKNetwork (DrainAll, SendTo), à son propre rythme.
//
//     boucle du jeu ── Envoyer() ──► [départs] ──► fil du transport ──► NkConnectionManager
//     boucle du jeu ◄── Recevoir() ── [arrivées] ◄── fil du transport ◄── NkConnectionManager
#pragma once

#include "NKNetwork/NKNetwork.h"
#include "NKThreading/NkThread.h"
#include "NKThreading/NkMutex.h"
#include "NKCore/NkAtomic.h"
#include "NKContainers/Sequential/NkVector.h"

#include "Messages.h"
#include "Adresses.h"

namespace reseau {

using namespace nkentseu;

// Le port de CALCIO : 78 pour J08, 53 pour ANI-2053.
constexpr uint16 PORT_CALCIO = 7853;

enum class EtatLien : int32 {
    Arrete,      // rien n'est lancé
    Attente,     // l'hôte attend un invité, ou l'invité attend la réponse de l'hôte
    Connecte,    // les deux machines se parlent
    Perdu,       // l'autre est parti, ou ne répond plus
    Echec,       // impossible d'ouvrir le port ou de joindre l'adresse
};

// Un message qui attend dans une boîte.
struct Paquet {
    u8 octets[TAILLE_MAX_MESSAGE];
    int32 taille = 0;
    bool fiable = false;
};

class Transport {
public:
    Transport() = default;
    ~Transport() { Arreter(); }
    Transport(const Transport &) = delete;
    Transport &operator=(const Transport &) = delete;

    // L'hôte ouvre le port et attend un invité (un seul : c'est un match à deux).
    bool Accueillir(uint16 port = PORT_CALCIO);
    // L'invité rejoint l'hôte par son adresse IP (« 192.168.1.12 », ou « 127.0.0.1 »).
    bool Rejoindre(const char *adresse, uint16 port = PORT_CALCIO);
    // Ferme proprement : prévient l'autre, arrête le fil, libère le port.
    void Arreter();

    // Fil du jeu : déposer un message. `fiable` : canal fiable et ordonné (événements) ;
    // sinon le canal rapide, qui peut perdre (entrées, instantanés).
    void Envoyer(const u8 *octets, int32 taille, bool fiable);
    // Fil du jeu : prend tous les messages arrivés depuis le dernier appel.
    void Recevoir(NkVector<Paquet> &sortie);

    // Les adresses de cette machine, rangées de la plus probable à la moins probable (l'hôte les
    // affiche). Vide tant que le fil ne les a pas trouvées. Rend leur nombre.
    static constexpr i32 MAX_ADRESSES = 3;
    i32 AdressesLocales(AdresseIPv4 sortie[MAX_ADRESSES]);

    EtatLien Etat() const { return (EtatLien)mEtat.Load(NkMemoryOrder::NK_ACQUIRE); }
    bool EstHote() const { return mHote; }

    // Mesures (lues par l'écran pour MESURES.md).
    uint64 OctetsEnvoyes() const { return mOctetsEnvoyes.Load(NkMemoryOrder::NK_RELAXED); }
    uint64 OctetsRecus() const { return mOctetsRecus.Load(NkMemoryOrder::NK_RELAXED); }
    float32 LatenceMoteurMs() const;   // l'estimation de NKNetwork (rttMs), pour comparer

private:
    void Boucle();
    void ChercherAdresses();
    void Poser(EtatLien e) { mEtat.Store((int32)e, NkMemoryOrder::NK_RELEASE); }

    net::NkConnectionManager mReseau;
    threading::NkThread mFil;
    threading::NkMutex mVerrou;          // protège les deux boîtes
    NkVector<Paquet> mDeparts;
    NkVector<Paquet> mArrivees;
    AdresseIPv4 mAdresses[MAX_ADRESSES];   // sous mVerrou aussi
    i32 mNbAdresses = 0;

    NkAtomic<int32> mEtat{(int32)EtatLien::Arrete};
    NkAtomic<bool> mEnMarche{false};
    NkAtomic<uint64> mPair{0};
    NkAtomic<uint64> mOctetsEnvoyes{0};
    NkAtomic<uint64> mOctetsRecus{0};
    bool mHote = false;
    bool mPlateforme = false;            // NkSocket::PlatformInit a réussi
};

} // namespace reseau
