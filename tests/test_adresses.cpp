// tests/test_adresses.cpp : les adresses tapées par l'invité et affichées par l'hôte (membre B, S5).
// Le code de sortie donne le numéro du contrôle qui a échoué.
#include "../reseau/Adresses.h"

using namespace reseau;

static AdresseIPv4 A(int a, int b, int c, int d) {
    AdresseIPv4 x;
    x.o[0] = (unsigned char)a; x.o[1] = (unsigned char)b; x.o[2] = (unsigned char)c; x.o[3] = (unsigned char)d;
    return x;
}

static i32 ControlerLecture() {
    AdresseIPv4 a;
    if (!LireAdresse("192.168.1.12", a) || !(a == A(192, 168, 1, 12))) return 1;
    if (!LireAdresse("127.0.0.1", a) || !(a == A(127, 0, 0, 1))) return 2;
    if (!LireAdresse("255.255.255.255", a)) return 3;
    // Ce qu'une main pressée peut taper.
    static const char *const fausses[] = {"", "192.168.1", "192.168.1.", "192.168.1.256", "192.168..12", ".192.168.1",
                                          "192.168.1.12.4", "192.168.1.12 ", "192,168,1,12", "1920.168.1.1", "bonjour"};
    for (const char *f : fausses) if (LireAdresse(f, a)) return 4;
    if (LireAdresse(nullptr, a)) return 5;
    return 0;
}

static i32 ControlerNote() {
    if (NoteAdresse(A(127, 0, 0, 1)) != 0 || NoteAdresse(A(169, 254, 3, 4)) != 0) return 11;
    if (NoteAdresse(A(192, 168, 1, 12)) != 3 || NoteAdresse(A(10, 0, 4, 9)) != 3) return 12;
    if (NoteAdresse(A(172, 16, 0, 5)) != 3 || NoteAdresse(A(172, 32, 0, 5)) != 2) return 13;
    if (NoteAdresse(A(192, 168, 176, 1)) != 1) return 14;
    return 0;
}

// Le cas d'une machine de développement : deux cartes virtuelles avant la vraie carte.
static i32 ControlerRangement() {
    AdresseIPv4 a[6] = {A(172, 24, 224, 1), A(192, 168, 176, 1), A(127, 0, 0, 1),
                        A(192, 168, 43, 161), A(169, 254, 9, 9), A(192, 168, 43, 161)};
    if (RangerAdresses(a, 6) != 3) return 21;                    // inutiles et doublon retirés
    if (!(a[0] == A(192, 168, 43, 161))) return 22;              // la vraie carte en premier
    if (!(a[1] == A(172, 24, 224, 1)) || !(a[2] == A(192, 168, 176, 1))) return 23;   // ordre gardé
    if (RangerAdresses(a, 0) != 0) return 24;
    return 0;
}

int main() {
    if (i32 r = ControlerLecture()) return r;
    if (i32 r = ControlerNote()) return r;
    if (i32 r = ControlerRangement()) return r;
    return 0;
}
