# `core` — what every library relies on

Level L0 (outside the strata). Header `<lever/core.hpp>`, CMake target `lever::core`.
Example: [`examples/core/contracts.cpp`](../../examples/core/contracts.cpp).

## Narrow contracts — `<lever/core/contract.hpp>`

`LEVER_PRE(condition)` states the precondition of a function with a narrow contract (charter §4.4,
level 4). It is checked according to `LEVER_CONTRACT_SEMANTIC`, one of the four semantics of C++26
contracts:

| Semantic | A violation |
|---|---|
| `LEVER_CONTRACT_IGNORE` | is not checked (the condition is not evaluated) |
| `LEVER_CONTRACT_OBSERVE` | is reported on `stderr`, and execution goes on |
| `LEVER_CONTRACT_ENFORCE` | is reported on `stderr`, then the program terminates |
| `LEVER_CONTRACT_QUICK_ENFORCE` | terminates at once |

The default is enforce, and ignore under `NDEBUG`. The semantic must be the same in every translation
unit of a program. A function with a narrow contract is never `noexcept` (Lakos rule). `LEVER_PRE`
will be replaced by `pre` and `contract_assert` once every compiler of the CI offers them.

```cpp
double mean(double const* values, int n) {
    LEVER_PRE(n > 0);
    …
}
```

## Compiler options — `<lever/core/floating.hpp>`, `<lever/core/subnormals.hpp>`

Options that break exact or certified results (charter §4.1) never do so silently:

- options the compiler announces (`-ffast-math` and its parts under GCC, `/fp:fast` under MSVC)
  are refused at compile time;
