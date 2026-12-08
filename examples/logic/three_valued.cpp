// Three-valued truth (docs/logic/README.md): a question that may not be decided says so.
// Built and run as the test example.logic.three_valued; it returns nonzero if a result differs.

#include <lever/logic.hpp>

#include <cstdio>

int main() {
    int failures = 0;

    lever::tribool const yes = true;
    lever::tribool const no = false;
    lever::tribool const maybe = lever::undecided;

    // Kleene's strong logic: false ∧ undecided is false, true ∨ undecided is true.
    failures += !(no && maybe).is_false();
    failures += !(yes || maybe).is_true();
    failures += !(!maybe).is_undecided();
    failures += !(yes && maybe).is_undecided();

    // A decided value converts to bool in a condition; an undecided one throws instead of choosing
    // a branch.
    if (yes) {
        std::printf("true is decided\n");
    }
    try {
        if (maybe) {
            failures += 1;
        }
        failures += 1; // not reached
    } catch (lever::undecidable const& e) {
        std::printf("undecided: %s\n", e.what());
    }

    // == compares the values themselves: tribool is a regular type.
    failures += !(maybe == lever::undecided);
    return failures;
}
