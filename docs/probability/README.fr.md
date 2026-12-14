# `probability` — lois et variables aléatoires

> Traduction française de [`docs/probability/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/probability/README.md sha256:5190ef961f92 -->

Strate M5. En-tête `<lever/probability>`, cible CMake `lever::probability` (elle
utilise `random`). Espace de noms `lever::probability` (alias `proba`). Exemple : [`examples/probability/laws.cpp`](../../examples/probability/laws.cpp).

## Lois — `lever::probability::laws`

Une loi est une mesure de probabilité sur la droite (`notions/probability/law.hpp`) : elle a des
masses, une densité, une fonction de répartition, des quantiles et des moments, mais pas de valeur —
seules les variables aléatoires sont tirées.

| Loi | Sur | Types de nombres |
|---|---|---|
| `bernoulli`, `binomial`, `geometric`, `discrete_uniform` | ℤ | `double`, ou un corps exact (`lever::rational`) |
| `poisson` | ℤ | `double` |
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
```

- **Sur `double`**, chaque fonction a la garantie que publie son en-tête : les moments sont exacts ou
  correctement arrondis (la référence, appelée sans étiquette) ; les densités, fonctions de
  répartition, quantiles et entropies sont à une borne près (0,51 ou 1 ulp, mesurée contre mpmath) et
  se demandent avec **`lever::approximate`** — sans elle, une surcharge supprimée refuse l'appel et
  nomme la règle (design/decisions.md S27).
- **Sur un corps exact**, chaque fonction est exacte, et la loi est une mesure de
  [`measure_theory`](../measure_theory/README.fr.md) : `L(I)` est la probabilité exacte d'un
  intervalle, et les mélanges (`½·P + ½·Q`), restrictions et images s'appliquent.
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
double const p = proba::mean(A, g, 100000, lever::approximate);   // P(X > 0), par Monte-Carlo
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
- **`mean(X, g, n, lever::approximate)`** : l'estimation de Monte-Carlo sur les issues
  `g.substream(0)` à `g.substream(n − 1)`, sommées exactement et arrondies une fois, puis divisées par
  n : les mêmes bits dans tout ordre et sur tout nombre de fils (charte R1, R2). Pour un événement, elle
  estime P(A). Son erreur est statistique, O(σ/√n). Contrat étroit : n > 0.
- **Pas encore** : les probabilités exactes d'événements quand la loi les permet ; les tableaux de
  variables et les tableaux aléatoires (refusés : ce sont des familles sur positions × Ω) ; les
  fonctions spéciales sur les variables.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S23 (lois et variables), S24 (la famille gamma),
S27 et S31 (`lever::approximate`), S48 (les opérations des tableaux sur les variables).
