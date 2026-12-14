# Charte de la refondation — version 1 (2026-12-04, nom et langue le 2026-12-05)

> Traduction française de [`design/charter.md`](charter.md), qui est la source et fait référence.

<!-- translation-of: design/charter.md sha256:38bbd39bd7fe -->

Statut : charte confrontée à une recherche documentaire,
décisions 1 à 30 tranchées avec l'utilisateur. À figer après le squelette vertical, qui doit
valider les points marqués « à mesurer ». Remplace les « priorités de conception » de l'ancien
dépôt.

Structure : mission → invariants → ordre des qualités → principes → architecture → méthode. Les
moyens (concepts, `constexpr`…) servent les principes et ne sont pas des priorités.

## 0. Identité

- **Nom : C++ LEVER — *Library for Exact, Verified and Elegant Reasoning*** (adopté le
  2026-12-05). Le levier d'Archimède, qui dans *La Méthode* découvre des théorèmes de géométrie en
  pesant des figures sur un levier : la physique sert à trouver, les mathématiques à prouver.
  « C++ LEVER » se lit aussi « clever ».
- Graphie : `lever` dans le code ; **LEVER** en majuscules dans tout le texte, titres compris (c'est
  un sigle ; aucune ambiguïté avec le verbe français), **C++ LEVER** en titre.
- Formes : espace de noms `lever` ; inclusions `<lever/<bibliothèque>>`, sans extension ;
  paquet CMake `find_package(lever)` ; cibles `lever::<bibliothèque>` et `lever::lever` ; macros
  `LEVER_…` ; dépôt `cpp-lever` (un nom de dépôt GitHub ne peut contenir `+`), décrit « C++ LEVER —
  Library for Exact, Verified and Elegant Reasoning ».
- Langue : l'anglais partout (code, commentaires, messages, documentation) ; le français comme
  première traduction de la documentation seulement, la CI signalant toute traduction plus
  ancienne que sa source. Les identifiants restent en anglais.

## 1. Mission

Permettre à un expert en mathématiques ou en physique de lire et d'écrire, dans la notation de
son domaine et sans syntaxe lourde, du code fidèle à la théorie, qui s'exécute avec la puissance
du C++, calcul scientifique de production compris (tester et valider des hypothèses, simuler).

Horizon : toutes les mathématiques et toute la physique ; la physique est le dernier niveau et
dépend des mathématiques.

Fidélité = **notation fidèle + honnêteté des résultats**.

### Périmètre

