# `combinatorics` — les objets finis que l'on compte, que l'on énumère et que l'on tire

> Traduction française de [`docs/combinatorics/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/combinatorics/README.md sha256:c0db9e9055ca -->

Strate M3, générique. En-tête `<lever/combinatorics>`, cible CMake `lever::combinatorics`.
Ses noms sont dans `lever::combinatorics`, alias `combin` (`namespace combin = lever::combinatorics;`),
sauf `lever::permutation`, dans `lever::`. Exemples :
[`examples/combinatorics/permutations.cpp`](../../examples/combinatorics/permutations.cpp),
[`examples/combinatorics/counting.cpp`](../../examples/combinatorics/counting.cpp),
[`examples/combinatorics/classes.cpp`](../../examples/combinatorics/classes.cpp),
[`examples/combinatorics/subsets.cpp`](../../examples/combinatorics/subsets.cpp).

Trois choses : les objets (une permutation, un mot, une partie), les nombres qui comptent les
familles classiques, et les classes d'objets — les permutations, les dérangements, les mots, les
arrangements, les combinaisons, les parties — avec leur cardinal, leurs objets dans l'ordre, le rang
d'un objet et l'objet d'un rang. Les partitions viennent ensuite.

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
| `s.size()`, `for (std::size_t image : s)`, `s.data()`, `s.is_identity()`, `fixed_points(s)` | large | O(1), O(n) |
| `s == t`, `s < t` (`<=>`) | large : des permutations de tailles différentes sont différentes ; l'ordre du dictionnaire sur les images | O(n) |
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
  dès n = 358, et sera rendu dans l'anneau choisi par l'utilisateur, comme les nombres ci-dessous). Le
  rang d'une permutation et l'énumération de Sₙ sont
  donnés par la classe `combin::permutations(n)`, plus bas ; une permutation uniforme se tire dans
  cette classe (`rnd::uniform_in`).

## `lever::combinatorics::word` — `notions/combinatorics/word.hpp`

Un mot : une suite finie (w₀, …, w_{k − 1}) d'entiers naturels, ses lettres. C'est l'objet de
plusieurs familles — les mots d'une longueur, les arrangements, plus tard les compositions et les
chemins de Dyck. Régulier ; `constexpr`.

```cpp
combin::word const podium{7, 2, 9};                   // trois lettres : 7, puis 2, puis 9
podium.size() == 3 && podium[0] == 7;
combin::word{2, 7, 9} < podium;                       // l'ordre du dictionnaire
for (runner const& r : select(podium, runners)) …     // runners[7], runners[2], runners[9]
```

| Opération | Contrat | Coût |
|---|---|---|
| `word{w₀, …, w_{k−1}}`, `word(letters)` (explicite : tout ce qui offre `data()` et `size()`), `word()` (le mot vide) | large : toute suite est un mot | O(k) |
| `w.size()`, `w[i]`, `for (std::size_t letter : w)`, `w.data()` | i < k (`LEVER_PRE`) | O(1) |
| `v == w`, `v < w` (`<=>`) | large ; l'ordre du dictionnaire, un mot qui en commence un autre venant d'abord | O(k) |
| `select(w, v)`, v tout ce qui offre `size()` et `v[i]` : une vue de v[w₀], v[w₁], … | les lettres sont des indices de v : sinon `lever::outside_domain`, vérifié à la création de la vue | O(k), puis O(1) par élément |

- **Un mot ne porte aucune contrainte et ne connaît aucun alphabet** : (7, 2, 9) est le même mot
  parmi 10 lettres ou parmi 20. C'est la classe qui dit quels mots sont les siens.
- **`select` applique un mot à une suite de l'utilisateur** : les classes travaillent sur des
  indices, {0, …, n − 1}, et ce qu'elles rendent s'applique ensuite à ses propres données — comme
  `permute` le fait pour une permutation. La vue ne copie rien et rend des références ; elle a
  `size()`, `[i]` et se parcourt par `for`. La vue d'un mot temporaire garde le mot ; une suite
  temporaire est refusée à la compilation, puisque la vue lui survivrait.
- **Un mot et une permutation se lisent l'un l'autre** : `lever::permutation(w)` est la permutation
  dont les images sont les lettres (vérifiée), `combin::word(s)` le mot des images.

## `lever::combinatorics::subset` — `notions/combinatorics/subset.hpp`

Un ensemble fini d'entiers naturels, comme {3, 17, 22}. C'est l'objet des combinaisons (les parties à
k éléments) et de la classe de toutes les parties de {0, …, n − 1}. Régulier ; `constexpr`.

```cpp
combin::subset const hand{17, 3, 22};                 // {3, 17, 22} : l'ordre d'écriture ne compte pas
hand.size() == 3 && hand.contains(17);
for (std::size_t i : hand) …                          // 3, 17, 22 : dans l'ordre croissant
hand | combin::subset{3, 4};                          // la réunion {3, 4, 17, 22} ; aussi union_of(s, t)
hand.subset_of(combin::subset{3, 17, 22, 40});        // l'inclusion
complement(combin::subset{0, 2}, 4);                  // {1, 3}
for (card const& c : select(hand, deck)) …            // deck[3], deck[17], deck[22]
```

| Opération | Contrat | Coût, pour k éléments |
|---|---|---|
| `subset{…}`, `subset(elements)` (explicite : tout ce qui offre `data()` et `size()`), `subset()` (∅) | large : les éléments dans un ordre quelconque, un élément écrit deux fois compte une fois | O(k log k) |
| `s.size()` (le nombre d'éléments), `s.is_empty()`, `for (std::size_t element : s)` (croissant), `s.data()` | large | O(1) |
| `s.contains(i)` | large | O(log k) |
| `s == t`, `s < t` (`<=>`) | large ; l'ordre de l'écriture binaire | O(k) |
| `s.subset_of(t)` | large | O(k) |
| `s & t`, `s \| t`, `s - t`, `s ^ t` et `&=`, `\|=`, `-=`, `^=` ; `intersection(s, t)`, `union_of(s, t)`, `difference(s, t)`, `symmetric_difference(s, t)` | large | O(k) |
| `complement(s, n)` : {0, …, n − 1} ∖ s | large | O(n) |
| `select(s, v)` : une vue des éléments de v aux indices de s, dans l'ordre croissant | les éléments sont des indices de v : sinon `lever::outside_domain` | O(k), puis O(1) par élément |

- **Une partie ne porte aucune contrainte et ne connaît pas n** : c'est une partie finie de ℕ, et
  c'est la classe qui dit quelles parties sont les siennes. C'est pourquoi le complémentaire prend n.
- **L'ordre est celui de l'écriture binaire**, le nombre Σ 2ⁱ sur les éléments (l'ordre
  colexicographique) : on compare d'abord les plus grands éléments — ∅ < {0} < {1} < {0, 1} < {2} < …,
  et {5} < {3, 5}. C'est l'ordre dans lequel les classes énumèrent. **`<` n'est donc pas
  l'inclusion**, qui s'écrit `s.subset_of(t)`.
- **Chaque opération ensembliste a un opérateur et un nom** : les opérateurs pour les formules
  brèves, les noms pour qui ne connaît pas la convention et pour le code écrit sur des ensembles en
  général (`union` étant un mot du langage, la réunion s'écrit `union_of`).
- **Une partie est un ensemble pour `sets`** : avec `contains`, `subset_of`, `is_empty` et
  `intersection`, elle passe la suite de conformité des opérations sur les ensembles, écrite pour
  les intervalles.
- **Une partie et un mot se lisent l'un l'autre** : `combin::subset(w)` est l'ensemble des lettres
  d'un mot, `combin::word(s)` le mot croissant des éléments.

## Les classes d'objets — `notions/combinatorics/classes.hpp`, `words.hpp`, `permutations.hpp`, `subsets.hpp`

Une classe est une valeur qui désigne un ensemble fini d'objets d'un même type. On lui demande
combien ils sont, si un objet en fait partie, tous dans l'ordre — et, pour une classe rangée, le rang
d'un objet et l'objet d'un rang.

```cpp
auto const podiums = combin::arrangements(10, 3);     // les mots de 3 lettres différentes inférieures à 10

cardinal<lever::integer>(podiums);                    // 720, dans l'anneau de l'utilisateur
podiums.size();                                       // 720, un std::uint64_t
podiums.contains(combin::word{7, 2, 9});              // vrai
for (combin::word const& podium : podiums) …          // tous, dans l'ordre des mots

rank(podiums, combin::word{7, 2, 9});                 // 527 : 527 podiums précèdent celui-ci
podiums[527];                                         // le mot (7, 2, 9)
```

| Classe | Ses objets | Combien | Rangée | Énumération (les premières classes) |
|---|---|---|---|---|
| `combin::permutations(n)` | les permutations de {0, …, n − 1} (`lever::permutation`) | n! | oui | n = 3 : 012 021 102 120 201 210 |
| `combin::derangements(n)` | celles qui n'ont pas de point fixe | `subfactorial(n)` | non | n = 3 : 120 201 |
| `combin::words(n, k)` | les mots de longueur k sur {0, …, n − 1} : les applications de k éléments dans n, les k-listes | nᵏ | oui | n = 2, k = 3 : 000 001 010 011 100 101 110 111 |
| `combin::arrangements(n, k)` | ceux de k lettres différentes : les injections, les choix ordonnés de k parmi n | `falling_factorial(n, k)` | oui | n = 3, k = 2 : (0,1) (0,2) (1,0) (1,2) (2,0) (2,1) |
| `combin::combinations(n, k)` | les parties à k éléments de {0, …, n − 1} (`combin::subset`) | `binomial(n, k)` | oui | n = 4, k = 2 : {0,1} {0,2} {1,2} {0,3} {1,3} {2,3} |
| `combin::subsets(n)` | toutes les parties de {0, …, n − 1} | 2ⁿ | oui | n = 3 : ∅ {0} {1} {0,1} {2} {0,2} {1,2} {0,1,2} |

| Opération | De | Résultat |
|---|---|---|
| `cardinal<R>(c)` | toute classe | le nombre d'objets, dans l'anneau R (comme les nombres qui comptent, plus bas) |
| `c.size()` | toute classe | le même en `std::uint64_t` ; `lever::outside_domain` pour une classe de 2⁶⁴ objets ou plus |
| `c.contains(x)` | toute classe | si x est un objet de la classe |
| `for (auto const& x : c)`, `c.begin()`, `c.end()` | toute classe | les objets, dans l'ordre de leur type |
| `rank(c, x)`, `rank<R>(c, x)` | une classe rangée | le nombre d'objets de c avant x, en `std::uint64_t` ou dans l'anneau R ; `lever::outside_domain` quand x n'est pas un objet de c |
| `c[i]` (un `std::uint64_t`), `c[r]` (r dans un anneau ordonné : `lever::integer`) | une classe rangée | l'objet de ce rang ; `lever::outside_domain` quand ce n'est pas un rang de c |

- **Deux niveaux**, les concepts `combin::combinatorial_class` et `combin::ranked_class`. Le rang et
  l'objet d'un rang tirent un objet uniformément (on tire un rang), découpent une énumération en
  blocs de rangs, gardent un objet comme un nombre, sans rien énumérer ; mais toutes les familles
  ne les ont pas à un coût raisonnable, et une classe ne promet pas ce qu'elle ne peut pas tenir.
  `derangements` est énumérée, non rangée.
- **L'ordre appartient au type des objets, pas à la classe** : les classes énumèrent leurs objets
  dans l'ordre de leur type (`x < y` : celui du dictionnaire pour les mots et pour les permutations,
  par leurs images ; celui de l'écriture binaire pour les parties). Toutes les classes d'un même type s'accordent donc — les dérangements viennent
  dans l'ordre des permutations, dont ils sont une partie — et le rang de x dans c est le nombre
  d'objets de c inférieurs à x.
- **Deux formes pour un nombre d'objets et pour un rang.** La forme machine (`c.size()`,
  `rank(c, x)`, `c[i]`) est celle, habituelle, d'une suite en C++, pour une table indexée par le
  rang ; elle est vérifiée : la classe sait dès sa construction si son cardinal tient en 64 bits,
  et sur une classe plus grande la forme est refusée, jamais fausse (20! tient, 21! non). La forme
  en anneau (`cardinal<R>`, `rank<R>`, `c[r]`) vaut pour une classe de toute taille : les 52! ordres
  d'un jeu de cartes, chacun avec son rang en `lever::integer`.
- **Les classes travaillent sur {0, …, n − 1}**, comme `lever::permutation` : ce qu'elles rendent est
  fait d'indices, que l'on applique à sa propre suite par `select` ou `permute`. Les indices
  commencent à 0.
- **Le rang d'une combinaison ne dépend pas de n** : {c₁ < … < c_k} a le rang
  C(c₁, 1) + C(c₂, 2) + … + C(c_k, k) (le système de numération combinatoire), de sorte que les
  combinaisons parmi n sont les premières parmi n + 1. Le prix : ce n'est pas l'ordre du dictionnaire
  sur l'écriture croissante, {0,1} {0,2} {0,3} {1,2} …, que suivent d'autres bibliothèques
  (`itertools.combinations` de Python).
- **Une énumération se parcourt une fois** : `c.begin()` est un itérateur d'entrée, qui porte l'objet
  qu'il montre et passe au suivant sur place (O(1) en moyenne pour les six classes : voir
  l'en-tête de chaque fichier pour chaque coût). Les classes sont des intervalles (*ranges*) de la
  bibliothèque standard.
- **`derangements` passe d'un dérangement au suivant directement.** Sauter les permutations qui ont
  un point fixe ne conviendrait pas, bien qu'une permutation sur e soit un dérangement : les (n − 1)!
  qui fixent 0 viennent d'abord, toutes ensemble.
- **Conformité** : `lever::conformance::check_combinatorial_class(c)` et `check_ranked_class(c)`
  (`notions/combinatorics/conformance.hpp`) parcourent une classe et comparent ce qu'elle dit de ses
  objets à ce que montre l'énumération — l'appartenance, l'ordre, le nombre d'objets, le rang comme
  place dans l'énumération, les deux formes d'un nombre l'une contre l'autre ;
  `check_ranks_in<I>(c)` fait de même pour les rangs donnés dans un anneau ordonné I.
- **Un objet se fabrique à partir de choix** : `from_choices(c, choose, x)` fabrique dans x l'objet de
  c que donne une suite de choix, `choose(m)` étant un nombre inférieur à m ; elle rend faux quand
  les choix sont refusés (les dérangements refusent une carte à sa propre place). Chaque objet vient
  du même nombre de suites de choix, de sorte que des choix uniformes donnent un objet uniforme :
  c'est ainsi que [`random`](../random/README.fr.md) tire dans une classe (`rnd::uniform_in(c, g)`),
  sans qu'aucun générateur soit nommé ici. Les choix sont ceux d'un jeu de cartes battu et distribué
  — une permutation est le jeu, un arrangement ses k premières cartes, une combinaison leur ensemble
  — ; une classe rangée qui ne dit rien se fabrique d'un seul choix, le rang.
  `lever::conformance::check_choices(c)` parcourt toutes les suites de choix et compte.
- **Pas encore** : les involutions, les multiensembles, les compositions, les chemins de Dyck, les
  partitions d'un ensemble et d'un entier, chacune avec son type là où il en faut un.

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
nombres qui comptent : leur anneau, leurs noms, l'alias), S77 (les classes d'objets : le protocole,
les types, l'ordre, les deux formes d'un rang), S78 (la partie : ses opérations, leurs opérateurs et
leurs noms), S79 (un objet fabriqué à partir de choix ; les tirages uniformes).
