# C++ LEVER — documentation

> Traduction française de [`docs/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/README.md sha256:904fcde7a968 -->

**Library for Exact, Verified and Elegant Reasoning** : une bibliothèque C++23 en en-têtes seuls
pour les mathématiques et la physique. Cette documentation suit les bibliothèques de LEVER, rangées
par domaine : un dossier par bibliothèque, un `README.md` par dossier, chacun avec sa traduction
française (`README.fr.md`). Les exemples cités sont dans [`examples/`](../examples), compilés et
exécutés par la CI comme des tests ; la conception de chaque bibliothèque (choix, algorithmes,
mesures) est dans [`design/decisions.md`](../design/decisions.md), sous la charte
[`design/charter.md`](../design/charter.md).

## Utiliser la bibliothèque

```cmake
find_package(lever REQUIRED)
target_link_libraries(app PRIVATE lever::lever)      # toutes les bibliothèques
target_link_libraries(app PRIVATE lever::rational)   # ou une bibliothèque et ce dont elle a besoin
```

Un en-tête par bibliothèque, sans extension, comme dans la bibliothèque standard :
`#include <lever/rational>`. C'est le seul à inclure : les fichiers qu'il rassemble, les notions
(`include/lever/notions/`), sont nommés dans ces pages pour dire où est le code, jamais pour être
inclus. Avec un simple chemin d'inclusion (`-I include`), sans CMake, tous les en-têtes sont là. Tout
est dans l'espace de noms `lever`.

## Conventions communes

- **Garanties** (charte §2.1) : aucun résultat ne prétend plus que sa garantie, et la garantie est
  portée par un type. Sans étiquette, une opération donne la référence : exacte sur les types exacts
  (`integer`, `rational`), correctement arrondie sur les types flottants. Une garantie plus faible se
  demande avec l'étiquette `lever::approximate` (`notions/core/approximate.hpp`) : `lever::erf(x,
  lever::approximate)` respecte sa borne publiée, et `lever::erf(x)` est refusé à la compilation tant
  qu'aucun erf correctement arrondi n'existe. Une comparaison qu'on ne peut trancher le dit
  (`lever::tribool`, `lever::undecidable`).
- **Contrats** (charte §4.4) : une fonction à contrat étroit vérifie sa précondition avec
  `LEVER_PRE`, selon `LEVER_CONTRACT_SEMANTIC` (ignore, observe, enforce, quick-enforce ; enforce
  par défaut, ignore sous `NDEBUG`), identique dans toutes les unités de traduction. Un résultat
  absent de son type est une erreur signalée (une exception ou un type de résultat).
- **Reproductibilité** (charte R1–R3) : les mêmes bits sur toutes les plateformes et tous les
  compilateurs de la CI, quel que soit le nombre de fils d'exécution ; l'aléa est fondé sur des
  compteurs (`lever::mix`).
- **Options du compilateur** (charte §4.1) : les options qui cassent une garantie sont refusées à la
  compilation quand le compilateur les annonce, et couvertes par des tests sinon ; les sous-normaux
  mis à zéro sont refusés à l'exécution.
- **`constexpr`** partout où le standard le permet.

## Domaines, bibliothèques, notions

Trois mots (design/decisions.md S61, S62 ; charte §5) :

- Un **domaine** est un champ des mathématiques ou de la physique, tel qu'un cours le nomme (algèbre
  linéaire, probabilités). Les domaines classent les bibliothèques, dans l'index ci-dessous ; ils
  sont côte à côte et s'emploient les uns les autres, et aucune règle d'inclusion ne porte sur eux.
- Une **bibliothèque** est l'unité de LEVER : son seul en-tête public `<lever/<bibliothèque>>`, sa cible
  `lever::<bibliothèque>`, son dossier dans cette documentation, ses dépendances déclarées et sans
  cycle. Un domaine peut avoir plusieurs bibliothèques, chacune placée par ce dont elle a besoin,
  non par son domaine : les nombres complexes sont dans `complex`, leurs fonctions dans
  `elementary_functions`.
- Une **notion** est un en-tête à l'intérieur d'une bibliothèque : un type, ou une famille de
  fonctions. L'utilisateur inclut des bibliothèques, jamais une notion ; les bibliothèques incluent
  les notions les unes des autres.

## Strates et marque générique

Chaque bibliothèque a une strate, et peut porter la marque générique (charte §5.1). Les lettres : M
pour mathematics, P pour physics.

- **La strate de contenu** dit où se placent les notions de la bibliothèque dans l'ordre des
  mathématiques, d'après ce que demande la définition de son objet : **M0** Logique et ensembles
  (des valeurs de vérité et des ensembles) ; **M1** Structures mères (des axiomes, sans modèle :
  ordre, algèbre générale, noyau de la topologie) ; **M2** Nombres (un système de nombres construit
  sans polynôme ni matrice : entiers, quotients, fractions, nombres réels, paires, encadrements) ;
  **M3** Mathématiques finies (un nombre fini de nombres ou d'éléments, sans limite : polynômes,
  matrices, tirages finis — et les nombres qui en ont besoin, comme les corps finis) ; **M4**
  Analyse (une limite : convergence, dérivée, intégrale, mesure) ; **M5** Branches (en plus de
  l'analyse, une notion de plus : géométrie différentielle, probabilités… ; sans ordre entre
  elles) ; puis **P0** Métrologie, **P1** Espace-temps, **P2** Théories, **P3** Domaines
  indépendants. Un domaine peut donc traverser plusieurs strates : le déterminant d'une matrice
  relève des mathématiques finies, ses valeurs propres de l'analyse. Deux sortes de bibliothèques
  sont hors strate : le noyau (contrats, options du compilateur, les protocoles), sur lequel tout
  repose, et le substrat, placé par besoin et non par son objet — ce sur quoi les autres sont
  bâties, la machinerie du calcul machine (grands entiers, arithmétique flottante, tableaux,
  générateurs, constantes). L'ordre est un losange à sa base : le substrat et les théories (M0, M1) reposent
  tous deux sur le noyau et s'ignorent ; les nombres (M2) reposent sur les deux.
- **La marque générique** dit de quelle nature est le code d'une bibliothèque. Une bibliothèque
  générique ne nomme aucun type de nombres concret : elle est écrite sur les théories (les strates
  M0 et M1 : logique, ensembles, structures algébriques), et marche donc pour un type que son
  utilisateur écrit — vecteurs et matrices, polynômes, mesures, grandeurs physiques. Les autres
  sont concrètes : les types de nombres et les fonctions sur eux.

**La double règle**, vérifiée sur le graphe des inclusions par le job Architecture de la CI à chaque
pull request :

1. Une bibliothèque n'inclut jamais contre l'ordre des strates : `complex` (M2) ne
   peut pas inclure `elementary_functions` (M4), quoi qu'elle y gagne ; et le substrat et les théories
   s'ignorent.
2. Une bibliothèque générique n'inclut aucune bibliothèque concrète des strates, sauf par une
   spécialisation nommée.
3. Toute dépendance entre bibliothèques est déclarée là où la bibliothèque est construite, et toute
   déclaration est utilisée ; les dépendances déclarées sont sans cycle.
4. Toute bibliothèque générique est testée avec des types écrits comme un utilisateur les écrirait
   — un corps fini, un anneau qui n'est pas un corps, un corps ordonné de fractions — que la
   bibliothèque n'a jamais vus (`tests/support/foreign.hpp`).

**Ce que cela change pour l'utilisateur.** Inclure une bibliothèque n'apporte que ce qui est en
dessous : un en-tête coûte ce dont ses notions ont besoin. Et quand deux bibliothèques doivent
travailler ensemble — les fonctions d'`elementary_functions` sur les complexes de `complex`, sur les tableaux
de `mdarray`, sur les encadrements de `certified` —, chacune lit un protocole défini en dessous des
deux (dans `core`), trouvé par la recherche dépendante des arguments ou déclaré par le type : avec
les en-têtes des deux bibliothèques, dans n'importe quel ordre, `lever::exp(z, lever::approximate)`
marche sur un `lever::complex<double>`, sans jamais demander un troisième en-tête à inclure à la
main (charte §5.2).

Chaque bibliothèque déclare son domaine, sa strate, la marque générique et ses dépendances là où
elle est construite, `lever_add_library(<nom> DOMAIN linear_algebra STRATUM M3 GENERIC DEPENDS
algebra)` dans `include/lever/notions/<nom>/CMakeLists.txt`, la source unique des vérifications.

## Bibliothèques, par domaine

Chaque bibliothèque avec ses coordonnées, sous son domaine ; la règle ci-dessus est vérifiée sur le
graphe des inclusions. Cet index est écrit à partir des déclarations des bibliothèques et du titre
de chaque page (`python3 ci/project/documentation.py --write-index` ; la CI le vérifie).

<!-- index: begin -->
### Fondements

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`logic`](logic/README.fr.md) | M0, générique | — | la vérité qu'on ne peut pas toujours trancher |
| [`sets`](sets/README.fr.md) | M0, générique | — | des intervalles, leurs produits, une appartenance honnête |

### Nombres

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`big_integers`](big_integers/README.fr.md) | substrat | `bigint` | les entiers naturels sans borne |
| [`floating_point_arithmetic`](floating_point_arithmetic/README.fr.md) | substrat | `fpa` | arithmétique flottante |
| [`numbers`](numbers/README.fr.md) | substrat | — | constantes mathématiques nommées |
| [`certified`](certified/README.fr.md) | M2 | — | des réels connus par un encadrement |
| [`complex`](complex/README.fr.md) | M2 | — | K[i] sur un anneau ou un type de nombres |
| [`integer`](integer/README.fr.md) | M2 | — | ℤ, clos et exact |
| [`modular`](modular/README.fr.md) | M2 | — | ℤ/nℤ et les corps premiers |
| [`rational`](rational/README.fr.md) | M2 | — | ℚ, clos et exact |
| [`real`](real/README.fr.md) | M2 | — | les réels calculables |

### Algèbre

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`algebra`](algebra/README.fr.md) | M1, générique | — | des structures par adhésion explicite |
| [`polynomial`](polynomial/README.fr.md) | M3, générique | — | K[X] sur un anneau |

### Algèbre linéaire

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`mdarray`](mdarray/README.fr.md) | substrat | — | tableaux multidimensionnels et notation indicielle |
| [`linear_algebra`](linear_algebra/README.fr.md) | M3, générique | — | Kⁿ et les matrices sur un corps quelconque |

### Combinatoire

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`combinatorics`](combinatorics/README.fr.md) | M3, générique | `combin` | les objets finis que l'on compte, que l'on énumère et que l'on tire |

### Analyse

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`elementary_functions`](elementary_functions/README.fr.md) | M4 | — | des fonctions élémentaires correctement arrondies |
| [`measure_theory`](measure_theory/README.fr.md) | M4, générique | `meas` | des mesures à masses exactes, sur la droite et sur des produits |
| [`special_functions`](special_functions/README.fr.md) | M4 | — | des fonctions spéciales à bornes publiées |

### Probabilités

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`generators`](generators/README.fr.md) | substrat | — | les sources de bits aléatoires |
| [`random`](random/README.fr.md) | M3 | `rnd` | des tirages de loi exacte |
| [`probability`](probability/README.fr.md) | M5 | `proba` | lois et variables aléatoires |

### Métrologie

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`quantity`](quantity/README.fr.md) | P0, générique | — | grandeurs physiques |

### Infrastructure

| Bibliothèque | Strate | Alias | Ce qu'elle apporte |
|---|---|---|---|
| [`core`](core/README.fr.md) | — | — | ce sur quoi toutes les bibliothèques s'appuient |
| [`version`](version/README.fr.md) | — | — | la version de C++ LEVER |
<!-- index: end -->

Une bibliothèque sans lien n'est pas encore documentée : ses en-têtes la décrivent en attendant
(`ci/project/documentation_pending.txt` les liste ; la CI vérifie que chaque bibliothèque a sa
documentation, sa traduction et un exemple).