- **Parallélisme** (cœurs, SIMD) : dans la mission.
- **GPU** : différé, conception compatible dès maintenant (couche d'exécution interne à blocs fixes,
  remplaçable ; espace mémoire en paramètre ; pas d'atomique flottante sur le chemin par défaut).
- **Distribué** : différé ; conception compatible (données partitionnables, algorithmes
  décomposables, réductions et tirages indépendants du découpage) ; couche de communication (MPI…)
  plus tard, en bibliothèque optionnelle à dépendance déclarée.
- **Identités** : testables en un point (numérique ou rigoureux), pour tout point (symbolique), en
  loi (structurellement ou statistiquement). Issues : **prouvé**, **réfuté** (avec témoin),
  **probable** (erreur ε rigoureusement bornée, ex. Schwartz–Zippel sur évaluation exacte),
  **indécidé** (à un budget donné). Le statistique a son vocabulaire : « rejeté / non rejeté au
  niveau α » (test, n, p), jamais « égales ». Pas de conversion implicite en `bool` hors prouvé ou
  réfuté (sinon `lever::undecidable`).

### Hors du périmètre

- Visualisation graphique (bibliothèques tierces).
- Interopérabilité avec la bibliothèque standard : pas un sujet avant la maturité.

## 2. Invariants

### 2.1 Honnêteté des résultats

Aucun résultat ne prétend plus que sa garantie. La garantie (exact, certifié, approché à une borne
près) est portée par le type : celui de la valeur, ou celui d'une étiquette de l'appel. Une
opération sans étiquette donne la garantie de référence (exacte sur un corps exact, correctement
arrondie en virgule flottante) ; une garantie plus faible se demande par une étiquette
(`lever::approximate`), et tant que la référence n'existe pas, l'appel sans étiquette est refusé à
la compilation. Une comparaison qu'on ne peut trancher le dit.

- **Borne de l'approché** : chaque fonction approchée publie sa borne et précise si elle est directe
  (sur le résultat) ou inverse (sur les données) ; algorithmes stables au sens inverse.
- **Aliasing** entre résultat et opérandes : exclu par construction ou détecté, jamais seulement
  documenté.

### 2.2 Vérifiabilité

Toute garantie déclarée est testée contre une référence indépendante, du rang le plus haut
disponible :

1. implémentation indépendante en haute précision (mpmath) ;
2. seconde implémentation d'algorithme différent ;
3. propriétés mathématiques (tests métamorphiques, identités) ;
4. tests statistiques, au niveau annoncé, tests d'une session comptés.

`exact` : coïncide au bit près ; `certifié` : encadre la référence ; `approché` : respecte sa borne.
Une fonction sans référence possible ne déclare que ce qu'on peut vérifier. Les contrôles du
niveau 4 (§4.4) sont eux aussi testés.

### 2.3 Reproductibilité (sens numérique)

| | Propriété | Constant | Ce qui varie |
|---|---|---|---|
| R1 | répétabilité | bits | rien (même build, mêmes entrées, même configuration) |
| R2 | indépendance des ressources | bits | nombre de cœurs ou de nœuds, découpage |
| R3 | portabilité | bits | compilateur, plateforme, options, CPU contre GPU |
| R4 | stabilité entre versions | bits | version de la bibliothèque |
| R5 | en loi | loi | chemin de calcul |

- **R1 : invariant du chemin par défaut.** Tout ce qui n'est pas marqué `lever::unordered` est
  répétable, sans dépendance à l'ordonnancement. Une variante non déterministe plus rapide
  (atomiques flottantes, asynchrone) peut être ajoutée, nommée explicitement et locale, seulement
  sur un cas mesuré. Les noyaux du chemin par défaut ne choisissent pas leur chemin de code selon le
  processeur à l'exécution (largeur vectorielle fixée par le build).
- **R2 quand il est gratuit** : taille de bloc constante (jamais fonction du nombre de cœurs), arbre
  de combinaison fonction de (n, bloc) seulement, répartition dynamique des blocs permise ;
  réductions R2 par défaut dans les solveurs ; itératifs, adaptatifs par générations, Monte-Carlo
  par lots ; tirages indexés par l'identité des variables (flux à compteur). Ailleurs, la
  dépendance aux ressources est documentée.
- **R3** : mêmes bits à build égal ; ailleurs, même résultat à la borne près ; mêmes bits partout
  pour l'exact (arrondi correct). La somme exacte (superaccumulateur) donne R2 + R3.
- **R4** : les bits peuvent changer à toute version (même version = mêmes bits) ; chaque changement
  est noté au CHANGELOG avec les fonctions touchées (empreintes). Un résultat exact déterministe ne
  change jamais.
- **R5** : règle écrite pour les tests statistiques.

## 3. Ordre des qualités

> **invariants > notation fidèle > temps d'exécution > temps de compilation**

La bibliothèque porte la complexité pour que les conflits restent rares (`inverse(A) * b` résolu
sans inverse) ; quand ils existent, la notation l'emporte (pas d'annotation à la `noalias()`), et une
échappée explicite vers le bas niveau reste offerte.

## 4. Principes

### 4.1 Options du compilateur

Une option ne casse jamais une garantie en silence.

- **GCC** : refus de `__FAST_MATH__`, `__FINITE_MATH_ONLY__`, `__ASSOCIATIVE_MATH__`,
  `__RECIPROCAL_MATH__`, `__NO_SIGNED_ZEROS__` (toutes vérifiées sous GCC 14 ; pas de pragma fiable).
- **Clang** : protection locale `#pragma float_control(precise, on, push)` + `#pragma clang fp
  contract(off)` là où la fma est interdite (`float_control` la réactive) ; `unfused_mul` gardé ;
  refus de `__FAST_MATH__` et `__FINITE_MATH_ONLY__` ; job de CI compilant les tests de `floating_point_arithmetic` sous les
  options indétectables (`-fassociative-math -freciprocal-math -fno-signed-zeros
  -fno-trapping-math -ffp-contract=fast`).
- **MSVC** : refus de `_M_FP_FAST` ; protection par `float_control`, `fp_contract`, `fenv_access`.
- **Sous-normaux mis à zéro à l'exécution** (FTZ/DAZ, `crtfastmath.o`) : vérification unique avant
  toute fonction exacte ou certifiée, qui refuse.

