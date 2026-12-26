// reseau/Transport.cpp : voir Transport.h (membre B, S3).
#include "Transport.h"

#include "NKTime/NkChrono.h"
#include "NKLogger/NkLog.h"

namespace reseau {

bool Transport::Accueillir(uint16 port) {
    Arreter();
    if (!mPlateforme) mPlateforme = NkSocket::PlatformInit() == NkNetResult::NK_NET_OK;
    if (!mPlateforme) { Poser(EtatLien::Echec); return false; }

    mHote = true;
    // Les rappels de NKNetwork tournent dans SON fil réseau : on ne touche qu'à des atomiques.
    mReseau.onPeerConnected = [this](NkPeerId pair) {
        mPair.Store(pair.value, NkMemoryOrder::NK_RELAXED);
        Poser(EtatLien::Connecte);
        logger.Info("[Reseau] Un invite a rejoint la partie.");
    };
    mReseau.onPeerDisconnected = [this](NkPeerId, const char *raison) {
        Poser(EtatLien::Perdu);
        logger.Warn("[Reseau] L'invite est parti ({0}).", raison ? raison : "sans raison");
    };
    if (mReseau.StartServer(port, 1) != NkNetResult::NK_NET_OK) {
        logger.Error("[Reseau] Impossible d'ouvrir le port {0}.", port);
        Poser(EtatLien::Echec);
        return false;
    }
    Poser(EtatLien::Attente);
    mEnMarche.Store(true, NkMemoryOrder::NK_RELEASE);
    mFil.Start([this](void *) { Boucle(); });
    logger.Info("[Reseau] Partie ouverte sur le port {0}.", port);
    return true;
}

bool Transport::Rejoindre(const char *adresse, uint16 port) {
    Arreter();
    if (!mPlateforme) mPlateforme = NkSocket::PlatformInit() == NkNetResult::NK_NET_OK;
    if (!mPlateforme) { Poser(EtatLien::Echec); return false; }

    mHote = false;
    mReseau.onPeerConnected = [this](NkPeerId pair) {
        mPair.Store(pair.value, NkMemoryOrder::NK_RELAXED);
        Poser(EtatLien::Connecte);
        logger.Info("[Reseau] Connecte a l'hote.");
    };
    mReseau.onPeerDisconnected = [this](NkPeerId, const char *raison) {
        // Pendant l'attente, une déconnexion veut dire que l'hôte n'a jamais répondu.
        Poser(Etat() == EtatLien::Attente ? EtatLien::Echec : EtatLien::Perdu);
        logger.Warn("[Reseau] Lien avec l'hote coupe ({0}).", raison ? raison : "sans raison");
    };
    if (mReseau.Connect(NkAddress(adresse, port)) != NkNetResult::NK_NET_OK) {
        logger.Error("[Reseau] Impossible de joindre {0}:{1}.", adresse, port);
        Poser(EtatLien::Echec);
        return false;
    }
    Poser(EtatLien::Attente);
    mEnMarche.Store(true, NkMemoryOrder::NK_RELEASE);
    mFil.Start([this](void *) { Boucle(); });
    logger.Info("[Reseau] Connexion demandee a {0}:{1}.", adresse, port);
    return true;
}

void Transport::Arreter() {
    if (mEnMarche.Load(NkMemoryOrder::NK_ACQUIRE)) {
        // On prévient l'autre avant de partir : il affichera « l'autre joueur est parti ».
        // Mesuré en S4 : envoyé d'ici par SendTo, l'adieu n'arrivait jamais (l'autre attendait la
        // fin de son délai de silence). Il passe donc par le fil réseau, comme tout le reste, en
        // fiable et en trois copies non fiables (un doublon ne gêne pas : l'état passe à Perdu).
        if (Etat() == EtatLien::Connecte) {
            const u8 octet = (u8)TypeMessage::AuRevoir;
            Envoyer(&octet, 1, true);
            for (i32 k = 0; k < 3; ++k) Envoyer(&octet, 1, false);
            NkChrono::SleepMilliseconds(100);   // le fil l'envoie, le moteur le pousse (tic de 16 ms)
        }
        mEnMarche.Store(false, NkMemoryOrder::NK_RELEASE);
        if (mFil.Joinable()) mFil.Join();
    }
    if (mReseau.IsRunning()) mReseau.Shutdown();
    mReseau.onPeerConnected = nullptr;
    mReseau.onPeerDisconnected = nullptr;
    {
        threading::NkScopedLock<threading::NkMutex> verrou(mVerrou);
        mDeparts.Clear();
        mArrivees.Clear();
    }
    mPair.Store(0, NkMemoryOrder::NK_RELAXED);
    Poser(EtatLien::Arrete);
}

// NkAddress::Resolve est bloquante (sa documentation l'interdit dans la boucle du jeu) : c'est le
// fil du transport qui l'appelle. Sous Windows, le nom vide désigne toutes les cartes de la machine.
void Transport::ChercherAdresses() {
    AdresseIPv4 trouvees[16];
    i32 n = 0;
    const NkVector<NkAddress> liste = NkAddress::Resolve("", PORT_CALCIO);
    for (usize i = 0; i < liste.Size() && n < 16; ++i) {
        if (!liste[i].IsIPv4()) continue;
        // Pas HostString() : elle rend « 192.192.192.192 » pour 192.168.43.161 (defaut du moteur,
        // moteur/NkSocket-HostString.diff). Les octets, eux, sont justes, dans l'ordre du reseau.
        sockaddr_storage brut{};
        socklen_t longueur = 0;
        liste[i].ToSockAddr(brut, longueur);
        const u8 *octets = reinterpret_cast<const u8 *>(&reinterpret_cast<const sockaddr_in *>(&brut)->sin_addr);
        for (i32 k = 0; k < 4; ++k) trouvees[n].o[k] = octets[k];
        ++n;
    }
    n = RangerAdresses(trouvees, n);
    if (n > MAX_ADRESSES) n = MAX_ADRESSES;
    threading::NkScopedLock<threading::NkMutex> verrou(mVerrou);
    for (i32 i = 0; i < n; ++i) mAdresses[i] = trouvees[i];
    mNbAdresses = n;
}

i32 Transport::AdressesLocales(AdresseIPv4 sortie[MAX_ADRESSES]) {
    threading::NkScopedLock<threading::NkMutex> verrou(mVerrou);
    for (i32 i = 0; i < mNbAdresses; ++i) sortie[i] = mAdresses[i];
    return mNbAdresses;
}

void Transport::Envoyer(const u8 *octets, int32 taille, bool fiable) {
    if (taille <= 0 || taille > TAILLE_MAX_MESSAGE) return;
    if (Etat() != EtatLien::Connecte) return;   // personne à qui parler
    Paquet p;
    for (int32 i = 0; i < taille; ++i) p.octets[i] = octets[i];
    p.taille = taille;
    p.fiable = fiable;
    threading::NkScopedLock<threading::NkMutex> verrou(mVerrou);
    mDeparts.PushBack(p);
}

void Transport::Recevoir(NkVector<Paquet> &sortie) {
    sortie.Clear();
    threading::NkScopedLock<threading::NkMutex> verrou(mVerrou);
    for (usize i = 0; i < mArrivees.Size(); ++i) sortie.PushBack(mArrivees[i]);
    mArrivees.Clear();
}

float32 Transport::LatenceMoteurMs() const {
    net::NkConnectionStats stats{};
    const NkPeerId pair{mPair.Load(NkMemoryOrder::NK_RELAXED)};
    if (Etat() != EtatLien::Connecte || !mReseau.GetConnectionStats(pair, stats)) return -1.f;
    return stats.rttMs;
}

// Le fil du transport : il vide la boîte de départ vers NKNetwork, et ce que NKNetwork a reçu
// vers la boîte d'arrivée. Une milliseconde de pause par tour : il ne mange pas un cœur entier.
void Transport::Boucle() {
    NkVector<Paquet> aEnvoyer;
    NkVector<NkReceiveMsg> recus;
    if (mHote) ChercherAdresses();
    while (mEnMarche.Load(NkMemoryOrder::NK_ACQUIRE)) {
        {
            threading::NkScopedLock<threading::NkMutex> verrou(mVerrou);
            aEnvoyer.Clear();
            for (usize i = 0; i < mDeparts.Size(); ++i) aEnvoyer.PushBack(mDeparts[i]);
            mDeparts.Clear();
        }
        const NkPeerId pair{mPair.Load(NkMemoryOrder::NK_RELAXED)};
        for (usize i = 0; i < aEnvoyer.Size(); ++i) {
            const Paquet &p = aEnvoyer[i];
            const net::NkNetChannel canal = p.fiable ? net::NkNetChannel::NK_NET_CHANNEL_RELIABLE_ORDERED
                                                     : net::NkNetChannel::NK_NET_CHANNEL_UNRELIABLE;
            if (mReseau.SendTo(pair, p.octets, (uint32)p.taille, canal) == NkNetResult::NK_NET_OK)
                mOctetsEnvoyes.FetchAdd((uint64)p.taille, NkMemoryOrder::NK_RELAXED);
        }

        recus.Clear();
        mReseau.DrainAll(recus);
        if (recus.Size() > 0) {
            threading::NkScopedLock<threading::NkMutex> verrou(mVerrou);
            for (usize i = 0; i < recus.Size(); ++i) {
                const NkReceiveMsg &m = recus[i];
                if (m.size == 0 || m.size > (uint32)TAILLE_MAX_MESSAGE) continue;
                if (TypeDe(m.data, (int32)m.size) == (u32)TypeMessage::AuRevoir) { Poser(EtatLien::Perdu); continue; }
                Paquet p;
                for (uint32 k = 0; k < m.size; ++k) p.octets[k] = m.data[k];
                p.taille = (int32)m.size;
                mArrivees.PushBack(p);
                mOctetsRecus.FetchAdd((uint64)m.size, NkMemoryOrder::NK_RELAXED);
            }
        }
        NkChrono::SleepMilliseconds(1);
    }
}

} // namespace reseau
