# `measure_theory` — des mesures à masses exactes, sur la droite et sur des produits

> Traduction française de [`docs/measure_theory/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/measure_theory/README.md sha256:5e176edcc90b -->

Strate M4, générique. En-tête `<lever/measure_theory>`, cible CMake `lever::measure_theory`.
Espace de noms `lever::measure_theory` (alias `meas`).
Exemples : [`examples/measure_theory/measures.cpp`](../../examples/measure_theory/measures.cpp),
[`examples/measure_theory/products.cpp`](../../examples/measure_theory/products.cpp),
[`examples/measure_theory/convolution.cpp`](../../examples/measure_theory/convolution.cpp).

Une mesure μ est donnée sur un **semi-anneau d'ensembles** — les intervalles de la droite (la droite
réelle, ou ℤ pour un ordre discret), les produits d'intervalles de ℝⁿ, les rectangles d'un produit —
et se prolonge à partir de lui d'une seule façon, quand elle est σ-finie, à la tribu que le
semi-anneau engendre (théorème d'extension de Carathéodory ; Folland, *Real Analysis*, 2e éd., 1999,
§1.4–1.5). Une mesure de la bibliothèque est donc donnée par μ(A) pour tout ensemble A de sa famille,
un ensemble de [`sets`](../sets/README.fr.md), écrit comme en mathématiques.

```cpp
namespace meas = lever::measure_theory;
meas::lebesgue<rational>(sets::interval<rational>(0, rational(1, 3)))   // 1/3
auto const mu = rational(1, 2) * meas::lebesgue<rational> + meas::dirac(rational(0));   // ½λ + δ₀
auto const area = meas::product(meas::lebesgue<rational>, meas::lebesgue<rational>);    // λ ⊗ λ
area(sets::product(sets::interval<rational>(0, 2), sets::interval<rational>(0, 3)))     // 6
```

Un type est une mesure (le concept `meas::measure`) quand il nomme le type des ensembles qu'il
mesure (`set_type`, un `sets::semiring_of_sets`) et l'anneau de ses masses (`mass_type`), et que μ(A)
rend un `extended_nonnegative<mass_type>` — pour A un ensemble de la famille, et pour A une réunion
finie de ceux-ci (`sets::finite_union`). Une mesure sur la droite nomme aussi le type de ses points
(`value_type`).

**Une mesure mesure les réunions finies de ses ensembles**, comme en mathématiques : une fonction
additive sur un semi-anneau se prolonge d'une seule façon à l'anneau de ses réunions finies,
μ(A₁ ⊔ … ⊔ Aₖ) = μ(A₁) + … + μ(Aₖ).

```cpp
meas::lebesgue<rational>(sets::interval<rational>(0, 1) | sets::interval<rational>(2, 3))   // 2
area(rectangle | other) + area(rectangle & other) == area(rectangle) + area(other)         // vrai
```

Ce prolongement est écrit une seule fois, dans `meas::additive_extension`, dont dérive chaque mesure
de la bibliothèque ; une mesure de l'utilisateur fait de même, en une ligne :

```cpp
struct my_measure : meas::additive_extension {
    using set_type = …;  using mass_type = …;
    using meas::additive_extension::operator();         // μ d'une réunion finie
    meas::extended_nonnegative<mass_type> operator()(set_type const& set) const;   // μ d'un ensemble
};
```

## Masses — `extended_nonnegative<K>` (`notions/measure_theory/extended.hpp`)

[0, +∞] sur un anneau commutatif exact et totalement ordonné K (`rational`, `integer` ; jamais un
entier machine, qui déborde, ni un type flottant, qui arrondit). L'arithmétique de la théorie de la
mesure (Rudin, *Real and Complex Analysis*, 3e éd., §1.22) : x + ∞ = ∞, x · ∞ = ∞ pour x > 0,
0 · ∞ = 0 ; pas de soustraction. Contrats : une valeur est positive ou nulle, `value()` exige une
valeur finie (`LEVER_PRE`).

## Mesures — `notions/measure_theory/measures.hpp`

| Mesure | μ(I) |
|---|---|
| `lebesgue<K>` (λ, K un corps ordonné) | la longueur sup I − inf I d'un intervalle borné, +∞ pour un non borné, 0 pour ∅ |
| `counting_measure<Z, K = Z>` (Z un type d'entiers) | le nombre d'entiers dans I, +∞ s'il n'est pas borné, une valeur de l'anneau exact K (`counting_measure<int, lever::integer>` compte les ints exactement ; `counting_measure<int>` est refusé) |
| `dirac(x)`, `dirac_measure<T, K = T>` (δₓ) | 1 si x ∈ I, 0 sinon ; x un point de la droite (ni NaN ni ±∞ : `LEVER_PRE`) |

`total_mass(μ)` est μ de l'espace entier (la droite ; un produit de droites). Un type flottant n'est pas un corps : ses intervalles se
mesurent sur les rationnels qu'ils désignent.

## Constructions — `notions/measure_theory/constructions.hpp`

| Construction | Sens |
|---|---|
| `c * μ` | (cμ)(A) = c · μ(A), c ≥ 0 fini |
| `μ + ν` | (μ + ν)(A) = μ(A) + ν(A), mêmes points et mêmes masses |
| `restriction(μ, B)` | A ↦ μ(A ∩ B), B un ensemble de la famille de μ |
| `pushforward(μ, affine_map<K>(a, b))` | la mesure image f#μ, A ↦ μ(f⁻¹(A)), f(x) = a·x + b, a ≠ 0 (`LEVER_PRE`) |

`c * μ`, `μ + ν` et `restriction` valent pour une mesure sur n'importe quelle famille d'ensembles ;
`pushforward` est pour la droite. Une construction garde des copies de ses opérandes ; μ(A) coûte ce
que coûtent ses opérandes, plus O(1) opérations sur des ensembles et des masses.

## La mesure produit — `notions/measure_theory/product.hpp`

`product(μ, ν, …)` est μ ⊗ ν ⊗ …, la mesure sur le produit des espaces dont la valeur sur un produit
d'ensembles est le produit des mesures des facteurs — ce qui la détermine ; `power<n>(μ)` est μ^⊗n.

```cpp
auto const area = meas::product(meas::lebesgue<rational>, meas::lebesgue<rational>);   // λ ⊗ λ
area(sets::product(sets::interval<rational>(0, 2), sets::interval<rational>(0, 3)));   // 6
auto const volume = meas::power<3>(meas::lebesgue<rational>);                          // λ³
meas::product(P, Q);                    // pour des lois exactes : la loi jointe de deux variables indépendantes
```

Une seule notion, comme pour les ensembles :

- **La puissance est un produit** : `power<n>(μ)` mesure ce que mesure `product(μ, …, μ)`, avec les
  mêmes masses.
- **Le produit est associatif** : un facteur qui est lui-même un produit est fondu dans la liste, et
  le produit d'une seule mesure est cette mesure.
- **Un produit d'ensembles se mesure quelle que soit son écriture** : `sets::product(a, b, c)` ou
  `sets::power<3>(a)`.
- **0 · ∞ = 0** : un ensemble qu'un facteur ne voit pas n'a pas de masse, quels que soient les
  autres — (λ ⊗ δ₀)(ℝ × {1}) = 0.

Les facteurs sont des mesures de même anneau de masses, chacune sur sa propre famille : λ ⊗ (la mesure
de comptage de ℤ) mesure les parties I × J de ℚ × ℤ. Les autres constructions s'appliquent à un
produit : `c * (μ ⊗ ν)`, une somme de produits, la restriction à un rectangle (le produit des
restrictions).

- **Pas encore** : les marginales et les images d'un produit (les projections).

## La convolution — `notions/measure_theory/convolution.hpp`

`convolution(μ, ν)` est μ ∗ ν, l'image de μ ⊗ ν par (x, y) ↦ x + y : pour des lois, la loi de X + Y pour
X et Y indépendantes.

```cpp
auto const two_dice = meas::convolution(die, die);     // la loi de la somme de deux dés
two_dice(sets::interval<std::int64_t>(7, 7));           // 1/6, exactement
meas::convolution(binomial, geometric);                // la loi de B + G
meas::convolution(mu, meas::dirac(rational(1, 2)));    // μ décalée de 1/2
```

L'ensemble {(x, y) : x + y ∈ A} n'est pas un rectangle : les masses de μ ⊗ ν sur les rectangles ne le
donnent pas en général. Deux cas sont exacts :

- **Sur ℤ**, pour des mesures finies dont le support est minoré — les lois discrètes exactes
  (Bernoulli, binomiale, géométrique, uniforme discrète), les sommes finies de masses de Dirac et de
  mesures de comptage restreintes à des intervalles bornés, et leurs convolutions :
  (μ ∗ ν)(A) = Σᵢ μ({i}) ν(A − i), une somme finie quand A est majoré, et μ(ℤ) ν(ℤ) moins la masse du
  complémentaire sinon. Le plus petit point de chaque support est trouvé à la construction, à partir
  de 0 vers l'extérieur. Une mesure infinie est refusée (`lever::outside_domain`).
- **Sur la droite, avec une masse de Dirac** : μ ∗ δₐ est μ décalée de a, son image par x ↦ x + a.

Coûts : (μ ∗ ν)([a, b]) demande b − l + 1 masses de points de μ et autant de masses d'intervalles de ν,
l la somme des plus petits points des supports.

- **Pas encore** : la convolution de mesures à densité sur la droite (λ restreinte à un intervalle,
  la loi uniforme) : les densités polynomiales par morceaux sont stables par convolution et exactes
  sur ℚ, et viendront avec une notion de densité.

## Conformité — `notions/measure_theory/conformance.hpp`

`lever::conformance::check_measure(μ, draw_set)` vérifie, sur n'importe quelle famille d'ensembles,
μ(∅) = 0, la monotonie, l'additivité — μ(A) = μ(A ∩ B) + la somme des μ des morceaux de A ∖ B, une
différence étant un nombre fini d'ensembles disjoints de la famille — et la mesure des réunions
finies : μ(A ∖ B) + μ(A ∩ B) = μ(A), μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B) ;
`check_measure(μ, draw_interval, draw_point)` ajoute, sur la droite, l'additivité sur un intervalle
coupé en un point. Chaque mesure de la
bibliothèque l'exécute. L'additivité dénombrable, un énoncé sur des limites, est démontrée pour chaque mesure dans
son en-tête, pas testée.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S20 (`sets` et `measure_theory`), S80 (une mesure est
définie sur une famille d'ensembles), S81 (la mesure produit), S82 (la
mesure d'une réunion finie), S83 (la convolution).
