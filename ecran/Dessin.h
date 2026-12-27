// ecran/Dessin.h : dessiner le match depuis l'état de la logique (membre B, S2-S3).
//
// L'écran ne décide rien : il reçoit des positions (en millimètres, celles de regles/) et les
// dessine. Les positions arrivent déjà interpolées entre deux pas (ou deux instantanés pour
// l'invité) : l'image reste fluide même si la logique avance par pas de 1/60 s.
//
// Repère : la logique a son origine au centre du terrain, x vers la droite, y vers le bas,
// en millimètres. L'écran multiplie par Vue::echelle (pixels par millimètre) et décale.
#pragma once

#include "NKCanvas/Renderer/Core/NkRenderer2D.h"
#include "NKCanvas/Renderer/Resources/NkTexture.h"
#include "NKCanvas/Renderer/Resources/NkFont.h"
#include "NKCanvas/Renderer/Resources/NkSprite.h"
#include "NKImage/Core/NkImage.h"

#include "Animation.h"
#include "Effets.h"

namespace ecran {

using namespace nkentseu;
using namespace nkentseu::renderer;

// Les planches, dans l'ordre où le chargement les lit.
enum class Planche : i32 { FootballeurRouge = 0, FootballeurBleu, GardienRouge, GardienBleu, Arbitre, Ballon, Nombre };
const char *FichierPlanche(Planche p);

// Le footballeur dessiné comme gardien : celui que PlacerLesEquipes met le plus près de son but
// (rang 4 de chaque équipe). À reprendre le jour où regles/ utilise la sorte Gardien.
constexpr i32 RANG_GARDIEN = 4;

// La fenêtre de jeu : 1280 x 720, la bande du score en haut.
constexpr float32 LARGEUR_ECRAN = 1280.f;
constexpr float32 HAUTEUR_ECRAN = 720.f;
constexpr float32 HAUTEUR_BANDEAU = 56.f;

struct Vue {
    float32 cx = LARGEUR_ECRAN * .5f;
    float32 cy = HAUTEUR_BANDEAU + (HAUTEUR_ECRAN - HAUTEUR_BANDEAU) * .5f;
    float32 echelle = .026f;   // 26 pixels par mètre : le terrain fait 1 040 x 520 pixels

    NkVec2f Ecran(float32 xmm, float32 ymm) const { return NkVec2f{cx + xmm * echelle, cy + ymm * echelle}; }
    float32 Pixels(float32 mm) const { return mm * echelle; }
    // 1 pour le terrain entier ; tout ce qui se mesure en pixels (corps, lignes) grandit avec lui.
    float32 Zoom() const { return echelle / .026f; }
};

// Un corps prêt à dessiner (positions en millimètres, déjà interpolées).
struct CorpsAffiche {
    float32 x = 0.f, y = 0.f;
    i32 direction = 0;          // 0..15
    ImagePlanche image;
    Planche planche = Planche::FootballeurRouge;
    bool aPortee = false;       // il peut jouer le ballon : son anneau se remplit
    bool cible = false;         // la passe irait vers lui
    i32 marque = -1;            // 0 ou 1 : footballeur commandé par l'humain de cette équipe
};

struct BallonAffiche {
    float32 x = 0.f, y = 0.f, z = 0.f;
};

// Couleurs des deux équipes, pour le bandeau et les marques.
NkColor2D CouleurEquipe(i32 equipe);
const char *NomEquipe(i32 equipe);   // « Équipe Rouge », « Équipe Bleue »

class Dessin {
public:
    // La police Inter, embarquée dans NKFont : immédiat, on la charge avant tout le reste.
    bool ChargerPolice(NkIRenderer2D &moteur);
    // Envoie les planches décodées à la carte graphique. Fil du jeu seulement.
    bool Initialiser(NkIRenderer2D &moteur, const NkImage images[(i32)Planche::Nombre]);
    bool PoliceChargee() const { return mPolice.IsValid(); }

    // `joie` : de 0 (le public est assis) à 1 (il saute). `temps` : en secondes.
    void Terrain(NkRenderer2D &r, const Vue &v, float32 joie = 0.f, float32 temps = 0.f) const;
    void SousLesCorps(NkRenderer2D &r, const Vue &v, const Effets &e) const;   // la traînée du ballon
    void SurLesCorps(NkRenderer2D &r, const Vue &v, const Effets &e) const;    // poussière et confettis
    // Le radar : tout le terrain en petit, `cadre` montre ce que la caméra voit.
    void Radar(NkRenderer2D &r, const Vue &v, const CorpsAffiche *corps, i32 nombre, const BallonAffiche &b, float32 cx, float32 y) const;
    // Les corps triés du haut vers le bas de l'écran : celui du bas passe devant.
    void Corps(NkRenderer2D &r, const Vue &v, CorpsAffiche *corps, i32 nombre, const BallonAffiche &ballon) const;

    // Texte : `y` est le haut du texte. Rend la largeur dessinée.
    float32 Texte(NkRenderer2D &r, const char *texte, float32 x, float32 y, uint32 taille,
                  const NkColor2D &couleur, bool contour = false) const;
    void TexteCentre(NkRenderer2D &r, const char *texte, float32 cx, float32 y, uint32 taille,
                     const NkColor2D &couleur, bool contour = false) const;
    void TexteADroite(NkRenderer2D &r, const char *texte, float32 droite, float32 y, uint32 taille,
                      const NkColor2D &couleur) const;
    float32 Largeur(const char *texte, uint32 taille) const;

private:
    void UnCorps(NkRenderer2D &r, const Vue &v, const CorpsAffiche &c) const;
    void LeBallon(NkRenderer2D &r, const Vue &v, const BallonAffiche &b) const;

    NkTexture mPlanches[(i32)Planche::Nombre];
    renderer::NkFont mPolice;   // celle de NKCanvas (NKFont a aussi un NkFont)
};

} // namespace ecran
