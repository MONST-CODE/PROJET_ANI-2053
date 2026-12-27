// effet/Affichage.h : ce que effet/ montre à l'écran (membre B) : la jauge, les noms, le plan de jeu.
#pragma once

#include "../ecran/Dessin.h"
#include "Jeu.h"

namespace effet {

using namespace nkentseu;
using namespace nkentseu::renderer;

// La carte du footballeur commandé, en bas de l'écran : la jauge, puis dessous son numéro et son nom,
// et son endurance. `jauge` : nullptr pour l'équipe qu'on ne commande pas.
void DessinerCarte(NkRenderer2D &r, const ecran::Dessin &d, i32 joueur, float endurance, const Jauge *jauge);

// Le nom au-dessus de la tête, et la petite jauge sous ses pieds pendant qu'il charge.
void DessinerNom(NkRenderer2D &r, const ecran::Dessin &d, const ecran::Vue &v, float x, float y, i32 joueur, bool grand);
void DessinerJaugeAuxPieds(NkRenderer2D &r, const ecran::Vue &v, float x, float y, const Jauge &jauge);

// L'écran « Plan de jeu » : `ligne` 0 dispositif, 1 attaque, 2 défense.
void DessinerPlan(NkRenderer2D &r, const ecran::Dessin &d, const Plan &plan, i32 ligne, i32 equipe, const char *bas,
                  const char *valider = "Entrée");

} // namespace effet
