# C++ LEVER — documentation

> Traduction française de [`docs/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/README.md sha256:6a3a978d4726 -->

**Library for Exact, Verified and Elegant Reasoning** : une bibliothèque C++23 en en-têtes seuls pour
les mathématiques et la physique. Cette documentation suit les domaines de la bibliothèque : un
dossier par domaine, un `README.md` par dossier, chacun avec sa traduction française
(`README.fr.md`). Les exemples cités sont dans [`examples/`](../examples), compilés et exécutés par
la CI comme des tests ; la conception de chaque domaine (choix, algorithmes, mesures) est dans
[`design/decisions.md`](../design/decisions.md), sous la charte [`design/charter.md`](../design/charter.md).

## Utiliser la bibliothèque

```cmake
find_package(lever REQUIRED)
target_link_libraries(app PRIVATE lever::lever)      # tous les domaines
target_link_libraries(app PRIVATE lever::rational)   # ou un domaine et ce dont il a besoin
```

Les en-têtes suivent l'espace de noms : `#include <lever/rational.hpp>` pour un domaine, `#include
<lever/rational/rational.hpp>` pour une de ses notions. Tout est dans l'espace de noms `lever`.

## Conventions communes

- **Garanties** (charte §2.1) : aucun résultat ne prétend plus que sa garantie, et la garantie est
  portée par un type. Sans étiquette, une opération donne la référence : exacte sur les types exacts
  (`integer`, `rational`), correctement arrondie sur les types flottants. Une garantie plus faible se
  demande avec l'étiquette `lever::approximate` (`<lever/core/approximate.hpp>`) : `lever::erf(x,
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

## Domaines

Chaque domaine a un niveau technique (L0 noyau à L5 physique) et une strate de contenu (M0 logique
et ensembles à M6 aléa, P0 métrologie), vérifiés sur le graphe des inclusions (charte §5.1).

| Domaine | Niveau, strate | Contenu |
|---|---|---|
| [`core`](core/README.fr.md) | L0 | contrats, options du compilateur, mélange par compteur, version |
| [`logic`](logic/README.fr.md) | L1, M0 | valeurs de vérité à trois valeurs, `undecidable` |
| [`sets`](sets/README.fr.md) | L1, M0 | intervalles à appartenance honnête |
| [`algebra`](algebra/README.fr.md) | L1, M1 | structures par adhésion explicite, suites de conformité |
| [`bigint`](bigint/README.fr.md) | L2, substrat | entiers naturels sur des mots de 64 bits |
| [`fpa`](fpa/README.fr.md) | L2, substrat | arithmétique flottante : transformations exactes, arrondis, sommes |
| [`numbers`](numbers/README.fr.md) | L2, substrat | constantes nommées : π, e, ln 2… dans tout type de nombres |
| [`generators`](generators/README.fr.md) | L2, substrat | générateurs de bits : Philox4x64, SplitMix64, xoshiro256++, PCG64 |
| [`mdarray`](mdarray/README.fr.md) | L2, substrat | tableaux multidimensionnels, notation indicielle, réductions |
| [`integer`](integer/README.fr.md) | L3, M2 | ℤ, clos et exact |
| [`rational`](rational/README.fr.md) | L3, M2 | ℚ, clos et exact ; rationnels de compilation |
| [`modular`](modular/README.fr.md) | L3, M2 | ℤ/nℤ et les corps premiers ; primalité ; restes chinois |
| [`complex`](complex/README.fr.md) | L3, M2 | K[i] sur un anneau ; complex<double> correctement arrondi |
| [`certified`](certified/README.fr.md) | L3, M2 | réels connus par un encadrement |
| [`real`](real/README.fr.md) | L3, M2 | réels calculables |
| [`elementary`](elementary/README.fr.md) | L3, M4 | fonctions élémentaires correctement arrondies |
| [`special`](special/README.fr.md) | L3, M4 | fonctions spéciales à bornes publiées |
| [`random`](random/README.fr.md) | L3, M6 | tirages de loi exacte |
| [`probability`](probability/README.fr.md) | L3, M6 | lois comme objets, variables aléatoires |
| [`linear`](linear/README.fr.md) | L4, M3 | Kⁿ et les matrices sur un corps quelconque ; élimination exacte |
| [`polynomial`](polynomial/README.fr.md) | L4, M3 | K[X] sur tout anneau ; division et pgcd sur un corps |
| [`measure_theory`](measure_theory/README.fr.md) | L4, M4 | mesures sur la droite à masses exactes |
| [`quantity`](quantity/README.fr.md) | L5, P0 | grandeurs physiques : le type de nombres d'abord, l'unité dans le type, conversions exactes ; le SI |

Un domaine sans lien n'est pas encore documenté : ses en-têtes le décrivent en attendant
(`ci/project/documentation_pending.txt` les liste ; la CI vérifie que chaque domaine a sa
documentation, sa traduction et un exemple).
