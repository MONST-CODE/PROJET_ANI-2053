// effet/Jeu.h : NOTRE TOUCHE. Le football complet, posé autour de la logique (membre B). Fichier PUR.
//
// regles/ reste l'arbitre : score, sorties, fautes, mi-temps, chrono. Elle n'est pas modifiée.
// À chaque pas, Jeu::Pas() :
//   1. choisit le footballeur commandé et fait décider les autres (plan de jeu, gardiens) ;
//   2. lit la jauge : tenir la touche charge, la lâcher frappe ;
//   3. donne sa vitesse au ballon (conduite, contrôle, rebonds, arrêts) ;
//   4. appelle Match::Pas ;
//   5. règle la frappe selon la jauge, puis fait courir les corps et règle les chocs.
// En réseau, seul l'hôte appelle Pas() ; l'invité reçoit le résultat.
#pragma once

#include "Physique.h"
#include "Tactique.h"

namespace effet {

using match::Match;
using match::TypeEvenement;

// L'entrée d'un joueur, plus deux touches que regles/ ne connaît pas. Ici tir, passe et lob veulent
// dire « la touche est enfoncée », pas « on vient d'appuyer ».
struct Commande : match::Entree {
    bool sprint = false;
    bool lob = false;
    Commande() = default;
    Commande(const match::Entree &e) : match::Entree(e) {}
};

enum class Frappe : unsigned char { Aucune, Tir, Passe, Lob };

struct Jauge {
    Frappe frappe = Frappe::Aucune;
    float force = 0.f;          // 0 à 1 ; au-delà de ZONE_ROUGE, la frappe s'envole
    bool charge = false;        // la touche est tenue
    bool arme = false;          // lâchée : part dès que le ballon est jouable
    i32 attente = 0;
};
constexpr float ZONE_ROUGE = .84f;
constexpr float PLONGEON = 35.f;    // mm par pas, sur un penalty

enum class Arret : unsigned char { Aucun, Engagement, Touche, Corner, SortieDeBut, CoupFranc, Penalty };

// La surface dessinée au sol : 5 m sur 12 m, le point de penalty à 4 m du but.
constexpr float SURFACE_LONG = 5000.f, SURFACE_LARGE = 6000.f, POINT_PENALTY = 4000.f;

struct Reprise {
    Arret type = Arret::Aucun;
    i32 equipe = -1, tireur = -1;
    Vec lieu;
    i32 depuis = 0, pretDepuis = 0;
    bool pret = false;
};

struct Jeu {
    Corps corps[match::NB_FOOTBALLEURS];
    Plan plans[2];
    Jauge jauges[2];
    bool aide[2] = {true, true};          // changement automatique de footballeur
    bool dort[2] = {false, false};        // entraînement : seul le gardien de cette équipe joue
    float qualite[2] = {.75f, .75f};      // sérieux des partenaires et du gardien, 0 à 1
    i32 porteur = -1;                     // qui conduit le ballon (-1 : personne)
    i32 receveur = -1;                    // à qui va la passe en cours
    bool dansLesMains = false;            // le gardien le tient
    Reprise reprise;
    i32 arrets[2] = {0, 0};
    // Ce qui vient de se passer, pour le son et l'image. Remis à zéro à chaque pas.
    bool poteau = false, arret = false, choc = false;
    Vec lieuChoc;

    void Preparer(Match &m, u32 graine) {
        const Plan p0 = plans[0], p1 = plans[1];
        const bool a0 = aide[0], a1 = aide[1];
        const float q0 = qualite[0], q1 = qualite[1];
        const bool d0 = dort[0], d1 = dort[1];
        *this = Jeu{};
        plans[0] = p0; plans[1] = p1; aide[0] = a0; aide[1] = a1; qualite[0] = q0; qualite[1] = q1; dort[0] = d0; dort[1] = d1;
        hasard.Graine(graine);
        Engager(m, 0);
        Placer(m);
    }

    // Tout le monde à sa place tout de suite (début, mi-temps, retour du ralenti).
    void Placer(Match &m) {
        if (reprise.type != Arret::Engagement) return;
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            const Vec p = PlaceDepart(m, i);
            m.joueurs[i].x = Arrondi(p.x); m.joueurs[i].y = Arrondi(p.y);
            m.joueurs[i].direction = m.Sens(Eq(i)) > 0 ? 0 : 8;
            const float e = corps[i].endurance;
            corps[i] = Corps{};
            corps[i].endurance = e;
        }
        reprise.pret = true;
    }

    void Pas(Match &m, const Commande c[2]) {
        poteau = arret = choc = false;
        match::Entree e[2];
        if (m.periode == match::Periode::Termine) { m.Pas(e); return; }
        for (Corps &k : corps) if (k.interdit > 0) --k.interdit;
        bool change[2] = {false, false};
        for (i32 eq = 0; eq < 2; ++eq) ChoisirActif(m, eq, c[eq], change);

        Vec voulu[match::NB_FOOTBALLEURS];
        bool sprint[match::NB_FOOTBALLEURS] = {};
        for (i32 eq = 0; eq < 2; ++eq) Decider(m, eq, c[eq], voulu, sprint);
        AvancerReprise(m);

        Coup coups[2];
        for (i32 eq = 0; eq < 2; ++eq) LireJauge(m, eq, c[eq], e[eq], coups[eq]);
        for (i32 eq = 0; eq < 2; ++eq) Tacler(m, eq, c[eq], e[eq]);
        PreparerBallon(m, voulu);

        // regles/ joue son pas. Les corps ne bougent pas là-bas : leurs vitesses sont mises à zéro.
        const Vec ballonAvant = Ou(m.ballon);
        const i32 hautAvant = m.ballon.z;
        i32 px[match::NB_FOOTBALLEURS], py[match::NB_FOOTBALLEURS];
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            px[i] = m.joueurs[i].x; py[i] = m.joueurs[i].y;
            m.joueurs[i].vx = m.joueurs[i].vy = 0;
        }
        const i32 ancienPorteur = porteur;
        m.Pas(e);
        for (i32 eq = 0; eq < 2; ++eq) if (change[eq]) m.Signaler(match::TypeEvenement::Changement, eq, m.joueurs[m.actif[eq]].x, m.joueurs[m.actif[eq]].y);

