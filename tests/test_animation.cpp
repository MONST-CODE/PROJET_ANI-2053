// tests/test_animation.cpp : le choix des images dans la planche (membre B, S2-S3).
// Le code de sortie donne le numéro du contrôle qui a échoué.
#include "../ecran/Animation.h"

using namespace match;
using namespace ecran;

// Les seize crans de la logique tombent sur les quatre directions dessinées.
static i32 ControlerDirections() {
    if (SensDepuisCran(CranDirection(1, 0)) != Sens4::Droite) return 1;
    if (SensDepuisCran(CranDirection(-1, 0)) != Sens4::Gauche) return 2;
    if (SensDepuisCran(CranDirection(0, 1)) != Sens4::Bas) return 3;
    if (SensDepuisCran(CranDirection(0, -1)) != Sens4::Haut) return 4;
    // Les diagonales du clavier se lisent de profil.
    if (SensDepuisCran(CranDirection(1, 1)) != Sens4::Droite) return 5;
    if (SensDepuisCran(CranDirection(-1, -1)) != Sens4::Gauche) return 6;
    // Gauche = droite retournée, sur la même ligne de planche.
    const ImagePlanche d = Image(Geste::Course, Sens4::Droite, 2), g = Image(Geste::Course, Sens4::Gauche, 2);
    if (d.ligne != g.ligne || d.miroir || !g.miroir) return 7;
    // Toutes les lignes restent dans la planche.
    for (i32 geste = 0; geste < 4; ++geste)
        for (i32 sens = 0; sens < 4; ++sens) {
            const ImagePlanche im = Image((Geste)geste, (Sens4)sens, 7);
            if (im.ligne < 0 || im.ligne >= LIGNES_PLANCHE || im.colonne < 0 || im.colonne >= IMAGES_PAR_ACTION) return 8;
        }
    return 0;
}

// La course fait défiler 4 images, une tous les 6 pas, et l'arrêt montre l'image 0.
static i32 ControlerCourse() {
    Animateur a;
    if (a.ImageCourante(0).colonne != 0) return 11;
    for (i32 pas = 1; pas <= 48; ++pas) {
        a.Pas(Action::Course);
        const i32 attendue = (pas / PAS_PAR_IMAGE_COURSE) % IMAGES_PAR_ACTION;
        if (a.ImageCourante(0).colonne != attendue) return 12;
        if (a.ImageCourante(0).ligne != 0) return 13;
    }
    a.Pas(Action::Arret);
    if (a.ImageCourante(4).colonne != 0 || a.ImageCourante(4).ligne != 1) return 14;   // à l'arrêt, vers le bas
    return 0;
}

// Un tir ne dure qu'un pas dans la logique, mais l'écran joue la frappe en entier (20 pas).
static i32 ControlerFrappeTenue() {
    Animateur a;
    a.Pas(Action::Course);
    a.Pas(Action::Frappe);                       // le pas du tir
    for (i32 pas = 0; pas < IMAGES_PAR_ACTION * PAS_PAR_IMAGE_GESTE - 1; ++pas) {
        const ImagePlanche im = a.ImageCourante(0);
        if (im.ligne != (i32)Geste::Frappe * DIRECTIONS_DESSINEES) return 21;
        if (im.colonne != pas / PAS_PAR_IMAGE_GESTE) return 22;
        a.Pas(Action::Course);                   // la logique est déjà repartie en course
    }
    a.Pas(Action::Course);
    if (a.enGeste || a.ImageCourante(0).ligne != 0) return 23;     // de retour à la course
    return 0;
}

