// ecran/Camera.h : la caméra, toujours vue de dessus, qui suit l'action (membre B, S5).
// Fichier PUR : tests/test_mise_en_scene.cpp. Positions en millimètres, comme la logique.
#pragma once

namespace ecran {

struct Camera {
    float x = 0.f, y = 0.f, zoom = 1.f;

    // `demiL`, `demiH` : ce que l'écran montre de chaque côté du centre, à zoom 1.
    // `bordX`, `bordY` : jusqu'où le décor existe. La caméra ne montre jamais plus loin.
    void Suivre(float cibleX, float cibleY, float cibleZoom, float dt, float demiL, float demiH, float bordX, float bordY) {
        // La même douceur à 30 et à 144 images par seconde (approche exponentielle).
        const float k = 1.f - 1.f / (1.f + 4.5f * dt + 10.f * dt * dt);
        zoom += (cibleZoom - zoom) * k * .6f;
        x += (cibleX - x) * k;
        y += (cibleY - y) * k;
        Borner(x, bordX - demiL / zoom);
        Borner(y, bordY - demiH / zoom);
    }

private:
    static void Borner(float &v, float max) {
        if (max <= 0.f) { v = 0.f; return; }   // tout le décor tient à l'écran : on centre
        if (v > max) v = max;
        if (v < -max) v = -max;
    }
};

} // namespace ecran