        const bool coupe = Arbitrer(m, px, py, ancienPorteur);
        for (i32 eq = 0; eq < 2; ++eq) if (coups[eq].part && !coupe) {
            if (reprise.type == Arret::Penalty) Plonger(m, 1 - eq, c[1 - eq].dy);
            Partir(m, eq, coups[eq], ballonAvant, hautAvant);
        }
        if (m.periode == match::Periode::Termine) return;
        Bouger(m, voulu, sprint);
        Montrer(m, coups);
        for (i32 eq = 0; eq < 2; ++eq) { tacleAvant[eq] = c[eq].tacle; changerAvant[eq] = c[eq].changer; }
    }

    // Une faute subie ici donne-t-elle un penalty à `equipe` ? regles/ ne siffle qu'un coup franc.
    static bool EstPenalty(const Match &m, i32 equipe, i32 x, i32 y) {
        return (float)(x * m.Sens(equipe)) > (float)match::DEMI_LONGUEUR - SURFACE_LONG && Abs((float)y) < SURFACE_LARGE;
    }
    // Le meilleur tireur debout s'avance.
    void AccorderPenalty(Match &m, i32 equipe) {
        Reprise r;
        r.type = Arret::Penalty;
        r.equipe = equipe;
        r.lieu = {(float)m.Sens(equipe) * ((float)match::DEMI_LONGUEUR - POINT_PENALTY), 0.f};
        for (i32 i = equipe * 5; i < equipe * 5 + 4; ++i)
            if (r.tireur < 0 || LaFiche(i).tir - (corps[i].chute ? 100 : 0) > LaFiche(r.tireur).tir - (corps[r.tireur].chute ? 100 : 0)) r.tireur = i;
        Reprendre(m, r);
    }

    // À qui irait la passe, dans la direction `dir` (l'écran l'entoure de points).
    i32 Cible(const Match &m, i32 joueur, Vec dir) const {
        const Vec p = Ou(m.joueurs[joueur]);
        i32 meilleur = -1;
        float min = 0.f;
        for (i32 i = Eq(joueur) * 5; i < Eq(joueur) * 5 + 5; ++i) {
            if (i == joueur || corps[i].chute > 0) continue;
            const Vec d = Ou(m.joueurs[i]) - p;
            const float n = Norme(d), aligne = Point(Unite(d), dir);
            float cout = (n + 1500.f) * (1.f + 3.2f * (1.f - aligne));
            if (EstGardien(i)) cout *= aligne > .85f ? 1.3f : 6.f;
            if (n < 1200.f) cout *= 2.f;
            if (meilleur < 0 || cout < min) { meilleur = i; min = cout; }
        }
        return meilleur;
    }
    static Vec Direction(const Match &m, i32 joueur, const match::Entree &e) {
        return e.dx || e.dy ? Unite({(float)e.dx, (float)e.dy}) : DuCran(m.joueurs[joueur].direction);
    }
    // Peut-il jouer le ballon maintenant ?
    bool PeutJouer(const Match &m, i32 i) const {
        if (reprise.equipe >= 0) return reprise.tireur == i && reprise.pret;
        return corps[i].Libre() && (porteur == i || (porteur < 0 && corps[i].interdit == 0)) &&
               m.ballon.z < 2300 && Match::Proche(m.joueurs[i], m.ballon);
    }
    static i32 Eq(i32 joueur) { return joueur / match::JOUEURS_PAR_EQUIPE; }

