#include <cstring>
#include <iostream>
#include <string>

#include "stb.h"

static bool same(const stb::image& a, const stb::image& b) {
    return a.width() == b.width() && a.height() == b.height() &&
           std::memcmp(a.data(), b.data(), std::size_t(a.width()) * a.height() * a.channels()) == 0;
}

int main() {
    const stb::image big = stb::image::open("astronaut.png").resize(1200, 800);
    const stb::image overlay = big.resize(1000, 700);

    // One resize (it can use several threads) and one blend (it has SIMD kernels).
    const auto work = [&](stb::image& resized, stb::image& blended) {
        resized = big.resize(300, 200);
        blended = big.copy();
        blended.blend(overlay, 10, 10);
    };

    stb::image reference_resized, reference_blended;
    work(reference_resized, reference_blended);  // automatic: the best backend and as many threads as pay for themselves

    bool has_scalar = false;
    for (const std::string& name : stb::simd_backends()) has_scalar = has_scalar || name == "scalar";
    std::cout << "scalar is always available: " << (has_scalar ? "yes" : "no") << "\n";

    // A scope changes this thread only, and the old setting comes back when it ends. Scopes nest.
    bool identical = false;
    {
        stb::thread_scope one_thread(1);  // no worker threads
        stb::simd_scope scalar("scalar");  // the portable code
        std::cout << "inside the block: " << stb::simd_name() << " backend, " << stb::thread_count() << " thread\n";
        stb::image resized, blended;
        work(resized, blended);
        identical = same(resized, reference_resized) && same(blended, reference_blended);
    }

    std::cout << "same pixels with one thread and the scalar code: " << (identical ? "yes" : "no") << "\n";
    std::cout << "after the block the best backend is back: " << (stb::simd_name() == stb::simd_backends().front() ? "yes" : "no") << "\n";
}
