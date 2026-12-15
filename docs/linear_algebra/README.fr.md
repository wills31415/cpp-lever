# `linear_algebra` — Kⁿ et les matrices sur un corps quelconque

> Traduction française de [`docs/linear_algebra/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/linear_algebra/README.md sha256:d593a7cb4466 -->

Strate M3, générique. En-tête `<lever/linear_algebra>`, cible CMake `lever::linear_algebra`.
Exemples : [`examples/linear_algebra/vectors.cpp`](../../examples/linear_algebra/vectors.cpp),
[`examples/linear_algebra/exact_elimination.cpp`](../../examples/linear_algebra/exact_elimination.cpp),
[`examples/linear_algebra/matrices_and_arrays.cpp`](../../examples/linear_algebra/matrices_and_arrays.cpp).

## `lever::vector<K, n>` — `notions/linear_algebra/vector.hpp`

L'espace vectoriel Kⁿ des n-uplets sur un corps K (tout type tel que `lever::field<K>` : `rational`,
un corps fini de l'utilisateur…). Régulier, et espace vectoriel sur K par adhésion explicite
(`lever::vector_space<lever::vector<K, n>, K>`), dont la suite de conformité vérifie les axiomes.

```cpp
lever::vector<rational, 3> u{1, 2, 3}, v{4, 5, 6};
auto w = 2 * u - v / 3;   // les opérations de Kⁿ, exactes quand K l'est
rational p = dot(u, v);   // Σ uᵢvᵢ
```

| Opération | Résultat | Coût |
|---|---|---|
| `vector<K, n>{k₁, …, kₙ}` | construit à partir d'exactement n composantes (une contrainte : les traits le disent) | O(n) |
| `u[i]` | la composante i ; contrat étroit i < n (`LEVER_PRE`) | O(1) |
| `u + v`, `u - v`, `-u`, `k * u`, `u * k`, `u / k` | les opérations de Kⁿ (`/ k` pour k ≠ 0, le contrat de la division de K) | O(n) opérations de K |
| `u == v` | égalité des composantes | O(n) |
| `dot(u, v)` | la forme bilinéaire standard Σ uᵢvᵢ : symétrique, pas toujours un produit scalaire (sur Z/pZ certains vecteurs non nuls sont orthogonaux à eux-mêmes ; sur ℂ, il n'y a pas de conjugaison) | O(n) |
| `vector<K, n>()` | le vecteur nul | O(n) |

Chaque opération est exacte relativement à l'arithmétique de K (charte §4.6). Les opérations sont
évaluées tout de suite : Kⁿ reste immédiat (il n'alloue rien sur des corps de mots machine ;
design/decisions.md S12, S19). K⁰ est aussi un type régulier.

## `lever::matrix<K, m, n>` — `notions/linear_algebra/matrix.hpp`

Les matrices m × n sur un corps K, chaque dimension connue à la compilation ou seulement à l'exécution
(`lever::dynamic_extent`, par défaut : `lever::matrix<K>`). Kᵐˣⁿ est un espace vectoriel sur K ; les
matrices carrées Kⁿˣⁿ une **algèbre** sur K (`lever::algebra_over<lever::matrix<K, n, n>, K>` : un
anneau, non commutatif, et un espace vectoriel, k(ab) = (ka)b = a(kb)), déclarée pour des dimensions
statiques. Une matrice dont les dimensions ne sont connues qu'à l'exécution ne déclare aucune structure
(son zéro et son identité n'ont pas de taille).

```cpp
lever::matrix<rational, 3, 3> const a{{2, 1, 0}, {1, 3, 1}, {0, 1, 4}};
det(a) == 18 && rank(a) == 3 && a * inverse(a) == lever::matrix<rational, 3, 3>::identity();
auto const x = solve(a, lever::vector<rational, 3>{1, 2, 3});   // *x == (1/3, 1/3, 2/3), exactement
lever::matrix<lever::modular<5>> d(4, 6);                       // tailles à l'exécution
auto const basis = kernel(d);                                   // ses colonnes : une base de ker d
```

| Opération | Contrat | Coût (opérations de K) |
|---|---|---|
| `matrix<K, m, n>{{…}, {…}}`, `matrix<K>(rows, columns)` (nulle) | lignes de même longueur, dimensions statiques respectées (`LEVER_PRE`) | O(mn) |
| `a[i, j]` | i < lignes, j < colonnes (`LEVER_PRE`) | O(1) |
| `a + b`, `a − b`, `−a`, `k * a`, `a * k`, `a / k` | formes égales | O(mn) |
| `a * b` (le produit matriciel), `a * v` (un vecteur) | dimensions intérieures égales | O(mnp) |
| `transpose(a)`, `==` | large | O(mn) |
| `rref(a)`, `rank(a)` | large | O(mn · min(m, n)) |
| `det(a)`, `inverse(a)` | carrée (`LEVER_PRE` à l'exécution) ; `inverse` d'une matrice singulière lève `lever::outside_domain` | O(n³) |
| `kernel(a)` (n × dim ker), `image(a)` (m × rang) | large ; une base en colonnes | O(mn · min(m, n)) |
| `solve(a, b)`, b une matrice ou un vecteur : un `std::optional`, vide quand a x = b n'a pas de solution | lignes de b = lignes de a | O(mn · min(m, n)) |

- **Formes** : des dimensions statiques qui ne s'accordent pas sont refusées à la compilation (`a * b`
  de 2 × 3 et 2 × 3) ; des dimensions d'exécution lèvent `lever::shape_mismatch`. Une matrice statique
  se convertit implicitement vers des dimensions d'exécution, en retour explicitement (vérifié).
  `matrix<K, 2, 3> * matrix<K>` est une matrice 2 × (exécution).
- **Élimination exacte** : Gauss–Jordan, le premier coefficient non nul d'une colonne pour pivot : sur
  un corps exact le résultat est exact, et sur ℚ la taille des nombres reste polynomiale. La base du
  noyau met les variables libres à 1 tour à tour ; celle de l'image est faite des colonnes pivots de a ;
  `solve` met les variables libres à 0 (toute solution est x + kernel(a) y).
- **`a * b` est le produit matriciel** : une matrice est une application linéaire. Le `*` de `mdarray`
  est point par point (l'algèbre de Kᴵ) : deux types, deux produits. `matrix(c)` est c fois l'identité,
  explicite : un scalaire n'est pas une matrice.
- **Matrices et tableaux** (S51), sans en-tête de pont : `lever::matrix m(x)` copie toute famille de
  rang 2 munie de l'interface de `std::mdspan` (un `lever::mdarray`, une vue, `std::mdspan`),
  explicitement, son type d'éléments et ses étendues statiques déduits (des étendues statiques
  différentes : refusées à la compilation ; une étendue d'exécution différente d'une statique :
  `lever::shape_mismatch`). `lever::as_mdarray(a)` voit les coefficients d'une matrice comme un tableau
  sans copie — produit de Hadamard, seuils, notation indicielle —, en écriture sauf si la matrice est
  const : une matrice déclare le protocole `lever::contiguous_row_major` de `notions/core/shape.hpp`.
- **Pas encore** : les matrices sur `double` (élimination approchée avec une borne et une étiquette),
  sur des anneaux qui ne sont pas des corps (déterminant de Bareiss sans fractions sur ℤ, formes de
  Smith et d'Hermite).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S8 (`linear_algebra`), S12 (expressions paresseuses mesurées sur Kⁿ),
S51 (matrices et tableaux), S46 (matrices).
