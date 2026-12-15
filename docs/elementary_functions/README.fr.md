# `elementary_functions` — des fonctions élémentaires correctement arrondies

> Traduction française de [`docs/elementary_functions/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/elementary_functions/README.md sha256:c82c86b35951 -->

Strate M4. En-tête `<lever/elementary_functions>`, cible CMake `lever::elementary_functions`.
Exemple : [`examples/elementary_functions/rounded.cpp`](../../examples/elementary_functions/rounded.cpp).

Les fonctions élémentaires pour `float` et `double`, avec les noms de `<cmath>`, dans l'espace de
noms `lever` :

| Famille | Fonctions |
|---|---|
| exponentielles et logarithmes | `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p` |
| puissances | `pow` |
| fonctions trigonométriques | `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2` |
| fonctions hyperboliques | `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh` |

- **Garantie** : chaque résultat est la valeur exacte **arrondie au plus proche, à égalité vers le
  pair** (méthode de Ziv : une phase rapide en double-double, une phase précise en virgule fixe
  multiprécision). Il est unique, donc donne les mêmes bits sur tous les compilateurs, toutes les
  plateformes et toutes les options, et à la compilation (charte R3).
- **Valeurs exceptionnelles** : IEEE 754 et l'annexe F de la norme C (exp(−∞) = +0, log(0) = −∞, le
  logarithme d'un négatif est NaN, asin et acos hors de [−1, 1] et acosh(x < 1) sont NaN,
  atanh(±1) = ±∞, un dépassement donne ±∞…).
- **Contrats** : larges, `noexcept`, `constexpr`.
- **Coût** (Apple Clang, `-O2`, x86-64 sans FMA) : exp 22 ns, log 17 ns, sin 32 ns, atan 30 ns,
  pow 69 ns par appel, contre 4 à 16 ns pour une libm qui n'est pas correctement arrondie.
- **Qualifier les appels** (`lever::exp`) : avec `using namespace lever`, `exp(2.0)` est ambigu avec
  `::exp` de `<math.h>`, qui n'est pas correctement arrondi — une erreur de compilation plutôt qu'un
  changement silencieux.

## Sur des familles — tableaux, variables aléatoires… (`notions/elementary_functions/pointwise.hpp`, dans `<lever/elementary_functions>`)

Chaque fonction appliquée point par point à toute famille qui définit le protocole `lever_map` de
`notions/core/pointwise.hpp` (design/decisions.md S53) — un tableau, une vue, une expression ou la
notation indicielle de [`mdarray`](../mdarray/README.fr.md), évalués dans l'unique boucle de
l'instruction (S35) ; une variable aléatoire de [`probability`](../probability/README.fr.md) (S48) ; un
type de l'utilisateur. Avec les en-têtes des deux bibliothèques, dans n'importe quel ordre, et aucun autre :

```cpp
a = lever::exp(x);    ≡    a[i] = lever::exp(x[i]);    ≡    a[i] = lever::exp(x)[i];
soft[i] = lever::exp(x[i]) / lever::sum[j](lever::exp(x[j]));
h[i, j] = lever::exp(-0.5 * (i + j));    // les axes comme valeurs
```

Une famille de l'utilisateur définit `lever_map(f, x)` (et `lever_map(f, x, c)` pour les fonctions
binaires), trouvé par la recherche dépendante des arguments, et reçoit toutes les fonctions d'un coup.

## Au-delà des flottants

- Sur les encadrements (`notions/elementary_functions/certified.hpp`, dans `<lever/elementary_functions>`) : les mêmes
  fonctions sur tout type du protocole des encadrements (`notions/core/enclosure.hpp`, S53 ;
  `lever::certified<F>` le déclare), encadrements arrondis vers l'extérieur, avec les en-têtes des deux
  bibliothèques dans n'importe quel ordre. Le résultat est construit par l'accès propre au type, jamais à
  partir de bornes de l'utilisateur (S14).
- Sur les réels : les mêmes fonctions viennent avec [`real`](../real/README.fr.md) lui-même
  (`<lever/real>`, S53) : leurs noyaux calculent sur ses boules et n'ont besoin de rien
  d'`elementary_functions`.
- Les constantes nommées (`lever::numbers::pi_v<T>`…) sont la bibliothèque [`numbers`](../numbers/README.fr.md),
  `<lever/numbers>`, inclus par `<lever/elementary_functions>` : chaque type de nombres apporte sa valeur
  (S53).
- Sur les nombres complexes sur double (`notions/elementary_functions/complex.hpp`, dans `<lever/elementary_functions>`) :
  tout type du protocole des nombres complexes (`notions/core/complex_number.hpp`, S53) —
  `lever::complex<double>` le déclare, `std::complex` non —, avec les en-têtes des deux bibliothèques dans
  n'importe quel ordre : `arg(z)` correctement arrondi (atan2), `abs(z)` correctement arrondi (S57 : une
  somme de carrés exacte, les milieux comparés exactement quand la phase rapide ne décide pas ; une hypoténuse pythagoricienne qui est un
  milieu va au pair),
  et `exp`, `log`, `sqrt`, les fonctions trigonométriques et hyperboliques et leurs réciproques
  (`sin` … `atanh`, tout `<complex>` du C) demandés avec `lever::approximate`, chaque partie dans sa borne
  mesurée contre mpmath (exp 3 ulps — 5 quand e^a déborde —, log 3, sqrt 3 ; sin, cos, sinh,
  cosh 3 — 5 au-delà de 709 —, tan, tanh 5, asin, acos, asinh, acosh 5, atan, atanh 3) ; les coupures,
  zéros signés et infinis de l'annexe G du C (`log(−1 ± 0i) = ±πi`, `sqrt(−4 ± 0i) = ±2i`,
  `asin(2 ± 0i) = π/2 ± 1,3169…i`). Et `pow(z, n)` pour un entier machine n
  (`notions/elementary_functions/complex_power.hpp`, S55) : chaque partie correctement arrondie, sans étiquette —
  les valeurs exactes exactes (i² = −1 + 0i), les milieux au pair ; `pow(z, w)` et `pow(z, x)` avec
  `lever::approximate`, chaque partie à 3 ulps plus 2^−64 (1 + |w log z|) |z^w| près. Sur float (S56),
  les mêmes fonctions, calculées sur double et arrondies une fois : à 1 ulp de float près, `arg` et
  `pow(z, n)` correctement arrondis.
- Sur les complexes à parties certifiées ou réelles calculables (`notions/elementary_functions/complex_formulas.hpp`,
  dans `<lever/elementary_functions>`, S58) : chaque fonction sans étiquette, par sa formule sur les parties —
  exacte sur `lever::real`, un encadrement sur `lever::certified<F>` ; les réciproques par leurs formules
  de définition (DLMF du NIST, §4.23, §4.37), la détermination principale sur les coupures.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S13 (`elementary_functions`), S14 (certifiés), S17 (réels), S49
(complexes).
