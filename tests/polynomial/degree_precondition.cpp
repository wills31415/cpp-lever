// The zero polynomial has no degree (−∞ in mathematics): degree(0) is a precondition violation.
#include <lever/integer.hpp>
#include <lever/polynomial.hpp>

int main() {
    lever::polynomial<lever::integer> const zero;
    return static_cast<int>(degree(zero));
}
