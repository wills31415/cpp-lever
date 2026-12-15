// Product measures (docs/measure_theory/README.md): the area and the volume as products of the
// length; the points of a grid as a product of counting measures; a set that one factor does not see;
// and the joint law of two independent variables. Built and run as the test
// example.measure_theory.products; it returns nonzero if a result differs.

#include <lever/measure_theory>
#include <lever/probability>
#include <lever/rational>

#include <cstdint>
#include <cstdio>

int main() {
    namespace sets = lever::sets;
    namespace meas = lever::measure_theory;
    using lever::rational;
    using line = sets::interval<rational>;
    using mass = meas::extended_nonnegative<rational>;
    int failures = 0;

    // The area: λ ⊗ λ, the measure whose value on a rectangle is the product of the lengths.
    auto const lambda = meas::lebesgue<rational>;
    auto const area = meas::product(lambda, lambda);
    auto const rectangle = sets::product(line(0, 2), line(0, rational(3, 2)));
    failures += !(area(rectangle) == mass(3));

    // The volume: λ³. The power is a product: the same measure, on a product of sets however written.
    auto const volume = meas::power<3>(lambda);
    failures += !(volume(sets::power<3>(line(0, 2))) == mass(8));
    failures += !(volume(sets::product(line(0, 2), line(0, 3), line(0, 5))) == meas::product(lambda, lambda, lambda)(sets::product(line(0, 2), line(0, 3), line(0, 5))));

    // The area of a rectangle less a smaller one inside it: by additivity, over the pieces of the
    // difference — four rectangles, disjoint.
    auto const hole = sets::product(line(rational(1, 2), 1), line(rational(1, 2), 1));
    mass rest;
    for (auto const& piece : difference(rectangle, hole)) rest = rest + area(piece);
    failures += !(rest + area(hole) == area(rectangle) && rest == mass(rational(11, 4)));

    // A measure measures the finite unions of its sets: an L made of two rectangles that overlap.
    auto const l_shape = sets::product(line(0, 2), line(0, 1)) | sets::product(line(0, 1), line(0, 2));
    failures += !(area(l_shape) == mass(3));                  // 2 + 2 − 1, the overlap counted once
    failures += !(lambda(line(0, 1) | line(2, 3)) == mass(2));

    // The points of a grid: the product of two counting measures of ℤ.
    meas::counting_measure<int, rational> const points{};
    auto const lattice = meas::product(points, points);
    failures += !(lattice(sets::product(sets::interval<int>(0, 7), sets::interval<int>(0, 5))) == mass(48));

    // A set that one factor does not see has no mass, whatever the others: 0 · ∞ = 0.
    auto const on_axis = meas::product(lambda, meas::dirac(rational(0)));      // the length carried by the axis y = 0
    failures += !(on_axis(sets::product(line::entire(), line(1, 2))) == mass());   // a strip away from the axis
    failures += !(on_axis(sets::product(line(0, 5), line(-1, 1))) == mass(5));

    // The joint law of two independent variables: a coin that falls on heads once in three, and a
    // point uniform in [0, 1].
    namespace laws = lever::probability::laws;
    laws::bernoulli<rational> const coin({.p = rational(1, 3)});
    laws::uniform<rational> const point({.lower = rational(0), .upper = rational(1)});
    auto const joint = meas::product(coin, point);
    auto const heads_and_low = sets::product(sets::interval<std::int64_t>(1, 1), line(0, rational(1, 4)));
    failures += !(joint(heads_and_low) == mass(rational(1, 12)) && meas::total_mass(joint) == mass(1));

    std::printf("%s\n", failures == 0 ? "products: every result as expected" : "products: a result differs");
    return failures;
}
