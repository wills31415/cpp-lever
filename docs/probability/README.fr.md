# `probability` — lois et variables aléatoires

> Traduction française de [`docs/probability/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/probability/README.md sha256:2da7daf1d896 -->

Strate M5. En-tête `<lever/probability>`, cible CMake `lever::probability` (elle
utilise `random`). Espace de noms `lever::probability` (alias `proba`). Exemples : [`examples/probability/laws.cpp`](../../examples/probability/laws.cpp),
[`events.cpp`](../../examples/probability/events.cpp), [`exact.cpp`](../../examples/probability/exact.cpp).

## Lois — `lever::probability::laws`

Une loi est une mesure de probabilité sur la droite (`notions/probability/law.hpp`) : elle a des
masses, une densité, une fonction de répartition, des quantiles et des moments, mais pas de valeur —
seules les variables aléatoires sont tirées.

| Loi | Sur | Types de nombres |
|---|---|---|
| `bernoulli`, `binomial`, `geometric`, `discrete_uniform` | ℤ | `double`, ou un corps exact (`lever::rational`) |
| `poisson` | ℤ | `double` |
| `hypergeometric`, `negative_binomial`, `beta_binomial`, `categorical` | ℤ | un corps exact (sur `double` : pas encore) |
| `uniform` | ℝ | `double`, ou un corps exact |
| `exponential`, `normal` | ℝ | `double` |
| `gamma`, `chi_squared`, `beta`, `student_t`, `fisher_f` | ℝ | `double` |

```cpp
namespace laws = lever::probability::laws;
laws::normal const N({.mean = 1, .stddev = 2});
N.variance();                          // la référence : correctement arrondie
N.cdf(3.0, lever::approximate);        // à 0,51 ulp près
laws::binomial<lever::rational> const B({.trials = 10, .p = lever::rational(1, 3)});
B.pmf(3) == lever::rational(15360, 59049);   // exact
laws::hypergeometric<lever::rational> const H({.population = 52, .marked = 13, .draws = 5});
H.cdf(2) == lever::rational(30229, 33320);   // au plus deux cœurs dans une main de cinq cartes
laws::categorical<lever::rational> const urn({.weights = {3, 5, 2}});   // 3 boules rouges, 5 bleues, 2 vertes
urn.pmf(1) == lever::rational(1, 2);         // une boule bleue
```

- **Sur `double`**, chaque fonction a la garantie que publie son en-tête : les moments sont exacts ou
  correctement arrondis (la référence, appelée sans étiquette) ; les densités, fonctions de
  répartition, quantiles et entropies sont à une borne près (0,51 ou 1 ulp, mesurée contre mpmath) et
  se demandent avec **`lever::approximate`** — sans elle, une surcharge supprimée refuse l'appel et
  nomme la règle (design/decisions.md S27).
- **Sur un corps exact**, chaque fonction est exacte, et la loi est une mesure de
  [`measure_theory`](../measure_theory/README.fr.md) : `L(I)` est la probabilité exacte d'un
  intervalle, et les mélanges (`½·P + ½·Q`), restrictions et images s'appliquent.
- **Les paramètres sont nommés par des mots**, comme `{.trials = 10, .p = …}`. La loi catégorielle
  sur {0, …, k − 1} prend ses probabilités, `{.probabilities = {…}}` (de somme 1 : une autre somme
  est refusée, jamais normalisée), ou des poids auxquels elle est proportionnelle,
  `{.weights = {3, 5, 2}}` (S87).
- **Une loi est une mesure de probabilité** (S86). Sur un corps exact, toute mesure de
  `measure_theory` sur la droite de masse totale 1 est une loi :
  - un mélange `⅓·P + ⅔·Q` ;
  - une convolution `meas::convolution(P, Q)` ;
  - la loi conditionnelle `proba::conditional(P, B)`, P(· ∩ B)/P(B), qui est P tronquée à B.

  On en fait une variable. Sur ℤ, elle se tire exactement par inversion de ses masses (O(log |k|)
  masses), et ses événements ont des probabilités exactes. Ses moments sont ceux que son type donne :
  une construction n'en a pas encore, donc `expectation` la refuse. Une mesure dont la masse totale
  n'est pas 1 est refusée à la création de la variable (contrat étroit).

  ```cpp
  proba::variable const S(omega, meas::convolution(die, die));                     // la somme de deux dés
  proba::probability(lever::equal(S, 7));                                           // 1/6
  proba::variable const M(omega, lever::rational(1, 3) * loaded + lever::rational(2, 3) * die);
  proba::variable const T(omega, proba::conditional(G, sets::interval<std::int64_t>(3, sets::infinity)));
  ```
- Toute fonction accepte aussi l'étiquette (une référence, ou une fonction exacte, répond avec
  elle-même), si bien que le code générique écrit `law.cdf(x, lever::approximate)` pour toute loi.
- Contrats : les paramètres (σ > 0, 0 ≤ p ≤ 1…) et les arguments des quantiles sont des contrats
  étroits (`LEVER_PRE`) ; un argument NaN donne un NaN. Chaque en-tête donne les coûts.

## Variables aléatoires — `notions/probability/variable.hpp`

```cpp
namespace proba = lever::probability;
proba::space omega;                                    // (Ω, F, P)
proba::variable const X(omega, N);                     // un nouveau facteur indépendant de Ω
proba::variable const Y(omega, laws::gamma({.shape = 2.5, .rate = 2}));
lever::generators::philox4x64 g(2026);
X(g);                                                 // l'arrondi correct d'un tirage exact
Y(g, lever::approximate);                             // Y n'a pas de tirage exact : demandé
auto const w = proba::outcome(omega, g);
(X - X)(w) == 0;  (X + Y)(w, lever::approximate);     // une seule valeur de X en ω, partout
```

- **L'espace** numérote ses variables dans l'ordre de leur création ; une issue ω lit deux mots du
  générateur, et chaque variable tire de son propre flux à compteur en ω : une valeur ne dépend que de
  (ω, identité) — la même à chaque occurrence, sur n'importe quel nombre de fils (charte R2).
- **Tirages** : `X(g)` tire exactement — la valeur est l'arrondi correct d'une valeur tirée exactement
  de la loi — et ne compile pas quand la loi n'a pas de tirage exact ; `X(g, lever::approximate)`
  utilise l'algorithme approché de la loi (ou l'exact). Tirages exacts : Bernoulli, la loi uniforme
  discrète, les lois normale et exponentielle, toute loi sur un corps exact ; approchés : binomiale,
  géométrique et uniforme sur `double`, Poisson, la famille gamma.
- **Expressions** : `X + Y`, `X − Y`, `X · Y`, `−X`, avec des constantes ; `/` pour les valeurs
  flottantes. Évaluées en une issue sur les valeurs des variables.

## Les opérations des tableaux sur les variables — `notions/probability/functions.hpp`

Une variable aléatoire est une famille indexée par les issues ω ∈ Ω, comme un tableau est une famille
indexée par des positions : les mêmes opérations s'appliquent, chaque famille les évaluant à sa façon
(S48).

```cpp
auto const Z = lever::exp(X) / (1.0 + lever::exp(X));      // les fonctions d'elementary, en chaque ω
auto const A = X > 0.0;                                     // un événement : une variable de booléens
auto const E = (B >= 3) && !(B > 5);                        // ∩, ∪, complémentaire
auto const F = lever::equal(B, 3);                          // l'événement {B = 3}
auto const Y = lever::where(A, X, 0.0);                     // max(X, 0)
auto const D = lever::cast<double>(B);                      // static_cast des valeurs
double const p = proba::probability(A, g, 100000, lever::approximate);   // P(X > 0), par Monte-Carlo
```

- **Fonctions** : `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p`, `sin`, `cos`, `tan`, `atan` ;
  `atan2` et `pow` de deux variables ou avec une constante ; sur des variables à valeurs flottantes,
  chaque valeur correctement arrondie comme sur les nombres. Une variable définit le protocole
  `lever_map` de `notions/core/pointwise.hpp` (S53), si bien que toute fonction d'`elementary_functions` s'y
  applique ; les fonctions spéciales, approchées, sont refusées (leur étiquette ne pourrait pas
  atteindre l'évaluation).
- **Événements** : `<`, `<=`, `>`, `>=` donnent des événements, combinés par `&&`, `||`, `!` ; les
  événements {X = Y} et {X ≠ Y} sont nommés, `lever::equal(X, Y)` et `lever::not_equal(X, Y)`, Y une
  variable ou une constante ; `==` reste l'identité de deux variables (la même application, un
  `bool`), comme `==` de deux tableaux est leur égalité : `B == 3` est donc refusé.
- **`where(A, X, Y)`**, X ou Y une constante ; **`lever::cast<T>(X)`**.
- **Pas encore** : les tableaux de variables et les tableaux aléatoires (refusés : ce sont des
  familles sur positions × Ω) ; les fonctions spéciales sur les variables.

## Probabilité et espérance — `notions/probability/expectation.hpp`

Quatre objets de `lever::probability`, nommés par des mots entiers : `probability`, `expectation`,
`variance`, `covariance`. La notation du tableau noir tient en une ligne de votre code par objet,
comme l'alias d'un espace de noms :

```cpp
constexpr auto const& P = proba::probability;
constexpr auto const& E = proba::expectation;
constexpr auto const& Var = proba::variance;
constexpr auto const& Cov = proba::covariance;

proba::variable const X(omega, laws::binomial<lever::rational>({.trials = 10, .p = lever::rational(1, 3)}));
proba::variable const Y(omega, laws::geometric<lever::rational>({.p = lever::rational(1, 2)}));
P(X > 2 && Y <= 1);                          // exacte : P(X > 2) · P(Y ≤ 1), un rationnel
P(lever::equal(X, 0) || !(3 > Y));           // des constantes de part et d'autre
E(X);  Var(X);  Cov(X, Y);  Cov(X, X);       // 10/3, 20/9, 0, 20/9
P(X > 2, g, 100000, lever::approximate);     // estimée par Monte-Carlo
E(X * Y, g, 100000, lever::approximate);
```

La bibliothèque ne définit pas elle-même `P` ni `E` : `P` est le type des nombres des lois (leur
paramètre de modèle), et les modèles nomment couramment leurs paramètres `P` et `E`.

- **`probability(A)`, exacte**, quand A compare des variables de lois exactes (sur un corps comme
  `lever::rational`) à des constantes — `X < c`, `c <= X`, `lever::equal(X, c)`… —, jointes par `&&`,
  `||` et `!`. Les variables d'un espace sont indépendantes : la droite de chacune est coupée à ses
  constantes en points et en intervalles ouverts, sur lesquels chaque comparaison garde sa valeur de
  vérité, et P(A) somme les produits des masses des morceaux où A est vrai ; elle s'arrête dès que les
  morceaux choisis décident A, et saute les morceaux de masse 0. Au plus Π (2kⱼ + 1) produits, kⱼ le
  nombre de constantes distinctes de la j-ième variable. Tout autre événement (une loi sur `double`,
  `X < Y`, `X + Y > 2`) est refusé à la compilation, la surcharge supprimée nommant la règle, et
  s'estime.
- **`expectation(X)`, `variance(X)`** d'une variable : la moyenne et la variance de sa loi, telles que
  la loi les donne (exactes sur un corps exact, la référence sur `double`). **`covariance(X, Y)`** :
  Var(X) quand X et Y sont une même variable, 0 sinon. Les moments d'une expression (E[X · Y],
  Var(X + Y)) viendront avec la loi d'une expression.
- **`probability(A, g, n, lever::approximate)`, `expectation(X, g, n, lever::approximate)`** :
  l'estimation de Monte-Carlo sur les issues `g.substream(0)` à `g.substream(n − 1)`, sommées
  exactement et arrondies une fois, puis divisées par n : les mêmes bits dans tout ordre et sur tout
  nombre de fils (charte R1, R2). Son erreur est statistique, O(σ/√n). Contrat étroit : n > 0.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S23 (lois et variables), S24 (la famille gamma),
S27 et S31 (`lever::approximate`), S48 (les opérations des tableaux sur les variables), S84 (probabilité
et espérance), S85 et S87 (les lois discrètes exactes), S86 (une loi est une mesure de probabilité).
