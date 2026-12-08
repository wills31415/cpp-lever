// Must NOT compile: the distribution function of a law over double is approximate, so the call
// without lever::approximate (which asks for the reference) is refused, and the message names the rule
// (design/decisions.md S27).
#include <lever/probability.hpp>

int main() {
    lever::probability::laws::normal const n({.mean = 0, .stddev = 1});
    return n.cdf(0.5) > 0 ? 0 : 1;
}
