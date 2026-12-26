// manettes/Manette.h : comprendre n'importe quelle manette (membre B, S5). Fichier PUR.
//
// Chaque modèle numérote ses boutons à sa façon : le n° 1 est Croix sur une PS4, Rond sur une vieille
// manette PS2 en USB. Trois étages :
//   Brut   : ce que NkGamepads() donne avant toute interprétation (boutons numérotés, axes, croix).
//   Fiche  : pour ce modèle, où se trouve chaque bouton. Dans notre table (LaTable), ou apprise.
//   Etat   : douze boutons nommés par leur PLACE, la croix et le stick, pareils pour toutes les manettes.
// Puis les Reglages : quel bouton fait quelle action, modèle par modèle.
#pragma once

namespace manettes {

using i32 = int;
using u8 = unsigned char;
using u16 = unsigned short;
using u32 = unsigned int;

// Les noms de place : Bas est Croix (PlayStation) ou A (Xbox).
enum class Bouton : u8 { Bas, Droite, Gauche, Haut, L1, R1, L2, R2, L3, R3, Select, Start, Nombre, Aucun = 255 };
constexpr i32 NB_BOUTONS = (i32)Bouton::Nombre;

enum class Action : u8 { Passe, PasseHaute, Tir, Tacle, Changer, Sprint, Plan, Attaque, Defense, Camera, Pause, Nombre };
constexpr i32 NB_ACTIONS = (i32)Action::Nombre;

enum class Famille : u8 { Auto, PlayStation, Xbox, Nintendo, Generique, Nombre };

enum Sens : u8 { HAUT, BAS, GAUCHE, DROITE };   // l'ordre de Fiche::croix et Fiche::stick

inline const char *Nom(Action a) {
    static const char *const noms[NB_ACTIONS] = {
        "Passe au sol", "Passe en l'air (en défense : tacle)", "Tir", "Tacle, ou annuler sa frappe", "Changer de footballeur",
        "Sprint", "Plan de jeu", "Consigne en attaque", "Consigne en défense", "Caméra", "Pause"};
    return noms[(i32)a];
}

// ---------------------------------------------------------------------------------------------
// Ce que la machine envoie
// ---------------------------------------------------------------------------------------------
struct Brut {
    static constexpr i32 BOUTONS = 64, AXES = 8;
    bool branchee = false, xinput = false;
    u16 vid = 0, pid = 0;          // la marque et le modèle, donnés par la prise USB ou le Bluetooth
    i32 nbBoutons = 0, nbAxes = 0;
    char nom[64] = {};
    bool b[BOUTONS] = {};
    float a[AXES] = {};            // X Y Z Rx Ry Rz et deux curseurs, de -1 à 1 ; y positif vers le bas
    u8 chapeau = 0;                // la croix : 1 haut, 2 droite, 4 bas, 8 gauche ; deux à la fois en diagonale
};

// Où lire une valeur dans un Brut.
struct Source {
    enum Genre : u8 { Rien, UnBouton, Axe, AxeInverse, AxePlus, AxeMoins, Chapeau };
    Genre genre = Rien;
    u8 numero = 0;                 // du bouton ou de l'axe ; pour Chapeau, la direction (1, 2, 4, 8)
};

inline float Pression(const Brut &e, Source s) {      // de 0 à 1
    const float v = s.genre >= Source::Axe && s.genre <= Source::AxeMoins && s.numero < Brut::AXES ? e.a[s.numero] : 0.f;
    switch (s.genre) {
        case Source::UnBouton:   return s.numero < Brut::BOUTONS && e.b[s.numero] ? 1.f : 0.f;
        case Source::Axe:        return (v + 1.f) * .5f;       // une gâchette : -1 au repos
        case Source::AxeInverse: return (1.f - v) * .5f;
        case Source::AxePlus:    return v > 0.f ? v : 0.f;
        case Source::AxeMoins:   return v < 0.f ? -v : 0.f;
        case Source::Chapeau:    return e.chapeau & s.numero ? 1.f : 0.f;
        default:                 return 0.f;
    }
}
// Avant le premier message d'une manette, ses axes valent 0 : une gâchette semble à moitié enfoncée.
inline bool Enfonce(const Brut &e, Source s) { return Pression(e, s) > .6f; }

struct Fiche {
    Source bouton[NB_BOUTONS];
    Source croix[4], stick[4];     // dans l'ordre de Sens
    char nom[48] = {};
    bool connue = false;           // dans notre table ou apprise ; faux : on a supposé
};

struct Etat {
    bool branchee = false;
    bool b[NB_BOUTONS] = {};
    signed char dx = 0, dy = 0;    // la croix, diagonales comprises
    float x = 0.f, y = 0.f;        // le stick gauche, y vers le bas ; effet/Guidage.h en fait huit directions
};

inline Etat Traduire(const Brut &e, const Fiche &f) {
    Etat r;
    r.branchee = e.branchee;
    if (!e.branchee) return r;
    for (i32 i = 0; i < NB_BOUTONS; ++i) r.b[i] = Enfonce(e, f.bouton[i]);
    r.x = Pression(e, f.stick[DROITE]) - Pression(e, f.stick[GAUCHE]);
    r.y = Pression(e, f.stick[BAS]) - Pression(e, f.stick[HAUT]);
    r.dx = (signed char)((Enfonce(e, f.croix[DROITE]) ? 1 : 0) - (Enfonce(e, f.croix[GAUCHE]) ? 1 : 0));
    r.dy = (signed char)((Enfonce(e, f.croix[BAS]) ? 1 : 0) - (Enfonce(e, f.croix[HAUT]) ? 1 : 0));
    return r;
}

// ---------------------------------------------------------------------------------------------
// Les fiches écrites : « bas:b1,droite:b2,L2:a3,croixhaut:c1,stickdroite:+a0 »
// ---------------------------------------------------------------------------------------------
namespace texte {
    inline bool Pareil(const char *s, i32 n, const char *mot) {
        for (i32 i = 0; i < n; ++i) if (mot[i] == '\0' || s[i] != mot[i]) return false;
        return mot[n] == '\0';
    }
    inline bool Commence(const char *s, const char *mot) { while (*mot) if (*s++ != *mot++) return false; return true; }
    inline i32 Nombre(const char *&s) { i32 v = 0; while (*s >= '0' && *s <= '9') { if (v < 100000) v = v * 10 + (*s - '0'); ++s; } return v; }
    inline char Hexa(i32 v) { return (char)(v < 10 ? '0' + v : 'a' + v - 10); }
    inline i32 DeHexa(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
    struct Sortie {                // écrit sans jamais déborder
        char *t; i32 cap; i32 n = 0; bool plein = false;
        Sortie(char *texte, i32 capacite) : t(texte), cap(capacite) { if (cap > 0) t[0] = '\0'; }
        void C(char c) { if (n < cap - 1) { t[n++] = c; t[n] = '\0'; } else plein = true; }
        void T(const char *s) { while (*s) C(*s++); }
        void N(i32 v) { char k[12]; i32 m = 0; do { k[m++] = (char)('0' + v % 10); v /= 10; } while (v && m < 11); while (m) C(k[--m]); }
        void H(u16 v) { for (i32 d = 12; d >= 0; d -= 4) C(Hexa((v >> d) & 15)); }
    };
    // Le nom de chaque bouton dans une fiche, dans l'ordre de Bouton puis de Sens.
    inline const char *Cle(i32 b) {
        static const char *const cles[NB_BOUTONS] = {"bas", "droite", "gauche", "haut", "L1", "R1", "L2", "R2", "L3", "R3", "select", "start"};
        return cles[b];
    }
    inline const char *CleCroix(i32 s) { static const char *const c[4] = {"croixhaut", "croixbas", "croixgauche", "croixdroite"}; return c[s]; }
    inline const char *CleStick(i32 s) { static const char *const c[4] = {"stickhaut", "stickbas", "stickgauche", "stickdroite"}; return c[s]; }
}

// Bouton « b3 », croix « c4 », axe entier « a2 » (« a2~ » à l'envers), moitié d'axe « +a1 » ou « -a1 ».
inline Source LireSource(const char *s) {
    Source r;
    char signe = 0;
    if (*s == '+' || *s == '-') signe = *s++;
    const char genre = *s++;
    if (*s < '0' || *s > '9') return r;
    const i32 n = texte::Nombre(s);
    if (genre == 'b' && n < Brut::BOUTONS) r.genre = Source::UnBouton;
    else if (genre == 'c' && (n == 1 || n == 2 || n == 4 || n == 8)) r.genre = Source::Chapeau;
    else if (genre == 'a' && n < Brut::AXES) r.genre = signe == '+' ? Source::AxePlus : signe == '-' ? Source::AxeMoins : *s == '~' ? Source::AxeInverse : Source::Axe;
    else return r;
    r.numero = (u8)n;
    return r;
}

// Lit les champs « clé:valeur » jusqu'à la fin de la ligne. Rend le nombre de champs compris.
inline i32 LireFiche(const char *s, Fiche &f) {
    i32 lus = 0;
    while (*s && *s != '\n' && *s != '\r') {
        const char *cle = s;
        while (*s && *s != ':' && *s != ',' && *s != '\n' && *s != '\r') ++s;
        const i32 n = (i32)(s - cle);
        if (*s == ':') {
            const Source v = LireSource(++s);
            if (v.genre != Source::Rien) {
                bool pris = false;
                for (i32 i = 0; i < NB_BOUTONS && !pris; ++i) if (texte::Pareil(cle, n, texte::Cle(i))) { f.bouton[i] = v; pris = true; }
                for (i32 i = 0; i < 4 && !pris; ++i) {
                    if (texte::Pareil(cle, n, texte::CleCroix(i))) { f.croix[i] = v; pris = true; }
                    else if (texte::Pareil(cle, n, texte::CleStick(i))) { f.stick[i] = v; pris = true; }
                }
                if (pris) ++lus;
            }
            while (*s && *s != ',' && *s != '\n' && *s != '\r') ++s;
        }
        if (*s == ',') ++s;
    }
    return lus;
}

inline bool EcrireFiche(const Fiche &f, char *t, i32 cap) {
    texte::Sortie o(t, cap);
    auto champ = [&](const char *cle, Source s) {
        if (s.genre == Source::Rien) return;
        o.T(cle); o.C(':');
        if (s.genre == Source::AxePlus) o.C('+');
        if (s.genre == Source::AxeMoins) o.C('-');
        o.T(s.genre == Source::UnBouton ? "b" : s.genre == Source::Chapeau ? "c" : "a");
        o.N(s.numero);
        if (s.genre == Source::AxeInverse) o.C('~');
        o.C(',');
    };
    for (i32 i = 0; i < NB_BOUTONS; ++i) champ(texte::Cle(i), f.bouton[i]);
    for (i32 i = 0; i < 4; ++i) champ(texte::CleCroix(i), f.croix[i]);
    for (i32 i = 0; i < 4; ++i) champ(texte::CleStick(i), f.stick[i]);
    return !o.plein;
}

// Notre table : le numéro que chaque modèle donne à ses boutons, dans l'ordre de Bouton. Sans elle, Croix
// d'une PS4 serait lue comme Rond : le moteur numérote tout comme une Xbox. Numéros comparés à ceux que
// publie SDL_GameControllerDB (aucun fichier ni code repris). Essayés sur une vraie 0079:0006 seulement.
struct Modele { u16 vid, pid; const char *nom; signed char n[NB_BOUTONS]; };
inline const Modele *LaTable(i32 &nombre) {
    static const Modele table[] = {
        //                                       bas dr ga ha L1 R1 L2 R2  L3  R3 sel sta
        {0x0810, 0x0001, "PS1 (adaptateur USB)",  {2, 1, 3, 0, 6, 7, 4, 5, 10, 11, 8, 9}},
        {0x0810, 0x0003, "PS2 (adaptateur USB)",  {2, 1, 3, 0, 6, 7, 4, 5, 10, 11, 8, 9}},
        {0x054C, 0x0268, "PS3",                   {2, 1, 3, 0, 6, 7, 4, 5, 10, 11, 9, 8}},
        {0x2563, 0x0575, "PS3 (copie)",           {2, 1, 3, 0, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x2563, 0x0523, "PS3 (copie)",           {2, 1, 3, 0, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x054C, 0x05C4, "PS4",                   {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x054C, 0x09CC, "PS4",                   {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x054C, 0x0BA0, "PS4 (sans fil)",        {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x0F0D, 0x0055, "PS4 (Hori)",            {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x0F0D, 0x0066, "PS4 (Hori)",            {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x054C, 0x0CE6, "PS5",                   {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x054C, 0x0DF2, "PS5 Edge",              {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x0079, 0x0006, "Manette USB",           {2, 1, 3, 0, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x046D, 0xC216, "Logitech F310",         {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x046D, 0xC218, "Logitech F510",         {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x046D, 0xC219, "Logitech F710",         {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
        {0x057E, 0x2009, "Switch Pro",            {0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 8, 9}},
    };
    nombre = (i32)(sizeof(table) / sizeof(table[0]));
    return table;
}

inline Fiche DepuisNumeros(const signed char *n, const char *nom, bool connue) {
    Fiche f;
    for (i32 i = 0; i < NB_BOUTONS; ++i) f.bouton[i] = {Source::UnBouton, (u8)n[i]};
    f.croix[HAUT] = {Source::Chapeau, 1}; f.croix[DROITE] = {Source::Chapeau, 2};
    f.croix[BAS] = {Source::Chapeau, 4};  f.croix[GAUCHE] = {Source::Chapeau, 8};
    f.stick[DROITE] = {Source::AxePlus, 0}; f.stick[GAUCHE] = {Source::AxeMoins, 0};
    f.stick[BAS] = {Source::AxePlus, 1};    f.stick[HAUT] = {Source::AxeMoins, 1};
    texte::Sortie(f.nom, (i32)sizeof(f.nom)).T(nom);
    f.connue = connue;
    return f;
}

inline bool DansLaTable(u16 vid, u16 pid) {
    i32 n = 0;
    const Modele *t = LaTable(n);
    for (i32 i = 0; i < n; ++i) if (t[i].vid == vid && t[i].pid == pid) return true;
    return false;
}

// Le moteur rend la marque à la place du modèle, et l'inverse (vu le 26/12/2026 sur une vraie manette
// 0079:0006). On les remet à l'endroit ; si le moteur est corrigé un jour, la table le voit et on ne touche à rien.
inline void RemettreNumeros(Brut &e) {
    if (e.xinput || DansLaTable(e.vid, e.pid)) return;
    const u16 v = e.vid; e.vid = e.pid; e.pid = v;
}

// Une manette Xbox arrive par deux chemins ; le second porte toujours un de ces noms, on l'ignore.
inline bool DoubleDeXbox(const char *nom) {
    static const char *const mots[3] = {"XBOX", "XINPUT", "Controller ("};
    for (const char *m : mots) for (const char *p = nom; *p; ++p) {
        i32 k = 0;
        while (m[k] && p[k] == m[k]) ++k;
        if (!m[k]) return true;
    }
    return false;
}

// La fiche de cette manette. Absente de la table : la disposition la plus répandue, celle de la PS4 ; si
// elle ne tombe pas juste, le joueur montre ses boutons (Apprentissage).
inline Fiche FicheDe(const Brut &e) {
    static const signed char xbox[NB_BOUTONS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};     // l'ordre où Manettes.cpp les range
    static const signed char supposee[NB_BOUTONS] = {1, 2, 0, 3, 4, 5, 6, 7, 10, 11, 8, 9};
    if (e.xinput) return DepuisNumeros(xbox, "Manette Xbox", true);
    i32 n = 0;
    const Modele *t = LaTable(n);
    for (i32 i = 0; i < n; ++i) if (t[i].vid == e.vid && t[i].pid == e.pid) return DepuisNumeros(t[i].n, t[i].nom, true);
    return DepuisNumeros(supposee, e.nom, false);
}

// ---------------------------------------------------------------------------------------------
// Les noms des boutons
// ---------------------------------------------------------------------------------------------
inline bool Contient(const char *s, const char *mot) {
    auto bas = [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; };
    for (; *s; ++s) { i32 i = 0; while (mot[i] && bas(s[i]) == mot[i]) ++i; if (!mot[i]) return true; }
    return false;
}

inline Famille LaFamille(const Brut &e, const Fiche &f) {
    if (e.xinput || e.vid == 0x045E || Contient(f.nom, "xbox")) return Famille::Xbox;
    if (e.vid == 0x054C || e.vid == 0x0810) return Famille::PlayStation;      // Sony ; adaptateurs PS1 et PS2
    if (e.vid == 0x057E) return Famille::Nintendo;
    static const char *const sony[] = {"ps1", "ps2", "ps3", "ps4", "ps5", "playstation", "dualshock", "dual shock", "dualsense"};
    for (const char *mot : sony)
        if (Contient(f.nom, mot) || Contient(e.nom, mot)) return Famille::PlayStation;
    return Famille::Generique;
}

// `f` : pour une manette sans marque, le numéro inscrit sur le bouton vaut mieux qu'un nom inventé.
inline void NomBouton(Famille fam, Bouton b, const Fiche &f, char *t, i32 cap) {
    static const char *const noms[3][NB_BOUTONS] = {
        {"Croix", "Rond", "Carré", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Select", "Start"},
        {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Stick gauche", "Stick droit", "Back", "Start"},
        {"B", "A", "Y", "X", "L", "R", "ZL", "ZR", "Stick gauche", "Stick droit", "-", "+"}};
    texte::Sortie o(t, cap);
    if (b >= Bouton::Nombre) { o.T("aucun"); return; }
    if (fam == Famille::Xbox) o.T(noms[1][(i32)b]);
    else if (fam == Famille::Nintendo) o.T(noms[2][(i32)b]);
    else if (fam == Famille::Generique && b <= Bouton::Haut && f.bouton[(i32)b].genre == Source::UnBouton) { o.T("Bouton "); o.N(f.bouton[(i32)b].numero + 1); }
    else o.T(noms[0][(i32)b]);
}

// ---------------------------------------------------------------------------------------------
// Les réglages : un par modèle de manette, gardés dans reglages_manettes.txt
// ---------------------------------------------------------------------------------------------
struct Reglage {
    u16 vid = 0, pid = 0;
    Bouton de[NB_ACTIONS] = {};
    bool vibration = true;
    Famille symboles = Famille::Auto;     // une copie de PS3 se présente parfois comme une Xbox
    bool apprise = false;                 // le joueur a montré ses boutons : sa fiche passe avant la table
    Fiche fiche;

    Reglage() { Origine(); }
    // Comme les jeux de football sur PlayStation : Croix passe, Rond centre, Carré tire, R1 sprinte.
    void Origine() {
        static const Bouton d[NB_ACTIONS] = {Bouton::Bas, Bouton::Droite, Bouton::Gauche, Bouton::Haut, Bouton::L1, Bouton::R1,
                                             Bouton::Select, Bouton::L2, Bouton::R2, Bouton::R3, Bouton::Start};
        for (i32 i = 0; i < NB_ACTIONS; ++i) de[i] = d[i];
    }
    // Un bouton ne fait qu'une chose : s'il servait déjà, les deux actions s'échangent.
    void Attribuer(Action a, Bouton b) {
        if (b >= Bouton::Nombre) return;
        for (i32 i = 0; i < NB_ACTIONS; ++i) if (de[i] == b) de[i] = de[(i32)a];
        de[(i32)a] = b;
    }
};

struct Reglages {
    static constexpr i32 MAX = 16;
    Reglage r[MAX];
    i32 nombre = 0;

    // Le réglage de ce modèle ; créé avec les boutons d'origine s'il n'existe pas.
    Reglage &De(u16 vid, u16 pid) {
        for (i32 i = 0; i < nombre; ++i) if (r[i].vid == vid && r[i].pid == pid) return r[i];
        if (nombre == MAX) { for (i32 i = 1; i < MAX; ++i) r[i - 1] = r[i]; --nombre; }     // le plus ancien s'en va
        r[nombre] = Reglage{};
        r[nombre].vid = vid; r[nombre].pid = pid;
        return r[nombre++];
    }
};

inline bool EcrireReglages(const Reglages &g, char *t, i32 cap) {
    texte::Sortie o(t, cap);
    o.T("# CALCIO : reglages des manettes\nversion=1\n");
    for (i32 k = 0; k < g.nombre; ++k) {
        const Reglage &r = g.r[k];
        o.T("manette="); o.H(r.vid); o.C(':'); o.H(r.pid);
        o.T("\nactions=");
        for (i32 i = 0; i < NB_ACTIONS; ++i) { if (i) o.C(','); o.N((i32)r.de[i]); }
        o.T("\nvibration="); o.N(r.vibration ? 1 : 0);
        o.T("\nsymboles="); o.N((i32)r.symboles);
        if (r.apprise) { char f[640]; if (EcrireFiche(r.fiche, f, 640)) { o.T("\nfiche="); o.T(f); } }
        o.C('\n');
    }
    return !o.plein;
}

// Un fichier abîmé ne casse rien : une ligne incomprise est ignorée.
inline void LireReglages(const char *s, Reglages &g) {
    g = Reglages{};
    Reglage *r = nullptr;
    while (s && *s) {
        if (texte::Commence(s, "manette=")) {
            const char *p = s + 8;
            i32 v[2] = {0, 0};
            bool bon = true;
            for (i32 k = 0; k < 2 && bon; ++k) {
                for (i32 d = 0; d < 4 && bon; ++d) { const i32 h = texte::DeHexa(*p); if (h < 0) bon = false; else { v[k] = v[k] * 16 + h; ++p; } }
                if (k == 0 && bon) { if (*p == ':') ++p; else bon = false; }
            }
            r = bon ? &g.De((u16)v[0], (u16)v[1]) : nullptr;
        } else if (r && texte::Commence(s, "actions=")) {
            const char *p = s + 8;
            Reglage lu;
            bool vu[NB_BOUTONS] = {}, bon = true;
            for (i32 i = 0; i < NB_ACTIONS && bon; ++i) {
                if (*p < '0' || *p > '9') { bon = false; break; }
                const i32 b = texte::Nombre(p);
                if (b >= NB_BOUTONS || vu[b]) { bon = false; break; }
                vu[b] = true; lu.de[i] = (Bouton)b;
                if (*p == ',') ++p;
            }
            if (bon) for (i32 i = 0; i < NB_ACTIONS; ++i) r->de[i] = lu.de[i];
        } else if (r && texte::Commence(s, "vibration=")) r->vibration = s[10] != '0';
        else if (r && texte::Commence(s, "symboles=")) { const i32 v = s[9] - '0'; if (v >= 0 && v < (i32)Famille::Nombre) r->symboles = (Famille)v; }
        else if (r && texte::Commence(s, "fiche=")) {
            Fiche f;
            if (LireFiche(s + 6, f) >= 4) { f.connue = true; r->fiche = f; r->apprise = true; }
        }
        while (*s && *s != '\n') ++s;
        if (*s == '\n') ++s;
    }
}

// ---------------------------------------------------------------------------------------------
// Apprendre une manette inconnue : le jeu demande un bouton après l'autre
// ---------------------------------------------------------------------------------------------
// La première chose qui a bougé depuis le repos. Les boutons d'abord : L2 d'une PS4 est aussi un axe.
inline Source Detecter(const Brut &repos, const Brut &e) {
    for (i32 i = 0; i < Brut::BOUTONS; ++i) if (e.b[i] && !repos.b[i]) return {Source::UnBouton, (u8)i};
    for (u8 d = 1; d <= 8; d = (u8)(d * 2)) if ((e.chapeau & d) && !(repos.chapeau & d)) return {Source::Chapeau, d};
    for (i32 i = 0; i < Brut::AXES; ++i) {
        const float ecart = e.a[i] - repos.a[i];
        if (ecart > .6f) return {repos.a[i] < -.6f ? Source::Axe : Source::AxePlus, (u8)i};
        if (ecart < -.6f) return {repos.a[i] > .6f ? Source::AxeInverse : Source::AxeMoins, (u8)i};
    }
    return {};
}

struct Apprentissage {
    static constexpr i32 ETAPES = NB_BOUTONS + 6;      // les boutons, la croix (4), le stick (droite, bas)
    i32 etape = 0;
    Brut repos;
    Fiche fiche;
    bool relache = false;          // il faut lâcher un bouton avant le suivant

    void Commencer(const Brut &maintenant) { *this = Apprentissage{}; repos = maintenant; relache = true; }
    bool Fini() const { return etape >= ETAPES; }
    void Passer() { if (!Fini()) { ++etape; relache = false; } }

    // À appeler à chaque image. Vrai quand un bouton vient d'être appris.
    bool Observer(const Brut &e) {
        const Source s = Detecter(repos, e);
        if (s.genre == Source::Rien) { relache = true; return false; }
        if (!relache || Fini()) return false;
        if (etape < NB_BOUTONS) fiche.bouton[etape] = s;
        else if (etape < NB_BOUTONS + 4) fiche.croix[etape - NB_BOUTONS] = s;
        else {
            const bool x = etape == NB_BOUTONS + 4;
            fiche.stick[x ? DROITE : BAS] = s;
            if (s.genre == Source::AxePlus || s.genre == Source::AxeMoins)
                fiche.stick[x ? GAUCHE : HAUT] = {s.genre == Source::AxePlus ? Source::AxeMoins : Source::AxePlus, s.numero};
        }
        Passer();
        return true;
    }
    // Assez pour jouer : au moins quatre boutons et une façon de courir.
    bool Utilisable() const {
        i32 n = 0;
        for (i32 i = 0; i < 4; ++i) if (fiche.bouton[i].genre != Source::Rien) ++n;
        return n == 4 && (fiche.croix[DROITE].genre != Source::Rien || fiche.stick[DROITE].genre != Source::Rien);
    }
    const char *Demande() const {
        static const char *const textes[ETAPES] = {
            "le bouton du BAS  (Croix, A)", "le bouton de DROITE  (Rond, B)", "le bouton de GAUCHE  (Carré, X)", "le bouton du HAUT  (Triangle, Y)",
            "L1  (gâchette gauche du haut)", "R1  (gâchette droite du haut)", "L2  (gâchette gauche du bas)", "R2  (gâchette droite du bas)",
            "le stick gauche, en appuyant dessus  (L3)", "le stick droit, en appuyant dessus  (R3)", "SELECT  (Share, Back)", "START  (Options, Menu)",
            "la croix vers le HAUT", "la croix vers le BAS", "la croix vers la GAUCHE", "la croix vers la DROITE",
            "le stick gauche, poussé à DROITE", "le stick gauche, tiré vers le BAS"};
        return Fini() ? "" : textes[etape];
    }
};

} // namespace manettes
