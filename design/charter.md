# Charter of the refoundation — version 1 (2026-12-04; name and language 2026-12-05)

Status: charter checked against a literature review,
decisions 1 to 30 settled with the user. To be frozen after the vertical skeleton, which must
validate the points marked “to be measured”. Replaces the “design priorities” of the old
repository.

Structure: mission → invariants → order of qualities → principles → architecture → method. The
means (concepts, `constexpr`…) serve the principles and are not priorities.

## 0. Identity

- **Name: C++ LEVER — *Library for Exact, Verified and Elegant Reasoning*** (adopted on
  2026-12-05). Archimedes’ lever: in *The Method*, he discovers theorems of geometry by weighing
  figures on a lever; physics serves to find, mathematics to prove.
  “C++ LEVER” also reads as “clever”.
- Spelling: `lever` in code; **LEVER** in capitals throughout the text, titles included (it is
  an acronym; no ambiguity with the French verb), **C++ LEVER** in titles.
- Forms: namespace `lever`; includes `<lever/<library>>`, without extension; CMake
  package `find_package(lever)`; targets `lever::<library>` and `lever::lever`; macros
  `LEVER_…`; repository `cpp-lever` (a GitHub repository name cannot contain `+`), described as
  “C++ LEVER — Library for Exact, Verified and Elegant Reasoning”.
- Language: English everywhere (code, comments, messages, documentation); French only as the
  first translation of the documentation, with CI flagging any translation older than its
  source. Identifiers stay in English.

## 1. Mission

Enable an expert in mathematics or physics to read and write, in the notation of their field and
without heavy syntax, code that is faithful to the theory and runs with the power of C++,
production scientific computing included (testing and validating hypotheses, simulating).

Horizon: all of mathematics and all of physics; physics is the last level and depends on
mathematics.

Fidelity = **faithful notation + honesty of results**.

### Scope

- **Parallelism** (cores, SIMD): within the mission.
- **GPU**: deferred, design compatible from now on (internal execution layer with fixed blocks,
  replaceable; memory space as a parameter; no floating-point atomics on the default path).
- **Distributed**: deferred; compatible design (partitionable data, decomposable algorithms,
  reductions and random draws independent of the partitioning); communication layer (MPI…)
  later, as an optional library with a declared dependency.
- **Identities**: testable at one point (numerically or rigorously), for every point
  (symbolically), in distribution (structurally or statistically). Outcomes: **proven**,
  **refuted** (with a witness), **probable** (error ε rigorously bounded, e.g. Schwartz–Zippel on
  exact evaluation), **undecided** (at a given budget). Statistics has its own vocabulary:
  “rejected / not rejected at level α” (test, n, p), never “equal”. No implicit conversion to
  `bool` except for proven or refuted (otherwise `lever::undecidable`).

### Out of scope

- Graphical visualization (third-party libraries).
- Interoperability with the standard library: not a topic before maturity.

## 2. Invariants

### 2.1 Honesty of results

No result claims more than its guarantee. The guarantee (exact, certified, approximate within a
bound) is carried by the type: the type of the value, or the type of a tag in the call. An
operation without a tag gives the reference guarantee (exact over an exact field, correctly rounded
over floating point); a weaker one is asked for by a tag (`lever::approximate`), and while the
reference does not exist the call without a tag is refused at compile time. A comparison that
cannot be decided says so.

- **Bound of the approximate**: every approximate function publishes its bound and states whether
  it is forward (on the result) or backward (on the data); algorithms are backward stable.
- **Aliasing** between result and operands: excluded by construction or detected, never merely
  documented.

### 2.2 Verifiability

Every declared guarantee is tested against an independent reference, of the highest rank
available:

1. independent high-precision implementation (mpmath);
2. second implementation with a different algorithm;
3. mathematical properties (metamorphic tests, identities);
4. statistical tests, at the stated level, with the tests of a session counted.

`exact`: matches bit for bit; `certified`: encloses the reference; `approximate`: respects its
bound. A function with no possible reference declares only what can be verified. The level 4
checks (§4.4) are tested too.

### 2.3 Reproducibility (numerical sense)

| | Property | Constant | What varies |
|---|---|---|---|
| R1 | repeatability | bits | nothing (same build, same inputs, same configuration) |
| R2 | resource independence | bits | number of cores or nodes, partitioning |
| R3 | portability | bits | compiler, platform, options, CPU versus GPU |
| R4 | stability across versions | bits | library version |
| R5 | in distribution | distribution | computation path |