### 4.2 Complexité

Portée par la bibliothèque, jamais par l'utilisateur : ce qui se lit comme les mathématiques se
comporte comme les mathématiques, à la vitesse du code écrit à la main. Acceptée en échange d'un
gain réel ; **confinée**, **testée** à proportion de son risque, **mesurée** dans ce qui atteint
l'utilisateur (temps de compilation par bibliothèque, messages d'erreur).

- **Types réguliers** : tout objet rendu est régulier (copie, affectation, égalité cohérentes),
  nommé « vue », une expression, ou un nombre dont l'égalité n'est pas décidable (certifié, réel :
  copie et affectation régulières, `==` à trois valeurs).
- **Expressions paresseuses** : un calcul sur des familles (tableaux, variables aléatoires) donne
  une expression, évaluée par ce qui la reçoit, en une boucle, sans temporaire, chaque
  sous-expression commune une seule fois ; `x = a + b + c` reste une seule boucle. Une expression
  emprunte les opérandes nommés et possède les temporaires. `auto e = a + b;` nomme une expression,
  évaluée à chaque usage ; `lever::mdarray x = a + b;` est une valeur. Un nom ferme ses axes : une
  expression nommée n'emporte aucun axe libre hors de son instruction. Sa durée de vie est vérifiée
  par le compilateur là où il le peut, et dans la construction vérifiée. Mesuré
  (design/decisions.md S19, S26) : posséder les opérandes par copie à l'écriture ralentit chaque
  écriture d'élément de 1,6 à 20 fois.

### 4.3 Temps

Le temps d'exécution prime sur le temps de compilation ; ni l'un ni l'autre ne prime sur les
invariants. Budget de compilation par en-tête public, mesuré en CI (unité témoin par bibliothèque, trois
compilateurs) ; un dépassement est un défaut.

### 4.4 Erreurs

Trois cas séparés :

1. **Bogue de l'appelant** (précondition) : hiérarchie de détection ci-dessous.
2. **Valeur exceptionnelle d'un type qui la représente** : sémantique IEEE 754, sans arrêt ; un NaN
   n'est jamais avalé en silence.
3. **Résultat absent du type** (`rational(1)/0`) : erreur signalée (exception ou type de résultat),
   contrôle à l'entrée.

Hiérarchie de détection :

1. **Impossible par construction** : notation sans indice, notation indicielle, indices issus du
   tableau.
2. **Détecté à la compilation** : dimensions statiques, unités, littéraux vérifiés (`consteval`).
3. **Vérifié une fois à l'entrée**, puis porté par le type (« parse, don't validate ») ; facultatif
   quand le contrôle est négligeable.
4. **Contrôlé selon le build** : contrats étroits de l'écriture de bas niveau ; macro de la
   bibliothèque aux quatre sémantiques des contrats C++26 (ignorer, observer, imposer, imposer
   vite), fixée par cible et identique dans toutes les unités, remplacée par `pre` /
   `contract_assert` quand les compilateurs de la CI les offriront ; mode durci de la bibliothèque
   standard dans les jobs Debug et Sanitizers.

Règle de coût : un contrôle négligeable devant le travail de l'opération est toujours fait (code
ordinaire, pas un contrat). **Règle de Lakos** : une fonction à contrat étroit n'est pas `noexcept`
(code release identique, mesuré) ; une fonction à contrat large peut l'être.

### 4.5 Puits du succès

L'écriture la plus sûre est aussi la plus courte ; la syntaxe s'alourdit en descendant la
hiérarchie, jamais l'inverse. Vérifié sur le squelette (longueur, vitesse, message d'erreur contre
la boucle à la main).

### 4.6 Ouvert et fermé

Les types qui portent une garantie de la bibliothèque (`integer`, `rational`, `real`,
`certified<F>`) sont fermés. Les structures (groupe, anneau, corps, espace vectoriel…) sont ouvertes
par adhésion explicite et suite de conformité ; un résultat sur un type de l'utilisateur est garanti
relativement à l'arithmétique de ce type.

### 4.7 Admission d'une notion

Axiomes énonçables, suite de conformité, et soit un algorithme dont elle est le cadre le plus
abstrait, soit une notion admise qui en a besoin pour être énoncée fidèlement.

### 4.8 Bon voisinage

Macros préfixées ; aucune sortie imposée ; aucun état global (arrondi, drapeaux flottants) modifié
sans être restauré ; version lisible à la compilation et à l'exécution ; pas d'interrupteur global
de comportement.

