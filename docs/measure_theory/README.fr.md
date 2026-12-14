# `measure_theory` — des mesures sur la droite à masses exactes

> Traduction française de [`docs/measure_theory/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/measure_theory/README.md sha256:769ad1878495 -->

Strate M4, générique. En-tête `<lever/measure_theory>`, cible CMake `lever::measure_theory`.
Espace de noms `lever::measure_theory` (alias `meas`).
Exemple : [`examples/measure_theory/measures.cpp`](../../examples/measure_theory/measures.cpp).

Une mesure μ sur les boréliens de la droite (la droite réelle, ou ℤ pour un ordre discret) est
déterminée, quand elle est σ-finie, par ses valeurs sur les intervalles (théorème d'extension de
Carathéodory ; Folland, *Real Analysis*, 2e éd., 1999, §1.4–1.5). Une mesure de la bibliothèque est
donc donnée par μ(I) pour tout intervalle I de [`sets`](../sets/README.fr.md), écrit comme en
mathématiques.

```cpp
namespace meas = lever::measure_theory;
meas::lebesgue<rational>(sets::interval<rational>(0, rational(1, 3)))   // 1/3
auto const mu = rational(1, 2) * meas::lebesgue<rational> + meas::dirac(rational(0));   // ½λ + δ₀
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

`total_mass(μ)` est μ de la droite entière. Un type flottant n'est pas un corps : ses intervalles se
mesurent sur les rationnels qu'ils désignent.

## Constructions — `notions/measure_theory/constructions.hpp`

| Construction | Sens |
|---|---|
| `c * μ` | (cμ)(A) = c · μ(A), c ≥ 0 fini |
| `μ + ν` | (μ + ν)(A) = μ(A) + ν(A), mêmes points et mêmes masses |
| `restriction(μ, B)` | A ↦ μ(A ∩ B), B un intervalle |
| `pushforward(μ, affine_map<K>(a, b))` | la mesure image f#μ, A ↦ μ(f⁻¹(A)), f(x) = a·x + b, a ≠ 0 (`LEVER_PRE`) |

Une construction garde des copies de ses opérandes ; μ(A) coûte ce que coûtent ses opérandes, plus
O(1) opérations sur des intervalles et des masses.

## Conformité — `notions/measure_theory/conformance.hpp`

`lever::conformance::check_measure` vérifie μ(∅) = 0, la monotonie, l'additivité sur un intervalle
coupé et μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B) sur des échantillons ; chaque mesure de la bibliothèque
l'exécute. L'additivité dénombrable, un énoncé sur des limites, est démontrée pour chaque mesure dans
son en-tête, pas testée.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S20 (`sets` et `measure_theory`).