- **R1: invariant of the default path.** Everything not marked `lever::unordered` is
  repeatable, with no dependence on scheduling. A faster non-deterministic variant
  (floating-point atomics, asynchronous) may be added, explicitly named and local, only for a
  measured case. Kernels on the default path do not choose their code path according to the
  processor at run time (vector width fixed by the build).
- **R2 when it is free**: constant block size (never a function of the number of cores),
  combination tree a function of (n, block) only, dynamic distribution of blocks allowed; R2
  reductions by default in solvers; iterative ones, adaptive ones by generations, Monte Carlo in
  batches; random draws indexed by the identity of the variables (counter-based streams).
  Elsewhere, the dependence on resources is documented.
- **R3**: same bits for the same build; elsewhere, same result up to the bound; same bits
  everywhere for the exact (correct rounding). Exact summation (superaccumulator) gives R2 + R3.
- **R4**: bits may change with any version (same version = same bits); every change is recorded
  in the CHANGELOG with the functions affected (fingerprints). A deterministic exact result never
  changes.
- **R5**: written rule for statistical tests.

## 3. Order of qualities

> **invariants > faithful notation > run time > compile time**

The library carries the complexity so that conflicts remain rare (`inverse(A) * b` solved
without an inverse); when they exist, notation wins (no `noalias()`-style annotation), and an
explicit escape hatch to the low level remains available.

## 4. Principles

### 4.1 Compiler options

An option never silently breaks a guarantee.

- **GCC**: rejection of `__FAST_MATH__`, `__FINITE_MATH_ONLY__`, `__ASSOCIATIVE_MATH__`,
  `__RECIPROCAL_MATH__`, `__NO_SIGNED_ZEROS__` (all verified under GCC 14; no reliable pragma).
- **Clang**: local protection `#pragma float_control(precise, on, push)` + `#pragma clang fp
  contract(off)` where fma is forbidden (`float_control` re-enables it); `unfused_mul` kept;
  rejection of `__FAST_MATH__` and `__FINITE_MATH_ONLY__`; a CI job compiling the `floating_point_arithmetic` tests
  under the undetectable options (`-fassociative-math -freciprocal-math -fno-signed-zeros
  -fno-trapping-math -ffp-contract=fast`).
- **MSVC**: rejection of `_M_FP_FAST`; protection through `float_control`, `fp_contract`,
  `fenv_access`.
- **Subnormals flushed to zero at run time** (FTZ/DAZ, `crtfastmath.o`): a single check, before
  any exact or certified function, that refuses.

### 4.2 Complexity

Carried by the library, never by the user: what reads like mathematics behaves like mathematics,
at the speed of hand-written code. Accepted in exchange for a real gain; **confined**, **tested**
in proportion to its risk, **measured** in what reaches the user (compile time per library, error
messages).

- **Regular types**: every returned object is regular (consistent copy, assignment, equality),
  named “view”, an expression, or a number whose equality is not decidable (certified, real:
  regular copies and assignment, a three-valued `==`).
- **Lazy expressions**: a computation on families (arrays, random variables) gives an expression,
  evaluated by what receives it, in one loop, without temporaries, each common subexpression once;
  `x = a + b + c` remains a single loop. An expression borrows the named operands and owns the
  temporaries. `auto e = a + b;` names an expression, evaluated at each use;
  `lever::mdarray x = a + b;` is a value. A name closes its axes: a named expression carries no
  free axis out of its statement. Its lifetime is checked by the compiler where it can, and in the
  checked build. Measured (design/decisions.md S19, S26): owning the operands through copy on write
  slows every element write 1.6 to 20 times.

### 4.3 Time

Run time takes precedence over compile time; neither takes precedence over the invariants.
Compile-time budget per public header, measured in CI (a probe unit per library, three
compilers); exceeding it is a defect.

### 4.4 Errors

Three separate cases:

1. **Caller bug** (precondition): detection hierarchy below.
2. **Exceptional value of a type that represents it**: IEEE 754 semantics, without stopping; a
   NaN is never silently swallowed.
3. **Result absent from the type** (`rational(1)/0`): reported error (exception or result type),
   checked on entry.

Detection hierarchy:

1. **Impossible by construction**: index-free notation, the index notation, indices drawn from the
   array.
