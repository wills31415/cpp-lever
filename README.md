# C++ LEVER

**Library for Exact, Verified and Elegant Reasoning** — a C++23 library for mathematics and
physics, built on mathematics first and physics last.

> In *The Method*, Archimedes discovered theorems of geometry by weighing figures on a lever:
> physics to find, mathematics to prove.

## What it is

C++ LEVER aims at all of mathematics and then all of physics, one domain at a time: logic and sets,
the number types, linear algebra and polynomials, analysis, measure and probability, physical
quantities. Its rule is that **a result never claims more than it guarantees, and the guarantee is
carried by the type**: an exact type computes exactly, a floating-point result is correctly rounded,
an enclosure contains the true value, and an approximation must be asked for by name and comes with
a published bound. What cannot be decided is said so (`lever::tribool`, `lever::undecidable`).

## A tour

<!-- examples/tour.cpp -->
```cpp
lever::rational const third = 1/3_q;                       // ℚ, exact
bool const whole = third + third + third == 1;              // true, not 0.999…

double const e = lever::exp(1.0);                           // correctly rounded: the same bits
static_assert(lever::exp(1.0) == 0x1.5bf0a8b145769p+1);     // everywhere, at compile time too

lever::real const root = lever::sqrt(lever::real(2));       // √2 itself, a computable real
double const read = static_cast<double>(root * root);       // read: exactly 2.0

auto const sine = lever::sin(lever::certified<double>(1));  // an enclosure of sin 1

lever::complex<double> const i{0.0, 1.0};
auto const square = lever::pow(i, 2);                       // −1 + 0i, exactly

auto const speed = lever::rational(90) * kilometre / hour;  // the unit in the type
lever::rational const v = speed.in(metre / second);         // 25, an exact conversion
```

This block is [`examples/tour.cpp`](examples/tour.cpp), built and run by the CI as a test: the README
cannot show code that fails.

## Guarantees

| Guarantee | Where | Example |
|---|---|---|
| exact | `integer`, `rational`, `modular`, `complex` over them, `polynomial`, matrices over a field | `1/3_q + 1/3_q + 1/3_q == 1` |
| exact (computable) | `real`: every read is correctly rounded, or `lever::undecidable` | `static_cast<double>(sqrt(real(2)))` |
| correctly rounded | `elementary_functions` on `float` and `double`; complex `abs`, `arg`, `pow(z, n)` | `lever::exp(1.0)`, the same bits everywhere |
| certified | `certified<F>`: an enclosure of the exact value | `lever::sin(certified<double>(1))` |
| approximate, on request | `lever::approximate`: within a published bound | `lever::erf(x, lever::approximate)` |

Without the tag `lever::approximate`, a call asks for the reference: where none exists yet, it does
not compile. The same results come out on every compiler, platform and option set the CI covers, in
constant evaluation too.

## Organisation

LEVER is a set of **libraries**, each a folder of `include/lever/` with its CMake target
`lever::<library>`, classified by **domain** (a field of mathematics or of physics: numbers, linear
algebra, probability…). Each library has a **content stratum** (M0 logic and sets to M5, then P0 to P3
for physics: where its notions stand in the order of mathematics), and is **generic** when it names
no concrete type of numbers. A library includes only lower strata and declares everything it
includes, checked on every pull request; two libraries that work together share a protocol defined
below both, never a header to include by hand. The details, and the libraries by domain, are in
[`docs/README.md`](docs/README.md#strata-and-the-generic-mark).

## Using it

C++23, headers only, CMake:

```cmake
find_package(lever REQUIRED)
target_link_libraries(app PRIVATE lever::lever)      # every library
target_link_libraries(app PRIVATE lever::rational)   # or one library and what it needs
```

Verified on Linux (x86-64 and arm64) with GCC 14 and 16 and Clang 18 and 23, on macOS with Apple
Clang and on Windows with MSVC (the versions are declared in [`project.yml`](project.yml)).

## How it is verified

The CI is deduced from a single file, [`project.yml`](project.yml): 26 jobs over the platforms and
compilers, each change tested in release, with sanitizers and contracts (verification), with and
without FMA, and under the floating-point options a compiler applies silently. The functions are
checked against reference vectors computed independently (mpmath, exact rational arithmetic), at run
time and in constant evaluation. The design is written down: the charter
[`design/charter.md`](design/charter.md) and every decision in
[`design/decisions.md`](design/decisions.md).

## Status

Version 0.4.0 ([`CHANGELOG.md`](CHANGELOG.md)). Before version 1, the interface may still change to
reach the best design.

## Documentation

[`docs/`](docs/README.md), one folder per library, each with its French translation; examples in
[`examples/`](examples). In French: [`README.fr.md`](README.fr.md).

## Licence

MIT.
