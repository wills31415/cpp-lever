# `integer` — ℤ, clos et exact

> Traduction française de [`docs/integer/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/integer/README.md sha256:4a7c07d87812 -->

Niveau N3, strate M2. En-tête `<lever/integer.hpp>`, cible CMake `lever::integer`.
Exemple : [`examples/integer/factorial.cpp`](../../examples/integer/factorial.cpp).

## `lever::integer` — `<lever/integer/integer.hpp>`

Les entiers sans borne : chaque opération rend la vraie valeur (charte §4.6). Signe et grandeur (un
`bigint::natural`) ; zéro n'est jamais négatif. Régulier, `constexpr` partout où le substrat l'est ; un
anneau commutatif par adhésion explicite (`lever::commutative_ring<lever::integer>`).

```cpp
lever::integer const n = pow(lever::integer(2), 200) - 1;   // 2^200 − 1, exactement
div_euclid(-7, 2) == -4 && rem_euclid(-7, 2) == 1;          // −7 = −4 · 2 + 1
static_cast<double>(n);                                      // correctement arrondi
```

| Opération | Contrat | Coût (m, n mots) |
|---|---|---|
| `+`, `−`, `−` unaire, `<=>`, `==` | large | O(m + n) |
| `·` | large | O(m · n) |
| `div_euclid(a, b)`, `rem_euclid(a, b)` | b ≠ 0 (`LEVER_PRE`) ; 0 ≤ r < \|b\| | O(m · n) |
| `gcd(a, b)` | large, ≥ 0 | O((m + n)²) |
| `pow(n, k)` | k ≥ 0 (`LEVER_PRE`) ; 0⁰ = 1 | O((k · m)²) |
| `static_cast<float>(n)`, `static_cast<double>(n)` | large | correctement arrondi |

- ℤ n'est pas clos pour la division : il n'y a ni `/` ni `%` ; `a / b` est un `lever::rational`
  ([`rational`](../rational/README.fr.md)).
- Les entiers machine se mélangent partout (implicitement, exactement) ; les valeurs flottantes jamais
  (refusé à la compilation) ; `integer(x)` convertit un flottant x qui est un entier, exactement, et
  lève `lever::outside_domain` sinon (±∞, NaN, une partie fractionnaire).
- Les valeurs sont des entiers : `lever::sets::interval<lever::integer>` est un ensemble d'entiers.

## Texte — `<lever/integer/text.hpp>`

`lever::to_decimal(n)` et `lever::from_decimal(text)` (un `std::optional` : un signe facultatif, puis
des chiffres décimaux, rien d'autre). O(n²).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S6 (`integer`), S32 (`lever::outside_domain`).