// Une chute dure une seconde (60 pas), reste au sol sur la dernière image, et ne recommence
// pas tant que la logique reste sur Chute.
static i32 ControlerChute() {
    Animateur a;
    a.Pas(Action::Chute);
    const i32 duree = Animateur::DureeGeste(Geste::Chute);
    if (duree != PAS_PAR_SECONDE) return 31;
    for (i32 pas = 1; pas < duree; ++pas) {
        a.Pas(Action::Chute);                    // la victime n'est pas relevée par la logique
        if (!a.enGeste) return 32;
    }
    if (a.ImageCourante(0).colonne != IMAGES_PAR_ACTION - 1) return 33;   // couché
    a.Pas(Action::Chute);
    if (a.enGeste) return 34;                    // fini : elle ne recommence pas
    for (i32 pas = 0; pas < 100; ++pas) a.Pas(Action::Chute);
    if (a.enGeste) return 35;
    // Une frappe ne coupe pas une chute ; une nouvelle chute, si.
    Animateur b;
    b.Pas(Action::Chute);
    b.Pas(Action::Frappe);
    if (b.geste != Geste::Chute) return 36;
    return 0;
}

// La cadence ne dépend que des pas : deux animateurs qui reçoivent les mêmes pas, quel que soit
// le nombre d'images dessinées entre deux pas, montrent la même image.
static i32 ControlerIndependanceDeLImage() {
    Animateur rapide, lent;
    const Action suite[] = {Action::Course, Action::Course, Action::Frappe, Action::Course,
                            Action::Tacle, Action::Course, Action::Arret, Action::Course};
    for (i32 pas = 0; pas < 400; ++pas) {
        const Action ac = suite[(pas / 7) % 8];
        rapide.Pas(ac); lent.Pas(ac);
        // L'écran rapide dessine 3 fois par pas, le lent une fois tous les 2 pas : on « dessine ».
        for (i32 k = 0; k < 3; ++k) (void)rapide.ImageCourante(pas & 15);
        if (pas % 2 == 0) {
            const ImagePlanche a = rapide.ImageCourante(pas & 15), b = lent.ImageCourante(pas & 15);
            if (a.ligne != b.ligne || a.colonne != b.colonne || a.miroir != b.miroir) return 41;
        }
    }
    return 0;
}

static i32 ControlerMesure() {
    MesureImage m;
    m.Ajouter(10000); m.Ajouter(20000); m.Ajouter(40000);
    if (m.Moyenne() != 23333 || m.pire != 40000) return 51;
    if (m.auDela16ms != 2 || m.auDela33ms != 1) return 52;
    m.Effacer();
    if (m.nombre != 0 || m.Moyenne() != 0) return 53;
    return 0;
}

// L'invité lance la frappe sur l'événement ; quand l'instantané montre ensuite l'action
// Frappe, le geste continue sans recommencer (pas de double frappe à l'écran).
static i32 ControlerGesteLanceParEvenement() {
    Animateur a;
    a.Pas(Action::Course);
    a.Lancer(Geste::Frappe, Action::Frappe);
    if (!a.enGeste || a.ImageCourante(0).ligne != (i32)Geste::Frappe * DIRECTIONS_DESSINEES) return 51;
    for (i32 k = 0; k < PAS_PAR_IMAGE_GESTE * 2; ++k) a.Pas(Action::Frappe);
    if (a.pasDansGeste != PAS_PAR_IMAGE_GESTE * 2) return 52;          // il n'a pas recommencé
    if (a.ImageCourante(0).colonne != 2) return 53;
    for (i32 k = 0; k < Animateur::DureeGeste(Geste::Frappe); ++k) a.Pas(Action::Course);
    if (a.enGeste) return 54;                                            // et il se termine
    return 0;
}

int main() {
    if (i32 r = ControlerDirections()) return r;
    if (i32 r = ControlerCourse()) return r;
    if (i32 r = ControlerFrappeTenue()) return r;
    if (i32 r = ControlerChute()) return r;
    if (i32 r = ControlerIndependanceDeLImage()) return r;
    if (i32 r = ControlerMesure()) return r;
    if (i32 r = ControlerGesteLanceParEvenement()) return r;
    return 0;
}
