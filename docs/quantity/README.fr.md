# `quantity` — grandeurs physiques

> Traduction française de [`docs/quantity/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/quantity/README.md sha256:061e83dfb149 -->

Niveau N5, strate P0. En-tête `<lever/quantity.hpp>`, cible CMake `lever::quantity`.
Exemple : [`examples/quantity/kinetic_energy.cpp`](../../examples/quantity/kinetic_energy.cpp).

Une grandeur est une valeur d'un type de nombres T dans une unité U connue à la compilation — le type
de nombres d'abord, comme `std::chrono::duration<Rep, Period>` (charte §5.2 ; S36). La dimension découle
de l'unité et est vérifiée à la compilation ; les conversions entre unités sont exactes là où elles
peuvent l'être, et implicites là seulement.

```cpp
using namespace lever::si;
lever::quantity<int, kilometre> a = 3 * kilometre;
lever::quantity<int, metre> b = a;              // × 1000, exact : implicite
auto d = a + 500 * metre;                       // l'unité commune : quantity<int, metre>, 3500
auto e = lever::rational(1, 2) * (lever::rational(3) * kilogram) * lever::pow<2>(lever::rational(4) * metre / second);
e.in(kilojoule);                                // 3/125, exact sur ℚ
lever::cast<kilometre>(1500 * metre);           // 1 km : explicite, tronqué sur int
lever::cast<radian>(90.0 * degree, lever::approximate);   // π/2, à 2 ulps près
```

## Dimensions — `<lever/quantity/dimension.hpp>`

Une dimension est une valeur : L^a M^b T^c I^d Θ^e N^f J^g, les exposants des sept grandeurs de base de
l'ISQ des rationnels exacts (`lever::ratio`), calculés à la compilation. `lever::dimensions::force ==
mass * length / pow<2>(time)` ; `pow<1/2_q>(area) == length`.

## Unités — `<lever/quantity/unit.hpp>`

Une unité est une dimension et une **magnitude**, son facteur vers l'unité SI cohérente, exacte :
c · 10ᵉ · πᵏ avec c un rationnel de compilation (`lever::magnitude`, normalisée : des magnitudes égales
sont des valeurs égales). Le kilomètre vaut 10³, la minute 60, l'électronvolt 1,602176634 · 10⁻¹⁹, le
degré π/180. Une constante d'unité a son propre type (`lever::unit<V>`, vide), si bien que
`3 * kilometre` connaît son unité à la compilation ; les unités se multiplient, se divisent et
prennent des puissances entières (`pow<2>(kilometre) == mega * metre * metre`). `lever::si::one` (l'unité un du SI) est
l'unité sans dimension de magnitude 1.

## `lever::quantity<T, U>` — `<lever/quantity/quantity.hpp>`

T est un type de nombres (`int`, `double`, `rational`, un corps de l'utilisateur) ou un module
(`quantity<vector<rational, 3>, metre / second>` : une unité pour tout le vecteur) ; une grandeur n'est
jamais à l'intérieur d'un autre type. `q.value()` est le nombre d'unités du type ; `q.in(u)` le nombre
d'unités de u, exactement.

| Opération | Règle |
|---|---|
| `x * unit`, `quantity<T, U>(x)` | x unités (`3 * metre` est sur `int`, `3.0 * metre` sur `double`) |
| `+`, `−`, `==`, `<=>` (donc `<`, `<=`, `>`, `>=`) | une seule dimension ; entre unités, dans l'unité commune (le pgcd des magnitudes : km + m en mètres, h + min en minutes) ; les valeurs comme les donnent les opérations de T |
| `·`, `÷` | les unités se multiplient et se divisent ; les valeurs comme celles de T |
| `s * q`, `q * s`, `q / s` | un scalaire (un nombre, jamais une grandeur) |
| `pow<k>(q)` | k entier ; une racine est refusée (√2 ∉ ℚ) |
| conversion implicite | même dimension, et exacte : un facteur entier pour un type entier ; tout facteur rationnel pour un corps ; pour `float` et `double` un facteur entier ou l'inverse d'un entier, appliqué par une seule opération correctement arrondie ; jamais un facteur avec π |
| `lever::cast<U>(q)` | types entiers : la valeur exacte tronquée vers zéro ; corps : exacte |
| `lever::cast<U>(q, lever::approximate)` | `float`, `double`, tout facteur (π compris) : x fois le facteur arrondi une fois, à 2 ulps près |
| `lever::quantity_of<Q, D>` | le concept de toute grandeur de dimension D, quels que soient son unité et son type de nombres : `void f(lever::quantity_of<lever::dimensions::length> auto d)` |

Des unités de puissances de π différentes n'ont pas d'unité commune exacte : degrés et radians ne
s'additionnent pas (convertir l'un d'abord). Les grandeurs d'une unité sur un corps K forment un espace
vectoriel sur K (`lever::vector_space`, par adhésion explicite). Coûts : O(1) opérations de T.

## Le SI — `<lever/quantity/si.hpp>`

Brochure du SI, 9ᵉ édition (2019, BIPM), dans `lever::si` : les unités de base (table 2 : `metre`,
`kilogram`, `second`, `ampere`, `kelvin`, `mole`, `candela`) ; les unités dérivées à nom spécial
(table 4 : `radian`, `hertz`, `newton`, `pascal`, `joule`, `watt`, `coulomb`, `volt`, `farad`, `ohm`,
`siemens`, `weber`, `tesla`, `henry`, `lumen`, `lux`, `becquerel`, `gray`, `sievert`, `katal`) ; les
préfixes de `yocto` à `yotta` (table 7), comme unités sans dimension (`kilo * metre == kilometre`), et
quelques unités préfixées nommées (`gram`, `kilometre`, `millisecond`, `kilojoule`…) ; les unités hors
SI en usage avec le SI dont la valeur est exacte (table 8 : `minute`, `hour`, `day`,
`astronomical_unit`, `degree`, `arcminute`, `arcsecond`, `hectare`, `litre`, `tonne`, `electronvolt`).

## Pas encore

Les natures de grandeurs (le hertz et le becquerel sont ici la même unité, comme le joule et le newton
mètre) ; d'autres systèmes de grandeurs (CGS gaussien, unités naturelles) en paramètre ; les grandeurs
affines (degrés Celsius) ; les conversions avec π sur les nombres calculables (`real`).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S9 (`quantity`), S36 (le type de nombres d'abord,
la grandeur à l'extérieur), S47 (unités dans le type, magnitudes, conversions).
