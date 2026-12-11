# `sets` — des intervalles à l'appartenance honnête

> Traduction française de [`docs/sets/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/sets/README.md sha256:0bb267579479 -->

Niveau L1, strate M0. En-tête `<lever/sets.hpp>`, cible CMake `lever::sets` (elle utilise `logic`).
Espace de noms `lever::sets`. Exemple : [`examples/sets/intervals.cpp`](../../examples/sets/intervals.cpp).

## `lever::sets::interval<T>` — `<lever/sets/interval.hpp>`

Un intervalle de la droite, {x : a ≤ x ≤ b}, chaque borne incluse, exclue ou infinie ; `T` est le type
des bornes. Les points sont les **entiers** quand `T` est un type d'entiers (les entiers machine,
`lever::integer` : `sets::discrete_order<T>`), les **réels** sinon (une borne rationnelle ou
flottante désigne sa valeur exacte : `interval<double>(0, 0.1)` est [0, x], x le double le plus
proche de 1/10).

```cpp
namespace sets = lever::sets;
sets::interval<double> const unit(0, 1);                 // [0, 1]
sets::interval<double>(sets::open(0), 1);                // ]0, 1]
sets::interval<double>(0, sets::infinity);               // [0, +∞[ : un côté infini est ouvert
sets::interval<int>(sets::open(0), 3);                   // ]0, 3] = [1, 3] dans ℤ
sets::interval<lever::rational>(3, 1).is_empty();        // a > b : l'ensemble vide
```

| Opération | Résultat | Coût |
|---|---|---|
| `interval(a, b)`, avec `sets::open(a)` ou `sets::infinity` d'un côté ou de l'autre ; `interval(x)` = [x, x] ; `interval()` = ∅ | l'intervalle, normalisé (vide si a > b, ou a = b avec un côté ouvert) | O(1) comparaisons de `T` |
| `contains(x)` | x ∈ I, du type des comparaisons de x avec les bornes : `bool` pour les doubles, les entiers, les rationnels ; `lever::tribool` pour les nombres `real` et `certified` | deux comparaisons |
| `subset_of(J)`, `I == J`, `is_empty()` | tranchés (`bool`) | O(1) comparaisons |
| `intersection(I, J)`, `convex_hull(I, J)` | I ∩ J ; le plus petit intervalle qui contient les deux | O(1) comparaisons |
| `lower()`, `upper()`, `lower_is_open()`, `upper_is_open()`, `bounded_below()`, `bounded_above()` | les bornes et leur nature | O(1) |

- **Bornes** : `T` doit être totalement ordonné, à comparaisons `bool`, pour que le vide, l'inclusion
  et l'égalité soient tranchés. Une valeur se convertit implicitement en `T` seulement si toute
  valeur se convertit exactement (une borne `int` pour `interval<double>`, pas pour
  `interval<float>` : écrire `0.0f`) ; jamais d'un type flottant vers un type entier.
- **Valeurs exceptionnelles** : ±∞ d'un type flottant signifie un côté non borné, comme
  `sets::infinity` ; +∞ en borne inférieure ou −∞ en borne supérieure donnent l'ensemble vide. Une
  borne NaN viole une précondition (`LEVER_PRE`).
- **Mélanges** : un type de nombre qui ne se mélange pas aux bornes est refusé à la compilation (un
  `double` dans un intervalle de rationnels : le convertir exactement, avec `rational(x)`).

## `lever::sets::infinity` — `<lever/sets/infinity.hpp>`

Le symbole +∞ (et `-sets::infinity`) : ce n'est un nombre d'aucun type, il dit qu'un côté n'est pas
borné, et c'est la valeur infinie d'une mesure (`measure_theory`). Un côté en ±∞ est toujours ouvert.

## `lever::sets::discrete_order<T>` — `<lever/sets/discrete.hpp>`

Si les valeurs de `T` sont les entiers. Vrai pour les entiers machine (pas `bool`) ; un type
d'entiers le déclare à côté de sa définition (`lever::integer` le fait).

## Conformité — `<lever/sets/conformance.hpp>`

`lever::conformance::check_set_operations<S>(draw_set, draw_point, options)` vérifie
l'intersection, l'inclusion, l'égalité, le vide et l'enveloppe convexe contre l'appartenance, sur des
échantillons tirés par indice. Avec des appartenances `tribool`, une loi n'est réfutée que si ses
deux côtés sont tranchés et différents (le verdict « certifié » de la charte §2.2).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S20 (`sets` et `measure_theory`).
