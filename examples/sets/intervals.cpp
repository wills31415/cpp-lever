// Intervals of the line (docs/sets/README.md): bounds included, excluded or infinite; points that
// are integers or real numbers according to the type of the bounds.
// Built and run as the test example.sets.intervals; it returns nonzero if a result differs.

#include <lever/sets.hpp>

#include <cstdio>

int main() {
    namespace sets = lever::sets;
    int failures = 0;

    sets::interval<double> const unit(0, 1);                       // [0, 1]
    sets::interval<double> const half_open(sets::open(0.5), 2.0);  // ]0.5, 2]
    sets::interval<double> const right(0, sets::infinity);         // [0, +∞[

    failures += !unit.contains(0.5) || unit.contains(1.5);
    failures += !unit.subset_of(right);

    auto const both = intersection(unit, half_open);   // ]0.5, 1]
    failures += !(both == sets::interval<double>(sets::open(0.5), 1.0));
    failures += !both.lower_is_open() || both.upper_is_open();

    auto const hull = convex_hull(unit, half_open);    // [0, 2]
    failures += !(hull == sets::interval<double>(0, 2));
    std::printf("hull: [%g, %g]\n", hull.lower(), hull.upper());

    // Integer bounds denote sets of integers: ]0, 3] = [1, 3] = {1, 2, 3}.
    failures += !(sets::interval<int>(sets::open(0), 3) == sets::interval<int>(1, 3));

    // a > b is the empty set.
    failures += !sets::interval<int>(3, 1).is_empty();
    return failures;
}
