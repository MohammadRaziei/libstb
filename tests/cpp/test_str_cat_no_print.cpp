// STB_NO_PRINT leaves `print` out (ADR-0006). The proof is that this file compiles: it has `using namespace stb;` and a `print` of its own, and
// a call to print() would be ambiguous if stb::print were declared.
#define STB_NO_PRINT
#include "conftest.hpp"  // the umbrella header brings str_cat.hpp, and the macro set above still works through it

#include <string>

namespace {

std::string last_printed;

template <class... Ts>
void print(const Ts&... parts) {
    last_printed = stb::str_cat(parts...);
}

}  // namespace

using namespace stb;

UTEST(str_cat_no_print, the_name_print_stays_free_for_the_program) {
    print("a", 1, std::string("b"));
    ASSERT_STREQ("a1b", last_printed.c_str());
    ASSERT_STREQ("x2", str_cat("x", 2).c_str());  // the rest of the header is still there
}
