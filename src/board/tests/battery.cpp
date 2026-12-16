#include "board/battery.hpp"

#include <cassert>
#include <cstdio>

int main() {
    board::Battery battery;
    battery.sample(1386);
    assert(battery.millivolts == 4158 && !battery.low);
    for (int i = 0; i < 5; ++i) battery.sample(0);
    assert(!battery.low);
    battery.sample(1150);
    battery.sample(1150);
    battery.sample(1200);
    battery.sample(1183);
    battery.sample(1183);
    assert(!battery.low);
    battery.sample(1183);
    assert(battery.low);
    for (int i = 0; i < 5; ++i) battery.sample(1210);
    battery.sample(1250);
    battery.sample(1250);
    assert(battery.low);
    battery.sample(1250);
    assert(!battery.low);
    std::puts("Batterie faible, mesures invalides, seuils et retour à la normale vérifiés");
}
