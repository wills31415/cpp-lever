# `random` — des tirages de loi exacte

> Traduction française de [`docs/random/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/random/README.md sha256:6c809ba716c7 -->

Strate M3 (des tirages finis : S63). En-tête `<lever/random>` (il inclut les générateurs), cible CMake
`lever::random`. Espace de noms `lever::random` (alias `rnd`). Exemples : [`examples/random/dice.cpp`](../../examples/random/dice.cpp),
[`examples/random/cards.cpp`](../../examples/random/cards.cpp).

**Loi exacte** : quand les mots du générateur sont indépendants et uniformes, chaque probabilité est
la probabilité exacte — un dé donne chaque face avec une probabilité exactement 1/6, pas 1/6 à un
biais près. Un tirage est une fonction des seuls mots du générateur : il donne donc les mêmes
résultats sur toutes les plateformes, tous les compilateurs et toutes les options, et à la
compilation (charte R3) ; sa **consommation de mots** fait partie de sa spécification.

| Fonction | Tire | Consommation de mots |
|---|---|---|
| `random_bits(g)` | 64 bits uniformes | un mot d'un générateur de 64 bits (⌈64/w⌉ pour 2^w valeurs ; rejet pour les autres étendues) |
| `uniform_below(n, g)` | un entier uniforme sur [0, n), n > 0 (contrat étroit) | méthode de Lemire : un mot, un de plus à chaque mot rejeté, avec probabilité (2⁶⁴ mod n)/2⁶⁴ < n/2⁶⁴ |
| `uniform_int(a, b, g)` | un entier uniforme sur [a, b], a ≤ b, de tout type entier d'au plus 64 bits sauf `bool` | celle de `uniform_below`, ou de `random_bits` quand [a, b] contient 2⁶⁴ valeurs |
| `uniform_real<T>(g)` | U ∈ [0, 1) arrondi **vers le bas** dans T : chaque x de T dans [0, 1) avec probabilité x⁺ − x, sous-normaux compris ; jamais 1 | les mots jusqu'au premier non nul (au plus 17 pour `double`, 3 pour `float` ; au-delà, le résultat est +0), puis un de plus avec probabilité 2⁻¹² (`double`) ou 2⁻⁴¹ (`float`) |
| `uniform_dyadic<T>(g)` | uniforme sur les multiples de 2^−p dans [0, 1), p la précision de T | un mot |
| `bernoulli_trial(num, den, g)` | `true` avec probabilité num/den, 0 ≤ num ≤ den, den > 0 | celle de `uniform_below(den, g)` |
| `bernoulli_trial(p, g)` | `true` avec probabilité p, un nombre binary64 de [0, 1] | un mot, un de plus avec probabilité 2⁻⁶⁴ chaque fois que le mot de U égale celui de p |
| `shuffle(sequence, g)` | une permutation uniforme sur place (Fisher–Yates, à partir du premier élément : l'élément i est échangé avec l'élément i + `uniform_below(n − i, g)`) : un tableau natif ou une séquence d'itérateurs à accès direct (les mandataires comme ceux de `std::vector<bool>` sont refusés) | un `uniform_below(m, g)` pour m de n à 2 |

**Le battage fixe d'abord le premier élément**, puis le deuxième, et ainsi de suite — comme on
distribue des cartes : après k étapes, les k premiers éléments sont k éléments de la suite tirés sans
remise, dans l'ordre de leurs tirages. La forme habituelle (l'algorithme P de Knuth ; les battages de
Python et de NumPy) fixe d'abord le dernier élément : la loi est la même, les tirages de
`uniform_below` et leur ordre aussi, mais les mêmes mots du générateur donnent une autre permutation
(design/decisions.md S79).

## Dans une classe d'objets — `notions/random/classes.hpp`

`uniform_in(c, g)` tire un objet d'une classe de [`combinatorics`](../combinatorics/README.fr.md),
chacun avec exactement la même probabilité.

```cpp
namespace combin = lever::combinatorics;
auto const hand  = rnd::uniform_in(combin::combinations(52, 5), g);   // une main de 5 cartes parmi 52
auto const order = rnd::uniform_in(combin::permutations(52), g);      // un ordre du jeu
select(rnd::uniform_in(combin::words(n, n), g), data);                // un rééchantillonnage bootstrap de data
```

Les tirages sont **une seule expérience vue de plusieurs façons** — un jeu de cartes battu,
distribué, une main regardée. Sur les mêmes mots du générateur :

| Classe | L'objet tiré | Tirages de `uniform_below` |
|---|---|---|
| `permutations(n)` | le jeu battu : s(i) est la carte qui arrive à la place i, et `shuffle(v, g)` met à la place i l'élément s(i) de v | n − 1 : bornes n, n − 1, …, 2 |
| `arrangements(n, k)` | les k premières cartes distribuées, dans l'ordre : s(0), …, s(k − 1) | les k premiers de ceux-ci |
| `combinations(n, k)` | l'ensemble de ces k cartes | les mêmes |
| `derangements(n)` | le battage, recommencé dès qu'une carte arrive à sa propre place | environ 1,7 n en moyenne |
| `words(n, k)` | k lettres, chacune `uniform_below(n, g)` | k, sous n |
| `subsets(n)` | chacun de 0, …, n − 1 gardé quand `uniform_below(2, g)` vaut 1 : les places des lettres 1 du mot de `words(2, n)` | n, sous 2 |
| toute autre classe rangée de moins de 2⁶⁴ objets | l'objet d'un rang uniforme | un, sous son nombre d'objets |

- **Les identités font partie de la spécification** : l'arrangement est le début de la permutation,
  la combinaison l'ensemble de l'arrangement, le battage l'action de la permutation
  (`permute(inverse(s), v)`). Aucun tirage n'est fait pour une borne 1.
- **Avec `select`, les échantillonnages de la statistique** : sans remise (une combinaison), le même
  ordonné (un arrangement), avec remise (un mot).
- **La classe dit comment un objet se fabrique à partir de choix** (`from_choices`, dans
  `combinatorics`), et les choix sont tirés ici : la loi uniforme sur la classe est l'image de la loi
  uniforme sur les choix. Cette loi est vérifiée là-bas sans générateur, en parcourant toutes les
  suites de choix.
- **k cartes coûtent k tirages et une mémoire en k**, quel que soit n : un jeu de 10¹² cartes n'est
  pas étalé.
- Une classe sans objet n'a pas de loi uniforme : `lever::outside_domain`.
- **Pas encore** : la loi elle-même, dans `probability` (la probabilité d'un objet, d'une classe dans
  une classe) : une loi y est une mesure sur la droite.

## Sur les nombres exacts

Sur les nombres exacts (S60), avec les en-têtes des deux bibliothèques, dans n'importe quel ordre —
`<lever/random>` n'inclut pas les types de nombres : les tirages lisent les protocoles de
`notions/core/exact_number.hpp`, que `lever::integer` et `lever::rational` déclarent (et qu'un type de
l'utilisateur peut déclarer) :

- `uniform_below(n, g)` et `uniform_int(a, b, g)` pour un entier non borné (`lever::integer` ; m =
  ⌈k/64⌉ mots par essai, moins de 2m en moyenne) ;
- `bernoulli_trial(p, g)` pour une fraction exacte (`lever::rational`) : vrai avec une probabilité
  exactement p.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S16 (`generators` et `random`), S79 (le battage à
partir du premier élément ; les tirages uniformes dans une classe).
