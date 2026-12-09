// Compile-fail test: a floating-point value never mixes with a residue, and the message says why
// (the name of the deleted overload's parameter).
#include <lever/modular.hpp>

int main() {
    lever::modular<7> const a = 3;
    auto const b = a * 0.5;
    return static_cast<int>(b.value());
}
