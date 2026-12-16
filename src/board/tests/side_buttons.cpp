#include <initializer_list>
#include "board/button.hpp"
#include <cassert>
int main() {
    board::SideButtons buttons;
    for (bool plus_first : {true,false}) {
        buttons.begin(false,false,0);
        unsigned sessions = 0;
        for (unsigned t=0;t<4000;t+=20) {
            const bool a = t < 3400, b = t >= 200 && t < 3700;
            auto e = buttons.poll(plus_first ? a : b, plus_first ? b : a,t);
            assert(!e.bag && !e.mute);
            if (e.connect) { assert(t >= 3200); ++sessions; }
        }
        assert(sessions == 1);
    }
    buttons.begin(false,false,0);
    buttons.poll(true,false,0);
    buttons.poll(true,false,40);
    buttons.poll(false,false,60);
    assert(buttons.poll(false,false,100).bag);
    buttons.poll(false,true,120);
    buttons.poll(false,true,160);
    assert(buttons.poll(false,true,2120).mute);
}
