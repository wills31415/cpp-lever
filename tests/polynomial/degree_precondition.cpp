// The degree of the zero polynomial is −∞, which is no natural number: degree(0).value() is a
// precondition violation (design/decisions.md S44).
#include <lever/integer.hpp>
#include <lever/polynomial.hpp>

int main() {
    lever::polynomial<lever::integer> const zero;
    return static_cast<int>(degree(zero).value());
}