2. **Detected at compile time**: static dimensions, units, checked literals (`consteval`).
3. **Checked once on entry**, then carried by the type (“parse, don't validate”); optional
   when the check is negligible.
4. **Checked depending on the build**: narrow contracts of low-level code; a library macro with
   the four semantics of C++26 contracts (ignore, observe, enforce, quick-enforce), fixed per
   target and identical in all translation units, replaced by `pre` / `contract_assert` once
   the CI compilers offer them; hardened mode of the standard library in the Debug and
   Sanitizers jobs.

Cost rule: a check that is negligible compared with the work of the operation is always performed
(ordinary code, not a contract). **Lakos rule**: a function with a narrow contract is not
`noexcept` (identical release code, measured); a function with a wide contract may be.

### 4.5 Pit of success

The safest way to write something is also the shortest; syntax grows heavier going down the
hierarchy, never the reverse. Verified on the skeleton (length, speed, error message compared
with the hand-written loop).

### 4.6 Open and closed

The types that carry a guarantee of the library (`integer`, `rational`, `real`,
`certified<F>`) are closed. The structures (group, ring, field, vector space…) are open through
explicit opt-in and a conformance suite; a result on a user type is guaranteed relative to the
arithmetic of that type.

### 4.7 Admission of a notion

Statable axioms, a conformance suite, and either an algorithm for which it is the most abstract
setting, or an admitted notion that needs it to be stated faithfully.

### 4.8 Good neighbourliness

Prefixed macros; no imposed output; no global state (rounding, floating-point flags) modified
without being restored; version readable at compile time and at run time; no global behaviour
switch.

### 4.9 Documentation and stability

Every public function documents its guarantee, its domain of definition, its cost, its consumption
of randomness and its semantics for exceptional values. An interface stability policy (deprecation,
semantic versioning) will be set before v1.

## 5. Architecture

### Domain, library, notion

- A **domain** is a field of mathematics or of physics, as a course or the Mathematics Subject
  Classification names it (linear algebra, probability, relativity). Domains classify and document;
  they stand side by side and use one another: no rule of inclusion bears on them. A domain may have
  subdomains.
- A **library** is the unit of the architecture: what `lever_add_library` declares — one public
  header `<lever/<library>>`, without extension, a target `lever::<library>`, a page of
  documentation, declared dependencies without a cycle. Every rule of this section bears on
  libraries. A library belongs to one domain; one that belongs to no field — the core, the version —
  is in `infrastructure`. A domain may have several libraries, each placed by what it needs, not by
  its domain (complex numbers: `complex`, and their functions in `elementary_functions`).
- A **notion** is a header inside a library: a type, or a family of functions. The user includes
  libraries, never a notion; the libraries include one another's notions.

### Names

- **The name of a library says what it holds, in whole words**: its main type in the singular
  (`integer`, `polynomial`, `quantity`), a collection in the plural (`generators`, `sets`,
  `big_integers`), or its field (`algebra`, `probability`, `linear_algebra`,
  `floating_point_arithmetic`). An abbreviation only when it dominates the literature and has one
  meaning in scientific computing (`mdarray`). The name is that of the header, of the target and
  of the page of the library.
- **The names of a library go in `lever::` when they are the mathematical notation** (`integer`,
  `matrix`, `exp`). A library has a namespace of its own, bearing its name, when its names are
  common words (`sets::interval`), a catalogue (`probability::laws`), or the machinery of the
  substrate.
- **One alias for a namespace** that is long, or that cannot be used as it is: recommended, used
  in all the documentation, defined by the user and never by the library (`namespace meas =
  lever::measure_theory;`). It is decided with its library, preferring the abbreviation that the
  field itself uses; the library declares it, and the CI checks that no other is written.

### 5.1 The stratum and the generic mark

- **Content stratum** (mathematical order). A stratum holds what the definition of its object
  requires (§5.2, item 7): M0 Logic and sets — truth values and sets; M1 Mother structures —
  axioms, with no model (order, general algebra, core of topology, categories as vocabulary); M2
  Numbers — a number system built with no polynomial and no matrix (the integers, quotients,
  fractions, completion, pairs, enclosures); M3 Finite mathematics — finitely many numbers or
  elements, with no limit (polynomials, matrices, graphs, finite draws, and the numbers that need
  them: finite fields, algebraic numbers); M4 Analysis — a limit (convergence, derivative,
  integral, series, measure); M5 Branches — beyond analysis, one more notion (differential
  geometry, probability…), with no order among them; P0 Metrology; P1 Spacetime; P2 Theories; P3
  Independent domains. Outside the strata: the core, on which everything stands, and the
  substrate, placed by need and not by its object — what the others are built on (machine
  computation: `floating_point_arithmetic`, big integers, mdarray, generators, execution layer), whatever its
  mathematics. The order is a diamond at its base: the substrate and the theories (M0, M1) both stand on the
  core and ignore each other; the numbers (M2) stand on both.
- **The generic mark** (nature of the code): a generic library names no concrete type of numbers;
  it is written over the theories — the strata M0 and M1, generic themselves. The others are
  concrete: the number types, the realizers of ef and sf.

The letters: M for mathematics, P for physics.

**Double rule**, checked on the include graph: never an include against the order of the strata —
from a higher stratum, or between the substrate and the theories —; a generic library includes no
concrete library of the strata except through a named specialization. **Every dependency between libraries is declared**, and every declaration is used:
what a library includes is written in its declaration (the core excepted, which all include),
checked both ways and acyclic. Domain, stratum, generic mark and dependencies are metadata of
`lever_add_library`. Indicators in CI: depth of the graph, include utilization rate, strongly
connected components. Fallback if impractical: the declared dependencies and the generic mark
only.

### 5.2 Placement

1. Topology split (core in M1, the rest in M3–M4).
2. Categories: vocabulary in M1; the theory, where its object is defined (item 7).
3. Numbers after the mother structures (`rational` opts in to `field`; ℝ by completion).
4. Algorithms in the domain of the problem they solve (no “numerical” domain).
5. All of metrology in P0, several unit systems (SI, natural, Gaussian) as dated and versioned
   content; theories use quantities without defining them; physics parameterized by the number
   type.
6. **No bridge header.** Each thing lives where everything it needs is. When two libraries must work
   together — the functions of one on the objects of another — each reads a protocol defined below
   both (in `core`, or in the lowest library both include) that the other adopts: found by
   argument-dependent lookup (`lever_map`) or declared by the type (`lever_row_major`,
   `lever_complex_parts`, `lever_enclosure_access`: an honest opt-in, §4.6). The headers of the two
   libraries, in any order, are always enough: never a third header to include by hand, never a
   result that depends on the order of the includes (S51, S53).
7. **The stratum of a library is that of its object.** A library is about one object — a type, a
   family of functions, a theory — and stands in the lowest stratum where that object can be
   defined, whatever its domain. What is computed from the object alone comes with it: a number
   type brings its functions and its text, a structure its conformance suite. A notion that stands
   higher than its mathematics requires is only less reusable: it moves down when a lower library
   needs it.
8. **A function applied to a type of another library lives with the function or with the type,
   never elsewhere.** With the function, when it is written on what the type declares by a
   protocol (its parts, its bounds, its elements): it then holds for every type that declares it,
   those of the user included, and its library does not include the type's. With the type, when
   its algorithm needs the representation of the type: the type then brings the function (item 7).
   Never in a third library (item 6).

### 5.3 Symbolic level

Types per class of expressions (the type says what is decidable: `bool` for polynomials, a
verdict for elementary expressions), above the numbers; first constants in the manner of Calcium
(an extension of `real`), then polynomials and fractions, then elementary expressions; outside
the skeleton. Note: `^` is not a power in C++ (notation to be decided).

### 5.5 Notation: powers and roots (to be revisited at implementation)

- `^` is never overloaded (lower precedence than `+`: `x^2 + 1` would be read as `x^(2+1)`,
  silently wrong).
- Exponent or index known at compile time (preferred): `pow<y>(x)`, `root<y>(x)`, with y an exact
  rational (`pow<2>(x)`, `pow<1/3_q>(x)`, `root<3>(x)`); the literal `1/3_q` produces at compile
  time a fixed-size rational accepted between `< >`, converted to `rational` elsewhere. Negative
  base allowed if the denominator of the exponent is odd (`pow<1/3_q>(-8.0)` = −2).
- Known at run time (acceptable): `pow(x, y)`, `root(x, y)`; if y is an integer or an exact
  rational, same rule; if y is real, x ≥ 0 (§4.4).
- `sqrt(x)` = `root<2>(x)`, the only shorthand (the symbol √); no `square`, no `cube`, no
  `cbrt`.
- Physical quantities: only the compile-time forms (dimension computed with the exact rational
  exponent).

### 5.4 Distribution

Header-only, with an internal boundary ready for an optional compiled target (non-generic
kernels), after measuring inlining and vectorization; precompiled headers for CI; no modules as
long as Apple Clang is in CI.

## 6. Method of the refoundation

1. Charter (this document); research on CI; freeze.
2. Minimal vertical skeleton (integer → rational → field → Kⁿ → physical quantity), equipped from
   its first level with a compile-time bench, a conformance suite per theory and the measurement
   of the pit of success; it crosses both coordinates and validates the points “to be measured”.
   Safeguard: second-system effect (Brooks, 1975), “Remember the Vasa” (P0977).
3. Transplantation, one by one, of the proven algorithms of the old repository, each reviewed;
   the old repository stays frozen at its last tag.

### Process: automate rather than write rules

Every recurring step of the circuit is made impossible to get wrong (by construction), otherwise
checked or performed automatically (script, hook, workflow). A written rule is only a last
resort, and its presence signals an automation to do. Reasons: fewer avoidable errors, on both
sides; fewer tokens spent outside what has value.

### Parallel work with several agents: deferred, compatible design

The current circuit assumes a single agent. A future version may have several agents work in
parallel; from now on, nothing must prevent it: automated steps rather than written rules
(previous section), PRs independent of one another, no file that every PR modifies (CHANGELOG as
fragments, one file per change, assembled at release), libraries with clean boundaries
(independent strata and leaves, §5.1).

### Fluidity

Each check runs only once, at the cheapest place that guarantees it: CI is the only gate, local
work is limited to the quick checks useful while coding. No needless waiting: the next step is
prepared while the CI of the previous one runs. A convenience, not an absolute: never at the
expense of an invariant.

## 7. CI and circuit (decisions of 2026-12-04)

### 7.1 Three levels

1. **Project** (written by the user, the only configuration file): what the library promises —
   platforms, compilers and versions, standard libraries, build variants (expressed per
   platform: fma is a variant only where the baseline target lacks it).
2. **Repository** (code, written once): realization deduced from each configuration (runner,
   image pinned by digest), infrastructure jobs on the best option, generic operating rules — no
   rule names an operating system or a compiler; they apply to declared properties
   (capabilities: `tsan`, fma…) or measured ones (durations, timeouts).
3. **Platform** (provider facts, read-only, dated and sourced): concurrent jobs per pool, cache
   size and expiry, announced retirements.

Measurements (durations, cache hit rate, unique failures per configuration) are produced
automatically, never written by hand.

### 7.2 Circuit

- A single PR open towards `main` at a time; the next step is prepared locally during CI. Branch
  required to be up to date; no run after merge (the PR has tested the merged tree).
- The circuit writes under an identity of its own (an application installed on this repository
  alone), whose pushes and pull requests start the workflows without approval; its key is never
  given to a workflow that a pull request triggers.
- Automatic reconciliation: a PR behind `main` is brought up to date, and a run that failed only on
  the circuit's rules is re-run. Only a run of the PR's own event counts for it: a head without one
  is reported, never re-triggered by hand (`workflow_dispatch`), nor closed and reopened. Conflicts
  are reported.
- Release PR kept up to date automatically (number deduced from the labels, CHANGELOG assembled
  from the fragments); merging it is the user's decision; tag and publication follow.
- Parallel form (several agents): deferred (merge queue via an organization, or native stacks).

### 7.3 Jobs

- **Architecture**, on every PR, blocking: double rule and cycles, headers compilable on their
  own (without PCH), prefixed macros, every opt-in covered by its conformance suite, every changed
  fingerprint cited in the CHANGELOG, `static_assert(!noexcept)` generated for each narrow
  contract; indicators (depth, include utilization) non-blocking.
- **Conformance suites**: in-house framework (fixed seed, three verdicts according to the
  guarantee, shrinking of counterexamples); an external test dependency is reconsidered if it
  grows.
- **Contracts**: four semantics tested in the Sanitizers jobs; ODR test at link time; hardened
  mode of the standard library.
- **§4.1 defences**: expected-failure test for each detectable option; Options job at `-O2`
  triggered by the relevant paths, blocking; subnormals test in every job.
- **R5**: in a PR, fixed seeds and a global α accounted for (Holm); in a background run, fresh
  seeds and batteries, non-blocking; a failure triggers a rerun on disjoint suites, then an issue.
- **R2 and concurrency**: test at several thread counts (same bits) as soon as the execution
  layer exists; ThreadSanitizer where the capability exists, triggered by paths, complete in a
  background run.
- **Compile-time budget**: first verify that instruction counters can be read on the runners;
  measurement in instructions, blocking only beyond an absolute budget per library; median time
  recorded elsewhere.
- **Mutation and fuzzing**: background runs; mutation of the diff in PRs, non-blocking, after
  measuring the cost.
- **Precompiled headers**: measured on the skeleton; if adopted, stable ones only, added to the
  include closure of each test.
- **Flakiness**: new or modified tests repeated N times; random order with a recorded seed;
  timeouts per configuration computed from history.
- **Matrix**: unique failures counted per configuration; a configuration leaves “every PR” only
  on evidence and the user's decision.

### 7.4 Background runs

Triggered when idle (two hours without activity, at most once every 24 hours), cancelled as soon
as a PR starts, placed where the pool has room, never blocking a PR. A failure is an anomaly of
the CI (the base receives only green PRs: a test the selection missed, a machine, a changed
environment, an unstable test): it is recorded, and the release waits until it is explained.

**Platform watch**: everything the repository depends on at the provider (runners, images, tools
and versions, actions, runtime environments, limits) is inventoried automatically; end-of-support
and change announcements are checked against this inventory, with an alert early enough to act
without urgency. A new stable version of a promised compiler opens a PR that updates the Project
file; merging it remains the user's decision.

### 7.5 Basis of optimization

A PR compiles and tests only what it touches (selection by the include graph,
over-approximated; unknown path ⇒ everything). The duration of a run is that of its slowest job
(critical path, measured): an added configuration changes it only if it becomes the slowest or
waits for a slot.

### 7.6 Caches and references

- **Compilation cache** inherited from PR to PR: each PR uploads its ccache cache as an artifact
  per configuration; the next one starts from that of the last merged PR; no job after merge,
  same rule for all operating systems; short timeout on restore. Fallback if the check on the
  skeleton fails: refresh when idle only, for all. Hit rate measured for information.
- Durable **reference store** (dedicated release, content-addressed), fed immediately by the run
  that computes; cleanup by marking (head of `main`, published versions, open PR) then sweeping,
  in a background run; a wrongful deletion costs at worst a recomputation.

### 7.7 Project file (user decisions)

- Families: Linux, macOS, Windows, all tested on every PR; none has a special status.
- Architectures: Linux x86-64 and arm64; macOS x86-64 (at least until the end of support);
  Windows x86-64.
- Versions: the oldest promised (Release only) and the most recent (all variants) of each
  compiler; the oldest, chosen by the user, sets what the code may use. Minimums: GCC 14,
  Clang 18. Apple Clang and MSVC: the version of the image.
- Standard library: the default one of each platform (libstdc++ on Linux, libc++ on macOS, MSVC
  STL on Windows); all three are thus covered.

### 7.8 Job inventory: a function of the Project file

**Per-configuration jobs** (what depends on the compiler or the platform): for each platform p,
compiler c of p and version v of c (without duplicates), one job per applicable variant:

- **Release** (`-O2`, no instrumentation): always; its most recent versions also carry the
  floating-point option tests (§4.1).
- **Verification** (available sanitizers, hardened standard library, contracts macro in “enforce”
  mode): if v is the most recent.
- **FMA**: if v is the most recent and the baseline target of p has no fma (a property of the
  architecture).

**Single jobs** (what depends only on our code), each run once, on the first capable
configuration in the order of the Project file: References, Architecture (graph, double rule,
self-contained headers, probe units of the compile-time budget), Concurrency (ThreadSanitizer),
Package (installation and `find_package`), Summary.

**Determinism**: the inventory = F(Project file, declared tables); the content of a job =
G(Project file, PR diff). No hidden input:

1. versions are explicit numbers in the Project file (never “the latest” resolved at run time;
   the platform watch proposes a PR to change them);
2. properties (available sanitizers, baseline fma of an architecture, ThreadSanitizer
   capability…) are declared and versioned tables, never detected on the runner;
3. a job with no relevant test still exists and finishes at once (“nothing to test”): selection
   changes the content, never the inventory;
4. declared limit of R1: the provider's macOS and Windows images cannot be pinned; the platform
   watch logs every image change.

Versioned **reference inventory**: a test checks on every PR that F(Project) reproduces it; any
change to the promise shows the added or removed jobs in the diff.

CI displays the computed inventory, the order of the jobs and the peak of simultaneous demand,
compared with the capacity of the pools (Platform level); beyond it, CI warns. Reducing the
inventory means changing the promise (Project file), never the CI. Current choices, validated:
26 jobs, peak of 21 to 23 (a few short jobs wait; the critical path remains macOS).

Deliberately not covered: compilation without optimization (`-O0`), close to Verification
(`-O1`).

## 8. Open questions

- Trademark check before the first public release.
