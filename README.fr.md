# C++ LEVER

> Traduction française de [`README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: README.md sha256:1c5655a29385 -->

**Library for Exact, Verified and Elegant Reasoning** — une bibliothèque C++23 de mathématiques et
de physique, bâtie sur les mathématiques d'abord et la physique en dernier.

> Dans *La Méthode*, Archimède découvrait des théorèmes de géométrie en pesant des figures sur un
> levier : la physique pour trouver, les mathématiques pour prouver.

## Ce que c'est

C++ LEVER vise toutes les mathématiques, puis toute la physique, un domaine après l'autre : logique
et ensembles, types de nombres, algèbre linéaire et polynômes, analyse, mesure et probabilités,
grandeurs physiques. Sa règle : **un résultat ne prétend jamais plus que sa garantie, et la garantie
est portée par le type**. Un type exact calcule exactement, un résultat flottant est correctement
arrondi, un encadrement contient la vraie valeur, et une approximation se demande par son nom et
vient avec une borne publiée. Ce qui ne peut pas être décidé est dit (`lever::tribool`,
`lever::undecidable`).

## Un aperçu

<!-- examples/tour.cpp -->
```cpp
lever::rational const third = 1/3_q;                       // ℚ, exact
bool const whole = third + third + third == 1;              // true, not 0.999…

double const e = lever::exp(1.0);                           // correctly rounded: the same bits
static_assert(lever::exp(1.0) == 0x1.5bf0a8b145769p+1);     // everywhere, at compile time too

lever::real const root = lever::sqrt(lever::real(2));       // √2 itself, a computable real
double const read = static_cast<double>(root * root);       // read: exactly 2.0

auto const sine = lever::sin(lever::certified<double>(1));  // an enclosure of sin 1

lever::complex<double> const i{0.0, 1.0};
auto const square = lever::pow(i, 2);                       // −1 + 0i, exactly

auto const speed = lever::rational(90) * kilometre / hour;  // the unit in the type
lever::rational const v = speed.in(metre / second);         // 25, an exact conversion
```

Ce bloc est [`examples/tour.cpp`](examples/tour.cpp), compilé et exécuté par la CI comme un test :
le README ne peut pas montrer du code qui échoue.

## Garanties

| Garantie | Où | Exemple |
|---|---|---|
| exacte | `integer`, `rational`, `modular`, `complex` sur eux, `polynomial`, matrices sur un corps | `1/3_q + 1/3_q + 1/3_q == 1` |
| exacte (calculable) | `real` : chaque lecture est correctement arrondie, ou `lever::undecidable` | `static_cast<double>(sqrt(real(2)))` |
| correctement arrondie | `elementary_functions` sur `float` et `double` ; `abs`, `arg`, `pow(z, n)` complexes | `lever::exp(1.0)`, les mêmes bits partout |
| certifiée | `certified<F>` : un encadrement de la valeur exacte | `lever::sin(certified<double>(1))` |
| approchée, sur demande | `lever::approximate` : dans une borne publiée | `lever::erf(x, lever::approximate)` |

Sans l'étiquette `lever::approximate`, un appel demande la référence : là où elle n'existe pas
encore, il ne compile pas. Les mêmes résultats sortent sur chaque compilateur, plateforme et jeu
d'options que la CI couvre, en évaluation constante aussi.

## Organisation

LEVER est un ensemble de **bibliothèques**, chacune un dossier de `include/lever/` avec sa cible
CMake `lever::<bibliothèque>`, classées par **domaine** (un champ des mathématiques ou de la
physique : nombres, algèbre linéaire, probabilités…). Chaque bibliothèque a une **strate de
contenu** (M0 logique et ensembles à M5, puis P0 à P3 pour la physique : la place de ses notions
dans l'ordre des mathématiques), et elle est **générique** quand elle ne nomme aucun type de nombres
concret. Une bibliothèque n'inclut que des strates plus basses et déclare tout ce qu'elle inclut,
vérifié à chaque pull request ; deux bibliothèques qui travaillent ensemble partagent un protocole défini en dessous des
deux, jamais un en-tête à inclure à la main. Le détail, et les bibliothèques par domaine, sont dans
[`docs/README.fr.md`](docs/README.fr.md#strates-et-marque-générique).

## Utilisation

C++23, en-têtes seulement, CMake :

```cmake
find_package(lever REQUIRED)
target_link_libraries(app PRIVATE lever::lever)      # toutes les bibliothèques
target_link_libraries(app PRIVATE lever::rational)   # ou une bibliothèque et ce qu'elle demande
```

Vérifiée sous Linux (x86-64 et arm64) avec GCC 14 et 16 et Clang 18 et 23, sous macOS avec Apple
Clang et sous Windows avec MSVC (les versions sont déclarées dans [`project.yml`](project.yml)).

## Vérification

La CI est déduite d'un seul fichier, [`project.yml`](project.yml) : 26 jobs sur les plateformes et
les compilateurs, chaque changement testé en release, avec les sanitizers et les contrats
(vérification), avec et sans FMA, et sous les options flottantes qu'un compilateur applique en
silence. Les fonctions sont contrôlées contre des vecteurs de référence calculés indépendamment
(mpmath, arithmétique rationnelle exacte), à l'exécution et en évaluation constante. La conception
est écrite : la charte [`design/charter.fr.md`](design/charter.fr.md) et chaque décision dans
[`design/decisions.md`](design/decisions.md).

## Statut

Version 0.4.0 ([`CHANGELOG.md`](CHANGELOG.md)). Avant la version 1, l'interface peut encore changer
pour atteindre la meilleure conception.

## Documentation

[`docs/`](docs/README.fr.md), un dossier par bibliothèque, chacun avec sa traduction française ; des
exemples dans [`examples/`](examples). En anglais : [`README.md`](README.md).

## Licence

MIT.
