// lever::crt against SymPy's solve_congruence (tools/references/modular.py): coprime and non-coprime
// moduli, systems without a solution, negative residues, moduli of several words, the empty system.
#include <lever/notions/big_integers/text.hpp>
#include <lever/notions/modular/crt.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <cstdio>
#include <string_view>
#include <vector>

namespace {

using lever::congruence;
using lever::integer;
namespace vectors = lever::test::modular_vectors;

integer parse(std::string_view text) {
    bool const negative = !text.empty() && text.front() == '-';
    if (negative) {
        text.remove_prefix(1);
    }
    auto const magnitude = lever::big_integers::from_hex(text);
    if (!magnitude) {
        ++lever::test::failures;
        return integer();
    }
    integer const m(*magnitude);
    return negative ? -m : m;
}

constexpr bool compile_time() {
    auto const x = lever::crt({{2, 3}, {3, 5}, {2, 7}});
    auto const y = lever::crt({{3, 4}, {5, 6}});
    return x && x->residue == 23 && x->modulus == 105 && !lever::crt({{1, 4}, {2, 6}}) && y &&
           *y == congruence{11, 12};
}
static_assert(compile_time());

} // namespace

int main() {
    int cases = 0;
    for (auto const& c : vectors::crt_cases) {
        ++cases;
        std::vector<congruence> system;
        for (int i = 0; i < c.count; ++i) {
            system.push_back({parse(c.system[i].residue), parse(c.system[i].modulus)});
        }
        auto const solution = lever::crt(system);
        LEVER_TEST_CHECK(solution.has_value() == c.solvable);
        if (solution && c.solvable) {
            LEVER_TEST_CHECK(solution->residue == parse(c.residue) && solution->modulus == parse(c.modulus));
        }
    }
    std::printf("%d systems\n", cases);
    return LEVER_TEST_RESULT();
}
