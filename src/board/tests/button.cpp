#include "board/button.hpp"

#include <cassert>
#include <cstdio>

int main() {
    using board::Press;
    board::Button button;
    button.begin(true, 0);
    assert(button.poll(true, 2200) == Press::none); // Held during power-up.
    assert(button.poll(false, 2210) == Press::none);
    assert(button.poll(false, 2240) == Press::none);

    assert(button.poll(true, 2300) == Press::none);
    assert(button.poll(false, 2310) == Press::none);
    assert(button.poll(true, 2320) == Press::none);
    assert(button.poll(true, 2350) == Press::down);
    assert(button.poll(false, 2400) == Press::none);
    assert(button.poll(true, 2410) == Press::none);
    assert(button.poll(false, 2420) == Press::none);
    assert(button.poll(false, 2449) == Press::none);
    assert(button.poll(false, 2450) == Press::short_press);
    assert(button.poll(false, 2500) == Press::none);

    assert(button.poll(true, 2600) == Press::none);
    assert(button.poll(true, 2630) == Press::down);
    assert(button.poll(true, 4599) == Press::none);
    assert(button.held_ms(4599) == 1999);
    assert(button.poll(true, 4600) == Press::long_press);
    assert(button.held_ms(4600) == 0);
    assert(button.poll(true, 4700) == Press::none);
    assert(button.poll(false, 4800) == Press::none);
    assert(button.poll(false, 4830) == Press::none);

    button.begin(false, UINT32_MAX - 100);
    assert(button.poll(true, UINT32_MAX - 50) == Press::none);
    assert(button.poll(true, 0) == Press::down);
    assert(button.poll(true, 1949) == Press::long_press);
    std::puts("Boutons: rebonds, appuis court/long, bouton tenu au reveil, compteur circulaire");
}
