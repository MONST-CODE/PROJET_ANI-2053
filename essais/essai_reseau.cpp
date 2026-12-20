// essais/essai_reseau.cpp : l'essai NKNetwork du plan J08, S1 (membre B).
//
// Deux programmes qui s'envoient un message sur la même machine (ou sur deux machines du même
// réseau local) : c'est la preuve que le kit porte NKNetwork et que la décision D1 (réseau
// local) tient. Un seul exécutable, deux rôles, comme au chapitre 06 :
//
//     Essai_Reseau hote                  (dans une première console)
//     Essai_Reseau invite 127.0.0.1      (dans une seconde ; ou l'adresse IP de l'hôte)
//
// L'invité envoie « Bonjour l'hôte ! », l'hôte le renvoie tel quel ; l'invité mesure le temps
// de l'aller-retour. Code de sortie 0 : l'échange a eu lieu.
#include "NKWindow/NKMain.h"
#include "NKNetwork/NKNetwork.h"
#include "NKCore/NkAtomic.h"
#include "NKTime/NkChrono.h"
#include "NKLogger/NkLog.h"

using namespace nkentseu;

namespace {

constexpr uint16 PORT_ESSAI = 7853;           // 78 pour J08, 53 pour ANI-2053
constexpr float64 DELAI_MAX_MS = 15000.0;

// Le rappel de connexion tourne dans le fil réseau du moteur : on publie par des atomiques.
NkAtomic<bool> gConnecte{false};
NkAtomic<uint64> gPair{0};

int LancerHote() {
    NkConnectionManager hote;
    hote.onPeerConnected = [](NkPeerId pair) { logger.Info("[Hote] Invite connecte : {0}", pair.value); };
    if (hote.StartServer(PORT_ESSAI, 1) != NkNetResult::NK_NET_OK) {
        logger.Error("[Hote] Impossible d'ecouter sur le port {0}", PORT_ESSAI);
        return 1;
    }
    logger.Info("[Hote] En ecoute sur le port {0}. J'attends un message...", PORT_ESSAI);

    NkChrono attente;
    while (attente.Elapsed().milliseconds < DELAI_MAX_MS * 4) {
        NkVector<NkReceiveMsg> messages;
        hote.DrainAll(messages);
        for (usize i = 0; i < messages.Size(); ++i) {
            const NkReceiveMsg &m = messages[i];
            const NkString texte(reinterpret_cast<const char *>(m.data), (usize)m.size);
            logger.Info("[Hote] Recu {0} octets : {1}", m.size, texte.CStr());
            // On renvoie le message tel quel : l'invité mesure l'aller-retour.
            if (hote.SendTo(m.from, m.data, m.size) != NkNetResult::NK_NET_OK) return 1;
            NkChrono::SleepMilliseconds(200);   // le temps que l'écho parte avant de fermer
            hote.Shutdown();
            return 0;
        }
        NkChrono::SleepMilliseconds(1);
    }
    logger.Error("[Hote] Personne n'est venu.");
    hote.Shutdown();
    return 1;
}

int LancerInvite(const char *adresse) {
    NkConnectionManager invite;
    invite.onPeerConnected = [](NkPeerId pair) {
        gPair.Store(pair.value, NkMemoryOrder::NK_RELAXED);
        gConnecte.Store(true, NkMemoryOrder::NK_RELEASE);
    };
    if (invite.Connect(NkAddress(adresse, PORT_ESSAI)) != NkNetResult::NK_NET_OK) {
        logger.Error("[Invite] Connexion impossible vers {0}", adresse);
        return 1;
    }
    NkChrono attente;
    while (!gConnecte.Load(NkMemoryOrder::NK_ACQUIRE) && attente.Elapsed().milliseconds < DELAI_MAX_MS)
        NkChrono::SleepMilliseconds(1);
    if (!gConnecte.Load(NkMemoryOrder::NK_ACQUIRE)) {
        logger.Error("[Invite] Delai depasse : l'hote est-il lance ? le pare-feu ouvert ?");
        invite.Shutdown();
        return 1;
    }

    const NkPeerId pair{gPair.Load(NkMemoryOrder::NK_RELAXED)};
    const char message[] = "Bonjour l'hôte !";
    NkChrono allerRetour;
    if (invite.SendTo(pair, reinterpret_cast<const uint8 *>(message), (uint32)(sizeof(message) - 1)) != NkNetResult::NK_NET_OK) {
        invite.Shutdown();
        return 1;
    }
    while (allerRetour.Elapsed().milliseconds < DELAI_MAX_MS) {
        NkVector<NkReceiveMsg> messages;
        invite.DrainAll(messages);
        if (messages.Size() > 0) {
            const float64 ms = allerRetour.Elapsed().milliseconds;
            const NkString texte(reinterpret_cast<const char *>(messages[0].data), (usize)messages[0].size);
            logger.Info("[Invite] Echo recu : {0}", texte.CStr());
            logger.Info("[Invite] Aller-retour : {0} ms ({1})", ms, adresse);
            invite.Shutdown();
            return texte == NkString(message) ? 0 : 1;
        }
        NkChrono::SleepMilliseconds(1);
    }
    logger.Error("[Invite] Pas d'echo.");
    invite.Shutdown();
    return 1;
}

} // namespace

int nkmain(const NkEntryState &state) {
    if (NkSocket::PlatformInit() != NkNetResult::NK_NET_OK) {
        logger.Error("Le reseau ne s'initialise pas.");
        return 1;
    }
    int code = 1;
    if (state.args.Size() >= 2 && state.args[1] == "hote") code = LancerHote();
    else if (state.args.Size() >= 2 && state.args[1] == "invite")
        code = LancerInvite(state.args.Size() >= 3 ? state.args[2].CStr() : "127.0.0.1");
    else logger.Info("Utilisation : Essai_Reseau hote   |   Essai_Reseau invite [adresse IP]");
    NkSocket::PlatformShutdown();
    return code;
}
