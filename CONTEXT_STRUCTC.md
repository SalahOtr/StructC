# CONTEXT_STRUCTC.md

## 1. Vue d'ensemble & Stack
- **Projet** : StructC — plateforme d'algorithmique et structures de données (FST Mohammedia, Univ. Hassan II de Casablanca).
- **Langage** : C11 (`-std=c11 -O2 -Wall -Wextra -pthread`).
- **Bibliothèques** : GTK4 (`gtk4`), Cairo / PangoCairo, `math` (`-lm`), `pthread`, `winmm` (`-lwinmm`, MIDI sous Windows).
- **Environnement** : Windows 11 / MSYS2 UCRT64 / GCC / `pkg-config` (`make`, `build.bat`, `lancer_app.bat`).
- **Échéance du rapport** : 28 décembre 2026.

## 2. Build & exécution
- **MSYS2 UCRT64** : `make clean && make` | tests : `make test` | lancer : `./tp_tri_app.exe` | CLI : `./benchmark_cli.exe`.
- **Windows (`cmd`)** : `build.bat` (compile `tp_tri_app.exe`) | `lancer_app.bat` (ajoute `C:\msys64\ucrt64\bin` au `PATH` et lance).
- **Tests directs sans sanitize** : `gcc -g -O2 -Wall -Wextra -std=c11 -D_USE_MATH_DEFINES -pthread -I. -o tests/test_logic.exe tests/test_logic.c validation.c tris.c donnees.c listes.c arbres.c graphes.c -lm -pthread` puis `.\tests\test_logic.exe`.

## 3. Arborescence active
- `Makefile` : cibles `all` (`tp_tri_app.exe`, `benchmark_cli.exe`), `test` (auto-détection ASan/UBSan), `clean`.
- `build.bat` / `lancer_app.bat` : script de compilation et lanceur Windows UCRT64.
- `README.md` : dépendances pacman, commandes, arborescence et liste des DLL/ressources de déploiement.
- `style.css` : thèmes Clair / Sombre GTK4 (sans `!important` ni `text-align`).
- `main.c` : fenêtre unique (`HeaderBar`, `GtkStack`), navigation, thème, langue et bascule RTL/LTR.
- `i18n.h` / `i18n.c` : localisation dynamique FR / EN / AR (tout texte visible passe par `t(...)`).
- `validation.h` / `validation.c` : parsing strict sans GTK (`int`, `size_t` borné, `float`/`double` finis, `char`, `string`).
- `tris.h` / `tris.c` : 6 tris génériques (`void*` + `CompareFunc`) + passes instrumentées `tri_*_stats` séparées.
- `donnees.h` / `donnees.c` : tableau maître jusqu'à 100M, saisie manuelle (10–30 valeurs), résultats et CSV.
- `listes.h` / `listes.c` : listes simplement chaînée, doublement chaînée et circulaire (logique pure).
- `arbres.h` / `arbres.c` : arbres binaires et N-aires typés, parcours/métriques/libération itératifs et chemin cible.
- `graphes.h` / `graphes.c` : graphes orientés/non orientés (`+`/`-`), Dijkstra (tas min), Bellman-Ford (cycles négatifs), démo négative.
- `export.h` / `export.c` : export CSV et rendu PNG Cairo.
- `gui_util.h` / `gui_util.c` : helper commun de numérotation automatique des sections (`.section-header`).
- `gui_accueil.h` / `gui_accueil.c` : page d'accueil 2×2 et modale Informations & Architecture.
- `gui_trilab.h` / `gui_trilab.c` : TP1 Tableaux & Tris, histogramme sonore MIDI 60 FPS, courbes Cairo, explorateur 100M, modale d'aide.
- `gui_listes.h` / `gui_listes.c` : TP2 Listes chaînées animées 60 FPS, tri à bulles avec compteurs, contrôle vitesse/Stopper.
- `gui_arbres.h` / `gui_arbres.c` : TP3 Arbres binaires & N-aires, CRUD, recherche chemin, séquences complètes, conversion.
- `gui_graphes.h` / `gui_graphes.c` : TP4 Graphes interactifs (glisser-déposer), plus courts chemins, popover Détails/Distances.
- `benchmark_cli.c` : outil CLI de benchmark des tris.
- `tests/test_logic.c` : suite unitaire pure C (sans GTK, 7/7 tests).
- `assets/` : `logo_sc.svg`, `icon_tableaux.svg`, `icon_listes.svg`, `icon_arbres.svg`, `icon_graphes.svg`, `icon_quit.svg`.
- `export/` : sorties CSV / PNG générées.

## 4. Architecture & conventions
- **Fenêtre unique** : `HeaderBar` personnalisée (Retour Accueil, Thème, Langue FR/EN/AR, Aide, Quitter, contrôles fenêtre) + `GtkStack` (`accueil`, `tableaux`, `listes`, `arbres`, `graphes`).
- **Séparation stricte** : aucun `#include <gtk/gtk.h>` dans les fichiers logique pure (`validation`, `tris`, `donnees`, `listes`, `arbres`, `graphes`).
- **Threads & UI** : appels GTK strictement sur le thread principal (`g_idle_add` depuis les workers), arrêt par `stdatomic.h` (`pthread_join` à la fermeture).
- **Rendu & grands volumes** : animations 60 FPS (`gtk_widget_add_tick_callback`), pagination par tranches de 100 dans l'explorateur jusqu'à 100M.
- **Thèmes & i18n** : toute couleur ajoutée existe en clair et `.theme-dark` ; tout texte visible passe par `i18n` (FR/EN/AR avec RTL automatique en arabe).
- **Numérotation des sections** : utiliser `gui_util_create_section_header` / `gui_util_update_section_header`.

