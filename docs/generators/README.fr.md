# `generators` — les sources de bits aléatoires

> Traduction française de [`docs/generators/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/generators/README.md sha256:5d4f6d36cc58 -->

Niveau N2 (substrat). En-tête `<lever/generators.hpp>`, cible CMake `lever::generators` (elle
utilise `bigint`). Espace de noms `lever::generators`.
Exemple : [`examples/generators/substreams.cpp`](../../examples/generators/substreams.cpp).

Chaque générateur est entièrement spécifié, donc donne **les mêmes mots sur toutes les plateformes,
tous les compilateurs et toutes les options**, et à la compilation. Chacun satisfait
`lever::generators::bit_generator` (et `uniform_random_bit_generator` du standard) : des mots de
64 bits, `min() = 0`, `max() = 2⁶⁴ − 1`. Ils sont statistiquement bons, **pas cryptographiques**. Les
tirages de loi exacte sont dans [`random`](../random/README.fr.md).

| Générateur | Nature | Opérations en plus de `g()` | Usage |
|---|---|---|---|
| `philox4x64` | fondé sur un compteur (Philox4x64-10, Salmon et al., 2011) | `philox4x64(seed, stream)`, `substream(i, j, k)`, `seek(word)` et `discard(n)` en O(1) | les tirages qui ne doivent pas dépendre de l'ordonnancement : chaque variable prend son propre sous-flux |
| `splitmix64` | suite de Weyl fondée sur un compteur | `discard(n)` en O(1) | ensemencer les autres ; son i-ème mot est `lever::mix(seed, i)` |
| `xoshiro256pp` | séquentiel (Blackman et Vigna) | `jump()` (2¹²⁸ mots), `long_jump()` (2¹⁹²), `discard(n)` | des flux séquentiels rapides |
| `pcg64` | séquentiel (PCG XSL RR 128/64, O'Neill) | `pcg64(seed, stream)` (2¹²⁷ flux), `advance(delta)` en O(log delta) | des flux séquentiels, nombreux |

Toutes les opérations sont `constexpr` et `noexcept`. Les sous-flux de Philox ne se chevauchent
jamais : le numéro de bloc reboucle au lieu de déborder sur les coordonnées.

```cpp
lever::generators::philox4x64 g(2026);
auto x = g.substream(7);    // les mots propres de la variable 7, quoi qu'aient tiré les autres
```

`bit_generator` est écrit sans `<random>` ; les moteurs du standard le satisfont aussi.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S16 (`generators` et `random`).
