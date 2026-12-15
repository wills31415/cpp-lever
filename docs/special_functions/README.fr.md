# `special_functions` — des fonctions spéciales à bornes publiées

> Traduction française de [`docs/special_functions/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/special_functions/README.md sha256:24fbb614ec4a -->

Strate M4. En-tête `<lever/special_functions>`, cible CMake `lever::special_functions` (elle utilise
`elementary_functions`). Exemple : [`examples/special_functions/normal_tail.cpp`](../../examples/special_functions/normal_tail.cpp).

Pour `float` et `double`, dans l'espace de noms `lever`, avec les noms de `<cmath>` quand il les a, de
Boost.Math sinon :

| Famille | Fonctions | En-tête |
|---|---|---|
| fonction d'erreur (DLMF 7) | `erf`, `erfc`, `erf_inv`, `erfc_inv` | `notions/special_functions/error_function.hpp` |
| fonction gamma (DLMF 5) | `tgamma`, `lgamma`, `digamma` | `notions/special_functions/gamma.hpp` |
| gamma incomplète (DLMF 8) | `gamma_p`, `gamma_q`, `gamma_p_inv`, `gamma_q_inv` | `notions/special_functions/incomplete_gamma.hpp` |
| fonctions bêta (DLMF 5.12, 8.17) | `beta`, `lbeta`, `ibeta`, `ibetac`, `ibeta_inv`, `ibetac_inv` | `notions/special_functions/beta.hpp` |
| Bessel modifiée (DLMF 10.25) | `cyl_bessel_i` | `notions/special_functions/bessel.hpp` |

## La garantie se demande

Aucune n'a encore de version correctement arrondie : chacune s'appelle avec **`lever::approximate`**
(design/decisions.md S27) :

```cpp
double p = lever::erfc(3.0, lever::approximate);   // à 0,51 ulp près
lever::erfc(3.0);                                  // refusé à la compilation : la référence est demandée
```

L'appel sans étiquette demande la référence (l'arrondi correct) ; c'est une surcharge supprimée dont
le message nomme la règle. Le jour où une fonction aura une version correctement arrondie, l'appel sans
étiquette la calculera, et le code étiqueté ne changera pas.

- **Borne** : une borne d'erreur directe en ulps de la valeur exacte — 0,51 ulp en `double`,
  (1/2 + 2⁻²⁸) ulp en `float` (le résultat `double` arrondi une fois) — mesurée contre mpmath sur les
  vecteurs de référence, non démontrée ; `lgamma` et `digamma` d'un argument négatif ne sont précises
  qu'en valeur absolue près de leurs zéros (2⁻⁵⁸), `lbeta` près de la courbe B(a, b) = 1 (2⁻⁷⁰).
- **Valeurs exceptionnelles** : l'annexe F de la norme C là où elle définit la fonction ; hors d'un
  domaine, NaN (chaque en-tête les liste) ; un argument NaN donne un NaN.
- **Reproductibilité** : les mêmes bits pour la même construction ; ailleurs le même résultat à la
  borne près.
- **Évaluation constante** : `constexpr` ; les fonctions incomplètes et I_ν peuvent demander des
  limites de pas relevées (leurs en-têtes disent combien).
- **Qualifier les appels** (`lever::erf`) : avec `using namespace lever`, `erf(2.0)` est ambigu avec
  `::erf` de `<math.h>`.

## Sur des familles (`notions/special_functions/pointwise.hpp`, dans `<lever/special_functions>`)

Chaque fonction appliquée point par point à toute famille qui définit le protocole `lever_map` de
`notions/core/pointwise.hpp` (design/decisions.md S53) — un tableau, une expression ou la notation
indicielle de [`mdarray`](../mdarray/README.fr.md) — avec l'étiquette comme sur les nombres :
`lever::erfc(x, lever::approximate)`, `r[i] = lever::gamma_p(a[i], x[i], lever::approximate)` (S35). Avec
les en-têtes des deux bibliothèques, dans n'importe quel ordre. Les foncteurs sont marqués approchés : une
variable aléatoire les refuse (son évaluation demande la référence, S48).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S15 (`special_functions`), S18 (fonctions incomplètes, I_ν),
S27 et S30 (`lever::approximate`).
