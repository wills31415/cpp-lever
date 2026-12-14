# `core` — ce sur quoi toutes les bibliothèques s'appuient

> Traduction française de [`docs/core/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/core/README.md sha256:0cb54cf7800c -->

Niveau L0 (hors strates). En-tête `<lever/core.hpp>`, cible CMake `lever::core`.
Exemple : [`examples/core/contracts.cpp`](../../examples/core/contracts.cpp).

## Contrats étroits — `<lever/core/contract.hpp>`

`LEVER_PRE(condition)` énonce la précondition d'une fonction à contrat étroit (charte §4.4,
niveau 4). Elle est vérifiée selon `LEVER_CONTRACT_SEMANTIC`, l'une des quatre sémantiques des
contrats de C++26 :

| Sémantique | Une violation |
|---|---|
| `LEVER_CONTRACT_IGNORE` | n'est pas vérifiée (la condition n'est pas évaluée) |
| `LEVER_CONTRACT_OBSERVE` | est signalée sur `stderr`, et l'exécution continue |
| `LEVER_CONTRACT_ENFORCE` | est signalée sur `stderr`, puis le programme s'arrête |
| `LEVER_CONTRACT_QUICK_ENFORCE` | arrête le programme aussitôt |

Par défaut : enforce, et ignore sous `NDEBUG`. La sémantique doit être la même dans toutes les unités
de traduction d'un programme. Une fonction à contrat étroit n'est jamais `noexcept` (règle de Lakos).
`LEVER_PRE` sera remplacé par `pre` et `contract_assert` quand tous les compilateurs de la CI les
offriront.

```cpp
double mean(double const* values, int n) {
    LEVER_PRE(n > 0);
    …
}
```

## Options du compilateur — `<lever/core/floating.hpp>`, `<lever/core/subnormals.hpp>`

Les options qui cassent les résultats exacts ou certifiés (charte §4.1) ne le font jamais en
silence :

- les options que le compilateur annonce (`-ffast-math` et ses parties sous GCC, `/fp:fast` sous
  MSVC) sont refusées à la compilation ;
- celles qu'il n'annonce pas (`-fassociative-math`, `-ffp-contract=fast`… de Clang) sont couvertes
  par une protection locale dans les en-têtes flottants, et testées par la CI ;
- les sous-normaux mis à zéro à l'exécution (FTZ/DAZ, posés par `crtfastmath.o` ou à la main) ne se
  voient pas à la compilation : `lever::subnormals_preserved()` les vérifie, une fois, avant toute
  fonction exacte ou certifiée, qui refuse alors de s'exécuter.

| Fonction | Résultat | Coût |
|---|---|---|
| `bool lever::subnormals_preserved() noexcept` | vrai quand les résultats ne sont pas mis à zéro et que les opérandes sous-normaux ne sont pas lus comme zéro | quelques opérations flottantes |

## Mélange par compteur — `<lever/core/mix.hpp>`

| Fonction | Résultat | Coût |
|---|---|---|
| `constexpr std::uint64_t lever::mix(std::uint64_t seed, std::uint64_t index) noexcept` | une valeur de 64 bits déterminée par (seed, index), bien répartie sur ses 2⁶⁴ valeurs | quelques opérations entières |

Le finaliseur de SplitMix64 (Steele, Lea et Flood, 2014) appliqué à une suite de Weyl. La i-ème
valeur d'un flux ne dépend que de (seed, i), jamais de l'ordre des tirages ni du découpage du
travail (charte R1, R2). Ce n'est pas un hachage cryptographique.

## Garanties demandées — `<lever/core/approximate.hpp>`

`lever::approximate`, l'étiquette qui demande une garantie plus faible que la référence (charte §2.1,
design/decisions.md S27). Sans elle, une opération donne sa référence — exacte sur les types exacts,
correctement arrondie sur les types flottants — et est refusée à la compilation tant qu'il n'y en a
pas ; avec elle, la borne que publie son en-tête. `lever::erf(x, lever::approximate)`,
`N.cdf(x, lever::approximate)`, `X(g, lever::approximate)`. Toute fonction accepte l'étiquette : celle
qui a sa référence répond avec elle, si bien que le code générique ne demande qu'une fois.

## Erreurs — `<lever/core/outside_domain.hpp>`

`lever::outside_domain`, l'exception levée quand le résultat d'une opération est absent de son type
(charte §4.4, cas 3) : ±∞ ou NaN converti en entier, l'inverse de zéro, la racine carrée d'un nombre
certainement négatif. Elle dérive de `std::exception`, comme `lever::undecidable` (un résultat non
tranché) et `lever::shape_mismatch` (des opérandes dont les formes ne s'accordent pas) ; `what()` est son
message.

## Point par point — `<lever/core/pointwise.hpp>`

Le protocole des familles auxquelles une fonction s'applique point par point (S53) : une famille — un
tableau de `mdarray`, une variable aléatoire de `probability`, un type de l'utilisateur — définit
`lever_map(f, x…)`, l'image de la famille par le foncteur pur f, trouvé par la recherche dépendante des
arguments à l'instanciation (l'ordre des inclusions ne compte pas). Les fonctions d'`elementary` et de
`special` s'appliquent à tout argument pour lequel il existe ; `lever::pointwise<F, X…>` dit s'il existe.

## Nombres complexes — `<lever/core/complex_number.hpp>`

Le protocole des nombres complexes (S53) : un type qui déclare `using lever_complex_parts = K;`, offre
`real()` et `imag()` et se construit à partir de deux parties est un nombre complexe sur K pour les
fonctions d'`elementary` (`lever::complex_number`, `lever::complex_number_over<Z, K>`).
`lever::complex<K>` le déclare.

## Nombres exacts — `<lever/core/exact_number.hpp>`

Les protocoles des nombres exacts (S60), pour les tirages de `random` : un entier non borné déclare le
type de sa magnitude, `using lever_unbounded_integer = M;`, et offre `magnitude()`, `bit_length()`,
une construction depuis un M et +, − et < (`lever::unbounded_integer`) ; une fraction exacte déclare le
type de son numérateur et de son dénominateur, `using lever_exact_fraction = N;`, et offre
`numerator()` et `denominator()` en fraction irréductible (`lever::exact_fraction`). `lever::integer`
et `lever::rational` les déclarent.

## Encadrements — `<lever/core/enclosure.hpp>`

Le protocole des encadrements (S53) : un type qui déclare `lever_enclosure_bounds` (F) et
`lever_enclosure_access` (son propre accès, dans un espace de noms de détail, avec
`from_bounds(low, high)`), et offre `lower()` et `upper()`, est un encadrement sur F pour les fonctions
d'`elementary` (`lever::enclosure`). `lever::certified<F>` le déclare ; l'accès reste celui de la
bibliothèque (S14).

## Formes — `<lever/core/shape.hpp>`

`lever::dynamic_extent`, une dimension connue seulement à l'exécution (tableaux, matrices), et
`lever::shape_mismatch`, levée par une opération entre opérandes dont les dimensions connues à
l'exécution ne s'accordent pas : `a + b` de tableaux, le produit de matrices (charte §4.4, cas 3).

`lever::contiguous_row_major<T>`, le protocole des familles rangées ligne par ligne (S51) : un type qui
déclare `static constexpr bool lever_row_major = true;` et offre `rank()`, `static_extent(r)`,
`extent(r)` et `data()` est vu comme un tableau sans copie par `lever::as_mdarray` — `lever::matrix`
le déclare. Le protocole vit ici, sous les deux bibliothèques, pour qu'aucune n'inclue l'autre et qu'aucun
en-tête de pont ne soit nécessaire.

## Réducteurs — `<lever/core/reducers.hpp>`

Les objets `lever::sum`, `prod`, `min`, `max`, `all`, `any`, `count`, `argmin` et `argmax`, un par nom
pour toute la bibliothèque : leurs parenthèses prennent des valeurs (`lever::sum(x)`,
`lever::max(a, b)`), leurs crochets des axes (`lever::sum[j](a[i, j])`). Les sens viennent des
bibliothèques, chacun par un point d'accroche trouvé par la recherche dépendante des arguments : tableaux
et axes de `mdarray`, le plus petit et le plus grand de deux nombres certifiés de `certified`. Un refus
est une surcharge supprimée dont l'argument de modèle nomme la règle : le message dit pourquoi, et
`requires { lever::sum(…); }` est faux.

Ce sont des objets, pas des fonctions (un nom de `lever` ne peut pas être les deux) : les écrire
qualifiés, `lever::max(x, 0)`, ou avec une déclaration using, comme `std::ranges::max`. Une variable
locale nommée `sum` ou `count` dans l'espace de noms `lever` les masquerait (`-Wshadow` de GCC, C4459
de MSVC).

## Version — `<lever/core/version.hpp>`

`lever::version` (`major`, `minor`, `patch`), lisible à la compilation comme à l'exécution, et les
macros `LEVER_VERSION_MAJOR`, `LEVER_VERSION_MINOR`, `LEVER_VERSION_PATCH`, `LEVER_VERSION_STRING`.
Générées depuis le fichier `VERSION` par CMake.

## Suites de conformité — `<lever/core/conformance.hpp>`

Le cadre des suites de conformité (un rapport, les options d'une exécution, la boucle sur les cas
qui s'arrête au premier contre-exemple). Les suites elles-mêmes appartiennent aux bibliothèques de leurs
notions (`algebra`, `sets`, `measure_theory`). Non inclus par `<lever/core.hpp>` : il coûte
`<string>`, que paient les tests, pas les utilisateurs.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S1 (la carte des bibliothèques), S3 (suites de
conformité), S4 (ce qu'inclut l'en-tête d'une bibliothèque), S26 et S28 (les réducteurs).
