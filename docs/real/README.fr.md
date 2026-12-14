# `real` — les réels calculables

> Traduction française de [`docs/real/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/real/README.md sha256:b235e988c5c4 -->

Strate M2. En-tête `<lever/real>`, cible CMake `lever::real` (elle utilise `integer`,
`rational` et `certified`). Exemple : [`examples/real/exact_reals.cpp`](../../examples/real/exact_reals.cpp).

## `lever::real` — `notions/real/real.hpp`

Un réel gardé comme le graphe de son calcul (des nœuds partagés et immuables), évalué à la demande,
comme une boule qui encadre sa valeur, à précision croissante (64, 128, …, 16 384 bits). **Aucune
opération n'arrondit** : lire un réel comme un `double` donne l'arrondi correct de l'expression
entière, une seule fois, à la fin (la stratégie de Ziv sur le graphe entier).

```cpp
using lever::real;
real const two = 2;
real const y = sqrt(two) * sqrt(two) - 2;    // rien n'est calculé : un graphe
static_cast<double>(sqrt(two));              // l'arrondi correct de √2
lever::certified<double>(sqrt(two));         // son encadrement le plus serré
sqrt(two) < 3/2_q;                           // lever::tribool : tranché (vrai)
y == 0;                                      // indécis : l'égalité des réels n'est pas décidable
```

- **Opérations** : `+ − × ÷`, `sqrt`, `abs`, puissances entières, comparaisons à trois valeurs
  (`lever::tribool`), l'arrondi correct vers `float` et `double`, et l'encadrement certifié le plus
  serré. Les fonctions élémentaires sur les réels (`lever::exp(x)`…, `notions/real/functions.hpp`) et
  les constantes nommées comme réels (`lever::numbers::pi_v<real>`) viennent avec `<lever/real>`
  lui-même (S53) : leurs noyaux calculent sur les boules de `real` et n'ont besoin de rien
  d'`elementary_functions`. Toutes les fonctions d'`elementary_functions` y sont ; `asin`, `acos` et les fonctions
  hyperboliques sont leurs définitions par `exp`, `log`, `sqrt` et `atan2`, exactes comme le reste
  (une lecture paie une compensation, comme `asinh` loin sous 0, des bits qu'il lui faut).
- **Garantie « exacte »** (charte §2.2) : chaque lecture est l'arrondi correct (au plus proche, à
  égalité vers le pair) de la valeur exacte, ou `lever::undecidable` ; chaque comparaison n'est vraie
  ou fausse que si c'est prouvé.
- **Décidabilité** (Richardson, 1968) : l'égalité, et l'arrondi correct d'un milieu exact, ne sont
  pas décidables en général ; ils sont tranchés quand les boules les tranchent — toujours pour les
  graphes exacts (entiers, valeurs dyadiques, leurs sommes, différences, produits, racines carrées
  exactes : √4 == 2). Au plafond de précision, une lecture lève `lever::undecidable` et une
  comparaison rend `lever::undecided`. Un zéro se lit +0 ; −0 seulement pour une valeur certainement
  négative.
- **Mélanges** : les entiers machine, `integer`, `rational` et `ratio` se convertissent
  implicitement et sans perte (ℤ ⊂ ℚ ⊂ ℝ) ; une valeur flottante ne se mélange jamais (refusé à la
  compilation) ; `real(x)` prend la valeur exacte d'un flottant x fini. Avec un `certified<F>`, le
  résultat est certifié.
- **Domaines** : une division par un zéro exact, ou la racine carrée d'un réel certainement négatif,
  lève `lever::outside_domain` à la lecture ; une valeur à cheval sur le bord jusqu'au plafond rend la
  lecture `lever::undecidable`.
- **Coûts** : construire coûte un nœud (une allocation) par opération. Une lecture évalue le graphe à
  des niveaux croissants jusqu'à trancher, chaque nœud au plus une fois par niveau : + − × de O(p) à
  O(p²) opérations sur des mots à p bits, ÷ et √ O(p²) ; une lecture tranchée au premier niveau coûte
  quelques microsecondes. Lire des réels égaux (une comparaison indécise) évalue tous les niveaux,
  jusqu'à 16 384 bits.
- **Fils d'exécution** : comme les types de la bibliothèque standard — des opérations `const`
  concurrentes n'ont besoin d'aucune synchronisation, même sur des réels qui partagent des nœuds ; un
  résultat ne dépend jamais de l'ordre des lectures.
- **Limites déclarées** : l'évaluation est récursive le long du graphe (un graphe profond de millions
  de nœuds peut épuiser la pile à la lecture) ; les exposants restent dans ±2⁶⁰.
- L'égalité est à trois valeurs : copie et affectation sont régulières, `==` n'est pas un `bool`
  (charte §4.2).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S17 (`real`), S27 (les nombres dont l'égalité
n'est pas décidable).
