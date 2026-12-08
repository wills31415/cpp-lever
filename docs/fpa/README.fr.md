# `fpa` — arithmétique flottante

> Traduction française de [`docs/fpa/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/fpa/README.md sha256:4f7091e65f55 -->

Niveau N2 (substrat). En-tête `<lever/fpa.hpp>`, cible CMake `lever::fpa` (elle utilise `bigint`).
Espace de noms `lever::fpa`. Exemple : [`examples/fpa/exact_sums.cpp`](../../examples/fpa/exact_sums.cpp).

La théorie des nombres flottants binaires (Muller et al., *Handbook of Floating-Point Arithmetic*,
2e éd., 2018) pour `float` (binary32) et `double` (binary64), avec ses noms. Chaque garantie tient
sous toute option du compilateur : les options qu'un compilateur annonce sont refusées, les autres
sont couvertes par une protection locale et par les tests de la charte §4.1
(`<lever/fpa/environment.hpp>`). Contrats larges, `constexpr`, `noexcept` sauf mention contraire.

## Représentation — `<lever/fpa/representation.hpp>`

| Fonction | Résultat |
|---|---|
| `exponent(x)` | l'exposant e de x = m · 2^e, 1 ≤ m < 2 (celui du plus petit normal pour les sous-normaux) |
| `ulp(x)` | l'unité de dernière place de x, l'écart entre x et le flottant suivant de plus grande valeur absolue dans sa binade |
| `successor(x)`, `predecessor(x)` | le flottant suivant vers le haut et vers le bas (±∞ et NaN comme `nextUp` et `nextDown` d'IEEE 754) |

## Transformations exactes — `<lever/fpa/error_free.hpp>`

| Fonction | Résultat |
|---|---|
| `two_sum(a, b)` | `{s, e}` avec s = arrondi(a + b) et a + b = s + e **exactement** (Knuth), pour a, b finis sans dépassement |
| `fast_two_sum(a, b)` | la même chose pour \|a\| ≥ \|b\| (Dekker), trois opérations |
| `two_product(a, b)` | `{p, e}` avec a · b = p + e exactement, sans instruction FMA (découpage de Dekker), pour que le résultat ne dépende jamais de la cible |
| `unfused_mul(a, b)` | arrondi(a · b), jamais contracté en FMA par le compilateur |

## Arrondis dirigés — `<lever/fpa/rounding.hpp>`

`add`, `subtract`, `multiply`, `divide`, `sqrt` et `round<T>(x)` (vers un format plus étroit)
prennent une direction, `fpa::to_nearest`, `fpa::toward_zero`, `fpa::toward_positive` ou
`fpa::toward_negative`, et donnent le résultat exact arrondi dans cette direction, **sans toucher au
mode d'arrondi du processeur** : les mêmes bits dans n'importe quel fil d'exécution et à la
compilation. Valeurs spéciales comme IEEE 754.

```cpp
double const below = fpa::divide(1.0, 3.0, fpa::toward_negative);   // below ≤ 1/3 ≤ above
double const above = fpa::divide(1.0, 3.0, fpa::toward_positive);
```

## Sommes correctement arrondies — `<lever/fpa/sum.hpp>`

`fpa::sum(terms)` et `fpa::sum(terms, direction)`, pour toute séquence de `float` ou de `double` :
la somme exacte, arrondie une seule fois, **indépendante de l'ordre des termes** (charte R2, R3).
L'accumulateur long de Kulisch (le petit superaccumulateur de Neal) ; au-delà de 16 384 termes
d'une séquence de taille connue, le grand superaccumulateur de Neal, deux fois plus rapide, aux
mêmes bits.

- Valeurs spéciales : un NaN, ou +∞ et −∞ ensemble, donnent NaN ; un infini l'emporte sur tout terme
  fini ; une somme vide vaut +0 ; une somme exactement nulle vaut −0 vers −∞ sauf si tous les termes
  sont +0, et +0 dans les autres directions sauf si tous les termes sont −0.
- Coût : temps O(n), mémoire O(1) (un bloc de 48 Kio sur le tas pour le grand accumulateur, donc pas
  `noexcept`).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S10 (`fpa`).
