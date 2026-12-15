# `big_integers` — les entiers naturels sans borne

> Traduction française de [`docs/big_integers/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/big_integers/README.md sha256:8319fa7d199b -->

Substrat. En-tête `<lever/big_integers>`, cible CMake `lever::big_integers`. Espace de noms
`lever::big_integers` (alias `bigint`). Exemple : [`examples/big_integers/naturals.cpp`](../../examples/big_integers/naturals.cpp).

Le support des types de nombres (`integer`, `rational`, `real`) : public, mais sans leurs garanties de
structure close. Tout est `constexpr` (une valeur possède une allocation, elle ne peut donc pas
survivre à une évaluation constante).

## `lever::big_integers::natural` — `notions/big_integers/natural.hpp`

ℕ en mots de 64 bits, du moins significatif au plus significatif, sans mot nul en tête (zéro n'a aucun
mot).

| Opération | Contrat | Coût (m, n mots) |
|---|---|---|
| `natural()`, `natural(word)`, `natural::from_words(word_array)` | large (les mots nuls de tête sont retirés) | O(n) |
| `a + b`, `a * b`, `<<`, `>>`, `<=>`, `==` | large | O(m + n) ; `*` O(m · n) (méthode scolaire) ; décalages O(m + n/64) |
| `a - b` | a ≥ b (`LEVER_PRE`) | O(m + n) |
| `divide(a, b)` → `{quotient, remainder}`, `a / b`, `a % b` | b ≠ 0 (`LEVER_PRE`) | O(m · n) (algorithme D de Knuth) |
| `gcd(a, b)` | large (gcd(0, 0) = 0) | algorithme binaire |
| `words()`, `is_zero()`, `bit_length()`, `bit(i)`, `trailing_zeros()` | `trailing_zeros` d'un nombre non nul | O(1) à O(n) |

Les mots sont un `lever::big_integers::word_array` (`notions/big_integers/word_array.hpp`) : un tableau de mots
extensible, utilisable à la compilation, le sous-ensemble de `std::vector` dont les grands entiers ont
besoin, sans son coût de compilation.

## Texte — `notions/big_integers/text.hpp`

`to_decimal(n)`, `to_hex(n)` (minuscules, sans zéro de tête), `from_decimal(text)`, `from_hex(text)`
(un `std::optional` : des chiffres seulement, zéros de tête permis, rien d'autre). Ils viennent avec
`<lever/big_integers>` (S62). Coûts : décimal O(n²),
hexadécimal O(n).

## Doubles mots — `notions/big_integers/word.hpp`

Les primitives des mots de 64 bits — sommes et différences avec retenue, produit et division en double
mot — portables (entiers de 128 bits quand le compilateur les a, intrinsèques MSVC à l'exécution,
moitiés de 32 bits ailleurs et à la compilation), les mêmes résultats sur toutes les plateformes.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S5 (`big_integers`), S32 (`word_array`).
