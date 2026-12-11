# `numbers` — constantes mathématiques nommées

> Traduction française de [`docs/numbers/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/numbers/README.md sha256:11571dd57543 -->

Niveau L2 (substrat). En-tête `<lever/numbers.hpp>`, cible CMake `lever::numbers` (il n'a besoin de
rien d'autre). Espace de noms `lever::numbers`. Exemple :
[`examples/numbers/constants.cpp`](../../examples/numbers/constants.cpp).

Les constantes de `<numbers>`, sous les mêmes noms, chacune un modèle de variable qui nomme son type :
e, log2e (log₂ e), log10e (log₁₀ e), pi, inv_pi (1/π), inv_sqrtpi (1/√π), ln2, ln10, sqrt2, sqrt3,
inv_sqrt3 (1/√3), phi (le nombre d'or).

```cpp
lever::numbers::pi_v<double>                     // l'arrondi correct de π : 0x1.921fb54442d18p+1
lever::numbers::pi_v<float>                      // en binary32
lever::numbers::pi_v<lever::certified<double>>   // l'encadrement le plus serré (avec <lever/certified.hpp>)
lever::numbers::pi_v<lever::real>                // π lui-même (avec <lever/real.hpp>)
```

- **Chaque type apporte sa valeur** (design/decisions.md S53) : `float` et `double` ici — l'arrondi
  correct au plus proche de la valeur exacte, irrationnelle donc jamais un point milieu, les valeurs de
  `<numbers>` vérifiées contre mpmath ; `certified<F>` dans `certified` (les deux voisins autour de la
  valeur) ; `lever::real` dans `real` (le nombre exact, évalué à la demande). Ainsi `pi_v<T>` marche
  dès que T est déclaré, sans autre en-tête ; `<lever/elementary.hpp>`, `<lever/certified.hpp>` et
  `<lever/real.hpp>` incluent celui-ci.
- **Arrondi une fois** : en double, `2 * pi_v<double> / 3` n'est pas l'arrondi correct de 2π/3 ;
  `static_cast<double>(2 * pi_v<real> / 3)` l'est.
- **Refusés** : un type entier ou `lever::rational` (les constantes sont irrationnelles), à la
  compilation.
- **La source de vérité** de chaque constante est son algorithme en précision arbitraire
  (`lever::real`) ; la table de `<lever/numbers/detail/table.hpp>` est générée par
  `tools/references/real.py` avec mpmath, et les tests vérifient que les deux s'accordent (charte §2.2).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S17 (les constantes), S53 (où vit chaque valeur).
