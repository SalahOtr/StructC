# StructC — Structures de Données Avancées (C11 / GTK4 / Cairo)

Application desktop native d'algorithmique et de structures de données (FST Mohammedia — Université Hassan II de Casablanca) couvrant 4 modules :
- **TP1 — Tableaux & Tris** : génération jusqu'à `100 000 000` éléments (`int`, `float`, `char`, `double`), saisie manuelle (10–30 valeurs), histogramme sonore 60 FPS avec MIDI, courbes Cairo (`Linéaire`, `Log Y`, `Log-Log`, courbes théoriques), tableau comparatif (`×T(2n)/T(n)`, comparaisons/affectations séparées) et explorateur paginé.
- **TP2 — Listes Chaînées** : simplement chaînée, doublement chaînée et circulaire ; insertion, suppression, recherche, parcours avant/arrière et tri à bulles animé.
- **TP3 — Arbres Binaires & N-aires** : `int`, `float`, `char`, `string` ; CRUD complet, recherche chemin racine → cible, parcours itératifs (`Pré-ordre`, `Ordre`, `Post-ordre`, `Largeur`), tri et conversion N-aire → Binaire.
- **TP4 — Graphes & Plus Courts Chemins** : graphe orienté ou non orienté à poids réels (`+`/`-`), déplacement souris des sommets, **Dijkstra** (`O((V+E) log V)`, tas binaire) et **Bellman-Ford** (`O(V·E)`, détection de cycles absorbants).

---

## 1. Dépendances MSYS2 UCRT64

Dans un terminal **MSYS2 UCRT64** :

```bash
pacman -Syu
pacman -S --needed \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-gtk4 \
  mingw-w64-ucrt-x86_64-cairo \
  mingw-w64-ucrt-x86_64-pkgconf \
  make
```

> Sous Windows, l'audio MIDI de l'histogramme utilise `winmm` (`-lwinmm`), inclus dans le SDK Windows de MinGW-w64.

---

## 2. Compilation et Exécution

### Avec `make` (MSYS2 UCRT64)
```bash
make clean && make
make test
./tp_tri_app.exe
```

### Avec les scripts Windows (`cmd` / Explorateur)
```bat
build.bat
lancer_app.bat
```

### Benchmark CLI & Tests unitaires manuels
```bash
./benchmark_cli.exe
./tests/test_logic.exe
```

> Le `Makefile` active automatiquement `-fsanitize=address,undefined` sur `make test` lorsque `libasan.a` et `libubsan.a` sont disponibles dans la chaîne d'outils, et bascule sans sanitize sinon.

---

## 3. Arborescence du projet

```text
tp_tri_gtk4/
├── Makefile                  # Compilation GTK4, CLI et tests unitaires
├── build.bat                 # Script de build Windows (UCRT64)
├── lancer_app.bat            # Lanceur Windows avec PATH UCRT64
├── README.md                 # Documentation de compilation et déploiement
├── style.css                 # Thèmes Clair / Sombre (GTK4 CSS)
├── main.c                    # Fenêtre principale, HeaderBar, navigation et RTL
├── i18n.h / i18n.c           # Traductions dynamiques FR / EN / AR
├── validation.h / .c         # Validation stricte des saisies (pure C)
├── tris.h / tris.c           # 6 algorithmes de tri + passes instrumentées (pure C)
├── donnees.h / donnees.c     # Génération jusqu'à 100M, saisie manuelle, résultats (pure C)
├── listes.h / listes.c       # Listes simples, doubles et circulaires (pure C)
├── arbres.h / arbres.c       # Arbres binaires et N-aires itératifs (pure C)
├── graphes.h / graphes.c     # Graphes, tas min Dijkstra et Bellman-Ford (pure C)
├── export.h / export.c       # Export CSV et PNG Cairo
├── gui_util.h / gui_util.c   # Helper commun de numérotation des sections
├── gui_accueil.h / .c        # Page d'accueil 2×2 et modale Informations
├── gui_trilab.h / .c         # Module TP1 Tableaux/Tris + modale d'aide
├── gui_listes.h / .c         # Module TP2 Listes Chaînées
├── gui_arbres.h / .c         # Module TP3 Arbres Binaires & N-aires
├── gui_graphes.h / .c        # Module TP4 Graphes & Plus Courts Chemins
├── benchmark_cli.c           # Exécutable CLI de benchmark
├── assets/                   # Icônes SVG et logo StructC
│   ├── logo_sc.svg
│   ├── icon_tableaux.svg
│   ├── icon_listes.svg
│   ├── icon_arbres.svg
│   ├── icon_graphes.svg
│   └── icon_quit.svg
├── export/                   # Sorties générées (CSV / PNG)
└── tests/
    └── test_logic.c          # Tests unitaires sans GTK
```

