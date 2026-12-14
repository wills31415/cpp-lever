# `certified` — des réels connus par un encadrement

> Traduction française de [`docs/certified/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/certified/README.md sha256:91033428e364 -->

Strate M2. En-tête `<lever/certified>`, cible CMake `lever::certified` (elle utilise
`integer` et `rational`). Exemple : [`examples/certified/enclosures.cpp`](../../examples/certified/enclosures.cpp).

## `lever::certified<F>` — `notions/certified/certified.hpp`

Un réel connu par un encadrement [lower, upper] de flottants F (`float` ou `double`). Garantie
« certifiée » (charte §2.2) : chaque opération rend un encadrement qui contient le résultat exact de
l'opération sur tous les réels des encadrements de ses opérandes. Les bornes sont arrondies vers
l'extérieur par les arrondis dirigés de [`floating_point_arithmetic`](../floating_point_arithmetic/README.fr.md), jamais par le mode d'arrondi
du processeur : les mêmes bits partout, à la compilation aussi.

```cpp
certified<double> const x = 2, third = lever::rational(1, 3);   // des valeurs exactes
auto const z = sqrt(x) * third + 1/10_q;   // 1/10_q : son encadrement le plus serré
z.lower(); z.upper();                      // le nombre est entre les deux
static_cast<double>(z);                    // son arrondi correct, ou lever::undecidable
z < 1;                                     // lever::tribool
```

**Naissance à partir de valeurs exactes seulement** (charte §2.1) : entiers machine,
`lever::integer`, `lever::rational`, le `ratio` de compilation (`1/10_q`), implicitement (leur
encadrement le plus serré) ; un `float` ou un `double` explicitement (`certified<double>(0.1)` dit
quel nombre est visé) ; jamais à partir de bornes données par l'appelant. Une valeur flottante ne se
mélange jamais à une opération (refusé à la compilation : 0,1 n'est pas 1/10). `certified<float>` se
convertit en `certified<double>` implicitement et exactement, l'inverse explicitement (arrondi vers
l'extérieur).

| Opération | Garantie | Coût |
|---|---|---|
| `+ − × ÷`, `sqrt`, `abs`, `lever::min`, `lever::max` | l'encadrement le plus serré de l'image exacte des encadrements des opérandes | O(1) opérations flottantes |
| `< <= > >= == !=` | `lever::tribool` : tranché quand les encadrements le tranchent ; face à une valeur exacte, les bornes sont comparées exactement | O(1) ; O(taille) face à un rationnel |
| `static_cast<F>(x)` | l'arrondi correct quand tous les points de l'encadrement s'arrondissent pareil, sinon `lever::undecidable` | O(1) |
| `lower()`, `upper()`, `midpoint()`, `width()` | les bornes ; une valeur entre elles ; un majorant de upper − lower | O(1) |

- **Domaines** (charte §4.4) : un encadrement entièrement hors du domaine lève `lever::outside_domain`
  (1/[0, 0], √[−2, −1]) ; un encadrement à cheval sur son bord lève `lever::undecidable` (1/[−1, 1],
  √[−1, 4]). L'appelant écrit l'hypothèse quand il la connaît : `sqrt(lever::max(x, 0))`.
- **Valeurs exceptionnelles** : aucune. Les bornes ne sont jamais NaN ; après un dépassement, une
  borne peut être infinie.
- **La dépendance n'est pas suivie** : x − x contient 0 sans être le point 0. Donc `certified<F>` n'est
  pas un corps, et son égalité est à trois valeurs : copie et affectation sont régulières, `==` n'est
  pas un `bool` (charte §4.2).
- **Options du compilateur** (charte §4.1) : une région protégée, et chaque opération refuse de
  s'exécuter quand les sous-normaux sont mis à zéro.

`lever::min` et `lever::max` sont les objets de [`core`](../core/README.fr.md), qualifiés (pas trouvés par la recherche dépendante des arguments).

Les fonctions élémentaires s'appliquent aux nombres certifiés avec `<lever/elementary_functions>`, dans
n'importe quel ordre ([`elementary_functions`](../elementary_functions/README.fr.md)) : `certified<F>` déclare le protocole
des encadrements (`notions/core/enclosure.hpp`, S53), son accès réservé à la bibliothèque. Les
constantes nommées viennent avec cet en-tête : `lever::numbers::pi_v<certified<double>>`, l'encadrement
le plus serré.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S14 (`logic` et `certified`), S27 (les nombres
dont l'égalité n'est pas décidable).
