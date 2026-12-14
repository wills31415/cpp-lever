# `modular` — ℤ/nℤ et les corps premiers

> Traduction française de [`docs/modular/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/modular/README.md sha256:5bc7c726e41b -->

Niveau L3, strate M2. En-tête `<lever/modular.hpp>`, cible CMake `lever::modular` (elle utilise
`integer`). Exemple : [`examples/modular/congruences.cpp`](../../examples/modular/congruences.cpp).

## `lever::modular<n>` — `<lever/modular/modular.hpp>`

Les entiers modulo n, pour un module 1 ≤ n < 2⁶⁴ connu à la compilation. Exact, régulier, `constexpr`,
un mot. Un **corps** (`lever::field<lever::modular<7>>`) quand n est premier, décidé à la compilation
par `lever::is_prime` ; un **anneau commutatif** sinon (`lever::modular<12>`) ; `lever::modular<1>` est
l'anneau nul, où 0 = 1.

```cpp
lever::modular<7> const a = 3, b = 5;
a * b == 1 && 1 / a == 5 && pow(a, 6) == 1;         // 𝔽₇, Fermat
lever::modular<12> const c = -1;                    // 11 : le résidu de −1
is_unit(c) && !is_unit(lever::modular<12>(4));      // 4 partage le facteur 2 avec 12
lever::modular<1'000'000'007> d = pow(lever::integer(10), 30);   // un grand entier, réduit
```

| Opération | Coût |
|---|---|
| `+`, `−`, `−` unaire, `==` | O(1) |
| `·` | O(1) : un mot quand n ≤ 2³², sinon un double mot réduit par une division |
| `/` (corps seulement), `inverse(a)`, `is_unit(a)` | O(log n) produits (Euclide étendu) |
| `pow(a, k)`, pour tout entier machine k | O(log \|k\|) produits |
| `modular<n>(x)` pour un `lever::integer` x de m mots | O(m) |

- **Le représentant** est dans [0, n) (`a.value()`) : `==` est l'égalité de ℤ/nℤ. Il n'y a pas
  d'ordre : ℤ/nℤ n'est pas un anneau ordonné.
- **Conversions** : l'application canonique ℤ → ℤ/nℤ. Les entiers machine et `lever::integer` se
  convertissent implicitement et se mêlent à toute opération (`a + 1`, `a == 1`) ; une valeur négative
  a son résidu (−1 donne n − 1). Les flottants ne se mêlent jamais (refusé à la compilation).
- **Erreurs** (charte §4.4, cas 3) : `/` n'existe que dans un corps ; diviser par zéro, ou inverser un
  résidu qui n'est pas inversible, lève `lever::outside_domain` ; une puissance négative demande un
  inversible. Tous les contrats sont larges.
- **Compositions** (S36) : `lever::vector<lever::modular<7>, 3>` est un espace vectoriel sur 𝔽₇ ; les
  polynômes et les complexes sur `modular` viendront avec leurs bibliothèques.

## `lever::is_prime` — `<lever/modular/prime.hpp>`

Si un nombre inférieur à 2⁶⁴ est premier, décidé exactement, `constexpr` : le test de Miller–Rabin
avec les douze bases premières de 2 à 37, qu'aucun nombre composé inférieur à 3,3 · 10²⁴ ne passe
(Sorenson et Webster, *Math. Comp.* 86, 2017). Au plus douze exponentiations modulaires.

## `lever::crt` — `<lever/modular/crt.hpp>`

Le théorème des restes chinois sur `lever::integer` : un système x ≡ rᵢ (mod nᵢ) n'a pas de solution,
ou une classe modulo ppcm(nᵢ). Les modules n'ont pas à être premiers entre eux ni à tenir dans un mot.

```cpp
auto const x = lever::crt({{2, 3}, {3, 5}, {2, 7}});   // x->residue == 23, x->modulus == 105
lever::crt({{3, 4}, {5, 6}});                           // 11 mod 12
lever::crt({{1, 4}, {2, 6}});                           // std::nullopt : x impair et x pair
```

Un `std::optional<lever::congruence>` ; il prend une liste entre accolades ou toute plage de
`lever::congruence`. Contrat étroit : chaque module ≥ 1 (`LEVER_PRE`).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S43 (`modular`), S36 (comment les constructions
se composent).
