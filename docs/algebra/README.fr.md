# `algebra` — des structures par adhésion explicite

> Traduction française de [`docs/algebra/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/algebra/README.md sha256:36ce473473d4 -->

Strate M1, générique. En-tête `<lever/algebra>`, cible CMake `lever::algebra`.
Exemple : [`examples/algebra/finite_field.cpp`](../../examples/algebra/finite_field.cpp).

## Déclarer une structure — `notions/algebra/structures.hpp`

Un type adhère à une structure **en la déclarant**, jamais par le seul fait d'avoir les opérateurs :
`int` a `+` et `*` mais déborde, ce n'est donc pas un anneau ; `double` arrondit, ce n'est donc pas un
corps (charte §4.6). Une déclaration par type, dans le type ou, pour un type qu'on ne peut pas
modifier, à côté :

```cpp
struct gf7 { using lever_structure = lever::structures::field; … };
template <> struct lever::structure_of<other> { using type = lever::structures::field; };
struct plane { using lever_structure = lever::structures::vector_space<gf7>; … };
```

Les structures sont ordonnées par héritage : déclarer la plus spécifique donne les autres.

| Étiquette (`lever::structures::`) | Concept (`lever::`) | Syntaxe exigée en plus de la déclaration |
|---|---|---|
| `ring` | `ring<T>` | régulier, `+`, `−`, `−` unaire, `·`, `T(0)`, `T(1)` depuis `int` |
| `commutative_ring` | `commutative_ring<T>` | comme `ring` |
| `field` | `field<T>` | et `/` par un élément non nul |
| `vector_space<K>` | `vector_space<V, K>` | régulier, `+`, `−`, `−` unaire, `k * v` et `v * k`, le vecteur nul `V()` ; K un corps |
| `algebra_over<K>` (un `ring` et un `vector_space<K>`) | `algebra_over<A, K>` | les deux : les matrices carrées Kⁿˣⁿ |

`lever::adheres_to<T, S>` dit si T déclare S ou une structure plus spécifique. Un concept vérifie la
déclaration et la syntaxe, à la compilation ; les **axiomes** sont vérifiés par les suites de
conformité, que chaque adhésion de la bibliothèque exécute dans ses tests. Les résultats des
opérations peuvent être des expressions paresseuses qui se convertissent en T.

Une propriété d'un corps que lisent les constructions : `lever::minus_one_is_square<K>::value`,
déclarée par les corps qui la connaissent (`rational` : non ; `modular<p>` : p = 2 ou p ≡ 1 mod 4), et
le concept `lever::minus_one_not_square<K>`. K[i] est un corps exactement quand −1 n'est pas un carré
dans K ([`complex`](../complex/README.fr.md)).

## Suites de conformité — `notions/algebra/conformance.hpp`

| Fonction (`lever::conformance::`) | Vérifie |
|---|---|
| `check_ring<T>(draw)`, `check_commutative_ring<T>(draw)`, `check_field<T>(draw)` | les axiomes sur des triplets d'échantillons |
| `check_vector_space<V, K>(draw_vector, draw_scalar)` | les axiomes sur des vecteurs et des scalaires |
| `check_algebra_over<A, K>(draw_element, draw_scalar)` | les axiomes d'anneau et d'espace vectoriel, et k(ab) = (ka)b = a(kb) |
| `check_encloses_field<T>(draw)` | pour des encadrements de réels (`lever::certified<F>`) : les deux côtés de chaque axiome ne doivent pas être certainement différents (le verdict « certifié », charte §2.2) |

`draw` est une fonction d'un indice de 64 bits ; les échantillons sont tirés en
`lever::mix(seed, index)`, donc la même graine donne les mêmes échantillons dans n'importe quel ordre
(charte R1). `options` fixe le nombre de cas (256) et la graine (0). Le résultat est un `report` :
`passed`, le nombre de cas, et en cas d'échec `axiom`, le premier axiome en défaut, et
`counterexample`, les indices de ses échantillons — des données, non un texte : celui qui l'affiche
compose le message (S62). Le verdict est l'égalité exacte pour les types exacts. Les suites viennent
avec `<lever/algebra>` : une structure et ce qui la vérifie ne font qu'un (charte §4.6).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S2 (adhésion explicite), S3 (suites de
conformité), S8 (l'espace vectoriel comme étiquette générique).
