#include "board/save_retry.hpp"

#include <cassert>
#include <cstdio>

int main() {
    board::SaveRetry blocked(false);
    blocked.request(100);
    assert(!blocked.pending() && !blocked.due(100));

    board::SaveRetry retry;
    uint32_t now = UINT32_MAX - 100;
    assert(!retry.due(now));
    retry.request(now);
    unsigned delay = 250;
    for (unsigned failures = 1; failures <= board::SaveRetry::max_failures; ++failures) {
        assert(retry.due(now));
        retry.complete(now, false);
        assert(retry.failures() == failures);
        if (failures < board::SaveRetry::max_failures) {
            retry.request(now + 1); // Coalesce updates while backoff is active.
            assert(!retry.due(now + delay - 1));
            now += delay;
            delay *= 2;
        }
    }
    assert(!retry.pending() && !retry.due(now + 20'000));
    retry.request(now + 1);
    assert(retry.failures() == 0 && retry.due(now + 1));
    retry.complete(now + 2, true);
    assert(!retry.pending() && retry.failures() == 0);
    retry.request(now + 3);
    assert(retry.due(now + 3));
    std::puts("Sauvegarde: blocage, delais croissants, cinq echecs et nouvelle demande");
}
