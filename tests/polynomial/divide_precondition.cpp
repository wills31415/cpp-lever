// Dividing by the zero polynomial is a precondition violation, as for lever::integer's div_euclid.
#include <lever/polynomial.hpp>
#include <lever/rational.hpp>

int main() {
    using P = lever::polynomial<lever::rational>;
    auto const [q, r] = divide(P{1, 2}, P());
    return q.is_zero() && r.is_zero() ? 0 : 1;
}
