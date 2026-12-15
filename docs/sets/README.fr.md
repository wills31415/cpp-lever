# `sets` — des intervalles, leurs produits, une appartenance honnête

> Traduction française de [`docs/sets/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/sets/README.md sha256:69326bd22410 -->

Strate M0, générique. En-tête `<lever/sets>`, cible CMake `lever::sets` (elle utilise `logic`).
Espace de noms `lever::sets`. Exemples : [`examples/sets/intervals.cpp`](../../examples/sets/intervals.cpp),
[`examples/sets/products.cpp`](../../examples/sets/products.cpp).

## `lever::sets::interval<T>` — `notions/sets/interval.hpp`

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
| `difference(I, J)` | I ∖ J : au plus deux intervalles disjoints, une `finite_union` (plus bas) | O(1) comparaisons, une allocation |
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

## `lever::sets::infinity` — `notions/sets/infinity.hpp`

Le symbole +∞ (et `-sets::infinity`) : ce n'est un nombre d'aucun type, il dit qu'un côté n'est pas
borné, et c'est la valeur infinie d'une mesure (`measure_theory`). Un côté en ±∞ est toujours ouvert.

## `lever::sets::discrete_order<T>` — `notions/sets/discrete.hpp`

Si les valeurs de `T` sont les entiers. Vrai pour les entiers machine (pas `bool`) ; un type
d'entiers le déclare à côté de sa définition (`lever::integer` le fait).

## Le produit — `notions/sets/product.hpp`

`product(A, B, …)` est le produit cartésien A × B × …, l'ensemble des points (x, y, …) avec x ∈ A,
y ∈ B… ; `power<n>(A)` est Aⁿ.

```cpp
auto const r = sets::product(sets::interval<int>(0, 2), sets::interval<int>(0, 3));   // [0, 2] × [0, 3]
r.contains(1, 2);                                       // (1, 2) ∈ r
r.contains(std::array{1, 2});  r.contains(std::tuple{1, 2});   // le même point
sets::power<3>(sets::interval<int>(0, 1));              // [0, 1]³
sets::product(sets::interval<rational>(0, 1), sets::interval<int>(0, 5));   // une partie de ℚ × ℤ
```

Une seule notion, comme en mathématiques :

- **La puissance est un produit** : `power<n>(A)` est le produit de n ensembles A, et il est égal à
  `product(A, …, A)`.
- **Le produit est associatif** : un facteur qui est lui-même un produit est fondu dans la liste, de
  sorte que `product(product(A, B), C)` est `product(A, B, C)` ; un produit est une seule liste plate
  de facteurs, et le produit d'un seul ensemble est cet ensemble.
- **L'ensemble ne choisit pas le type de ses points** : un point est tout ce qui a n coordonnées —
  les coordonnées elles-mêmes, un n-uplet, un couple, un tableau. Comme un intervalle accepte tout
  nombre qui se compare à ses bornes, et avec la même honnêteté : l'appartenance est la conjonction
  de celles des coordonnées, un `bool`, ou un `lever::tribool` quand l'une d'elles peut ne pas être
  tranchée.

| Opération | Résultat |
|---|---|
| `product(A, B, …)`, `power<n>(A)` (n ≥ 1) | le produit ; son type est un `sets::product_set` |
| `P.contains(x, y, …)`, `P.contains(point)` | (x, y, …) ∈ P |
| `P.subset_of(Q)`, `P == Q`, `P.is_empty()` | tranchés (`bool`) ; un produit dont un facteur est vide est l'ensemble vide |
| `intersection(P, Q)` | le produit des intersections des facteurs |
| `difference(P, Q)` | P ∖ Q, une `finite_union` de produits disjoints : au plus deux par facteur qui est un intervalle |
| `auto const& [a, b] = P;`, `get<i>(P)` | les facteurs, comme ceux d'un n-uplet |

Les facteurs sont des ensembles quelconques : des intervalles de bornes différentes, d'autres
familles à venir. Chaque opération interroge chaque facteur une fois.

## Les réunions finies et le semi-anneau d'ensembles — `notions/sets/finite_union.hpp`, `semiring.hpp`

La différence de deux intervalles n'est pas un intervalle en général, mais c'en est au plus deux,
disjoints : `difference(I, J)` rend une `sets::finite_union`, une réunion finie d'ensembles d'une
famille, deux à deux disjoints.

```cpp
auto const rest = difference(sets::interval<int>(0, 10), sets::interval<int>(3, 4));   // [0, 2] ∪ [5, 10]
for (sets::interval<int> const& piece : rest) …         // ses morceaux : [0, 2], puis [5, 10]
rest.contains(7);  rest.is_empty();
```

Une famille qui contient l'ensemble vide, l'intersection de deux de ses ensembles, et où une
différence est un nombre fini de ses ensembles, disjoints, est un **semi-anneau d'ensembles** (le
concept `sets::semiring_of_sets<S>`) : les intervalles en forment un, et les produits d'ensembles de
semi-anneaux aussi — les pavés de ℝⁿ. C'est la famille sur laquelle une mesure est donnée (le
prolongement de Carathéodory part d'une fonction additive sur un semi-anneau).

Les réunions finies des ensembles d'un semi-anneau forment l'**anneau** qu'il engendre : elles
contiennent la réunion, l'intersection et la différence de deux d'entre elles. Chaque opération a un
opérateur et un nom, comme pour `combin::subset` :

```cpp
using I = sets::interval<int>;
auto const a = I(0, 3) | I(7, 9);                         // [0, 3] ∪ [7, 9]
a & I(2, 8);  a - I(1, 1);  a ^ I(3, 7);  a | I(4, 6);    // [2, 3] ∪ [7, 8] ; … ; [0, 9]
complement(a);                                            // ]−∞, −1] ∪ [4, 6] ∪ [10, +∞[
```

| Opération | Résultat |
|---|---|
| `a \| b`, `union_of(a, b)` | A ∪ B |
| `a & b`, `intersection(a, b)` | A ∩ B (de deux ensembles de la famille : un ensemble de la famille) |
| `a - b`, `difference(a, b)` | A ∖ B |
| `a ^ b`, `symmetric_difference(a, b)` | A Δ B, les points d'un seul des deux |
| `complement(a)` | le complémentaire dans l'espace entier, pour une famille qui en a un (`S::entire()`) |
| `a.subset_of(b)`, `a == b`, `a.is_empty()`, `a.contains(x)` | tranchés comme pour les ensembles de la famille |
| `for (S const& piece : a)` | les morceaux : des ensembles de S, aucun vide, deux à deux disjoints |

ainsi que `|=`, `&=`, `-=`, `^=`. Elles acceptent indifféremment des ensembles de la famille et des
réunions finies : un ensemble de la famille est la réunion d'un morceau (d'aucun quand il est vide),
implicitement.

- **`==` est l'égalité des ensembles, quels que soient les morceaux** : deux réunions finies sont
  égales quand aucune n'a de point qui manque à l'autre. Sur la droite, les morceaux sont gardés sous
  une **forme normale** — dans l'ordre croissant, deux intervalles qui se touchent réunis en un seul
  (dans ℤ, [0, 3] ∪ [4, 6] est [0, 6]) — ; les réunions de produits n'en ont pas, un même ensemble se
  découpant de plusieurs façons.
- **Coûts**, pour des réunions de p et q morceaux : l'appartenance p appartenances ; l'intersection
  p · q intersections ; la réunion, la différence, l'inclusion et l'égalité au plus p · q différences
  d'ensembles.

## Conformité — `notions/sets/conformance.hpp`

`lever::conformance::check_set_operations<S>(draw_set, draw_point, options)` vérifie
l'intersection, l'inclusion, l'égalité, le vide et l'enveloppe convexe contre l'appartenance, sur des
échantillons tirés par indice. Avec des appartenances `tribool`, une loi n'est réfutée que si ses
deux côtés sont tranchés et différents (le verdict « certifié » de la charte §2.2).

`lever::conformance::check_semiring_of_sets<S>(draw_set, draw_point, options)` vérifie la
différence : ses morceaux ne sont pas vides, sont dans A, à l'écart de B et les uns des autres ;
x ∈ A ∖ B exactement quand x ∈ A et x ∉ B ; A ∖ A = ∅, A ∖ ∅ = A ; A ⊆ B exactement quand A ∖ B = ∅ ;
et les lois des réunions finies que le semi-anneau engendre (l'appartenance à une réunion et à une
différence symétrique, A ∪ B = B ∪ A, (A ∪ B) ∖ B = A ∖ B, A Δ B = (A ∪ B) ∖ (A ∩ B)…).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S20 (`sets` et `measure_theory`), S80 (le produit,
les réunions finies, le semi-anneau d'ensembles), S82 (l'anneau des réunions finies).