### 4.9 Documentation et stabilité

Chaque fonction publique documente sa garantie, son domaine de définition, son coût, sa consommation
d'aléa et sa sémantique des valeurs exceptionnelles. Une politique de stabilité de l'interface
(dépréciation, versions sémantiques) sera fixée avant la v1.

## 5. Architecture

### Domaine, bibliothèque, notion

- Un **domaine** est un champ des mathématiques ou de la physique, tel qu'un cours ou la Mathematics
  Subject Classification le nomme (algèbre linéaire, probabilités, relativité). Les domaines classent
  et documentent ; ils sont côte à côte et s'emploient les uns les autres : aucune règle d'inclusion
  ne porte sur eux. Un domaine peut avoir des sous-domaines.
- Une **bibliothèque** est l'unité de l'architecture : ce que déclare `lever_add_library` — un seul
  en-tête public `<lever/<bibliothèque>>`, sans extension, une cible `lever::<bibliothèque>`, une
  page de documentation, des dépendances déclarées et sans cycle. Toutes les règles de cette section
  portent sur les bibliothèques. Une bibliothèque appartient à un domaine ; celle qui ne relève
  d'aucun champ — le noyau, la version — est dans `infrastructure`. Un domaine peut avoir plusieurs
  bibliothèques, chacune placée par ce dont elle a besoin, non par son domaine (les nombres
  complexes : `complex`, et leurs fonctions dans `elementary_functions`).
- Une **notion** est un en-tête à l'intérieur d'une bibliothèque : un type, ou une famille de
  fonctions. L'utilisateur inclut des bibliothèques, jamais une notion ; les bibliothèques incluent
  les notions les unes des autres.

### Les noms

- **Le nom d'une bibliothèque dit ce qu'elle contient, en mots entiers** : son type principal au
  singulier (`integer`, `polynomial`, `quantity`), une collection au pluriel (`generators`, `sets`,
  `big_integers`), ou son champ (`algebra`, `probability`, `linear_algebra`,
  `floating_point_arithmetic`). Une abréviation seulement quand elle domine dans la littérature et
  n'a qu'un sens en calcul scientifique (`mdarray`). Ce nom est celui de l'en-tête, de la cible et
  de la page de la bibliothèque.
- **Les noms d'une bibliothèque vont dans `lever::` quand ils sont la notation mathématique**
  (`integer`, `matrix`, `exp`). Une bibliothèque a son propre espace de noms, à son nom, quand ses
  noms sont des mots courants (`sets::interval`), un catalogue (`probability::laws`), ou la
  machinerie du substrat.
