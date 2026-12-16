#include "board/update.hpp"
#include <cassert>
#include <vector>

int main() {
    using namespace board::update;
    uint8_t bytes[8]{}, packet[4]{1,2,3,4};
    Buffer b{bytes,8,0};
    b.append(4,packet,4);
    assert(b.used == 0);
    b.append(0,packet,4);
    b.append(0,packet,4);
    b.append(UINT32_MAX,packet,4);
    b.append(4,packet,5);
    assert(b.used == 4);
    b.append(4,packet,4);
    assert(b.used == 8 && !memcmp(bytes,bytes+4,4));

    std::vector<uint8_t> file(129);
    std::copy_n(magic,sizeof(magic),file.data());
    file[12] = 1;
    file[48] = 70;
    file[128] = 0xe9;
    auto check = [&]{ return valid_header(file.data(),file.size()); };
    assert(!check());
    for (unsigned i=0;i<4;i++) file[8+i] = uint8_t(version>>(8*i));
    assert(!check());
    for (unsigned i=0;i<4;i++) file[8+i] = uint8_t((version+1)>>(8*i));
    assert(check());
    for (auto index : {0, 7, 11, 12, 48, 127, 128}) {
        file[index] ^= 0xff;
        assert(!check());
        file[index] ^= 0xff;
    }
    assert(!valid_header(file.data(),128));
}
