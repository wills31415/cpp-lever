# `rational` — ℚ, clos et exact

> Traduction française de [`docs/rational/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/rational/README.md sha256:35e88eef99eb -->

Niveau N3, strate M2. En-tête `<lever/rational.hpp>`, cible CMake `lever::rational` (elle utilise
`integer`). Exemple : [`examples/rational/exact_fractions.cpp`](../../examples/rational/exact_fractions.cpp).

## `lever::rational` — `<lever/rational/rational.hpp>`

Les rationnels sans borne : chaque opération rend la vraie valeur. Un numérateur et un dénominateur
(`lever::integer`), toujours normalisés (pgcd 1, dénominateur > 0), si bien que des valeurs égales ont
des membres égaux. Régulier, `constexpr`, un corps par adhésion explicite (`lever::field<lever::rational>`).

```cpp
lever::rational const x(1, 3);
x + lever::rational(1, 6) == lever::rational(1, 2);
lever::integer(1) / 3 == x;            // ℤ n'est pas clos pour la division : un rationnel
lever::rational(0.1);                  // la valeur exacte du double 0.1, pas 1/10
static_cast<double>(x);                // correctement arrondi
```

| Opération | Coût (m, n mots) |
|---|---|
| `+ − × ÷` (pgcd compris) | O((m + n)²) |
| comparaison | O(m · n) |
| `pow(x, k)` pour tout entier k ; `inverse(x)` ; `floor`, `ceil`, `trunc` | O((k · m)²) pour `pow` |
| `static_cast<float>(x)`, `static_cast<double>(x)` | correctement arrondi |

- **Erreurs** (charte §4.4, cas 3) : un dénominateur nul, une division par zéro, l'inverse de zéro,
  une puissance négative de zéro, un infini ou un NaN lèvent `lever::outside_domain`. Tous les
  contrats sont larges.
- **Mélanges** : les entiers machine, `lever::integer` et `lever::ratio` se convertissent
  implicitement et exactement ; les valeurs flottantes ne se mélangent jamais (refusé à la
  compilation) ; `rational(x)` prend la valeur exacte d'un flottant x fini.

## `lever::ratio` — `<lever/rational/ratio.hpp>`

Le rationnel de compilation : une fraction exacte de deux `std::int64_t`, utilisable comme argument de
modèle (`pow<1/3_q>(x)`). Chaque opération est `consteval` : un dépassement ou un dénominateur nul est
une erreur de compilation, jamais une valeur fausse.

```cpp
using namespace lever::literals;
static_assert(1/3_q + 1/6_q == 1/2_q);
```

## Texte — `<lever/rational/text.hpp>`

`lever::to_decimal(x)` (`"-3/2"`, `"2"`) et `lever::from_decimal<lever::rational>(text)` (un
`std::optional`).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S7 (`rational`), S7a (`ratio`), S32
(`lever::outside_domain`, le coût de l'en-tête).
