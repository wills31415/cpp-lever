// Must NOT compile: the gamma law has no exact draw yet, so X(g) (which asks for one) is refused, and
// the message names the rule; X(g, lever::approximate) draws by Marsaglia and Tsang's method
// (design/decisions.md S27).
#include <lever/probability>

int main() {
    namespace proba = lever::probability;
    proba::space omega;
    proba::variable const X(omega, proba::laws::gamma({.shape = 2.5, .rate = 2}));
    lever::generators::philox4x64 g(1);
    return X(g) > 0 ? 0 : 1;
}
