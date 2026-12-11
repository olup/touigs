#include "board/touch.hpp"

#include <cassert>
#include <cstdio>

int main() {
    board::Touch touch;
    assert(!touch.finger(0));
    const uint8_t down[]{0, 1, 0x00, 236, 0x00, 179};
    touch.packet(down, 20);
    const auto finger = touch.finger(20);
    assert(finger && finger->x == 78 && finger->y == 59);
    assert(touch.finger(139));
    assert(!touch.finger(140));

    assert(!touch.finger(200));
    touch.packet(down, 220);
    const uint8_t up[]{0, 1, 0x40, 236, 0x00, 179};
    touch.packet(up, 240);
    assert(!touch.finger(240));

    touch.packet(down, UINT32_MAX - 100);
    assert(touch.finger(17));
    assert(!touch.finger(19));
    std::puts("Tactile: coordonnees, fin de contact et expiration sans paquet");
}
