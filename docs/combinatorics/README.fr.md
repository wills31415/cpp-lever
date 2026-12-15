# `combinatorics` — les objets finis que l'on compte, que l'on énumère et que l'on tire

> Traduction française de [`docs/combinatorics/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/combinatorics/README.md sha256:2e224e3be0ed -->

Strate M3, générique. En-tête `<lever/combinatorics>`, cible CMake `lever::combinatorics`.
Ses fonctions de dénombrement sont dans `lever::combinatorics`, alias `combin`
(`namespace combin = lever::combinatorics;`) ; `lever::permutation` est dans `lever::`. Exemples :
[`examples/combinatorics/permutations.cpp`](../../examples/combinatorics/permutations.cpp),
[`examples/combinatorics/counting.cpp`](../../examples/combinatorics/counting.cpp).

La bibliothèque contient aujourd'hui les permutations et les nombres qui comptent les familles
classiques. Les classes d'objets (arrangements, combinaisons, partitions…), avec leur énumération,
viennent ensuite.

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
  permutation (le plus petit commun multiple des longueurs de ses cycles ; il peut sortir des 64 bits
  dès n = 358, et sera rendu dans l'anneau choisi par l'utilisateur, comme les nombres ci-dessous), le rang dans l'ordre
  lexicographique et l'énumération de Sₙ (les classes d'objets), les tirages uniformes (dans
  `random` : `shuffle`).

## Les nombres qui comptent — `notions/combinatorics/counting.hpp`

Combien d'objets contient une famille classique, **dans l'anneau choisi par l'utilisateur**. Les
fonctions sont dans `lever::combinatorics`, alias `combin`.

```cpp
namespace combin = lever::combinatorics;

combin::factorial<lever::integer>(25);          // 15511210043330985984000000
combin::binomial<lever::integer>(52, 5);        // 2598960 : les mains de 5 cartes parmi 52
combin::binomial<lever::modular<7>>(10, 3);     // 1 : 120 = 17 · 7 + 1
combin::binomial<lever::modular<7>>(7, 7);      // 1, alors que 7! = 0 dans ce corps
combin::subfactorial<lever::rational>(10) / combin::factorial<lever::rational>(10);   // 16481/44800
```

| Fonction | Elle compte | Exemple | Coût, en opérations de R |
|---|---|---|---|
| `factorial<R>(n)` | les permutations de n éléments : n! | 5 → 120 | n · log₂ n / 64 produits |
| `falling_factorial<R>(n, k)` | les arrangements de k éléments parmi n : n (n − 1) … (n − k + 1) | 10, 3 → 720 | k · log₂ n / 64 produits |
| `rising_factorial<R>(n, k)` | n (n + 1) … (n + k − 1) | 10, 3 → 1320 | k · log₂ (n + k) / 64 produits |
| `binomial<R>(n, k)` | les parties à k éléments parmi n (les combinaisons) | 10, 3 → 120 | m · log₂ n / 64 produits, m = min(k, n − k) |
| `multinomial<R>({k₁, …, kᵣ})` | les mots à kᵢ lettres de la i-ième sorte | {2, 3, 5} → 2520 | un binomial par part |
| `subfactorial<R>(n)` | les dérangements : les permutations sans point fixe | 4 → 9 | n produits et sommes |
| `catalan<R>(n)` | les chemins de Dyck de 2n pas, les arbres binaires à n nœuds | 4 → 14 | n · log₂ n / 64 produits |
| `stirling_first<R>(n, k)` | les permutations de n éléments à k cycles | 5, 2 → 50 | n · min(k, n − k + 1) produits et sommes |
| `stirling_second<R>(n, k)` | les partitions de n éléments en k blocs | 5, 2 → 15 | n · min(k, n − k + 1) produits et sommes |
| `bell<R>(n)` | les partitions de n éléments | 5 → 52 | n² / 2 sommes |

- **Le résultat est l'image d'un entier naturel.** Un nombre d'objets est un entier naturel N ; une
  fonction rend N · 1 dans R, son image par l'unique morphisme d'anneaux ℤ → R : N lui-même dans ℤ
  et ℚ, son résidu dans ℤ/nℤ. Rien n'est donc divisé dans R, où n! / (k! (n − k)!) peut ne pas
  exister (0 / 0 pour `binomial<lever::modular<7>>(7, 7)`) : les divisions des formules classiques
  sont faites d'avance, sur les facteurs, en arithmétique machine, et R ne fait que multiplier et
  additionner.
- **R est un anneau quelconque** (`lever::ring` : un type qui déclare la structure) —
  `lever::integer`, `lever::rational`, `lever::modular<n>` pour tout n, un anneau de l'utilisateur.
  Il n'a pas de valeur par défaut : un entier machine déborde (21! sort des 64 bits) et n'est pas
  un anneau, donc `combin::factorial<int>(5)` ne compile pas.
- **Les arguments sont des entiers naturels** (`std::uint64_t`), **et tous les contrats sont
  larges** : une famille sans objet en compte 0 — `binomial<R>(3, 5)`, `falling_factorial<R>(3, 5)`,
  `stirling_second<R>(3, 5)` valent 0 — et les cas vides valent 1 (0!, `binomial<R>(n, 0)`, C₀, B₀,
  S(0, 0)). La seule limite : la somme des parts de `multinomial` est inférieure à 2⁶⁴ (sinon
  `lever::outside_domain`). `multinomial` accepte aussi tout ce qui offre `data()` et `size()`.
- **`stirling_first` est le nombre non signé**, celui qui compte ; les conventions diffèrent. Le
  nombre signé vaut (−1)^(n − k) fois celui-ci, un coefficient du polynôme X (X − 1) … (X − n + 1).
- **Chaque nombre porte son nom de nombre** ; les noms d'objets (arrangements, combinaisons,
  dérangements, partitions) sont réservés aux classes d'objets à venir, dont chacune donnera son
  nombre d'objets. `binomial` et `multinomial` nomment aussi des lois de `probability` : les
  espaces de noms les distinguent.
- **Mémoire** : `binomial` et `catalan` gardent leurs m (leurs n) facteurs, 9 octets chacun ; les
  nombres de Stirling k + 1 éléments de R ; `bell` n.
- **Pas encore** : les nombres d'un second cercle (double factorielle, nombres eulériens, de Lah,
  de Narayana, de Motzkin…) ; les nombres sans nom propre (les partitions d'un entier, les
  involutions…), qui viennent avec leur classe ; les résultats approchés (`double` : `lgamma` de
  `special_functions` donne le logarithme d'une factorielle).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S75 (`combinatorics`, la permutation), S76 (les
nombres qui comptent : leur anneau, leurs noms, l'alias).
