# `logic` — la vérité qu'on ne peut pas toujours trancher

> Traduction française de [`docs/logic/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/logic/README.md sha256:8d2064c8ed15 -->

Niveau L1, strate M0. En-tête `<lever/logic.hpp>`, cible CMake `lever::logic`.
Exemple : [`examples/logic/three_valued.cpp`](../../examples/logic/three_valued.cpp).

Une comparaison qu'on ne peut trancher le dit (charte §2.1). Deux encadrements [1, 3] et [2, 4] de
réels ne disent pas si le premier nombre est inférieur au second ; [1, 2] et [3, 4] le disent.

## `lever::tribool` — `<lever/logic/tribool.hpp>`

Le résultat d'une question qu'on ne peut pas toujours trancher : `true`, `false` ou `lever::undecided`.

| Opération | Sens | Coût |
|---|---|---|
| `tribool t = true;` · `t = lever::undecided;` | depuis un `bool`, ou la troisième valeur ; `tribool()` vaut `false` | O(1), `constexpr` |
| `t.is_true()`, `t.is_false()`, `t.is_undecided()` | quelle valeur c'est | O(1), `noexcept` |
| `!t`, `a && b`, `a \|\| b` | la logique forte à trois valeurs de Kleene (1952, §64) : faux ∧ indécis = faux, vrai ∨ indécis = vrai, ¬indécis = indécis ; avec des opérandes `bool` aussi | O(1), `noexcept` |
| `if (t)` | conversion explicite en `bool` : la valeur si elle est tranchée, **lève `lever::undecidable`** si elle est indécise | O(1) |
| `a == b` | compare les valeurs elles-mêmes (`t == lever::undecided`), pas leur vérité : `tribool` est régulier | O(1), `noexcept` |

Les `&&` et `||` surchargés évaluent leurs deux opérandes (pas de court-circuit). La conversion en
`bool` est explicite : elle n'a lieu que dans une condition, et ne choisit jamais de branche pour une
valeur indécise.

Un tribool est le verdict d'un calcul rigoureux : vrai est prouvé, faux est réfuté, indécis l'est à
la précision du calcul.

## `lever::undecidable` — `<lever/logic/undecidable.hpp>`

L'exception levée quand un résultat non tranché est utilisé comme s'il l'était : un tribool indécis lu
comme un `bool`, une opération dont l'argument peut sortir de son domaine (la racine carrée d'un
nombre dont on sait seulement qu'il est dans [−1, 4]), l'arrondi correct d'un nombre connu trop
grossièrement. Elle signale une limite du calcul, ni une erreur de l'appelant ni une valeur absente
d'un type.

Elle dérive directement de `std::exception`, pas de `lever::outside_domain` : un résultat hors du domaine
d'une opération et un résultat non tranché sont distincts, et un `catch` ne doit pas prendre l'un
pour l'autre.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S14 (`logic` et `certified`).
