// reseau/Prediction.h : l'invité ne prédit que son footballeur (membre B, S4).
//
// Le problème : l'invité appuie sur une flèche, son entrée met une demi-latence à atteindre
// l'hôte, puis l'instantané met une autre demi-latence à revenir. Sans rien faire, son
// footballeur répond avec un aller-retour de retard (50 à 100 ms en réseau local, plus l'attente
// du prochain instantané) : la commande paraît molle.
//
// La méthode (plan J08, § 4.1) :
//   1. l'invité garde chaque entrée qu'il envoie, avec son numéro ;
//   2. à chaque instantané, il repart de la position de l'hôte (l'autorité) ;
//   3. il rejoue par-dessus les entrées que l'hôte n'a pas encore jouées (numéro plus grand que
//      `entreeAppliquee`, écrit dans l'instantané) ;
//   4. le résultat est ce qu'il affiche pour son footballeur. Les dix autres corps viennent
//      tels quels de l'hôte (interpolés à l'écran).
// Si la prédiction s'est trompée (un tacle adverse, une touche), l'instantané suivant la corrige :
// on n'a jamais raison contre l'hôte.
//
// Le déplacement rejoué est EXACTEMENT celui de la logique (Match::Deplacer, puis Avancer et
// Borner) : quand rien d'autre ne touche le footballeur, la prédiction tombe pile sur ce que
// l'hôte calculera. tests/test_prediction.cpp le vérifie.
#pragma once

#include "../regles/Regles.h"

namespace reseau {

struct Predicteur {
    static constexpr match::i32 CAPACITE = 128;   // 2 s d'entrées : bien plus que la latence

    match::Entree historique[CAPACITE];
    match::u32 numeros[CAPACITE] = {};
    match::u32 dernierNumero = 0;

    // Match::Deplacer ne lit rien de l'état du match : une instance suffit pour s'en servir,
    // et on garde ainsi une seule écriture du déplacement, celle de la logique.
    mutable match::Match calcul;

    // L'entrée numéro `numero` vient d'être envoyée.
    void Noter(match::u32 numero, const match::Entree &e) {
        const match::i32 i = (match::i32)(numero % CAPACITE);
        historique[i] = e;
        numeros[i] = numero;
        if (numero > dernierNumero) dernierNumero = numero;
    }

    // Combien d'entrées l'hôte n'a pas encore jouées.
    match::i32 EnAttente(match::u32 entreeAppliquee) const {
        if (entreeAppliquee >= dernierNumero) return 0;
        const match::u32 n = dernierNumero - entreeAppliquee;
        return n > (match::u32)(CAPACITE - 1) ? CAPACITE - 1 : (match::i32)n;
    }

    // La position de l'hôte, plus les entrées pas encore jouées.
    match::Footballeur Predire(const match::Footballeur &autorite, match::u32 entreeAppliquee) const {
        match::Footballeur f = autorite;
        const match::i32 n = EnAttente(entreeAppliquee);
        for (match::u32 numero = dernierNumero - (match::u32)n + 1; numero <= dernierNumero && n > 0; ++numero) {
            const match::i32 i = (match::i32)(numero % CAPACITE);
            if (numeros[i] != numero) continue;   // trou dans l'historique : on n'invente rien
            calcul.Deplacer(f, historique[i]);
            f.Avancer();
            match::Match::Borner(f);
        }
        return f;
    }

};

} // namespace reseau
