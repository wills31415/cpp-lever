# `linear` — Kⁿ sur un corps quelconque

> Traduction française de [`docs/linear/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/linear/README.md sha256:2e382983a286 -->

Niveau N4, strate M3. En-tête `<lever/linear.hpp>`, cible CMake `lever::linear`.
Exemple : [`examples/linear/vectors.cpp`](../../examples/linear/vectors.cpp).

## `lever::vector<K, n>` — `<lever/linear/vector.hpp>`

L'espace vectoriel Kⁿ des n-uplets sur un corps K (tout type tel que `lever::field<K>` : `rational`,
un corps fini de l'utilisateur…). Régulier, et espace vectoriel sur K par adhésion explicite
(`lever::vector_space<lever::vector<K, n>, K>`), dont la suite de conformité vérifie les axiomes.

```cpp
lever::vector<rational, 3> u{1, 2, 3}, v{4, 5, 6};
auto w = 2 * u - v / 3;   // les opérations de Kⁿ, exactes quand K l'est
rational p = dot(u, v);   // Σ uᵢvᵢ
```

| Opération | Résultat | Coût |
|---|---|---|
| `vector<K, n>{k₁, …, kₙ}` | construit à partir d'exactement n composantes (une contrainte : les traits le disent) | O(n) |
| `u[i]` | la composante i ; contrat étroit i < n (`LEVER_PRE`) | O(1) |
| `u + v`, `u - v`, `-u`, `k * u`, `u * k`, `u / k` | les opérations de Kⁿ (`/ k` pour k ≠ 0, le contrat de la division de K) | O(n) opérations de K |
| `u == v` | égalité des composantes | O(n) |
| `dot(u, v)` | la forme bilinéaire standard Σ uᵢvᵢ : symétrique, pas toujours un produit scalaire (sur Z/pZ certains vecteurs non nuls sont orthogonaux à eux-mêmes ; sur ℂ, il n'y a pas de conjugaison) | O(n) |
| `vector<K, n>()` | le vecteur nul | O(n) |

Chaque opération est exacte relativement à l'arithmétique de K (charte §4.6). Les opérations sont
évaluées tout de suite : Kⁿ reste immédiat (il n'alloue rien sur des corps de mots machine ;
design/decisions.md S12, S19). K⁰ est aussi un type régulier.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S8 (`linear`), S12 (expressions paresseuses mesurées sur Kⁿ).