## 5. État actuel des modules
- **Terminé** :
  - Phase 1 (robustesse, atomiques, validation, itératif 100k, tas min Dijkstra, Bellman-Ford, `tests/test_logic.c`).
  - Phase 2 (`gui_trilab.c`, saisie manuelle 10–30, courbes Okabe-Ito/Log-Log/théoriques, `×T(2n)/T(n)`, passes `tri_*_stats`, alerte `n > 100 000`).
  - Phase 3 (`gui_util`, `gui_listes.c`, padding `NULL ←`, vitesse/Stopper sous canvas, états boutons, compteurs tri, circulaire).
  - Phase 4 (`gui_arbres.c`, `Vider l'arbre`, badge `O(h), h=…`, feuilles, séquences complètes, recherche chemin, infobulle profondeur).
  - Phase 5 (`gui_graphes.c`, courbure bidirectionnelle, pills `d=` opaques, inaccessibles orientés, popover Détails, démo négative).
  - Phase 6 (`style.css` sombre accueil, FR dropdown sans cadre, modales sombres/RTL, i18n FR/EN/AR complet).
  - Phase 7 (nettoyage CSS `!important`/`text-align`, 0 warning compilation/GTK au lancement, `README.md`, 7/7 tests OK).
- **En cours** :
  - Aucun chantier de code actif.
- **À faire** :
  - Lancer `make clean && make && make test` et `ldd tp_tri_app.exe | grep ucrt64` dans un terminal MSYS2 UCRT64 hors sandbox.
  - Exécuter `make test` avec ASan/UBSan sur un compilateur supportant `libasan.a`/`libubsan.a`.
  - Vérification visuelle finale des contrastes Clair/Sombre et RTL AR après retrait de `!important`.
  - Archiver ou supprimer si souhaité les fichiers hérités non compilés (`gui_aide.c`, `gui_comparaison.c`, `gui_execution.c`, `gui_gestion.c`, `gui_visualisation.c`, `test_donnees.c`, `test_tris.c`, `generer_graphique_png.c`, `runtime_*.log`, `err.log`, `tp_tri_app_old.exe`).
  - Rédiger / finaliser le rapport pour le 28 décembre 2026.

## 6. Contraintes & points sensibles
- **Sandbox Windows** : `mingw32-make.exe` plante (`0xc0000008`) et `C:\msys64\usr\bin\ldd.exe` est inaccessible dans le sandbox ; utiliser `build.bat` / `gcc` direct dans le sandbox.
- **ASan/UBSan** : absents sous MSYS2 UCRT64 ici (`Makefile` désactive automatiquement les flags sanitize).
- **CSS GTK4** : ne jamais réintroduire `!important` ni `text-align` dans `style.css` (provoque des `Gtk-WARNING`).
- **Audio & perf** : ne pas casser l'audio MIDI (`-lwinmm`), les animations 60 FPS, la pagination 100M ni l'isolation du chronométrage (`tri_*_stats` séparé).
- **Déploiement** : `tp_tri_app.exe` requiert `style.css`, `assets/`, les schémas GLib, loaders `gdk-pixbuf` et DLL UCRT64 (voir `README.md`).

## 7. Journal des modifications
- 2026-12-24 | `CONTEXT_STRUCTC.md`, `AGENTS.md` | Création du contexte compact et de la règle permanente de mise à jour.
- 2026-12-24 | `style.css`, `README.md` | Suppression des `!important`/`text-align` (0 warning GTK) et génération de la doc MSYS2/DLL.
- 2026-12-24 | `style.css`, `main.c`, `gui_accueil.c`, `gui_trilab.c`, `gui_arbres.c`, `i18n.*` | Phase 6 : accueil sombre, RTL arabe, modales sombres et finalisation i18n.
- 2026-12-24 | `graphes.*`, `gui_graphes.c`, `i18n.*`, `tests/test_logic.c` | Phase 5 : lisibilité Cairo bidirectionnelle, démo cycle négatif et popover Détails/Distances.
- 2026-12-24 | `arbres.*`, `gui_arbres.c`, `style.css`, `i18n.*`, `tests/test_logic.c` | Phase 4 : recherche chemin racine→cible, séquences complètes, `O(h)` et infobulle profondeur.
- 2026-12-23 | `gui_util.*`, `gui_listes.c`, `Makefile`, `build.bat`, `style.css`, `i18n.*` | Phase 3 : helper de numérotation, padding `NULL ←`, vitesse/Stopper et états des boutons.
- 2026-12-23 | `tris.*`, `donnees.*`, `gui_trilab.c`, `main.c`, `style.css`, `i18n.*`, `tests/test_logic.c` | Phase 2 : saisie manuelle, courbes Okabe-Ito/Log-Log/théoriques, tableau 8 colonnes et passes stats.
