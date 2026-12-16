#include "board/companion.hpp"
#include <cassert>

int main() {
    using namespace board::companion;
    Request packet{1, 0xd2, 4, 0, 0, 0, 0x6b, 60, 0, 0, 0, 1, 0x6b, 120, 0};
    assert(!decode(packet, 4321));
    const auto sync = decode(packet, 1234);
    assert(sync && sync->utc == 0x6b000000 && sync->zone.minutes == 60 &&
           sync->zone.transition == 0x6b010000 && sync->zone.next_minutes == 120);
    packet[11] = 0;
    assert(!decode(packet, 1234));
    packet[12] = 0;
    packet[8] = 4;
    assert(!decode(packet, 1234));
    packet[8] = 0;
    packet[0] = 2;
    assert(!decode(packet, 1234));
    const auto report = encode({47,11,90,16,2,false,false,false,true,false,false},
                               4010,false,0x6b000000,-300);
    assert((report == Report{1,1,2,16,47,0,11,0,90,0,16,0,170,15,0,0,0,107,212,254}));
}
