# `combinatorics` — les objets finis que l'on compte, que l'on énumère et que l'on tire

> Traduction française de [`docs/combinatorics/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/combinatorics/README.md sha256:b2093447e25d -->

Strate M3, générique. En-tête `<lever/combinatorics>`, cible CMake `lever::combinatorics`.
Exemple : [`examples/combinatorics/permutations.cpp`](../../examples/combinatorics/permutations.cpp).

La bibliothèque contient aujourd'hui les permutations. Les fonctions de dénombrement (factorielles,
arrangements, combinaisons…) et les classes d'objets avec leur énumération viennent ensuite.

## `lever::permutation` — `notions/combinatorics/permutation.hpp`

Une permutation de {0, …, n − 1} : une bijection de cet ensemble sur lui-même, un élément du groupe
symétrique Sₙ. Elle est donnée par ses images s(0), …, s(n − 1), ou comme produit de cycles
disjoints. Régulière ; `constexpr`.

```cpp
lever::permutation const s{2, 0, 1};                           // s(0) = 2, s(1) = 0, s(2) = 1
auto const t = lever::permutation::from_cycles(3, {{0, 1}});   // la transposition (0 1)
(s * t)(0) == 0;                                               // s(t(0)) = s(1) : t d'abord
inverse(s) * s == lever::permutation::identity(3);
sign(s) == 1 && sign(t) == -1;                                 // un 3-cycle est pair
pow(s, -1) == inverse(s) && pow(s, 3).is_identity();
permute(s, std::array{'a', 'b', 'c'});                         // {'b', 'c', 'a'}
```

| Opération | Contrat | Coût |
|---|---|---|
| `permutation{s₀, …, sₙ₋₁}`, `permutation(images)` (explicite : tout ce qui offre `data()` et `size()`) | les images sont 0, …, n − 1, chacune une fois : sinon `lever::outside_domain` | O(n) |
| `permutation::identity(n)`, `permutation()` (la permutation de l'ensemble vide) | large | O(n) |
| `permutation::from_cycles(n, {{a₀, a₁, …}, …})` | des cycles disjoints dans {0, …, n − 1} : sinon `lever::outside_domain` ; les éléments qu'aucun cycle ne nomme sont fixes | O(n) |
| `s(i)` | i < n (`LEVER_PRE`) | O(1) |
| `s.size()`, `for (std::size_t image : s)`, `s.is_identity()`, `fixed_points(s)` | large | O(1), O(n) |
| `s == t` | large : des permutations de tailles différentes sont différentes | O(n) |
| `s * t`, `s *= t` | tailles égales : sinon `lever::shape_mismatch` | O(n) |
| `inverse(s)` | large | O(n) |
| `pow(s, k)`, k un entier de 64 bits quelconque | large ; `pow(s, 0)` est l'identité, `pow(s, -1)` l'inverse | O(n), quel que soit k |
| `sign(s)` (+1 ou −1), `cycle_count(s)` (points fixes compris) | large | O(n) |
| `inversions(s)` : les paires i < j avec s(i) > s(j) | large | O(n log n) |
| `permute(s, v)`, v tout type régulier avec `size()` et `v[i]` | v de longueur n : sinon `lever::shape_mismatch` | O(n) |

- **Le produit est la composition des applications**, celle de droite d'abord :
  `(s * t)(i) == s(t(i))`, comme on écrit s ∘ t. (Certains textes et programmes composent de gauche
  à droite ; pas cette bibliothèque.)
- **L'action sur les suites** : `permute(s, v)` déplace l'élément d'indice i à la position s(i),
  `permute(s, v)[s(i)] == v[i]`, de sorte que `permute(s * t, v) == permute(s, permute(t, v))` : une
  action de Sₙ sur les suites de longueur n.
- **Toute valeur est une bijection** : les images sont vérifiées une fois, à la construction, et ce
  qui n'est pas une permutation est hors du domaine du type (charte §4.4). La taille est connue à
  l'exécution : les permutations de toutes les tailles partagent un même type, comme les matrices
  aux dimensions connues à l'exécution.
- **Une puissance coûte une passe**, quel que soit l'exposant : sur un cycle de longueur l, sᵏ
  déplace chaque élément de k mod l places le long du cycle.
- **La signature** vaut (−1)^(n − c) pour c cycles ; c'est la parité du nombre d'inversions, et un
  morphisme : `sign(s * t) == sign(s) * sign(t)`.
- **Pas encore** : les cycles comme valeurs et le type cyclique (une partition de n), l'ordre d'une
  permutation (il peut sortir des 64 bits dès n = 358 : il attend les fonctions de dénombrement, qui
  rendent leur résultat dans l'anneau choisi par l'utilisateur), le rang dans l'ordre
  lexicographique et l'énumération de Sₙ (les classes d'objets), les tirages uniformes (dans
  `random` : `shuffle`).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S75 (`combinatorics`, la permutation).
