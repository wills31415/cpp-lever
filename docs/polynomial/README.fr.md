# `polynomial` — K[X] sur un anneau

> Traduction française de [`docs/polynomial/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/polynomial/README.md sha256:67f7a897bafc -->

Niveau L4, strate M3. En-tête `<lever/polynomial.hpp>`, cible CMake `lever::polynomial` (générique :
elle ne nomme aucun type de nombre). Exemple :
[`examples/polynomial/roots_and_gcd.cpp`](../../examples/polynomial/roots_and_gcd.cpp).

## `lever::polynomial<K>` — `<lever/polynomial/polynomial.hpp>`

Les polynômes à une indéterminée sur tout anneau K d'[`algebra`](../algebra/README.fr.md) : `integer`,
`rational`, `modular<n>`, ou des polynômes eux-mêmes (ℤ[X][Y]). Une construction d'anneaux (S36) :
K[X] est un anneau, commutatif quand K l'est ; sur un corps il est euclidien. Exact quand K l'est ;
régulier ; `constexpr`.

```cpp
using P = lever::polynomial<lever::rational>;
auto const X = P::monomial(1);
P const p{1, 0, -2};                        // 1 − 2X² : coefficients par degré croissant
p == 1 - 2 * X * X;                         // le même polynôme, écrit avec X
p(lever::rational(1, 2)) == lever::rational(1, 2);        // évaluation, Horner
auto const [q, r] = divide(p, X + 1);       // q = 2 − 2X, r = −1
gcd((X - 1) * (X - 1) * (X + 2), (X - 1) * (X + 3)) == X - 1;   // unitaire
p(X + 1);                                   // composition : évaluation en un polynôme
```

| Opération | Contrat | Coût (degrés m, n) |
|---|---|---|
| `+`, `−`, `−` unaire, `==` | large | O(m + n) |
| `·` | large | O(m · n), méthode scolaire |
| `p(x)`, x dans K ou dans un anneau qui contient K | large | O(n) opérations |
| `derivative(p)` | large | O(n) |
| `pow(p, k)` | k ≥ 0 (`LEVER_PRE`) | O(k² n²) |
| `degree(p)` : un `lever::polynomial_degree`, −∞ pour p = 0 | large | O(1) |
| `leading(p)` | p ≠ 0 (`LEVER_PRE`) | O(1) |
| `divide(a, b)` → `{quotient, remainder}`, K un corps | b ≠ 0 (`LEVER_PRE`) | O((m − n + 1) · n) |
| `gcd(a, b)`, K un corps | large ; unitaire, pgcd(0, 0) = 0 | O(m · n) divisions |

- **Représentation** : dense, a₀ d'abord, sans zéros de tête ; `p[k]` est le coefficient de Xᵏ (zéro
  au-delà du degré). Des polynômes égaux ont des représentations égales.
- **Le degré du polynôme nul est −∞** : `degree(p)` est un `lever::polynomial_degree`
  (`<lever/polynomial/degree.hpp>`), exactement ℕ ∪ {−∞}. Il se compare aux degrés et aux entiers de
  tout type (−∞ au-dessous de tous : `for (std::size_t k = 0; k <= degree(p); ++k)` ne fait aucun tour
  pour 0) ; `+` est total (−∞ absorbe : deg(pq) = deg p + deg q sur un anneau intègre, 0 compris) ;
  `a − b` demande b fini et b ≤ a (ou a = −∞) ; `value()` demande un degré fini
  (`p[degree(p).value()]`). −∞ s'écrit `-lever::sets::infinity`. `leading(p)` demande p ≠ 0 ;
  `p.is_zero()` le dit.
- **Constantes** : toute valeur qui se convertit en K se convertit en polynôme constant (K ⊂ K[X]) :
  `2 * p`, `p + 1`, `p == 1`.
- **Évaluation** en une valeur de K, ou de tout anneau A qui contient K (`A(c)` pour c dans K) : un
  polynôme (composition), plus tard une matrice ou un complexe. Méthode de Horner.
- **Caractéristique** : k·aₖ dans la dérivée est aₖ ajouté k fois, si bien que 𝔽ₚ[X] se comporte
  comme il faut : (Xᵖ)′ = 0.
- **Pas encore** : les polynômes sur `double` (ils attendent la règle des nombres approchés dans les
  constructions, S44), la pseudo-division sur les anneaux qui ne sont pas des corps, les racines, les
  résultants, les produits plus rapides (Karatsuba, FFT sur 𝔽ₚ).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S44 (`polynomial`), S36 (comment les
constructions se composent).