---

## 4. Déploiement sur une autre machine Windows (DLL & ressources)

Pour exécuter `tp_tri_app.exe` hors de l'environnement MSYS2, copiez dans le même dossier que `tp_tri_app.exe` :

### A. Ressources applicatives & GTK4
- `style.css`
- `assets/` (`logo_sc.svg`, `icon_tableaux.svg`, `icon_listes.svg`, `icon_arbres.svg`, `icon_graphes.svg`, `icon_quit.svg`)
- `share/glib-2.0/schemas/gschemas.compiled` (depuis `C:\msys64\ucrt64\share\glib-2.0\schemas\`)
- `lib/gdk-pixbuf-2.0/2.10.0/` (chargeurs d'images SVG/PNG, depuis `C:\msys64\ucrt64\lib\gdk-pixbuf-2.0\2.10.0\`)
- `share/icons/Adwaita/` (icônes symboliques et curseurs, depuis `C:\msys64\ucrt64\share\icons\Adwaita\`)

### B. Bibliothèques DLL MSYS2 UCRT64 (`C:\msys64\ucrt64\bin\`)
Liste des DLL UCRT64 résolues récursivement depuis `tp_tri_app.exe` (vérifiable sous MSYS2 via `ldd tp_tri_app.exe | grep ucrt64`) :

```text
libcairo-2.dll              libcairo-gobject-2.dll      libcairo-script-interpreter-2.dll
libgtk-4-1.dll              libgdk_pixbuf-2.0-0.dll     libgio-2.0-0.dll
libglib-2.0-0.dll           libgmodule-2.0-0.dll        libgobject-2.0-0.dll
libgraphene-1.0-0.dll       libpango-1.0-0.dll          libpangocairo-1.0-0.dll
libpangoft2-1.0-0.dll       libpangowin32-1.0-0.dll     libharfbuzz-0.dll
libharfbuzz-subset-0.dll    libfontconfig-1.dll         libfreetype-6.dll
libfribidi-0.dll            libgraphite2.dll            libepoxy-0.dll
libpcre2-8-0.dll            libpixman-1-0.dll           libpng16-16.dll
libjpeg-8.dll               libtiff-6.dll               libwebp-7.dll
libsharpyuv-0.dll           libjbig-0.dll               libLerc.dll
libexpat-1.dll              libffi-8.dll                libiconv-2.dll
libintl-8.dll               libdatrie-1.dll             libthai-0.dll
libbz2-1.dll                libbrotlicommon.dll         libbrotlidec.dll
libdeflate.dll              liblzma-5.dll               liblzo2-2.dll
libzstd.dll                 zlib1.dll                   liborc-0.4-0.dll
libgcc_s_seh-1.dll          libstdc++-6.dll             libwinpthread-1.dll
libgstreamer-1.0-0.dll      libgstallocators-1.0-0.dll  libgstaudio-1.0-0.dll
libgstbase-1.0-0.dll        libgstd3d12-1.0-0.dll       libgstd3dshader-1.0-0.dll
libgstgl-1.0-0.dll          libgstpbutils-1.0-0.dll     libgstplay-1.0-0.dll
libgsttag-1.0-0.dll         libgstvideo-1.0-0.dll       vulkan-1.dll
```

*(Les DLL système Windows `KERNEL32.dll`, `WINMM.dll` et `api-ms-win-crt-*.dll` sont fournies par Windows.)*
