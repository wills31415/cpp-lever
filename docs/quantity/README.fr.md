# `quantity` — les grandeurs physiques

> Traduction française de [`docs/quantity/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/quantity/README.md sha256:cc3f0a155cbd -->

Niveau N5, strate P0. En-tête `<lever/quantity.hpp>`, cible CMake `lever::quantity`.
Exemple : [`examples/quantity/kinetic_energy.cpp`](../../examples/quantity/kinetic_energy.cpp).

Des grandeurs paramétrées par leur type de nombre K (charte §5.2) : la dimension est vérifiée à la
compilation, la valeur est exacte dans K.

```cpp
using namespace lever::si;
auto v = K(3) * metre / second;          // quantity<dimensions::velocity, K>
auto e = K(1) / K(2) * m * pow<2>(v);    // énergie cinétique : quantity<dimensions::energy, K>
K n = (d / metre).value();               // une valeur seulement à travers une unité
```

## Dimensions — `<lever/quantity/dimension.hpp>`

Une dimension est une valeur : L^a M^b T^c I^d Θ^e N^f J^g, les exposants des sept grandeurs de base
des rationnels exacts (`lever::ratio`), calculés à la compilation. `lever::dimensions::force == mass *
length / pow<2>(time)` ; `pow<1/2_q>(area) == length`.

## `lever::quantity<D, K>` — `<lever/quantity/quantity.hpp>`

Une valeur de K dans l'unité SI cohérente de la dimension D. K est un corps (arithmétique exacte :
`lever::rational`, Z/pZ) ; un type flottant n'est pas un corps et attend les structures approchées.

| Opération | Règle |
|---|---|
| `+`, `−`, comparaisons | dans une seule dimension |
| `·`, `÷` | les dimensions se multiplient et se divisent |
| `k * q`, `q * k` | l'espace vectoriel sur K (les grandeurs d'une dimension, par adhésion explicite) |
| `k * unit`, `q / unit` | entrer dans une grandeur et en sortir : une valeur seulement à travers une unité |
| `pow<y>(q)` | y exact à la compilation ; un y entier seulement (√2 ∉ ℚ) : une racine attend un type de nombre qui en a |

Chaque opération est exacte relativement à K, `constexpr`, en O(1) opérations de K. `3 * si::metre`
est refusé (un `int` n'est pas un corps) : écrire `K(3) * si::metre`. En faire un
`quantity<…, rational>` attend une décision sur le budget de compilation de N5 (design/decisions.md
S27, S32).

## Le SI — `<lever/quantity/si.hpp>`

Les unités cohérentes du Système international d'unités, Brochure du SI, 9e édition (2019, BIPM) : les
unités de base (tableau 2 : `metre`, `kilogram`, `second`, `ampere`, `kelvin`, `mole`, `candela`) et les
unités dérivées à nom spécial (tableau 4 : `newton`, `joule`, `watt`, `pascal`, `coulomb`, `volt`…),
dans `lever::si`.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S9 (`quantity`), S27 (`3 * si::metre`).