private:
    struct Coup { bool part = false; i32 joueur = -1; Frappe frappe = Frappe::Aucune; float force = 0.f; Vec dir; i32 dy = 0; };

    match::Hasard hasard;
    float enroule = 0.f;                  // rotation du ballon : il tourne en l'air
    i32 verrou[2] = {0, 0};
    i32 tientDepuis[2] = {0, 0};
    i32 alerte[2] = {0, 0};               // depuis combien de pas le gardien voit venir le tir
    bool tacleAvant[2] = {false, false}, changerAvant[2] = {false, false};

    float Alea() { return (float)(hasard.Suivant() >> 16) / 32767.5f - 1.f; }      // de -1 à 1
    bool Chance(float p) { return (float)(hasard.Suivant() >> 16) < p * 65536.f; }

    static Vec But(const Match &m, i32 equipe) { return {-(float)m.ButAttaque(equipe), 0.f}; }   // celui qu'on défend
    static bool DansSaSurface(const Match &m, i32 gardien) {
        const Vec d = Ou(m.joueurs[gardien]) - But(m, Eq(gardien));
        return Abs(d.x) < 6200.f && Abs(d.y) < 6500.f;
    }

    // --- 1. Qui commande-t-on ? ---------------------------------------------------------------
    void ChoisirActif(Match &m, i32 eq, const Commande &c, bool change[2]) {
        i32 &actif = m.actif[eq];
        if (verrou[eq] > 0) --verrou[eq];
        if (reprise.equipe == eq) { actif = reprise.tireur; return; }
        if (porteur >= 0 && Eq(porteur) == eq) { actif = porteur; return; }
        if (receveur >= 0 && Eq(receveur) == eq) { actif = receveur; return; }
        if (corps[actif].glisse > 0 && !EstGardien(actif)) return;
        const bool demande = c.changer && !changerAvant[eq];
        if (!demande && (verrou[eq] > 0 || (!aide[eq] && !EstGardien(actif)))) return;
        const Vec b = Ou(m.ballon) + Vec{(float)m.ballon.vx, (float)m.ballon.vy} * 10.f;
        i32 meilleur = -1;
        float min = 0.f;
        for (i32 i = eq * 5; i < eq * 5 + 4; ++i) {            // jamais le gardien : il a son métier
            if (demande && i == actif) continue;
            const float d = Norme(Ou(m.joueurs[i]) - b) + (corps[i].Libre() ? 0.f : 3000.f);
            if (meilleur < 0 || d < min) { meilleur = i; min = d; }
        }
        if (meilleur < 0 || meilleur == actif) return;
        if (!demande && !EstGardien(actif) && min + 1300.f > Norme(Ou(m.joueurs[actif]) - b)) return;
        actif = meilleur;
        change[eq] = demande;                                  // Pas le signale : la fiche de séance le compte
        verrou[eq] = demande ? 75 : 22;
    }

    // --- Les dix volontés ---------------------------------------------------------------------
    void Decider(Match &m, i32 eq, const Commande &c, Vec voulu[], bool sprint[]) {
        const i32 moi = m.actif[eq], sens = m.Sens(eq);
        const Vec ballon = Ou(m.ballon), vb{(float)m.ballon.vx, (float)m.ballon.vy};
        const bool arretDeJeu = reprise.equipe >= 0;
        const bool nous = arretDeJeu ? reprise.equipe == eq
                        : porteur >= 0 ? Eq(porteur) == eq : m.dernierTouche == eq;
        const float allure = .8f + .2f * qualite[eq];

        // Qui va au ballon ? Les plus proches, autant que le plan en demande.
        i32 chasseurs = nous && porteur >= 0 ? 0 : NombreAuPressing(plans[eq], ballon.x * (float)sens / (float)match::DEMI_LONGUEUR);
        if (!arretDeJeu && porteur < 0 && receveur < 0 && chasseurs == 0) chasseurs = 1;     // ballon libre
        if (arretDeJeu || (receveur >= 0 && Eq(receveur) == eq)) chasseurs = 0;
        bool chasse[5] = {};
        for (i32 k = 0; k < chasseurs; ++k) {
            i32 choisi = -1;
            float min = 0.f;
            for (i32 r = 0; r < 4; ++r) {
                const i32 i = eq * 5 + r;
                if (i == moi || chasse[r] || !corps[i].Libre()) continue;
                const float d = Norme(Ou(m.joueurs[i]) - ballon);
                if (choisi < 0 || d < min) { choisi = r; min = d; }
            }
            if (choisi >= 0) chasse[choisi] = true;
        }

        bool marque[match::NB_FOOTBALLEURS] = {};
        for (i32 r = 0; r < 4; ++r) {
            const i32 i = eq * 5 + r;
            if (i == moi) continue;
            const Vec p = Ou(m.joueurs[i]);
            Vec but;
            bool vite = false;
            if (arretDeJeu && reprise.type == Arret::Engagement) but = PlaceDepart(m, i);
            else if (chasse[r]) {
                // Sur un porteur, on arrive du côté de notre but ; sur un ballon libre, on coupe sa route.
                but = porteur >= 0 ? ballon + Unite(But(m, eq) - ballon) * 350.f : ballon + vb * 9.f;
                vite = corps[i].endurance > .25f;
            } else {
                but = Placement(plans[eq], r, sens, ballon, nous);
                but = nous ? SeDemarquer(m, eq, but) : Marquer(m, eq, but, marque);
                vite = corps[i].endurance > .4f && Norme(but - p) > (nous && plans[eq].attaque == Attaque::Direct ? 2500.f : 4500.f);
            }
            if (arretDeJeu && reprise.type == Arret::Penalty) but = HorsSurface(m, but);
            else if (arretDeJeu && reprise.equipe != eq) but = Reculer(but);
            for (i32 k = eq * 5; k < eq * 5 + 4; ++k) {          // ne pas se marcher dessus
                if (k == i) continue;
                const Vec ecart = p - Ou(m.joueurs[k]);
                const float n = Norme(ecart);
                if (n < 1500.f && n > 1.f) but = but + ecart * ((1500.f - n) / n);
            }
            voulu[i] = Vers(p, but) * allure;
            sprint[i] = vite || (arretDeJeu && reprise.type == Arret::Engagement);      // on ne traîne pas
        }
        DeciderGardien(m, eq, voulu, sprint);
        if (dort[eq]) { for (i32 r = 0; r < 4; ++r) { voulu[eq * 5 + r] = Vec{}; sprint[eq * 5 + r] = false; } return; }

        // Le footballeur commandé.
        Vec d = Unite({(float)c.dx, (float)c.dy});
        const Vec p = Ou(m.joueurs[moi]);
        if (reprise.tireur == moi && arretDeJeu) {
            voulu[moi] = reprise.pret ? Vec{} : Vers(p, PlaceTireur(m));
            sprint[moi] = !reprise.pret;
            return;
        }
        if (EstGardien(moi) && porteur != moi) return;           // le gardien se débrouille
        if (c.dx == 0 && c.dy == 0 && moi == receveur) { voulu[moi] = Vers(p, ballon + vb * 8.f); sprint[moi] = true; return; }
        if (dansLesMains && porteur == moi) {                    // le gardien ne sort pas de sa surface avec les mains
            const Vec g = p - But(m, eq);
            if ((g.x * (float)sens > 5200.f && d.x * (float)sens > 0.f)) d.x = 0.f;
            if (Abs(g.y) > 5500.f && d.y * g.y > 0.f) d.y = 0.f;
        }
        if (arretDeJeu && reprise.type == Arret::Penalty) {
            const Vec dehors = HorsSurface(m, p + d * 400.f);
            d = Norme(dehors - p) < 180.f ? Vec{} : Unite(dehors - p);
        } else if (arretDeJeu && reprise.equipe != eq && Norme(p - reprise.lieu) < 3000.f) d = Unite(p - reprise.lieu);
        voulu[moi] = d;
        sprint[moi] = c.sprint;
    }

    static Vec Vers(Vec p, Vec but) {
        const Vec d = but - p;
        const float n = Norme(d);
        return n < 180.f ? Vec{} : d * (Borne(n / 1200.f, .3f, 1.f) / n);      // on ralentit en arrivant
    }

    Vec SeDemarquer(const Match &m, i32 eq, Vec but) const {
        for (i32 k = (1 - eq) * 5; k < (1 - eq) * 5 + 4; ++k) {
            const Vec e = but - Ou(m.joueurs[k]);
            const float n = Norme(e);
            if (n < 2600.f && n > 1.f) but = but + e * ((2600.f - n) * .6f / n);
        }
        but.x = Borne(but.x, -18600.f, 18600.f); but.y = Borne(but.y, -9300.f, 9300.f);
        return but;
    }

    // Chacun prend l'adversaire le plus proche de sa zone, et se met entre lui et notre but.
    Vec Marquer(const Match &m, i32 eq, Vec but, bool marque[]) const {
        i32 lui = -1;
        float min = plans[eq].defense == Defense::BlocBas ? 3000.f : 5200.f;
        for (i32 k = (1 - eq) * 5; k < (1 - eq) * 5 + 4; ++k) {
            if (marque[k] || k == porteur) continue;
            const float n = Norme(Ou(m.joueurs[k]) - but);
            if (n < min) { min = n; lui = k; }
        }
        if (lui < 0) return but;
        marque[lui] = true;
        const Vec o = Ou(m.joueurs[lui]);
        return but + (o + Unite(But(m, eq) - o) * 1000.f - but) * .6f;
    }

    // Sur un coup de pied arrêté, l'adversaire se tient à 3 m.
    Vec Reculer(Vec but) const {
        const Vec e = but - reprise.lieu;
        const float n = Norme(e);
        return n >= 3200.f ? but : reprise.lieu + (n > 1.f ? e * (1.f / n) : Vec{1.f, 0.f}) * 3200.f;
    }

    // Pendant un penalty, seuls le tireur et le gardien restent devant le but.
    Vec HorsSurface(const Match &m, Vec but) const {
        const float s = (float)m.Sens(reprise.equipe), bord = (float)match::DEMI_LONGUEUR - SURFACE_LONG - 700.f;
        if (but.x * s > bord) but.x = bord * s;
        return but;
    }

    void DeciderGardien(Match &m, i32 eq, Vec voulu[], bool sprint[]) {
        const i32 g = LeGardien(eq);
        Corps &k = corps[g];
        const Vec p = Ou(m.joueurs[g]), but = But(m, eq), b = Ou(m.ballon);
        const float sens = (float)m.Sens(eq);
        if (reprise.type == Arret::Penalty && reprise.equipe != eq) { voulu[g] = Vers(p, but + Vec{250.f * sens, 0.f}); return; }
        if (reprise.equipe >= 0) {
            voulu[g] = Vers(p, reprise.type == Arret::Engagement ? PlaceDepart(m, g) : but + Vec{900.f * sens, Borne(b.y * .2f, -1500.f, 1500.f)});
            return;
        }
        // Un tir arrive : où passera-t-il ? On déroule le ballon, avec le frottement de regles/.
        if (porteur < 0 && -(float)m.ballon.vx * sens > 110.f) {
            float x = b.x, y = b.y, vx = (float)m.ballon.vx, vy = (float)m.ballon.vy;
            i32 n = 0;
            while (n < 70 && (x - p.x) * sens > 0.f) { x += vx; y += vy; vx *= .96875f; vy *= .96875f; ++n; }
            if ((x - p.x) * sens <= 0.f && Abs(y) < 3000.f) {
                const i32 reflexe = (i32)(20.f - 10.f * qualite[eq] - 6.f * (float)LaFiche(g).defense / 100.f);
                if (++alerte[eq] < reflexe) return;
                const float dy = y - p.y;
                if (Abs(dy) > 180.f) voulu[g] = {0.f, dy > 0.f ? 1.f : -1.f};
                sprint[g] = true;
                if (k.Libre() && Abs(dy) > 700.f && n < 24) {          // il plonge
                    k.glisse = 20;
                    k.v = {0.f, Borne(dy / (float)(n < 6 ? 6 : n), -150.f, 150.f)};
                }
                return;
            }
        }
        alerte[eq] = 0;
        // Un ballon qui traîne dans la surface : il sort s'il y est le premier.
        if (porteur < 0 && Norme(b - but) < 6000.f) {
            const float moi = Norme(b - p);
            bool premier = true;
            for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i)
                if (i != g && Norme(b - Ou(m.joueurs[i])) < moi * (Eq(i) == eq ? .6f : 1.f)) premier = false;
            if (premier) { voulu[g] = Vers(p, b); sprint[g] = true; return; }
        }
        // Sinon il ferme l'angle : sur la ligne ballon - but, d'autant plus avancé que le ballon est près.
        const float loin = Norme(b - but);
        const float sortie = loin < 9000.f ? Borne(3900.f - loin * .32f, 900.f, 2900.f) : 1100.f;
        voulu[g] = Vers(p, but + Unite(b - but) * sortie);
        sprint[g] = loin < 9000.f;
    }

    // --- Les coups de pied arrêtés --------------------------------------------------------------
    void Engager(Match &m, i32 equipe) {
        if (dort[equipe]) equipe = 1 - equipe;
        reprise = Reprise{};
        reprise.type = Arret::Engagement;
        reprise.equipe = equipe;
        reprise.tireur = equipe * 5;
        Lacher();
        m.actif[equipe] = reprise.tireur;
        jauges[0] = jauges[1] = Jauge{};
    }
    void Lacher() { porteur = receveur = -1; dansLesMains = false; enroule = 0.f; }

    Vec PlaceDepart(const Match &m, i32 i) const {
        return PlaceEngagement(plans[Eq(i)], i % 5, m.Sens(Eq(i)), Eq(i) == reprise.equipe);
    }
    Vec PlaceTireur(const Match &m) const {
        if (reprise.type == Arret::Engagement) return PlaceDepart(m, reprise.tireur);
        const float s = (float)m.Sens(reprise.equipe);
        return {Borne(reprise.lieu.x - s * 480.f, -19990.f, 19990.f), reprise.lieu.y};
    }

    void AvancerReprise(Match &m) {
        if (reprise.equipe < 0) return;
        ++reprise.depuis;
        m.ballon = match::Ballon{};
        m.ballon.x = Arrondi(reprise.lieu.x); m.ballon.y = Arrondi(reprise.lieu.y);
        if (!reprise.pret) {
            match::Footballeur &f = m.joueurs[reprise.tireur];
            const bool arrive = Norme(PlaceTireur(m) - Ou(f)) < 260.f;
            bool enPlace = true;
            if (reprise.type == Arret::Engagement)
                for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i)
                    if (Norme(PlaceDepart(m, i) - Ou(m.joueurs[i])) > 1500.f) enPlace = false;
            if (reprise.type == Arret::Penalty) {
                const i32 g = LeGardien(1 - reprise.equipe);
                enPlace = Norme(Ou(m.joueurs[g]) - But(m, 1 - reprise.equipe)) < 700.f;
                for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i)
                    if (i != reprise.tireur && i != g && Norme(HorsSurface(m, Ou(m.joueurs[i])) - Ou(m.joueurs[i])) > 300.f) enPlace = false;
            }
            reprise.pret = (arrive && enPlace) || (arrive && reprise.depuis > 200);
            if (!reprise.pret && reprise.depuis > 300) {        // coincé : on ne bloque jamais le match
                const Vec p = PlaceTireur(m);
                f.x = Arrondi(p.x); f.y = Arrondi(p.y);
                reprise.pret = true;
            }
            return;
        }
        // Personne ne joue pendant 6 s : la passe part toute seule (sauf si la jauge se charge déjà).
        if (++reprise.pretDepuis > 360 && !jauges[reprise.equipe].charge && !jauges[reprise.equipe].arme) {
            Jauge &j = jauges[reprise.equipe];
            j = Jauge{};
            j.frappe = Frappe::Passe; j.force = .4f; j.arme = true; j.attente = 10;
        }
    }

    // --- 2. La jauge ----------------------------------------------------------------------------
    void LireJauge(const Match &m, i32 eq, const Commande &c, match::Entree &e, Coup &coup) {
        Jauge &j = jauges[eq];
        // Le gardien ne garde pas le ballon dans les mains : 5 s au plus, puis il relance.
        tientDepuis[eq] = dansLesMains && Eq(porteur) == eq ? tientDepuis[eq] + 1 : 0;
        if (tientDepuis[eq] > (dort[eq] ? 50 : 300) && !j.charge && !j.arme) { j = Jauge{}; j.frappe = Frappe::Passe; j.force = .5f; j.arme = true; j.attente = 10; }
        const i32 moi = m.actif[eq];
        const bool arretDeJeu = reprise.equipe >= 0;
        if (arretDeJeu && (reprise.equipe != eq || !reprise.pret)) { j = Jauge{}; return; }
        if (c.tacle && !tacleAvant[eq] && j.charge) { j = Jauge{}; j.attente = -1; }     // feinte : on annule
        const Frappe f = c.tir ? Frappe::Tir : c.lob ? Frappe::Lob : c.passe ? Frappe::Passe : Frappe::Aucune;
        if (f != Frappe::Aucune) {
            if (j.attente < 0) return;                            // annulée : attendre que la touche soit lâchée
            if (!j.charge || j.frappe != f) { j = Jauge{}; j.frappe = f; j.charge = true; }
            j.force = Borne(j.force + (f == Frappe::Tir ? 1.f / 54.f : 1.f / 44.f), 0.f, 1.f);
            return;
        }
        if (j.attente < 0) j = Jauge{};
        if (j.charge) { j.charge = false; j.arme = true; j.attente = 32; }     // demi-seconde pour toucher le ballon
        if (!j.arme) return;
        if (!PeutJouer(m, moi)) { if (--j.attente <= 0) j = Jauge{}; return; }
        coup.part = true;
        coup.joueur = moi;
        coup.frappe = j.frappe;
        coup.force = j.force;
        coup.dir = Direction(m, moi, c);
        coup.dy = c.dy;
        // Pas de tir sur une touche ni sur un engagement.
        if (coup.frappe == Frappe::Tir && (reprise.type == Arret::Touche || reprise.type == Arret::Engagement)) coup.frappe = Frappe::Passe;
        if (reprise.type == Arret::Penalty) coup.frappe = Frappe::Tir;       // quelle que soit la touche
        if (coup.frappe == Frappe::Tir) e.tir = true; else e.passe = true;
        j = Jauge{};
    }

    // À quatre mètres, un gardien n'a pas le temps de voir : il choisit un côté au moment de la frappe. Celui
    // qui défend le choisit avec haut ou bas ; sinon le gardien parie, ou reste au milieu une fois sur cinq.
    void Plonger(const Match &m, i32 eq, i32 cote) {
        const i32 g = LeGardien(eq);
        if (!corps[g].Libre()) return;
        if (cote == 0) { if (Chance(.2f)) return; cote = Chance(.5f) ? 1 : -1; }
        corps[g].glisse = 20;
        corps[g].v = {0.f, (float)cote * (PLONGEON + 20.f * qualite[eq])};
        (void)m;
    }

    // regles/ vient de jouer la frappe à sa façon : on lui donne la force, la visée et l'effet voulus.
    void Partir(Match &m, i32 eq, const Coup &c, Vec b, i32 haut) {
        const Fiche &q = LaFiche(c.joueur);
        const float allure = Norme(corps[c.joueur].v) / 140.f;
        Vec v;
        float vz;
        enroule = 0.f;
        receveur = -1;
        if (c.frappe == Frappe::Tir) {
            const float bx = (float)m.ButAttaque(eq), sens = (float)m.Sens(eq);
            float ty = 0.f;
            if (c.dy) ty = (float)c.dy * 1950.f;
            else if (c.dir.x * sens > .3f) ty = Borne(b.y + c.dir.y / c.dir.x * (bx - b.x), -1700.f, 1700.f);
            float vitesse = (215.f + 345.f * c.force) * (.86f + .28f * (float)q.tir / 100.f);
            vz = 26.f + 100.f * c.force + (c.force > ZONE_ROUGE ? (c.force - ZONE_ROUGE) * 1300.f : 0.f);
            if (haut > 900) { vitesse *= .72f; vz = 10.f; }                                  // de la tête, ou de volée
            const float rate = .055f + (1.f - (float)q.tir / 100.f) * .2f + allure * .045f + (c.force > ZONE_ROUGE ? .06f : 0.f);
            Vec d = Unite(Vec{bx, ty} - b);
            float angle = Alea() * rate;
            if (c.dy && c.force > .3f) {                          // enroulée : elle part large et revient
                angle += (float)c.dy * sens * .05f;
                enroule = -(float)c.dy * sens * .0045f;
            }
            v = (d + Perpendiculaire(d) * angle) * vitesse;
        } else {
            const i32 cible = Cible(m, c.joueur, c.dir);
            if (cible < 0) return;
            // On vise où il SERA.
            const Vec avance = corps[cible].v * Borne(Norme(Ou(m.joueurs[cible]) - b) / 330.f, 0.f, 26.f);
            const Vec d = Ou(m.joueurs[cible]) + avance - b;
            const float n = Norme(d);
            float vitesse;
            if (c.frappe == Frappe::Lob) {
                vz = 125.f + 70.f * c.force;
                float r = 1.f;
                for (float t = 0.f; t < vz / 5.f; t += 1.f) r *= .96875f;
                vitesse = n * (.82f + .3f * c.force) / (32.f * (1.f - r));
            } else {
                vz = reprise.type == Arret::Touche ? 50.f : 0.f;
                vitesse = Borne(n / 32.f * 1.2f + 60.f + 170.f * c.force, 90.f, 540.f);
            }
            const Vec u = Unite(d);
            v = (u + Perpendiculaire(u) * (Alea() * (.03f + (1.f - (float)q.passe / 100.f) * .22f + allure * .03f))) * vitesse;
            receveur = cible;
        }
        m.ballon.x = Arrondi(b.x + v.x); m.ballon.y = Arrondi(b.y + v.y);
        m.ballon.vx = Arrondi(v.x); m.ballon.vy = Arrondi(v.y);
        m.ballon.z = haut; m.ballon.vz = Arrondi(vz);
        porteur = -1;
        dansLesMains = false;
        corps[c.joueur].interdit = 18;
        reprise = Reprise{};
    }

    // --- Le tacle glissé --------------------------------------------------------------------------
    void Tacler(Match &m, i32 eq, const Commande &c, match::Entree &e) {
        const i32 moi = m.actif[eq];
        Corps &k = corps[moi];
        const Vec p = Ou(m.joueurs[moi]);
        if (c.tacle && !tacleAvant[eq] && k.Libre() && porteur != moi && reprise.equipe < 0 && !EstGardien(moi)) {
            Vec d = Norme(k.v) > 20.f ? Unite(k.v) : DuCran(m.joueurs[moi].direction);
            const Vec vers = Ou(m.ballon) - p;
            if (Norme(vers) < 2600.f && Point(Unite(vers), d) > .2f) d = Unite(vers);
            k.v = d * Borne(Norme(k.v) + 60.f, 110.f, 178.f);
            k.glisse = 22;
            k.endurance = Borne(k.endurance - .05f, 0.f, 1.f);
        }
        if (k.glisse == 0 || EstGardien(moi)) return;
        const bool ballon = Match::Proche(m.joueurs[moi], m.ballon);
        if (ballon) { e.tacle = m.ballon.z == 0 && !dansLesMains && (porteur < 0 || Eq(porteur) != eq); return; }
        for (i32 i = (1 - eq) * 5; i < (1 - eq) * 5 + 5; ++i)
            if (corps[i].chute == 0 && Norme(Ou(m.joueurs[i]) - p) < 2.f * RAYON_CORPS + 20.f) { e.tacle = true; return; }   // les jambes : faute
    }

    // --- 3. Le ballon -------------------------------------------------------------------------------
    void PreparerBallon(Match &m, const Vec voulu[]) {
        if (reprise.equipe >= 0) return;
        if (porteur >= 0 && (!corps[porteur].Libre() || Norme(Ou(m.ballon) - Ou(m.joueurs[porteur])) > 1400.f)) Lacher();
        if (porteur >= 0) SeLeDisputer(m);
        if (porteur >= 0) { Conduire(m, voulu[porteur]); return; }
        if (enroule != 0.f) {
            const Vec v = Vec{(float)m.ballon.vx, (float)m.ballon.vy};
            const Vec w = v + Perpendiculaire(v) * enroule;
            m.ballon.vx = Arrondi(w.x); m.ballon.vy = Arrondi(w.y);
            enroule *= .975f;
        }
        Toucher(m);
        if (porteur >= 0) return;
        // Les poteaux et la barre.
        const float x = (float)match::DEMI_LONGUEUR, y = (float)match::DEMI_BUT;
        if ((float)m.ballon.z < HAUTEUR_BARRE + 60.f)
            for (i32 k = 0; k < 4; ++k)
                if (Rebondir(m.ballon, {k & 1 ? x : -x, k & 2 ? y : -y}, RAYON_POTEAU + RAYON_BALLON, .62f)) { poteau = true; enroule = 0.f; }
        const i32 bx = m.ballon.x + m.ballon.vx;
        const float bz = (float)(m.ballon.z + m.ballon.vz);
        if (Abs((float)bx) > x && Abs((float)m.ballon.y) < y && Abs(bz - HAUTEUR_BARRE - 60.f) < 130.f) {
            m.ballon.vx = -m.ballon.vx / 2;
            poteau = true;
        }
    }

    // Le ballon roule devant les pieds : une petite poussée à chaque pas, plus loin quand on sprinte.
    void Conduire(Match &m, Vec voulu) {
        const match::Footballeur &f = m.joueurs[porteur];
        const Vec v = corps[porteur].v, dir = DuCran(f.direction);
        const float loin = dansLesMains ? 330.f : 430.f + Norme(v) * 1.25f;
        const Vec d = Ou(f) + v + dir * loin - Ou(m.ballon);
        const float n = Norme(d), max = Norme(v) + 95.f;
        const Vec w = n > max ? d * (max / n) : d;
        (void)voulu;
        m.ballon.vx = Arrondi(w.x); m.ballon.vy = Arrondi(w.y);
        m.ballon.z = m.ballon.vz = 0;
        m.dernierTouche = Eq(porteur);
    }

    // Un adversaire au contact peut chiper le ballon. De dos, le corps le protège.
    void SeLeDisputer(Match &m) {
        if (dansLesMains) return;
        const Vec p = Ou(m.joueurs[porteur]), dir = DuCran(m.joueurs[porteur].direction);
        for (i32 i = (1 - Eq(porteur)) * 5; i < (1 - Eq(porteur)) * 5 + 5; ++i) {
            if (!corps[i].Libre() || corps[i].interdit > 0 || dort[Eq(i)]) continue;
            const Vec o = Ou(m.joueurs[i]);
            if (Norme(o - Ou(m.ballon)) > 720.f) continue;
            const float face = Borne(Point(Unite(o - p), dir), 0.f, 1.f);
            float chance = .012f + .03f * face + .03f * (float)(LaFiche(i).defense - LaFiche(porteur).technique) / 100.f;
            if (i != m.actif[Eq(i)]) chance *= .5f + .5f * qualite[Eq(i)];
            if (!Chance(chance < .004f ? .004f : chance)) continue;
            const Vec w = Unite(Ou(m.ballon) - p) * 45.f + Unite(o - p) * 70.f;
            corps[porteur].interdit = 28;
            Lacher();
            m.ballon.vx = Arrondi(w.x); m.ballon.vy = Arrondi(w.y);
            m.dernierTouche = Eq(i);
            return;
        }
    }

    // Le ballon libre rencontre un corps : contrôle s'il est assez lent, rebond sinon.
    void Toucher(Match &m) {
        const Vec b = Ou(m.ballon), v{(float)m.ballon.vx, (float)m.ballon.vy};
        const float vv = Point(v, v);
        i32 qui = -1;
        float min = 1e30f;
        bool mains = false;
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            const Corps &k = corps[i];
            const bool g = EstGardien(i) && DansSaSurface(m, i) && k.chute == 0;
            if (k.interdit > 0 || (!g && (!k.Libre() || dort[Eq(i)]))) continue;
            if (m.ballon.z > (g ? 2300 : 1100)) continue;
            const Vec p = Ou(m.joueurs[i]);
            const float t = vv > 1.f ? Borne(Point(p - b, v) / vv, 0.f, 1.f) : 0.f;
            const float d = Norme(b + v * t - p);
            if (d > (g ? (k.glisse > 0 ? 1250.f : 960.f) : 640.f) || d >= min) continue;
            qui = i; min = d; mains = g;
        }
        if (qui < 0) return;
        const Fiche &q = LaFiche(qui);
        const float relative = Norme(v - corps[qui].v), vitesse = Racine(vv);
        const i32 eq = Eq(qui);
        if (mains) {
            // Une passe en retrait d'un partenaire se joue au pied : pas les mains.
            const bool retrait = m.dernierTouche == eq && receveur == qui;
            const bool cadre = vitesse > 170.f && m.dernierTouche != eq && -(float)m.ballon.vx * (float)m.Sens(eq) > 0.f;
            if (cadre) { ++arrets[eq]; arret = true; }
            if (relative < 320.f + 1.2f * (float)q.defense) { Prendre(m, qui); dansLesMains = !retrait; return; }
            // Trop fort pour être bloqué : il le repousse sur le côté. Du bout des doigts, il le dévie à peine.
            const float cote = b.y + v.y - (float)m.joueurs[qui].y >= 0.f ? 1.f : -1.f;
            const Vec w = min < 860.f ? Vec{-.25f * v.x, cote * .45f * vitesse} : Vec{.6f * v.x, v.y * .7f + cote * .42f * vitesse};
            m.ballon.vx = Arrondi(w.x); m.ballon.vy = Arrondi(w.y); m.ballon.vz = 55;
            m.dernierTouche = eq;
            corps[qui].interdit = 14;
            receveur = -1; enroule = 0.f;
            return;
        }
        if (relative < 235.f + 1.3f * (float)q.technique + (qui == receveur ? 170.f : 0.f)) { Prendre(m, qui); return; }
        if (min < RAYON_CORPS + RAYON_BALLON + 40.f && Rebondir(m.ballon, Ou(m.joueurs[qui]), RAYON_CORPS + RAYON_BALLON + 40.f, .3f)) {
            m.dernierTouche = eq;
            corps[qui].interdit = 10;
            receveur = -1; enroule = 0.f;
        }
    }
    void Prendre(Match &m, i32 i) {
        Lacher();
        porteur = i;
        m.dernierTouche = Eq(i);
        m.actif[Eq(i)] = i;
        const Vec w = corps[i].v;                       // l'amorti : le ballon prend la vitesse du corps
        m.ballon.vx = Arrondi(w.x); m.ballon.vy = Arrondi(w.y);
        m.ballon.z = m.ballon.vz = 0;
    }

    // --- 4. Ce que l'arbitre a sifflé. Vrai si le jeu est arrêté. -----------------------------------
    bool Arbitrer(Match &m, const i32 px[], const i32 py[], i32 ancienPorteur) {
        bool coupe = false;
        for (i32 k = 0; k < m.nbEvenements; ++k) {
            const match::Evenement ev = m.evenements[k];
            Arret type = Arret::Aucun;
            switch (ev.type) {
                case TypeEvenement::But: Engager(m, 1 - ev.equipe); coupe = true; continue;
                case TypeEvenement::MiTemps: Engager(m, 1); Placer(m); coupe = true; continue;
                case TypeEvenement::FinDuMatch: Lacher(); coupe = true; continue;
                case TypeEvenement::Tacle: {
                    // Il a eu le ballon : il le pousse devant lui.
                    const i32 moi = m.actif[ev.equipe];
                    const Vec w = Unite(corps[moi].v) * 105.f;
                    m.ballon.vx = Arrondi(w.x); m.ballon.vy = Arrondi(w.y);
                    if (ancienPorteur >= 0) corps[ancienPorteur].interdit = 32;
                    if (corps[moi].glisse > 7) corps[moi].glisse = 7;
                    Lacher();
                    continue;
                }
                case TypeEvenement::Touche: type = Arret::Touche; break;
                case TypeEvenement::Corner: type = Arret::Corner; break;
                case TypeEvenement::SortieDeBut: type = Arret::SortieDeBut; break;
                case TypeEvenement::Faute: type = Arret::CoupFranc; break;
                default: continue;
            }
            coupe = true;
            // regles/ a déplacé le tireur d'un coup sur le ballon : ici, il y va en courant.
            const i32 deplace = m.actif[ev.equipe];
            m.joueurs[deplace].x = px[deplace]; m.joueurs[deplace].y = py[deplace];
            if (type == Arret::CoupFranc) {
                Corps &fautif = corps[m.actif[1 - ev.equipe]];
                fautif.glisse = 0; fautif.recup = 40;
                i32 victime = -1;
                float min = 0.f;
                for (i32 i = ev.equipe * 5; i < ev.equipe * 5 + 5; ++i) {
                    const float d = Norme(Ou(m.joueurs[i]) - Vec{(float)ev.x, (float)ev.y});
                    if (victime < 0 || d < min) { victime = i; min = d; }
                }
                corps[victime].chute = DUREE_CHUTE + 14;
            }
            Reprise r;
            r.type = type;
            r.equipe = dort[ev.equipe] && type != Arret::SortieDeBut ? 1 - ev.equipe : ev.equipe;
            r.lieu = Ou(m.ballon);
            if (type == Arret::SortieDeBut) r.tireur = LeGardien(ev.equipe);
            else {
                float min = 0.f;
                for (i32 i = r.equipe * 5; i < r.equipe * 5 + 4; ++i) {
                    const float d = Norme(Ou(m.joueurs[i]) - r.lieu) + (corps[i].chute ? 4000.f : 0.f);
                    if (r.tireur < 0 || d < min) { r.tireur = i; min = d; }
                }
            }
            if (type == Arret::CoupFranc && r.equipe == ev.equipe && EstPenalty(m, ev.equipe, ev.x, ev.y)) AccorderPenalty(m, ev.equipe);
            else Reprendre(m, r);
        }
        return coupe;
    }
    void Reprendre(Match &m, const Reprise &r) {
        Lacher();
        reprise = r;
        m.actif[r.equipe] = r.tireur;
        jauges[0] = jauges[1] = Jauge{};
    }

    // --- 5. Les corps ----------------------------------------------------------------------------------
    void Bouger(Match &m, const Vec voulu[], const bool sprint[]) {
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            Corps &k = corps[i];
            match::Footballeur &f = m.joueurs[i];
            if (k.chute > 0) { --k.chute; k.v = k.v * .86f; }
            else if (k.glisse > 0) { k.v = k.v * .965f; if (--k.glisse == 0) k.recup = EstGardien(i) ? 12 : 22; }
            else if (k.recup > 0) { --k.recup; k.v = k.v * .8f; }
            else {
                const bool court = sprint[i] && Norme(voulu[i]) > .5f;
                k.v = Elan(k.v, voulu[i] * VitesseMax(i, court, porteur == i, k.endurance));
                Fatiguer(k, court && k.endurance > .04f);
                // Le corps se tourne vers où il va ; à l'arrêt, il regarde le ballon.
                Vec regard = Norme(voulu[i]) > .2f ? voulu[i] : Norme(k.v) > 14.f ? k.v : Ou(m.ballon) - Ou(f);
                if (porteur == i && Norme(voulu[i]) <= .2f) regard = DuCran(f.direction);
                Tourner(f, VersCran(regard, f.direction), m.pas);
            }
            Deplacer(f, k);
        }
        for (i32 tour = 0; tour < 2; ++tour)
            for (i32 a = 0; a < match::NB_FOOTBALLEURS; ++a)
                for (i32 b = a + 1; b < match::NB_FOOTBALLEURS; ++b) {
                    if (corps[a].chute || corps[b].chute) continue;      // on enjambe celui qui est à terre
                    const float force = Choquer(m.joueurs[a], corps[a], Masse(a), m.joueurs[b], corps[b], Masse(b));
                    if (force > 45.f && Eq(a) != Eq(b)) Bousculer(m, a, b, force);
                }
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i)
            for (i32 k = 0; k < 4; ++k)
                Buter(m.joueurs[i], corps[i], {(float)(k & 1 ? match::DEMI_LONGUEUR : -match::DEMI_LONGUEUR),
                                              (float)(k & 2 ? match::DEMI_BUT : -match::DEMI_BUT)});
    }

    // Épaule contre épaule : le plus faible perd le ballon, et tombe si le choc est violent.
    void Bousculer(const Match &m, i32 a, i32 b, float force) {
        choc = true;
        lieuChoc = (Ou(m.joueurs[a]) + Ou(m.joueurs[b])) * .5f;
        const float da = (float)LaFiche(a).physique + 18.f * Alea(), db = (float)LaFiche(b).physique + 18.f * Alea();
        const i32 faible = da < db ? a : b;
        if (EstGardien(faible)) return;
        if (faible == porteur) { corps[faible].interdit = 20; Lacher(); }
        if (force > CHOC_CHUTE && corps[faible].Libre()) corps[faible].chute = DUREE_CHUTE;
    }

    // Un cran (22,5 degrés) par pas au plus : on ne fait pas demi-tour d'un coup.
    static void Tourner(match::Footballeur &f, i32 but, i32 pas) {
        const i32 d = (but - f.direction) & 15;
        if (d == 0 || (pas & 1)) return;
        f.direction = (f.direction + (d <= 8 ? 1 : 15)) & 15;
    }

    // Ce que regles/ et le réseau montreront.
    void Montrer(Match &m, const Coup coups[2]) {
        for (i32 i = 0; i < match::NB_FOOTBALLEURS; ++i) {
            match::Footballeur &f = m.joueurs[i];
            const Corps &k = corps[i];
            f.vx = Arrondi(k.v.x); f.vy = Arrondi(k.v.y);
            const bool frappe = (coups[0].part && coups[0].joueur == i) || (coups[1].part && coups[1].joueur == i);
            f.action = k.chute > 0 ? match::Action::Chute : k.glisse > 0 ? match::Action::Tacle
                     : frappe ? match::Action::Frappe : Norme(k.v) > 16.f ? match::Action::Course : match::Action::Arret;
        }
    }
};

} // namespace effet
