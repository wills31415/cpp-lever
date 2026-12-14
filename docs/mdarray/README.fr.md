# `mdarray` — tableaux multidimensionnels et notation indicielle

> Traduction française de [`docs/mdarray/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/mdarray/README.md sha256:e21e5c9d3009 -->

Substrat. En-tête `<lever/mdarray>`, cible CMake `lever::mdarray`.
Exemple : [`examples/mdarray/index_notation.cpp`](../../examples/mdarray/index_notation.cpp).

Un tableau est une **famille indexée**, une fonction I → T sur un produit d'ensembles finis : chaque
opération agit **point par point**, dans l'algèbre de T^I (`A * B` est le produit point par point ; le
produit matriciel s'écrit avec des axes). Les mathématiques comme au tableau, à la vitesse de la
boucle écrite à la main.

## Tableaux, vues, ensembles d'indices

| Type | Sens |
|---|---|
| `lever::mdarray<T, Extents, Layout = layout_right>` | le tableau propriétaire (le sens du `std::mdarray` proposé) : régulier — copie profonde, affectation, `==` l'égalité de deux tableaux ; un tableau natif quand toutes les étendues sont statiques (aucune allocation, entièrement `constexpr` : tenseurs 3 × 3), le tas sinon ; littéraux à partir du rang 2 (`{{1, 2}, {3, 4}}`) |
| `lever::mdarray_view<T, Extents, Layout>` | une fenêtre sur une mémoire (le sens de `std::mdspan`) : la copier copie la référence ; pas d'égalité |
| `lever::extents<I, E…>`, `lever::dims<N>` | l'ensemble d'indices [0, n₀) × ⋯ × [0, n_{N−1}) : chaque étendue statique ou `lever::dynamic_extent` |
| `layout_right`, `layout_left`, `layout_stride` | par lignes (par défaut), par colonnes, pas quelconques |
| `lever::mdposition`, `lever::mddisplacement` | positions et déplacements, le modèle affine de `std::chrono` (position − position = déplacement) |

```cpp
lever::mdarray<double, lever::dims<2>> a(3, 4);                 // 3 × 4, des zéros
lever::mdarray<double, lever::extents<std::size_t, 3, 3>> g;    // 3 × 3, sans allocation
a[1, 2] = 7.0;                                                  // contrat étroit : la position est dans l'ensemble d'indices
```

Opérations entre tableaux de formes différentes : des étendues statiques différentes sont refusées à la
compilation ; des dynamiques lèvent `lever::shape_mismatch` (une comparaison par dimension).

**D'autres familles comme tableaux** (S51) : `lever::as_mdarray(x)` est une vue, sans copie, de toute
famille qui déclare le protocole `lever::contiguous_row_major` de `notions/core/shape.hpp` — une
`lever::matrix`, ou un type de l'utilisateur. Les étendues statiques sont gardées ; la vue écrit dans x
sauf si x est const ; un temporaire est refusé (ses éléments meurent avec lui). Aucun en-tête au-delà
de ceux des deux bibliothèques.

```cpp
lever::matrix<rational, 2, 2> a{{1, -2}, {-3, 4}};
lever::mdarray h = lever::as_mdarray(a) * lever::as_mdarray(a);   // le produit de Hadamard, 2 × 2
auto v = lever::as_mdarray(a);
v[i, j] = lever::where(v[i, j] < 0, rational(0), v[i, j]);        // écrit dans a
```

## Expressions sur tableaux entiers

`a * b + 1` est une **expression** : rien n'est calculé tant que rien ne la reçoit — un tableau
(`lever::mdarray c = …`, `c = …`), une réduction (`lever::sum(a * b)`) — et alors en **une seule
boucle**, sans temporaire, à la vitesse de la boucle écrite à la main (design/decisions.md S19).

- **Nommée**, `auto e = a + b;` est une formule vivante : évaluée à chaque usage avec les valeurs du
  moment, un opérande comme un tableau nommé (emprunté), copiée avec ce qu'elle contient.
  `lever::mdarray c = a + b;` est la valeur, calculée tout de suite (gratuite sur les petits tableaux).
  Une expression ne doit pas survivre aux tableaux qu'elle emprunte : Clang avertit quand on en renvoie
  une qui emprunte un tableau local (`return x + 1.0;`), un temporaire étant possédé
  (`return make(n) + 1.0;` est correct).
- **Chevauchement** : `x = x * 2 + y` écrit sur place ; une expression qui lit la cible ailleurs qu'à
  l'élément écrit est d'abord calculée dans un temporaire (sémantique de valeur).
- **Écrire** une expression dans un tableau : seulement quand la conversion est exacte pour toute valeur
  (des int dans des double, pas des int64 dans des double ni des double dans des float ou des int) ;
  `lever::cast<T>(…)` convertit explicitement, dans les deux mondes (`notions/mdarray/cast.hpp`).
  Les positions et les comptes sont bornés par les longueurs, ils s'écrivent donc dans des double :
  `a[i] = i`, `h[i, j] = 2 * i + j`, `c[i] = lever::count[j](m[i, j] > 0)` (leur étendue vérifiée une
  fois par instruction : dans ±2⁵³, ±2²⁴ pour float).
- **Entiers de signes différents** : deux tableaux dont le type commun serait non signé (−1 + 0u) sont
  refusés ; un scalaire adopte le type entier des tableaux quand il y tient (`counts + 1`), et viole un
  contrat sinon.

## La notation indicielle — `notions/mdarray/indexed.hpp`

```cpp
using namespace lever::axes;                         // i, j, k… : axes prédéfinis
c[i, k] = a[i, j] * b[j, k];                         // j absent à gauche : sommé (un produit matriciel)
y[i] = A[i, j] * x[j] + b[i];                        // (Ax)ᵢ + bᵢ
double n2 = x[i] * x[i];                             // Σ xᵢ²
A[i, i] = 1;  d[i] = A[i, i];  c[i, j] = a[i] + b[j];  // la diagonale, la diffusion
h[i, j] = 1.0 / (i + j + 1);                         // les axes comme valeurs : leurs positions
```

- **Le côté gauche décide** : ses axes sont des axes de boucle, jamais sommés. Un axe absent à gauche
  apparaît **au moins deux fois** à droite (garde 1 : un axe oublié n'est jamais sommé en silence) et
  est sommé sur **la plus petite sous-expression qui contient toutes ses occurrences écrites**,
  quelles que soient les opérations : `exp(x[j] * y[j])` est exp(Σ xⱼyⱼ), `exp(x[j] * y[j]) * z[j]` est
  Σ exp(xⱼyⱼ) zⱼ.
- **Équivalences** : pour un axe de boucle, indexer commute avec toute opération point par point :
  `a = exp(x * y)` ≡ `a[i] = exp(x[i] * y[i])` ≡ `a[i] = exp(x * y)[i]`.
- **Les axes comme valeurs** : un axe vaut sa position, un `std::ptrdiff_t` à partir de 0, et c'est une
  occurrence comme une autre (`double m = p[k] * k;` est une espérance) ; sa longueur vient d'un
  tableau où il repère une dimension.
- **Un nom ferme ses axes** : `auto dot = x[j] * y[j];` est Σⱼ xⱼyⱼ, calculée là où on l'utilise, comme un
  scalaire ; `auto e = a[j];` (j une seule fois) est refusé à l'usage.
- **De la notation indicielle à un tableau** : `lever::make_mdarray[i, j](a[i] + b[j])`, la famille
  (aᵢ + bⱼ)ᵢⱼ comme un nouveau tableau (les crochets donnent l'ordre de ses dimensions).
- **Refusés, chacun avec un message qui nomme la règle** (à la compilation) : un axe une seule fois
  (garde 1), un axe lié par une réduction réutilisé dehors (garde 3), un axe qui ne repère aucune
  dimension, des longueurs statiques différentes, une somme de valeurs de vérité, un tableau entier
  mêlé à la notation indicielle (`v * x[i]` : l'indexer), les indices calculés (`x[i + 1]` : pas encore,
  design/decisions.md S26).
- Les sommes sont prises dans un **ordre fixé** (par lignes, un arbre par paires) : les mêmes bits quelle
  que soit la disposition (charte §2.3).

## Réductions, comparaisons, masques

Les réducteurs sont les objets de [`core`](../core/README.fr.md) — entre parenthèses des valeurs, entre
crochets des axes :

```cpp
lever::sum(x);  lever::max(a, 0.0);  lever::argmax(a);             // tableaux entiers, point par point
r[i] = lever::sum[j](a[i, j]);  r[i] = lever::argmax[j](a[i, j]);  // le long d'axes
auto n = lever::count[i](x[i] == y[i]);  bool ok = lever::all(a <= b);
lever::max(i, j);                                                   // la plus grande de deux positions
```

Ensembles vides : Σ vaut 0, Π vaut 1, `all` vrai, `any` faux, `count` 0 ; `min`, `max`, `argmin`,
`argmax` demandent un élément (contrat étroit) ; un NaN l'emporte. Les comparaisons de tableaux entiers
donnent des **masques** (`a < b` : l'ensemble {a < b}) ; `a == b` reste l'égalité de deux tableaux,
`lever::equal(a, b)` celle point par point. Dans une opération numérique, une valeur de vérité est un
crochet d'Iverson (`(x > 0) * x`) ; une somme de valeurs de vérité est refusée — `count`, `all` et `any`
disent ce qu'on veut. `lever::where(c, x, y)` choisit.

## Fonctions

Les fonctions élémentaires et spéciales s'appliquent aux tableaux et à la notation indicielle avec les
seuls en-têtes des bibliothèques (`lever::exp(x)`, `lever::exp(x[i])`, voir [`elementary_functions`](../elementary_functions/README.fr.md)) :
toute famille de `mdarray` définit le protocole `lever_map` de `notions/core/pointwise.hpp` (S53) ;
une fonction de l'utilisateur passe par `lever::vectorize(f)` : `soft[i] = f(x[i]) / lever::sum[j](f(x[j]))`.

**Sous-expressions communes.** Une fonction de la bibliothèque répétée dans une instruction sur les
mêmes valeurs est calculée une fois par élément : `c = lever::exp(x) / (1.0 + lever::exp(x))` coûte un
seul `exp`, comme `e * e` pour un `e = lever::exp(x)` nommé. C'est décidé une fois par instruction, et
les valeurs ne changent pas (les mêmes bits). Une fonction de l'utilisateur est appelée à chaque
occurrence, comme écrit, sauf si son type se déclare pur (`using lever_pure = void;`). Tableaux entiers
pour l'instant ; la notation indicielle suit (S37).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S19 (tableaux, expressions), S21 (positions,
axes, notation indicielle), S22 (comparaisons, masques), S26 (la notation tranchée), S28 (les
réducteurs), S29 (`make_mdarray`, `cast`, conversions exactes), S33 (expressions nommées), S34
(signes).
