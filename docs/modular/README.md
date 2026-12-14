# `modular` — ℤ/nℤ and the prime fields

Level L3, stratum M2. Header `<lever/modular.hpp>`, CMake target `lever::modular` (it uses
`integer`). Example: [`examples/modular/congruences.cpp`](../../examples/modular/congruences.cpp).

## `lever::modular<n>` — `<lever/modular/modular.hpp>`

The integers modulo n, for a modulus 1 ≤ n < 2⁶⁴ known at compile time. Exact, regular, `constexpr`,
one word. A **field** (`lever::field<lever::modular<7>>`) when n is prime, decided at compile time by
`lever::is_prime`; a **commutative ring** otherwise (`lever::modular<12>`); `lever::modular<1>` is the
zero ring, where 0 = 1.

```cpp
lever::modular<7> const a = 3, b = 5;
a * b == 1 && 1 / a == 5 && pow(a, 6) == 1;         // 𝔽₇, Fermat
lever::modular<12> const c = -1;                    // 11: the residue of −1
is_unit(c) && !is_unit(lever::modular<12>(4));      // 4 shares the factor 2 with 12
lever::modular<1'000'000'007> d = pow(lever::integer(10), 30);   // a big integer, reduced
```

| Operation | Cost |
|---|---|
| `+`, `−`, unary `−`, `==` | O(1) |
| `·` | O(1): one word when n ≤ 2³², a double word reduced by one division otherwise |
| `/` (fields only), `inverse(a)`, `is_unit(a)` | O(log n) products (extended Euclid) |
| `pow(a, k)`, any machine integer k | O(log \|k\|) products |
| `modular<n>(x)` for a `lever::integer` x of m words | O(m) |

- **The representative** is in [0, n) (`a.value()`): `==` is the equality of ℤ/nℤ. There is no order:
  ℤ/nℤ is not an ordered ring.
- **Conversions**: the canonical map ℤ → ℤ/nℤ. Machine integers and `lever::integer` convert
  implicitly and mix in every operation (`a + 1`, `a == 1`); a negative value has its residue (−1 is
  n − 1). Floating-point values never mix (refused at compile time).
- **Errors** (charter §4.4, case 3): `/` exists in a field only; dividing by zero, or the inverse of a
  residue that is not a unit, throws `lever::outside_domain`; a negative power needs a unit. Every
  contract is wide.
- **Compositions** (S36): `lever::vector<lever::modular<7>, 3>` is a vector space over 𝔽₇; the
  polynomials and the complex numbers over `modular` come with their libraries.

## `lever::is_prime` — `<lever/modular/prime.hpp>`

Whether a number below 2⁶⁴ is prime, decided exactly, `constexpr`: the Miller–Rabin test with the
twelve prime bases 2 to 37, which no composite number below 3.3 · 10²⁴ passes (Sorenson and Webster,
*Math. Comp.* 86, 2017). At most twelve modular exponentiations.

## `lever::crt` — `<lever/modular/crt.hpp>`

The Chinese remainder theorem over `lever::integer`: a system x ≡ rᵢ (mod nᵢ) has no solution, or one
class modulo lcm(nᵢ). The moduli need not be coprime nor fit in a word.

```cpp
auto const x = lever::crt({{2, 3}, {3, 5}, {2, 7}});   // x->residue == 23, x->modulus == 105
lever::crt({{3, 4}, {5, 6}});                           // 11 mod 12
lever::crt({{1, 4}, {2, 6}});                           // std::nullopt: x odd and x even
```

A `std::optional<lever::congruence>`; it takes a braced list or any range of `lever::congruence`.
Narrow contract: every modulus ≥ 1 (`LEVER_PRE`).

## Design

[`design/decisions.md`](../../design/decisions.md): S43 (`modular`), S36 (how constructions compose).
