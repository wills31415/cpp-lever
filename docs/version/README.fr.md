# `version` — la version de C++ LEVER

> Traduction française de [`docs/version/README.md`](README.md), qui est la source et fait référence.

<!-- translation-of: docs/version/README.md sha256:16bbfbb71a02 -->

Niveau L0 (hors strate), domaine infrastructure. En-tête `<lever/version>`, cible CMake
`lever::version`. Exemple : [`examples/version/which.cpp`](../../examples/version/which.cpp).

Ce que `<version>` est à la bibliothèque standard : ce qu'un programme peut demander avant d'inclure
quoi que ce soit d'autre.

| Nom | Ce que c'est |
|---|---|
| `LEVER_VERSION_MAJOR`, `LEVER_VERSION_MINOR`, `LEVER_VERSION_PATCH` | des entiers, pour le préprocesseur |
| `LEVER_VERSION_STRING` | `"majeur.mineur.correctif"` |
| `lever::version` | une constante avec `.major`, `.minor`, `.patch`, lisible à la compilation comme à l'exécution |

```cpp
#if __has_include(<lever/version>)
#    include <lever/version>
#    if LEVER_VERSION_MAJOR >= 1
//       … l'interface stable
#    endif
#endif
```

- **Il n'inclut rien et ne refuse rien.** [`<lever/core>`](../core/README.fr.md) refuse les options du
  compilateur qui brisent une garantie (`-ffast-math`…) ; `<lever/version>` contient des macros et une
  constante, et compile sous n'importe quelles options et dès C++17. Un programme, ou une autre
  bibliothèque, peut connaître la version quelles que soient ses propres options.
- **C'est un fichier du dépôt**, non un fichier qu'une construction engendre : avec un simple chemin
  d'inclusion (`-I include`), sans CMake, tous les en-têtes de LEVER sont là. L'étape de publication
  l'écrit à partir du fichier `VERSION`, et la CI vérifie que les deux concordent.
- Avant 1.0.0, chaque version mineure peut changer l'interface.

## Conception

[`design/decisions.md`](../../design/decisions.md) : S62 (une bibliothèque à part, hors de `core` ;
écrite à la publication).
