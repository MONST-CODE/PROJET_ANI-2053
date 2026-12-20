// tests/test_prediction.cpp : la prédiction du footballeur de l'invité (membre B, S4).
// Le code de sortie donne le numéro du contrôle qui a échoué.
//
// On simule le réseau sans réseau : l'hôte reçoit les entrées de l'invité avec RETARD pas de
// retard et envoie un instantané tous les 3 pas, qui arrive lui aussi avec RETARD pas de retard.
// L'invité prédit son footballeur ; la prédiction doit tomber exactement sur ce que l'hôte
// calculera, et l'instantané suivant doit corriger toute erreur.
#include "../reseau/Messages.h"
#include "../reseau/Prediction.h"

using namespace match;
using namespace reseau;

static const i32 RETARD = 4;     // 4 pas = 67 ms dans chaque sens : un réseau local chargé

// Une course en zigzag : 40 pas dans chaque direction.
static Entree Course(i32 numero) {
    Entree e;
    static const signed char dx[8] = {1, 1, 0, -1, -1, -1, 0, 1};
    static const signed char dy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    e.dx = dx[(numero / 40) % 8];
    e.dy = dy[(numero / 40) % 8];
    return e;
}

static i32 ControlerPredictionExacte() {
    Match hote; hote.Initialiser(2053u);
    // On éloigne le ballon : personne ne le touche, le footballeur n'obéit qu'à ses entrées.
    hote.ballon.x = -19000; hote.ballon.y = -9000;

    Predicteur pred;
    Match vuParInvite = hote;          // le dernier instantané reçu
    u32 appliqueeVue = 0;

    // Les messages en route : entrées vers l'hôte, instantanés vers l'invité.
    static u8 enRoute[1000][TAILLE_MAX_MESSAGE];
    static i32 tailles[1000];
    static i32 arrivee[1000];
    i32 nombreEnRoute = 0;
    static Entree entreesEnRoute[2000];

    const i32 PAS = 900;
    i32 controles = 0;
    for (i32 t = 1; t <= PAS; ++t) {
        // L'invité joue son entrée numéro t et la prédit tout de suite.
        const Entree e = Course(t);
        pred.Noter((u32)t, e);
        entreesEnRoute[t] = e;

        // L'hôte reçoit l'entrée envoyée il y a RETARD pas et joue un pas.
        const i32 recue = t - RETARD;
        Entree entrees[2];
        if (recue >= 1) entrees[1] = entreesEnRoute[recue];
        hote.Pas(entrees);
        const u32 appliquee = recue >= 1 ? (u32)recue : 0u;

        if (t % PAS_PAR_INSTANTANE == 0) {
            tailles[nombreEnRoute] = EcrireInstantane(hote, (u32)t, appliquee, enRoute[nombreEnRoute], TAILLE_MAX_MESSAGE);
            arrivee[nombreEnRoute] = t + RETARD;
            ++nombreEnRoute;
        }
        // L'invité lit les instantanés arrivés.
        for (i32 k = 0; k < nombreEnRoute; ++k) {
            if (arrivee[k] != t) continue;
            u32 numero;
            if (!LireInstantane(enRoute[k], tailles[k], vuParInvite, numero, appliqueeVue)) return 1;
        }
        // Ce que l'invité affiche pour son footballeur, maintenant :
        const i32 moi = vuParInvite.actif[1];
        const Footballeur predit = pred.Predire(vuParInvite.joueurs[moi], appliqueeVue);

        // L'hôte jouera l'entrée t au pas t + RETARD : on compare la prédiction faite maintenant
        // à ce que l'hôte aura calculé à ce moment-là. On le vérifie en rejouant à part.
        if (t > 60 && t + RETARD <= PAS) {
            Match futur = hote;
            for (i32 j = t - RETARD + 1; j <= t; ++j) {
                Entree ej[2]; ej[1] = entreesEnRoute[j];
                futur.Pas(ej);
            }
            const Footballeur &vrai = futur.joueurs[moi];
            if (predit.x != vrai.x || predit.y != vrai.y) return 2;
            if (predit.direction != vrai.direction) return 3;
            ++controles;
        }
    }
    if (controles < 800) return 4;
    return 0;
}

// L'hôte a raison contre la prédiction : si l'invité s'est trompé (l'hôte a déplacé son
// footballeur, par une touche par exemple), il revient sur la position de l'hôte dès que
// toutes ses entrées ont été jouées.
static i32 ControlerCorrection() {
    Predicteur pred;
    for (u32 n = 1; n <= 10; ++n) { Entree e; e.dx = 1; pred.Noter(n, e); }
    Footballeur autorite; autorite.equipe = 1; autorite.x = 5000; autorite.y = 2000;
    // Rien de joué par l'hôte : on rejoue les 10 entrées par-dessus.
    Footballeur f = pred.Predire(autorite, 0);
    if (f.x != 5000 + 10 * VITESSE_COURSE || f.y != 2000) return 11;
    // L'hôte a tout joué : la prédiction EST la position de l'hôte, même si elle surprend.
    autorite.x = -7000;
    f = pred.Predire(autorite, 10);
    if (f.x != -7000) return 12;
    // Le footballeur ne sort jamais du terrain, même prédit.
    autorite.x = DEMI_LONGUEUR - 50;
    f = pred.Predire(autorite, 5);
    if (f.x != DEMI_LONGUEUR) return 13;
    if (pred.EnAttente(5) != 5 || pred.EnAttente(10) != 0 || pred.EnAttente(99) != 0) return 14;
    return 0;
}

int main() {
    if (i32 r = ControlerPredictionExacte()) return r;
    if (i32 r = ControlerCorrection()) return r;
    return 0;
}
