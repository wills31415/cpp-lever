# `elementary` — des fonctions élémentaires correctement arrondies

> Traduction française de [`docs/elementary/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/elementary/README.md sha256:7b1761c991ce -->

Niveau N3, strate M4. En-tête `<lever/elementary.hpp>`, cible CMake `lever::elementary`.
Exemple : [`examples/elementary/rounded.cpp`](../../examples/elementary/rounded.cpp).

Les fonctions élémentaires pour `float` et `double`, avec les noms de `<cmath>`, dans l'espace de
noms `lever` :

| Famille | Fonctions |
|---|---|
| exponentielles et logarithmes | `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p` |
| puissances | `pow` |
| fonctions trigonométriques | `sin`, `cos`, `tan`, `atan`, `atan2` |

- **Garantie** : chaque résultat est la valeur exacte **arrondie au plus proche, à égalité vers le
  pair** (méthode de Ziv : une phase rapide en double-double, une phase précise en virgule fixe
  multiprécision). Il est unique, donc donne les mêmes bits sur tous les compilateurs, toutes les
  plateformes et toutes les options, et à la compilation (charte R3).
- **Valeurs exceptionnelles** : IEEE 754 et l'annexe F de la norme C (exp(−∞) = +0, log(0) = −∞, le
  logarithme d'un négatif est NaN, un dépassement donne ±∞…).
- **Contrats** : larges, `noexcept`, `constexpr`.
- **Coût** (Apple Clang, `-O2`, x86-64 sans FMA) : exp 22 ns, log 17 ns, sin 32 ns, atan 30 ns,
  pow 69 ns par appel, contre 4 à 16 ns pour une libm qui n'est pas correctement arrondie.
- **Qualifier les appels** (`lever::exp`) : avec `using namespace lever`, `exp(2.0)` est ambigu avec
  `::exp` de `<math.h>`, qui n'est pas correctement arrondi — une erreur de compilation plutôt qu'un
  changement silencieux.

## Sur des tableaux — `<lever/elementary/mdarray.hpp>`

Chaque fonction appliquée point par point à un tableau, une vue, une expression ou la notation
indicielle — l'image d'une famille par la fonction, évaluée dans l'unique boucle de l'instruction
(design/decisions.md S35) :

```cpp
a = lever::exp(x);    ≡    a[i] = lever::exp(x[i]);    ≡    a[i] = lever::exp(x)[i];
soft[i] = lever::exp(x[i]) / lever::sum[j](lever::exp(x[j]));
h[i, j] = lever::exp(-0.5 * (i + j));    // les axes comme valeurs
```

Un en-tête à part, inclus volontairement : il tire [`mdarray`](../mdarray/README.fr.md).

## Au-delà des flottants, dans des en-têtes à part

- `<lever/elementary/certified.hpp>` : les mêmes fonctions sur les nombres certifiés (encadrements
  arrondis vers l'extérieur ; il tire `lever::rational`).
- `<lever/elementary/real.hpp>` : les mêmes fonctions sur les réels, et les constantes nommées comme
  réels.
- `<lever/elementary/constants.hpp>` : les constantes nommées de `<numbers>` sous les mêmes noms,
  dans `lever::numbers` (`pi_v<double>`, `e_v<float>`… : e, log2e, log10e, pi, inv_pi, inv_sqrtpi,
  ln2, ln10, sqrt2, sqrt3, inv_sqrt3, phi), correctement arrondies en `float` et `double`,
  l'encadrement le plus serré en nombres certifiés, la valeur exacte en réels.
- `<lever/elementary/complex.hpp>` : sur `lever::complex<double>`, `arg(z)` correctement arrondi (atan2),
  et `abs`, `exp`, `log`, `sqrt` demandés avec `lever::approximate`, chaque partie dans sa borne mesurée
  contre mpmath (abs 1,5 ulp, exp 3 — 5 quand e^a déborde —, log 3, sqrt 3) ; les coupures, zéros signés
  et infinis de l'annexe G du C (`log(−1 ± 0i) = ±πi`, `sqrt(−4 ± 0i) = ±2i`). Il tire `lever::rational`
  par `complex`.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S13 (`elementary`), S14 (certifiés), S17 (réels), S49
(complexes).