- options it does not announce (Clang's `-fassociative-math`, `-ffp-contract=fast`…) are covered by
  local protection in the floating-point headers, and tested by the CI;
- subnormal numbers flushed to zero at run time (FTZ/DAZ, set by `crtfastmath.o` or by hand) cannot
  be seen at compile time: `lever::subnormals_preserved()` checks them, once, before any exact or
  certified function, which then refuses to run.

| Function | Result | Cost |
|---|---|---|
| `bool lever::subnormals_preserved() noexcept` | true when results are not flushed to zero and subnormal operands are not read as zero | a few floating-point operations |

## Counter-based mixing — `<lever/core/mix.hpp>`

| Function | Result | Cost |
|---|---|---|
| `constexpr std::uint64_t lever::mix(std::uint64_t seed, std::uint64_t index) noexcept` | a 64-bit value determined by (seed, index), well spread over its 2⁶⁴ values | a few integer operations |

The finalizer of SplitMix64 (Steele, Lea and Flood, 2014) applied to a Weyl sequence. The i-th value
of a stream depends on (seed, i) only, never on the order of the draws or on how the work is split
(charter R1, R2). Not a cryptographic hash.

## Guarantees asked for — `<lever/core/approximate.hpp>`

`lever::approximate`, the tag that asks for a guarantee weaker than the reference (charter §2.1,
design/decisions.md S27). Without it, an operation gives its reference — exact over exact types,
correctly rounded over floating-point types — and is refused at compile time while none exists;
with it, the bound its header publishes. `lever::erf(x, lever::approximate)`,
`N.cdf(x, lever::approximate)`, `X(g, lever::approximate)`. Every function accepts the tag: one that
has its reference answers with it, so generic code asks once.

## Errors — `<lever/core/outside_domain.hpp>`

`lever::outside_domain`, the exception thrown when the result of an operation is absent from its type
(charter §4.4, case 3): ±∞ or NaN converted to an integer, the inverse of zero, the square root of a
number certainly negative. It derives from `std::exception`, as `lever::undecidable` (a result not
decided) and `lever::shape_mismatch` (operands whose shapes do not fit); `what()` is its message.

## Pointwise — `<lever/core/pointwise.hpp>`

The protocol of families on which a function applies pointwise (S53): a family — an array of
`mdarray`, a random variable of `probability`, a type of the user — defines `lever_map(f, x…)`, the
image of the family by the pure functor f, found by argument-dependent lookup at instantiation (the
order of the includes does not matter). The functions of `elementary` and `special` apply to every
argument for which it exists; `lever::pointwise<F, X…>` tells whether it does.

## Complex numbers — `<lever/core/complex_number.hpp>`

The protocol of complex numbers (S53): a type that declares `using lever_complex_parts = K;`, offers
`real()` and `imag()` and is built from two parts is a complex number over K for the functions of
`elementary` (`lever::complex_number`, `lever::complex_number_over<Z, K>`). `lever::complex<K>`
declares it.

## Exact numbers — `<lever/core/exact_number.hpp>`

The protocols of exact numbers (S60), for the draws of `random`: an unbounded integer declares the
type of its magnitude, `using lever_unbounded_integer = M;`, and offers `magnitude()`, `bit_length()`,
a construction from an M and +, − and < (`lever::unbounded_integer`); an exact fraction declares the
type of its numerator and denominator, `using lever_exact_fraction = N;`, and offers `numerator()` and
`denominator()` in lowest terms (`lever::exact_fraction`). `lever::integer` and `lever::rational`
declare them.

## Enclosures — `<lever/core/enclosure.hpp>`

The protocol of enclosures (S53): a type that declares `lever_enclosure_bounds` (F) and
`lever_enclosure_access` (its own access, in a detail namespace, with `from_bounds(low, high)`), and
offers `lower()` and `upper()`, is an enclosure over F for the functions of `elementary`
(`lever::enclosure`). `lever::certified<F>` declares it; the access stays the library's (S14).

## Shapes — `<lever/core/shape.hpp>`

`lever::dynamic_extent`, an extent known only at run time (arrays, matrices), and
`lever::shape_mismatch`, thrown by an operation between operands whose run-time extents do not fit:
`a + b` of arrays, the product of matrices (charter §4.4, case 3).

`lever::contiguous_row_major<T>`, the protocol of families stored row by row (S51): a type that
declares `static constexpr bool lever_row_major = true;` and offers `rank()`, `static_extent(r)`,
`extent(r)` and `data()` is seen as an array without copy by `lever::as_mdarray` — `lever::matrix`
declares it. The protocol lives here, below both libraries, so that neither includes the other and no
bridge header is needed.

## Reducers — `<lever/core/reducers.hpp>`

The objects `lever::sum`, `prod`, `min`, `max`, `all`, `any`, `count`, `argmin` and `argmax`, one per
name for the whole library: their parentheses take values (`lever::sum(x)`, `lever::max(a, b)`), their
brackets take axes (`lever::sum[j](a[i, j])`). The meanings come from the libraries, each through a hook
found by argument-dependent lookup: arrays and axes from `mdarray`, the least and greatest of two
certified numbers from `certified`. A refusal is a deleted overload whose template argument names the
rule, so the message says why and `requires { lever::sum(…); }` is false.

They are objects, not functions (a name of `lever` cannot be both): write them qualified,
`lever::max(x, 0)`, or with a using-declaration, as for `std::ranges::max`. A local variable named
`sum` or `count` inside namespace `lever` would hide them (GCC's `-Wshadow`, MSVC's C4459).

## Version — `<lever/core/version.hpp>`

`lever::version` (`major`, `minor`, `patch`), readable at compile time and at run time, and the
macros `LEVER_VERSION_MAJOR`, `LEVER_VERSION_MINOR`, `LEVER_VERSION_PATCH`, `LEVER_VERSION_STRING`.
Generated from the file `VERSION` by CMake.

## Conformance suites — `<lever/core/conformance.hpp>`

The frame of the conformance suites (a report, the options of a run, the loop over cases that stops
at the first counterexample). The suites themselves belong to the libraries of their notions
(`algebra`, `sets`, `measure_theory`). Not included by `<lever/core.hpp>`: it costs `<string>`, which
the tests pay, not the users.

## Design

[`design/decisions.md`](../../design/decisions.md): S1 (the map of the libraries), S3 (conformance
suites), S4 (what a library's header includes), S26 and S28 (the reducers).