- **Un alias pour un espace de noms** long, ou inutilisable tel quel : recommandé, employé dans
  toute la documentation, défini chez l'utilisateur et jamais par la bibliothèque (`namespace meas
  = lever::measure_theory;`). Il se décide avec sa bibliothèque, en préférant l'abréviation en
  usage dans le domaine ; la bibliothèque le déclare, et la CI vérifie qu'aucun autre n'est écrit.

### 5.1 La strate et la marque générique

- **Strate de contenu** (ordre mathématique). Une strate reçoit ce que demande la définition de son
  objet (§5.2, point 7) : M0 Logique et ensembles — des valeurs de vérité et des ensembles ; M1
  Structures mères — des axiomes, sans modèle (ordre, algèbre générale, noyau de topologie,
  catégories comme vocabulaire) ; M2 Nombres — un système de nombres construit sans polynôme ni
  matrice (les entiers, quotients, fractions, complétion, paires, encadrements) ; M3 Mathématiques
  finies — un nombre fini de nombres ou d'éléments, sans limite (polynômes, matrices, graphes,
  tirages finis, et les nombres qui en ont besoin : corps finis, nombres algébriques) ; M4 Analyse
  — une limite (convergence, dérivée, intégrale, série, mesure) ; M5 Branches — en plus de
  l'analyse, une notion de plus (géométrie différentielle, probabilités…), sans ordre entre elles ;
  P0 Métrologie ; P1 Espace-temps ; P2 Théories ; P3 Domaines indépendants. Hors strate : le noyau,
  sur lequel tout repose, et le substrat, placé par besoin et non par son objet — ce sur quoi les
  autres sont bâties (le calcul machine : `floating_point_arithmetic`, grands entiers, mdarray, générateurs, couche
  d'exécution), quelles que soient ses mathématiques. L'ordre est un losange à sa base : le substrat et les théories (M0, M1) reposent
  tous deux sur le noyau et s'ignorent ; les nombres (M2) reposent sur les deux.
- **La marque générique** (nature du code) : une bibliothèque générique ne nomme aucun type de
  nombres concret ; elle est écrite sur les théories — les strates M0 et M1, elles-mêmes
  génériques. Les autres sont concrètes : les types de nombres, les réaliseurs de ef et sf.

Les lettres : M pour mathematics, P pour physics.

**Double règle**, vérifiée par le graphe d'inclusion : jamais d'inclusion contre l'ordre des
strates — d'une strate plus haute, ou entre le substrat et les théories — ; une bibliothèque
générique n'inclut aucune bibliothèque concrète des strates sauf spécialisation nommée.
**Toute dépendance entre bibliothèques est déclarée**, et toute déclaration est utilisée : ce qu'une
bibliothèque inclut est écrit dans sa déclaration (le noyau excepté, que toutes incluent), vérifié
dans les deux sens et sans cycle. Domaine, strate, marque générique et dépendances sont des
métadonnées de `lever_add_library`. Indicateurs en CI : profondeur du graphe, taux d'utilisation des
inclusions, composantes fortement connexes. Repli si impraticable : les dépendances déclarées et la
marque générique seules.

### 5.2 Placement

1. Topologie scindée (noyau en M1, reste en M3–M4).
2. Catégories : vocabulaire en M1 ; la théorie, là où son objet se définit (point 7).
3. Nombres après les structures mères (`rational` adhère à `field` ; ℝ par complétion).
4. Algorithmes dans le domaine du problème qu'ils résolvent (pas de domaine « numérique »).
5. Toute la métrologie en P0, plusieurs systèmes d'unités (SI, naturelles, gaussiennes) comme
   contenu daté et versionné ; les théories utilisent les grandeurs sans les définir ; physique
   paramétrée par le type de nombre.
6. **Pas d'en-tête de pont.** Chaque chose vit là où se trouve tout ce dont elle a besoin. Quand
   deux bibliothèques doivent travailler ensemble — les fonctions de l'une sur les objets de l'autre —
   chacune lit un protocole défini en dessous des deux (dans `core`, ou dans la plus basse bibliothèque
   que toutes deux incluent) que l'autre adopte : trouvé par la recherche dépendante des arguments
   (`lever_map`) ou déclaré par le type (`lever_row_major`, `lever_complex_parts`,
   `lever_enclosure_access` : une adhésion honnête, §4.6). Les en-têtes des deux bibliothèques, dans
   n'importe quel ordre, suffisent toujours : jamais un troisième en-tête à inclure à la main,
   jamais un résultat qui dépend de l'ordre des inclusions (S51, S53).
7. **La strate d'une bibliothèque est celle de son objet.** Une bibliothèque parle d'un objet — un
   type, une famille de fonctions, une théorie — et se place dans la strate la plus basse où cet
   objet peut être défini, quel que soit son domaine. Ce qui se calcule à partir de l'objet seul
   vient avec lui : un type de nombres apporte ses fonctions et son écriture, une structure sa suite
   de conformité. Une notion placée plus haut que ses mathématiques ne l'exigent est seulement moins
   réutilisable : elle descend quand une bibliothèque plus basse en a besoin.
8. **Une fonction appliquée au type d'une autre bibliothèque vit avec la fonction ou avec le type,
   jamais ailleurs.** Avec la fonction, quand elle s'écrit sur ce que le type déclare par un
   protocole (ses parties, ses bornes, ses éléments) : elle vaut alors pour tout type qui le
   déclare, ceux de l'utilisateur compris, et sa bibliothèque n'inclut pas celle du type. Avec le
   type, quand son algorithme a besoin de la représentation du type : le type apporte alors la
   fonction (point 7). Jamais dans une troisième bibliothèque (point 6).

### 5.3 Niveau symbolique

Types par classe d'expressions (le type dit ce qui est décidable : `bool` pour les polynômes,
verdict pour les expressions élémentaires), au-dessus des nombres ; d'abord les constantes à la
manière de Calcium (extension de `real`), puis polynômes et fractions, puis élémentaires ; hors
squelette. Note : `^` n'est pas une puissance en C++ (notation à trancher).

### 5.5 Notation : puissances et racines (à revoir à l'implémentation)

- `^` n'est jamais surchargé (priorité inférieure à `+` : `x^2 + 1` serait lu `x^(2+1)`, faux en
  silence).
- Exposant ou indice connu à la compilation (préféré) : `pow<y>(x)`, `root<y>(x)`, avec y rationnel
  exact (`pow<2>(x)`, `pow<1/3_q>(x)`, `root<3>(x)`) ; le littéral `1/3_q` produit à la compilation un
  rationnel de taille fixe accepté entre `< >`, converti en `rational` ailleurs. Base négative permise
  si le dénominateur de l'exposant est impair (`pow<1/3_q>(-8.0)` = −2).
- Connu à l'exécution (acceptable) : `pow(x, y)`, `root(x, y)` ; si y est entier ou rationnel exact,
  même règle ; si y est réel, x ≥ 0 (§4.4).
- `sqrt(x)` = `root<2>(x)`, seul raccourci (le symbole √) ; ni `square`, ni `cube`, ni `cbrt`.
- Grandeurs physiques : seules les formes à la compilation (dimension calculée avec l'exposant
  rationnel exact).

### 5.4 Distribution

En-têtes seuls, avec une frontière interne prête pour une cible compilée facultative (noyaux non
génériques), après mesure de l'inlining et de la vectorisation ; en-têtes précompilés pour la CI ;
pas de modules tant qu'Apple Clang est dans la CI.

## 6. Méthode de la refondation

1. Charte (ce document) ; recherche sur la CI ; figer.
2. Squelette vertical minimal (entier → rationnel → corps → Kⁿ → grandeur physique), équipé dès son
   premier niveau d'un banc de compilation, d'une suite de conformité par théorie et de la mesure
   du puits du succès ; il traverse les deux coordonnées et valide les points « à mesurer ».
   Garde-fou : effet du second système (Brooks, 1975), « Remember the Vasa » (P0977).
3. Transplantation un à un des algorithmes éprouvés de l'ancien dépôt, chacun revu ; l'ancien dépôt
   reste figé à son dernier tag.

### Processus : automatiser plutôt que consigner

Toute étape récurrente du circuit est rendue impossible à mal faire (par construction), sinon
vérifiée ou exécutée automatiquement (script, hook, workflow). Une consigne écrite n'est qu'un
dernier recours, et sa présence signale une automatisation à faire. Raisons : moins d'erreurs
évitables, de part et d'autre ; moins de tokens dépensés hors de ce qui a de la valeur.

### Travail parallèle à plusieurs agents : différé, conception compatible

Le circuit actuel suppose un seul agent. Une version future pourra faire travailler plusieurs
agents en parallèle ; dès maintenant, rien ne doit l'empêcher : étapes automatisées plutôt que
consignes (§ précédent), PR indépendantes les unes des autres, pas de fichier que toute PR modifie
(CHANGELOG en fragments, un fichier par changement, assemblés à la publication), bibliothèques aux
frontières nettes (strates et feuilles indépendantes, §5.1).

### Fluidité

Chaque vérification s'exécute une seule fois, à l'endroit le moins coûteux qui la garantit : la CI
est la seule porte, le local se limite aux vérifications rapides utiles pendant le codage. Aucune
attente inutile : l'étape suivante se prépare pendant la CI de la précédente. Un confort, pas un
absolu : jamais au détriment d'un invariant.

## 7. CI et circuit (décisions du 2026-12-04)

### 7.1 Trois niveaux

1. **Projet** (écrit par l'utilisateur, seul fichier de configuration) : ce que la bibliothèque
   promet — plateformes, compilateurs et versions, bibliothèques standard, variantes de build
   (exprimées par plateforme : la fma n'est une variante que là où la cible de base n'en a pas).
2. **Dépôt** (code, écrit une fois) : réalisation déduite de chaque configuration (runner, image
   épinglée par condensat), jobs d'infrastructure sur la meilleure option, règles de
   fonctionnement génériques — aucune règle ne nomme un système ou un compilateur ; elles portent
   sur des propriétés déclarées (capacités : `tsan`, fma…) ou mesurées (durées, délais).
3. **Plateforme** (faits du fournisseur, en lecture seule, datés et sourcés) : jobs simultanés par
   réserve, taille et expiration du cache, retraits annoncés.

Les mesures (durées, taux de succès du cache, échecs uniques par configuration) sont produites
automatiquement, jamais écrites à la main.

### 7.2 Circuit

- Une seule PR ouverte vers `main` à la fois ; l'étape suivante se prépare en local pendant la CI.
  Branche à jour exigée ; pas de run après fusion (la PR a testé l'arbre fusionné).
- Le circuit écrit sous une identité propre (une application installée sur ce seul dépôt), dont
  les pushes et les PR déclenchent les workflows sans approbation ; sa clé n'est jamais remise à un
  workflow que déclenche une PR.
- Réconciliation automatique : une PR en retard sur `main` est mise à jour, et un run qui n'a échoué
  que sur les règles du circuit est relancé. Seul un run de l'événement de la PR compte pour elle :
  une tête sans run est signalée, jamais relancée à la main (`workflow_dispatch`), ni fermée et
  rouverte. Conflits signalés.
- PR de version tenue à jour automatiquement (numéro déduit des étiquettes, CHANGELOG assemblé des
  fragments) ; la fusionner est la décision de l'utilisateur ; tag et publication suivent.
- Forme parallèle (plusieurs agents) : différée (merge queue via organisation ou piles natives).

### 7.3 Jobs

- **Architecture**, à chaque PR, bloquant : double règle et cycles, en-têtes compilables seuls (sans
  PCH), macros préfixées, toute adhésion couverte par sa suite de conformité, toute empreinte changée
  citée au CHANGELOG, `static_assert(!noexcept)` engendré pour chaque contrat étroit ; indicateurs
  (profondeur, utilisation des inclusions) non bloquants.
- **Suites de conformité** : cadre maison (graine fixe, trois verdicts selon la garantie, réduction
  des contre-exemples) ; une dépendance de test externe se reconsidère s'il grossit.
- **Contrats** : quatre sémantiques testées dans les jobs Sanitizers ; test d'ODR à l'édition de
  liens ; mode durci de la bibliothèque standard.
- **Défenses §4.1** : test d'échec attendu par option détectable ; job Options en `-O2` déclenché par
  les chemins concernés, bloquant ; test des sous-normaux dans tous les jobs.
- **R5** : en PR, graines fixes et α global compté (Holm) ; en run de fond, graines neuves et
  batteries, non bloquantes ; un échec déclenche une relance sur suites disjointes, puis un ticket.
- **R2 et concurrence** : test à plusieurs nombres de threads (mêmes bits) dès que la couche
  d'exécution existe ; ThreadSanitizer là où la capacité existe, déclenché par chemins, complet en
  run de fond.
- **Budget de compilation** : vérifier d'abord la lecture des compteurs d'instructions sur les
  runners ; mesure en instructions, bloquante seulement au-delà d'un budget absolu par bibliothèque ;
  temps médian relevé ailleurs.
- **Mutation et fuzzing** : runs de fond ; mutation du diff en PR, non bloquante, après mesure du coût.
- **En-têtes précompilés** : mesurés sur le squelette ; s'ils sont adoptés, seulement stables, ajoutés
  à la fermeture d'inclusion de chaque test.
- **Instabilité** : tests nouveaux ou modifiés répétés N fois ; ordre aléatoire à graine enregistrée ;
  délais par configuration calculés sur l'historique.
- **Matrice** : échecs uniques comptés par configuration ; une configuration ne quitte le « chaque
  PR » que sur preuve et décision de l'utilisateur.

### 7.4 Runs de fond

Déclenchés au repos (deux heures sans activité, au plus une fois par 24 heures), annulés dès qu'une
PR démarre, placés là où la réserve a de la place, jamais bloquants pour une PR. Un échec est une
anomalie de la CI (la base ne reçoit que des PR vertes : un test que la sélection a manqué, une
machine, un environnement qui a changé, un test instable) : il est consigné, et la version attend
qu'il soit expliqué.

**Veille de la plateforme** : tout ce dont le dépôt dépend chez le fournisseur (runners, images,
outils et versions, actions, environnements d'exécution, limites) est inventorié automatiquement ;
les annonces de fin de support et de changement sont confrontées à cet inventaire, avec une alerte
assez tôt pour agir sans urgence. Une nouvelle version stable d'un compilateur promis fait ouvrir
une PR qui met à jour le fichier Projet ; la fusionner reste la décision de l'utilisateur.

### 7.5 Base de l’optimisation

Une PR ne compile et ne teste que ce qu'elle touche (sélection par le graphe d'inclusion,
sur-approximée ; chemin inconnu ⇒ tout). La durée d'un run est celle de son job le plus lent
(chemin critique, mesuré) : une configuration ajoutée ne la change que si elle devient la plus lente
ou attend une place.

### 7.6 Caches et références

- **Cache de compilation** hérité de PR en PR : chaque PR dépose son cache ccache en artefact par
  configuration ; la suivante part de celui de la dernière PR fusionnée ; aucun job après fusion,
  même règle pour tous les systèmes ; délai de garde court sur la restauration. Repli si la
  vérification sur le squelette échoue : rafraîchissement au repos seulement, pour tous. Taux de
  succès mesuré pour information.
- **Magasin de références** durable (release dédiée, adressé par contenu), alimenté aussitôt par le
  run qui calcule ; nettoyage par marquage (tête de `main`, versions publiées, PR ouverte) puis
  balayage, en run de fond ; une suppression à tort coûte au pire un recalcul.

### 7.7 Fichier Projet (décisions de l'utilisateur)

- Familles : Linux, macOS, Windows, toutes testées à chaque PR ; aucune n'a de statut particulier.
- Architectures : Linux x86-64 et arm64 ; macOS x86-64 (au moins jusqu'à la fin du support) ;
  Windows x86-64.
- Versions : la plus ancienne promise (Release seulement) et la plus récente (toutes les variantes)
  de chaque compilateur ; la plus ancienne, choisie par l'utilisateur, fixe ce que le code peut
  utiliser. Minimums : GCC 14, Clang 18. Apple Clang et MSVC : la version de l'image.
- Bibliothèque standard : celle par défaut de chaque plateforme (libstdc++ sous Linux, libc++ sous
  macOS, MSVC STL sous Windows) ; les trois sont ainsi couvertes.

### 7.8 Inventaire des jobs : une fonction du fichier Projet

**Jobs par configuration** (ce qui dépend du compilateur ou de la plateforme) : pour chaque
plateforme p, compilateur c de p et version v de c (sans doublon), un job par variante applicable :

- **Release** (`-O2`, sans instrumentation) : toujours ; ses versions les plus récentes portent en plus
  les tests d'options flottantes (§4.1).
- **Vérification** (sanitizers disponibles, bibliothèque standard durcie, macro de contrats en mode
  « imposer ») : si v est la plus récente.
- **FMA** : si v est la plus récente et que la cible de base de p n'a pas de fma (propriété de
  l'architecture).

**Jobs uniques** (ce qui ne dépend que de notre code), chacun une fois, sur la première
configuration capable dans l'ordre du fichier Projet : Références, Architecture (graphe, double
règle, en-têtes autonomes, unités témoins du budget de compilation), Concurrence (ThreadSanitizer),
Paquet (installation et `find_package`), Synthèse.

**Déterminisme** : l'inventaire = F(fichier Projet, tables déclarées) ; le contenu d'un job =
G(fichier Projet, diff de la PR). Aucune entrée cachée :

1. les versions sont des numéros explicites dans le fichier Projet (jamais « la dernière » résolue
   au run ; la veille propose une PR pour les changer) ;
2. les propriétés (sanitizers disponibles, fma de base d'une architecture, capacité
   ThreadSanitizer…) sont des tables déclarées et versionnées, jamais détectées sur le runner ;
3. un job sans test concerné existe quand même et finit aussitôt (« rien à tester ») : la
   sélection change le contenu, jamais l'inventaire ;
4. limite déclarée de R1 : les images macOS et Windows du fournisseur ne s'épinglent pas ; la
   veille consigne chaque changement d'image.

**Inventaire de référence** versionné : un test vérifie à chaque PR que F(Projet) le reproduit ;
toute modification de la promesse montre dans le diff les jobs ajoutés ou retirés.

La CI affiche l'inventaire calculé, l'ordre des jobs et le pic de demande simultanée, comparé à la
capacité des réserves (niveau Plateforme) ; au-delà, elle avertit. Réduire l'inventaire, c'est
modifier la promesse (fichier Projet), jamais la CI. Choix actuels, validés : 26 jobs, pic de 21 à 23
(quelques jobs courts attendent ; le chemin critique reste macOS).

Non couvert, sciemment : la compilation sans optimisation (`-O0`), proche de Vérification (`-O1`).

## 8. Questions ouvertes

- Vérification des marques avant la première version publique.
