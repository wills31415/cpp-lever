# `complex` — K[i] sur un anneau ou un type de nombres

> Traduction française de [`docs/complex/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/complex/README.md sha256:a0be41edcc57 -->

Niveau N3, strate M2. En-tête `<lever/complex.hpp>`, cible CMake `lever::complex` (elle utilise
`integer` et `rational`). Exemple :
[`examples/complex/gaussian_and_exact.cpp`](../../examples/complex/gaussian_and_exact.cpp).

## `lever::complex<K>` — `<lever/complex/complex.hpp>`

Les nombres complexes sur K, K[i] = K[X]/(X² + 1) : une construction d'anneaux (S36), dont la garantie
est celle de K. `z.real()`, `z.imag()` ; les parties se suivent en mémoire, comme dans `std::complex`.

```cpp
lever::complex<lever::rational> const z{1, 2};       // ℚ(i), exact
z * conj(z) == 5 && 1 / z == lever::complex<lever::rational>{lever::rational(1, 5), lever::rational(-2, 5)};
lever::complex<lever::integer> g{3, 4};             // les entiers de Gauss ℤ[i]
lever::complex<lever::modular<7>> f{2, 3};          // 𝔽₄₉, un corps (7 ≡ 3 mod 4)
lever::complex<double> w{0.1, 0.2};  w * w;         // chaque partie correctement arrondie
lever::complex<lever::certified<double>> c;         // une paire d'encadrements
```

| K | Structure | Division |
|---|---|---|
| un corps où −1 n'est pas un carré : `rational`, `modular<p>` avec p ≡ 3 mod 4 | `field` | exacte ; par zéro : la règle de K (`lever::outside_domain`) |
| un autre corps (`modular<5>` : −1 = 2²) ou un anneau commutatif (`integer`, `modular<12>`) | `commutative_ring` | aucune |
| `float`, `double` | aucune (pas un anneau, S2) | chaque partie correctement arrondie |
| `certified<F>`, `real` | aucune (S14, S17) | celle de K : encadrements, ou calculables |

- **Opérations** : `+`, `−`, `−` unaire, `·`, `/` (tableau), `==` (un `bool`, ou un `lever::tribool`
  sur les nombres certifiés et calculables), `conj(z)`, `norm(z)` = |z|² = a² + b² (dans K). O(1)
  opérations de K.
- **Sur `float` et `double`, la référence** (S27) : chaque partie de `z * w`, `z / w` et `norm(z)` est
  la valeur exacte correctement arrondie (au plus proche, égalités vers le pair), sous-normaux et
  dépassement compris. La formule des manuels ac − bd peut perdre tous ses chiffres (ac ≈ bd) ; ici,
  non. Sur `double`, un chemin rapide donne les mêmes bits : chaque partie calculée en arithmétique
  double-double avec une borne de son erreur, retenue quand toute valeur à moins de la borne s'arrondit
  au même double (environ 55 ns pour `z * w`, 115 ns pour `z / w` ; le quotient des manuels : 3 ns) ;
  sinon — à moins de 2⁻⁹⁶ environ d'un point milieu, près des sous-normaux — produits exacts et somme
  correctement arrondie, ou arithmétique rationnelle exacte (environ 20 µs pour un quotient). `float`
  prend le chemin exact. Une partie
  exactement nulle a le signe que donne la formule des manuels (+0 là où elle donne NaN). Avec une
  partie infinie ou NaN : la formule des manuels en arithmétique IEEE, et pour la division la
  récupération des infinis de l'annexe G du C.
- **Conversions** : toute valeur qui se convertit en K se convertit en nombre complexe réel (K ⊂ K[i]) ;
  tout type complexe muni de `real()` et `imag()`, dont `std::complex`, se convertit explicitement dans
  les deux sens. `lever::complex{1.0, 2.0}` déduit `complex<double>`.
- **Refusés** (S36) : `complex<int>` (les entiers machine débordent : `complex<lever::integer>` est
  ℤ[i]), `complex<vector<…>>` (pas de produit de deux vecteurs), les grandeurs.
- **Compositions** : `lever::vector<lever::complex<rational>, n>`, `lever::polynomial<lever::complex<K>>`
  (X² + 1 = (X − i)(X + i) sur ℚ(i)).
- **Fonctions** (dans [`elementary`](../elementary/README.fr.md), avec `<lever/elementary.hpp>`, dans
  n'importe quel ordre) : `arg(z)` et `abs(z)` correctement arrondis (`abs` aussi avec
  `lever::approximate`, plus rapide) ; `exp`, `log`, `sqrt`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh` avec
  `lever::approximate`, dans des bornes publiées, les coupures de l'annexe G du C. `complex<K>` déclare
  le protocole des nombres complexes (`<lever/core/complex_number.hpp>`, S53) : les fonctions prennent
  tout type qui le déclare, selon le type de ses parties, sans qu'`elementary` inclue `complex`.
- **Puissances** (S55) : `pow(z, n)` pour un entier machine n : sur double chaque partie correctement
  arrondie (dans `elementary`, sans étiquette : i² = −1 + 0i, (2 + 3i)² = −5 + 12i exactement), sur des
  parties exactes la puissance exacte (un n négatif sur un corps) ; `pow(z, w)` et `pow(z, x)` avec
  `lever::approximate`, chaque partie à 3 ulps plus 2^−64 (1 + |w log z|) |z^w| près, exactes pour un
  exposant entier et sur les axes ((−4 + 0i)^0,5 = 0 + 2i).
- **Sur float** (S56) : les mêmes fonctions sur `complex<float>`, calculées sur double et chaque partie
  arrondie une fois (à 1 ulp de float près ; mesuré 0,5), `arg` et `pow(z, n)` correctement arrondis en
  binary32 même.
- **Sur les certifiés et les réels calculables** (S58) : les mêmes fonctions sans étiquette, écrites une
  fois par leurs formules sur les parties (`<lever/elementary/complex_formulas.hpp>`) : sur `lever::real`
  chaque partie exacte (une lecture correctement arrondie), sur `lever::certified<F>` un encadrement
  (valide, pas toujours le plus serré) ; la détermination principale sur les coupures
  (`log(−1 + 0i) = iπ`), un argument à cheval sur une coupure `lever::undecidable`.
- **Pas encore** : la division euclidienne des entiers de Gauss (un domaine de théorie des nombres).

## Conception

[`design/decisions.md`](../../design/decisions.md) : S45 (`complex`), S36 (comment les constructions
se composent), S27 (garanties), S49 (fonctions).
