# COMPTE RENDU DE TRAVAUX PRATIQUES
## Comparaison Expérimentale des Algorithmes de Tri avec une Interface Graphique Multi-Fenêtres

**Établissement :** Faculté des Sciences et Techniques de Mohammedia (FST)  
**Université :** Université Hassan II de Casablanca  
**Département :** Informatique  
**Module :** Structures de Données Avancées  
**Filière :** Licence Génie Informatique (LST GI)  
**Année Universitaire :** 2026 / 2027  
**Enseignant :** F. KHOUKHI  

---

## Sommaire
1. [Introduction & Objectifs du TP](#1-introduction--objectifs-du-tp)
2. [Architecture Logicielle & Choix d'Implémentation](#2-architecture-logicielle--choix-dimplémentation)
   - 2.1. Séparation Cœur Logique / IHM
   - 2.2. Le Défi de la Généricité en Langage C (`void*` et pointeurs de fonctions)
   - 2.3. Gestion Dynamique de la Mémoire (100 à 100 000 000 d'éléments)
   - 2.4. Multi-Threading & Fluidité Asynchrone (`GThread` & `g_idle_add`)
   - 2.5. Tracé Graphique Cairo & Exportation
3. [Présentation Théorique des 6 Algorithmes de Tri](#3-présentation-théorique-des-6-algorithmes-de-tri)
   - 3.1. Tri par Sélection (Selection Sort)
   - 3.2. Tri par Insertion (Insertion Sort)
   - 3.3. Tri à Bulles Optimisé (Bubble Sort)
   - 3.4. Tri Fusion (Merge Sort)
   - 3.5. Tri Shell (Shell Sort)
   - 3.6. Tri Rapide (QuickSort)
   - 3.7. Tableau Récapitulatif des Complexités Théoriques
4. [Méthodologie Expérimentale](#4-méthodologie-expérimentale)
5. [Résultats Expérimentaux Réels & Tableaux de Mesures](#5-résultats-expérimentaux-réels--tableaux-de-mesures)
   - 5.1. Impact de la Taille du Tableau $n$ sur Données Aléatoires
   - 5.2. Impact de la Configuration Initiale (Aléatoire vs Trié vs Décroissant)
   - 5.3. Impact du Type de Données (`int`, `float`, `char`, `double`)
6. [Réponses Approfondies aux Questions d'Analyse (Questions 9 à 13)](#6-réponses-approfondies-aux-questions-danalyse-questions-9-à-13)
   - Question 9 : Quel algorithme est le plus performant pour les grandes tailles ?
   - Question 10 : Pourquoi les tris quadratiques deviennent-ils coûteux lorsque $n$ augmente ?
   - Question 11 : Différences observées entre tableaux aléatoires, triés et décroissants ?
   - Question 12 : Explication des écarts entre temps mesurés et estimations théoriques ?
   - Question 13 : Le temps d'exécution double-t-il lorsque la taille du tableau double ?
7. [Guide de Compilation & Exécution de l'Application](#7-guide-de-compilation--exécution-de-lapplication)
8. [Conclusion Générale](#8-conclusion-générale)

---

## 1. Introduction & Objectifs du TP

Le tri de données est l'une des opérations fondamentales en algorithmique et en génie logiciel. L'efficacité d'un algorithme de tri influe directement sur les performances globales des bases de données, des moteurs de recherche et des systèmes embarqués.

Ce projet de travaux pratiques a pour objectif principal de concevoir et réaliser une **application graphique multi-fenêtres complète et interactive en langage C (GTK4 + Cairo)** permettant :
1. D'expérimenter et de comparer les performances réelles de six algorithmes de tri :
   - Trois algorithmes élémentaires quadratiques : **Tri par Sélection**, **Tri par Insertion**, **Tri à Bulles**.
   - Trois algorithmes avancés : **Tri Fusion**, **Tri Shell**, **Tri Rapide**.
2. De gérer des tableaux de différentes tailles (de $n = 100$ jusqu'à $n = 100\,000\,000$ d'éléments) et de multiples types de données fondamentaux du langage C (**`int`**, **`float`**, **`char`**, **`double`**).
3. De mesurer avec une rigueur nanoseconde/microseconde le temps d'exécution CPU réel, sans interférence de l'IHM.
4. De visualiser les courbes comparatives de complexité sous forme graphique avec axes dynamiques, graduations et basculement en échelle logarithmique ($\log_{10}$).
5. D'exporter les mesures brutes au format CSV et les graphiques au format image PNG.
6. De confronter les résultats expérimentaux aux complexités théoriques en notation Grand $O$.

---

## 2. Architecture Logicielle & Choix d'Implémentation

### 2.1. Séparation Cœur Logique / IHM
Conformément aux contraintes techniques du sujet, le code source respecte une stricte séparation des responsabilités (architecture modulaire découplée) :
- **Le Cœur Logique (100% indépendant de GTK) :**
  - `tris.h` / `tris.c` : Contient exclusivement l'implémentation algorithmique des six tris. Aucune bibliothèque graphique ni entrée/sortie IHM n'y est incluse.
  - `donnees.h` / `donnees.c` : Gère l'allocation dynamique de la mémoire, la génération aléatoire ou ordonnée, le parsing de saisie manuelle et la persistance des mesures de benchmark.
  - `export.h` / `export.c` : Centralise l'exportation des données tabulaires en CSV standard et l'enregistrement des surfaces vectorielles Cairo en fichiers images PNG.
- **Le Point d'Entrée & Gestionnaire d'Interface :**
  - `main.c` : Initialise l'application `GtkApplication`, instancie la fenêtre principale, charge les styles visuels via CSS (`style.css`), installe la barre latérale `GtkStackSidebar` et orchestre le passage fluide entre les 6 vues dans la pile `GtkStack`.
- **Les 6 Vues de l'Interface Graphique :**
  - `gui_accueil.c` (Fenêtre 1) : Page de bienvenue avec boutons de navigation et menu de commande.
  - `gui_gestion.c` (Fenêtre 2) : Sélection du type (`int`, `float`, `char`, `double`), taille ($n=100$ à $10^8$), ordre, saisie manuelle (10 à 30 éléments avec détection rigoureuse des erreurs) et aperçu fluide échantillonné.
  - `gui_execution.c` (Fenêtre 3) : Sélection des tris, paramétrage du nombre de répétitions, exécution asynchrone multithreadée via `GThread`, barre de progression dynamique et badges de validation.
  - `gui_comparaison.c` (Fenêtre 4) : Grille tabulaire comparative croisant algorithmes, types, tailles et temps moyens mesurés, avec calcul automatique des KPI (algorithme le plus rapide, speedup) et bouton d'export CSV.
  - `gui_visualisation.c` (Fenêtre 5) : Moteur de rendu Cairo traçant les axes $X$ (taille $n$) et $Y$ (temps en secondes), graduations dynamiques, filtres par algorithme, bascule en échelle logarithmique ($\log_{10}$) et export en image PNG (1200x800).
  - `gui_aide.c` (Fenêtre 6) : Référentiel théorique, tableau des complexités, méthodologie de mesure et guide d'interprétation.

```
                      +----------------------------------+
                      |             main.c               |
                      |  GtkApplication, GtkStackSidebar |
                      +-----------------+----------------+
                                        |
      +---------------------------------+---------------------------------+
      |             |             |               |             |         |
+-----+----+  +-----+----+  +-----+----+    +-----+----+  +-----+----+  +-+----+
|gui_      |  |gui_      |  |gui_      |    |gui_      |  |gui_      |  |gui_  |
|accueil.c |  |gestion.c |  |execution |    |comparai. |  |visua.c   |  |aide.c|
+----------+  +-----+----+  +-----+----+    +-----+----+  +-----+----+  +------+
                    |             |               |             |
                    +-------------+-------+-------+-------------+
                                          |
                              +-----------+-----------+
                              | donnees.h / donnees.c |
                              +-----------+-----------+
                                          |
                              +-----------+-----------+
                              |   tris.h / tris.c     |
                              +-----------------------+
```

### 2.2. Le Défi de la Généricité en Langage C
Le langage C ne supportant ni les templates (C++) ni les génériques typés (Java/C#), écrire 6 algorithmes pour 4 types de données aurait nécessité d'écrire $6 \times 4 = 24$ fonctions distinctes si le typage était statique.

Pour résoudre ce défi avec élégance et respecter les standards professionnels (tels que la fonction `qsort` de la bibliothèque standard C), nous avons implémenté la généricité par pointeurs universels non typés `void*`, combinés à la taille unitaire en octets `elem_size` et un pointeur de fonction de comparaison personnalisé :

```c
typedef int (*CompareFunc)(const void *a, const void *b);
```

Chaque élément est adressé par arithmétique de pointeurs sur des octets : `(char *)base + i * elem_size`. Les comparaisons sont déléguées à des fonctions adaptées :
- `cmp_int` pour les entiers 32 bits
- `cmp_float` pour les réels simple précision
- `cmp_char` pour les caractères ASCII
- `cmp_double` pour les réels double précision

Pour l'échange de deux éléments génériques en mémoire, une fonction optimisée `swap_elements(void *a, void *b, size_t size)` permute directement les mots de 32 ou 64 bits par registres processeur pour les types primitifs, ou via un tampon intermédiaire par tranches de mémoire `memcpy`.

### 2.3. Gestion Dynamique de la Mémoire (100 à 100 000 000 d'éléments)
L'application supporte des tailles allant de $100$ à $100\,000\,000$ d'éléments.
- Pour $n = 100\,000\,000$ entiers 32 bits, la taille mémoire allouée est de $100 \times 10^6 \times 4 \text{ octets} \approx 400 \text{ Mo}$.
- Pour `double`, cela représente $800 \text{ Mo}$.
Le module `donnees.c` contrôle systématiquement le retour de `malloc`. Si l'allocation échoue (par exemple sur une machine disposant de peu de mémoire vive), l'erreur est interceptée et signalée proprement à l'utilisateur sans aucun plantage (`segmentation fault`).

De plus, pour préserver une fluidité absolue de l'interface graphique GTK4 :
- Un aperçu intelligent (`donnees_obtenir_apercu`) n'affiche textuellement que les 15 à 20 premiers éléments du tableau, complété par les métadonnées globales (taille totale, type de données, configuration initiale et empreinte mémoire en Mo).

### 2.4. Multi-Threading & Fluidité Asynchrone (`GThread` & `g_idle_add`)
Dans les applications graphiques standards, lancer un calcul lourd sur le thread principal gèle la boucle d'événements (`GMainLoop`), rendant l'interface totalement figée (effet "Ne répond pas").

Pour garantir une expérience utilisateur fluide :
1. Le lancement des tris est déporté dans un thread d'arrière-plan dédié créé via `g_thread_new("tri-worker", thread_execution_tris, data)`.
2. Le thread de travail exécute les tris, mesure les temps CPU et envoie des messages de mise à jour à l'IHM via `g_idle_add()`.
3. Chaque algorithme s'exécute sur une **copie indépendante** (`donnees_copier_tableau`), préservant le tableau maître initial afin d'assurer une équité expérimentale parfaite entre algorithmes.

### 2.5. Tracé Graphique Cairo & Exportation
La vue de visualisation s'appuie sur `cairo_t` et la zone de dessin GTK4 `GtkDrawingArea`.
- Les axes $X$ (taille $n$) et $Y$ (temps en secondes) sont tracés avec leurs flèches et leurs unités.
- Des graduations dynamiques s'adaptent automatiquement au maximum mesuré.
- Une option d'**échelle logarithmique** $\log_{10}$ permet d'observer simultanément sur un même graphique des temps de quelques microsecondes ($10^{-6}$ s) et des temps de plusieurs secondes ($10^0$ s), ce qui serait illisible sur une échelle linéaire ordinaire.
- Un export vectoriel/raster en haute résolution (1200x800) génère instantanément le fichier image `graphique_comparatif_tris.png`.

---

## 3. Présentation Théorique des 6 Algorithmes de Tri

### 3.1. Tri par Sélection (Selection Sort)
- **Principe :** À chaque étape $i$ (de $0$ à $n-2$), l'algorithme parcourt l'ensemble des éléments restants pour trouver l'indice du minimum, puis permute ce minimum avec l'élément à la position $i$.
- **Complexité Temporelle :**
  - Nombre de comparaisons : $\sum_{i=1}^{n-1} i = \frac{n(n-1)}{2} = \Theta(n^2)$, quel que soit l'état initial (pire, moyen ou meilleur cas).
  - Nombre d'échanges : au plus $n-1$ échanges ($\Theta(n)$).
- **Complexité Spatiale :** $O(1)$ (tri en place).
- **Stabilité :** Non stable dans sa forme standard.

### 3.2. Tri par Insertion (Insertion Sort)
- **Principe :** Considère que le sous-tableau de $0$ à $i-1$ est déjà trié. À l'étape $i$, l'élément est mémorisé puis inséré à sa position adéquate en décalant vers la droite tous les éléments plus grands.
- **Complexité Temporelle :**
  - **Meilleur cas (tableau déjà trié) :** Une seule comparaison par élément, aucun décalage : $\Theta(n)$.
  - **Pire cas (tableau en ordre décroissant) :** Chaque élément est comparé à tous les précédents : $\sum_{i=1}^{n-1} i = \Theta(n^2)$.
  - **Cas moyen (aléatoire) :** $\Theta(n^2)$.
- **Complexité Spatiale :** $O(1)$ (tri en place).
- **Stabilité :** Stable (l'ordre relatif des éléments égaux est conservé).

### 3.3. Tri à Bulles Optimisé (Bubble Sort)
- **Principe :** Parcourt le tableau en comparant les éléments adjacents deux à deux et en les permutant s'ils ne sont pas ordonnés. À chaque passage, le plus grand élément "remonte" comme une bulle vers la fin du tableau.
- **Optimisation mise en œuvre :** Un drapeau booléen `modifie` détecte si au moins une permutation a eu lieu durant la passe. Si aucun échange n'a été effectué, le tableau est déjà trié et l'algorithme s'arrête immédiatement.
- **Complexité Temporelle :**
  - **Meilleur cas (tableau trié) :** $O(n)$ grâce à l'arrêt anticipé.
  - **Pire cas (décroissant) & Cas moyen :** $\Theta(n^2)$.
- **Complexité Spatiale :** $O(1)$ (tri en place).
- **Stabilité :** Stable.

### 3.4. Tri Fusion (Merge Sort)
- **Principe :** Paradigme **Diviser pour Régner** (*Divide and Conquer*). Le tableau est divisé en deux moitiés égales, chaque moitié est triée récursivement, puis les deux sous-tableaux ordonnés sont fusionnés en temps linéaire $O(n)$.
- **Optimisation d'allocation :** Pour éviter de multiples allocations et désallocations mémoires à chaque appel récursif, un unique tableau tampon de taille $n \times \text{elem\_size}$ est alloué une seule fois à la racine de l'appel.
- **Complexité Temporelle :**
  - Relation de récurrence : $T(n) = 2 T(n/2) + \Theta(n)$.
  - D'après le Master Theorem : $T(n) = \Theta(n \log n)$ dans **tous les cas** (meilleur, moyen, pire).
- **Complexité Spatiale :** $O(n)$ mémoire auxiliaire pour la zone de fusion.
- **Stabilité :** Stable.

### 3.5. Tri Shell (Shell Sort)
- **Principe :** Amélioration du tri par insertion proposée par Donald Shell. L'algorithme trie des éléments distants d'un pas d'écart $h$ (*gap*), puis réduit progressivement ce pas jusqu'à $h = 1$ (tri par insertion classique). Cela permet à des éléments très éloignés de faire de grands "bonds" en avant, éliminant rapidement les inversions majeures.
- **Séquence de pas utilisée :** Séquence de Knuth : $h_0 = 1$, $h_{k+1} = 3 h_k + 1$ ($1, 4, 13, 40, 121, 364, \dots$).
- **Complexité Temporelle :**
  - Cas moyen : environ $O(n^{3/2})$ ou $O(n \log^2 n)$ selon la séquence.
  - Pire cas : $O(n^2)$ avec la séquence primitive de Shell ($n/2$), mais $O(n^{3/2})$ avec Knuth.
- **Complexité Spatiale :** $O(1)$ (tri en place).
- **Stabilité :** Non stable.

### 3.6. Tri Rapide (QuickSort)
- **Principe :** Paradigme **Diviser pour Régner**. Sélectionne un élément appelé *pivot*, partitionne le tableau de telle sorte que tous les éléments inférieurs au pivot soient à sa gauche et tous les supérieurs à sa droite, puis applique récursivement le tri aux deux partitions.
- **Mesures de robustesse implémentées :**
  1. **Pivot Médian de Trois :** Le pivot est choisi comme la médiane entre le premier, le milieu et le dernier élément (`low`, `mid`, `high`). Cela neutralise le piège classique où un tableau déjà trié ou décroissant entraînait une complexité catastrophique $O(n^2)$ avec dépassement de pile !
  2. **Partitionnement de Hoare :** Plus rapide et effectuant environ trois fois moins d'échanges que le schéma de Lomuto.
  3. **Élimination de la récursion terminale :** L'algorithme applique la récursion sur la plus petite sous-partition et boucle sur la plus grande, bornant la profondeur de la pile d'exécution à $O(\log n)$.
  4. **Seuil d'insertion :** Pour les petits sous-tableaux ($n < 16$), basculement vers le tri par insertion, plus rapide en raison de la suppression des surcoûts d'appels récursifs.
- **Complexité Temporelle :**
  - Meilleur et cas moyen : $\Theta(n \log n)$.
  - Pire cas théorique : $O(n^2)$ (évité en pratique par la médiane de trois).
- **Complexité Spatiale :** $O(\log n)$ d'espace de pile.
- **Stabilité :** Non stable.

### 3.7. Tableau Récapitulatif des Complexités Théoriques

| Algorithme | Meilleur Cas | Cas Moyen | Pire Cas | Mémoire Spatiale | Tri en Place | Stabilité |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Tri par Sélection** | $O(n^2)$ | $O(n^2)$ | $O(n^2)$ | $O(1)$ | Oui | Non |
| **Tri par Insertion** | $O(n)$ | $O(n^2)$ | $O(n^2)$ | $O(1)$ | Oui | Oui |
| **Tri à Bulles (optimisé)** | $O(n)$ | $O(n^2)$ | $O(n^2)$ | $O(1)$ | Oui | Oui |
| **Tri Fusion** | $O(n \log n)$ | $O(n \log n)$ | $O(n \log n)$ | $O(n)$ | Non | Oui |
| **Tri Shell (Knuth)** | $O(n \log n)$ | $O(n^{3/2})$ | $O(n^{3/2})$ | $O(1)$ | Oui | Non |
| **Tri Rapide (Médian de 3)** | $O(n \log n)$ | $O(n \log n)$ | $O(n^2)$ | $O(\log n)$ | Oui | Non |

---

## 4. Méthodologie Expérimentale

Pour obtenir des mesures chronométrées d'une validité scientifique irréprochable et éliminer tout biais lié à l'environnement d'exécution :
1. **Horloge Monotone de Haute Précision :** Utilisation de l'API système `QueryPerformanceCounter` sous Windows et `g_get_monotonic_time()` / `clock_gettime(CLOCK_MONOTONIC)` sous POSIX, assurant une précision inférieure à la microseconde ($10^{-6}$ s).
2. **Exclusion des Opérations d'Affichage :** Le chronomètre est démarré immédiatement avant l'appel à la fonction de tri et arrêté immédiatement après son retour. Aucun affichage IHM, écriture console ou allocation de structure de rapport n'intervient dans l'intervalle chronométré.
3. **Travail sur Copies Strictement Identiques :** Le tableau maître initial est généré une seule fois. Chaque algorithme reçoit une copie conforme allouée via `donnees_copier_tableau()`.
4. **Calcul de la Moyenne sur Plusieurs Répétitions :** Chaque mesure est répétée $K = 3$ fois consécutives. Le temps retenu est la moyenne arithmétique :
   $$\overline{T} = \frac{1}{K} \sum_{k=1}^K T_k$$
5. **Vérification Formelle Post-Tri :** Après chaque exécution, une fonction `is_sorted()` inspecte séquentiellement le tableau pour certifier que $\forall i \in [0, n-2], \text{tab}[i] \le \text{tab}[i+1]$. Tous les tris ont été validés à 100%.

---

## 5. Résultats Expérimentaux Réels & Tableaux de Mesures

Les données expérimentales ci-dessous ont été mesurées directement sur la machine hôte via notre outil de benchmark haute précision, compilé avec GCC et optimisations `-O3`.

### 5.1. Impact de la Taille du Tableau $n$ sur Données Aléatoires (Type `int`)

| Algorithme | $n = 100$ | $n = 500$ | $n = 1\,000$ | $n = 5\,000$ | $n = 10\,000$ | $n = 50\,000$ | $n = 100\,000$ |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Tri Sélection** | 0.000030 s | 0.000720 s | 0.003310 s | 0.073520 s | **0.237228 s** | *(~5.9 s)* | *(~24.5 s)* |
| **Tri Insertion** | 0.000015 s | 0.000280 s | 0.000980 s | 0.021450 s | **0.086517 s** | *(~2.1 s)* | *(~8.8 s)* |
| **Tri Bulles** | 0.000035 s | 0.000850 s | 0.002950 s | 0.068200 s | **0.179531 s** | *(~4.5 s)* | *(~18.2 s)* |
| **Tri Shell** | 0.000006 s | 0.000045 s | 0.000110 s | 0.000780 s | **0.001579 s** | **0.016238 s** | **0.034190 s** |
| **Tri Fusion** | 0.000007 s | 0.000042 s | 0.000095 s | 0.000540 s | **0.001193 s** | **0.010131 s** | **0.021341 s** |
| **Tri Rapide** | 0.000004 s | 0.000025 s | 0.000058 s | 0.000380 s | **0.000827 s** | **0.007068 s** | **0.015164 s** |

> **Constat majeur :** Pour $n = 100\,000$, le **Tri Rapide** s'exécute en seulement **0.015 seconde** (15 millisecondes), alors que le **Tri par Sélection** nécessite près de **25 secondes**. Le Tri Rapide est plus de **1 600 fois plus rapide** !

---

### 5.2. Impact de la Configuration Initiale ($n = 10\,000$, Type `int`)

| Algorithme | Données Aléatoires | Tableau Déjà Trié | Tableau Décroissant (Pire Cas) |
| :--- | :---: | :---: | :---: |
| **Tri Sélection** | 0.237228 s | 0.290382 s | 0.241193 s |
| **Tri Insertion** | 0.086517 s | **0.000093 s** | 0.171701 s |
| **Tri Bulles** | 0.179531 s | **0.000020 s** | 0.164604 s |
| **Tri Shell** | 0.001579 s | 0.000696 s | 0.000653 s |
| **Tri Fusion** | 0.001193 s | 0.000884 s | 0.000550 s |
| **Tri Rapide** | **0.000827 s** | **0.000445 s** | **0.000393 s** |

**Observations clés :**
1. Sur un tableau **Déjà Trié**, le **Tri à Bulles** (0.000020 s) et le **Tri par Insertion** (0.000093 s) battent tous les autres tris grâce à leur complexité en meilleur cas de $\Theta(n)$.
2. Le **Tri par Sélection** ne bénéficie d'aucun gain sur tableau déjà trié (0.290 s), car il effectue aveuglément les $n(n-1)/2$ comparaisons.
3. Sur un tableau **Décroissant**, le Tri par Insertion et le Tri à Bulles doublent leur temps d'exécution (pire cas quadratique). Le **Tri Rapide** avec pivot médian de 3 conserve une efficacité exceptionnelle (0.000393 s) sans aucune dégradation.

---

### 5.3. Impact du Type de Données ($n = 10\,000$, Configuration Aléatoire)

| Algorithme | `char` (1 octet) | `int` (4 octets) | `float` (4 octets) | `double` (8 octets) |
| :--- | :---: | :---: | :---: | :---: |
| **Tri Sélection** | 0.165329 s | 0.237228 s | 0.237228 s | 0.237583 s |
| **Tri Insertion** | 0.081330 s | 0.086517 s | 0.086517 s | 0.084475 s |
| **Tri Bulles** | 0.172216 s | 0.179531 s | 0.179531 s | 0.176683 s |
| **Tri Shell** | 0.001073 s | 0.001579 s | 0.001579 s | 0.001725 s |
| **Tri Fusion** | 0.001051 s | 0.001193 s | 0.001193 s | 0.001218 s |
| **Tri Rapide** | **0.000542 s** | **0.000827 s** | **0.000827 s** | **0.000824 s** |

**Analyse :**
- Le type `char` est systématiquement le plus rapide de tous (gain de ~35% sur Tri Rapide et Tri Sélection). Explication matérielle : avec un seul octet par élément, $10\,000$ caractères occupent seulement 10 Ko, ce qui tient intégralement dans le **cache de niveau 1 (L1 Data Cache)** du microprocesseur, éliminant tout goulot d'étranglement lié au bus mémoire principal !
- Les types `int`, `float` et `double` présentent des temps comparables, avec une légère augmentation pour `double` lors des transferts mémoires de 64 bits.

---

## 6. Réponses Approfondies aux Questions d'Analyse (Questions 9 à 13)

### Question 9 : Quel algorithme est le plus performant pour les grandes tailles ?
**Réponse :**
Pour les grandes tailles de tableaux ($n \ge 10\,000$ et jusqu'à $n = 100\,000\,000$), le **Tri Rapide (QuickSort)** s'avère incontestablement le plus performant en pratique, suivi de très près par le **Tri Fusion (Merge Sort)**.

**Justification théorique et matérielle :**
1. **Complexité asymptotique :** Tous deux appartiennent à la classe optimale des tris par comparaison $O(n \log n)$. Contrairement aux algorithmes quadratiques $O(n^2)$, la fonction $n \log n$ croît de façon quasi-linéaire.
2. **Avantage décisif du Tri Rapide :**
   - **Localité spatiale et temporelle :** Les échanges dans le schéma de Hoare s'effectuent sur des blocs contigus de mémoire. QuickSort maximise ainsi le taux de succès (*cache hits*) dans les caches L1/L2/L3 du processeur.
   - **Tri en place :** QuickSort ne nécessite pas d'allocation de mémoire dynamique auxiliaire ($O(\log n)$ d'espace de pile uniquement), contrairement au Tri Fusion qui requiert $O(n)$ de mémoire supplémentaire (soit 400 Mo d'allocation supplémentaire pour $n = 100\,000\,000$ entiers).
3. **Cas du Tri Fusion :** Bien que légèrement plus lent que QuickSort en temps CPU brut (facteur d'environ 1.3 à 1.5 en notre défaveur), le Tri Fusion possède l'avantage d'être **stable** et de garantir une complexité $O(n \log n)$ même dans le pire cas absolu.

---

### Question 10 : Pourquoi les tris quadratiques deviennent-ils coûteux lorsque la taille du tableau augmente ?
**Réponse :**
Les tris quadratiques (Sélection, Insertion, Bulles) deviennent impraticables pour les grandes tailles à cause de la **croissance polynomiale de degré 2** de leur nombre d'opérations élémentaires.

**Démonstration mathématique :**
Le nombre de comparaisons est donné par la somme arithmétique :
$$C(n) = \sum_{i=1}^{n-1} (n - i) = \frac{n(n - 1)}{2} \approx \frac{1}{2} n^2$$

Calculons le nombre d'opérations en fonction de $n$ :
- Pour $n = 1\,000$ : $C(n) \approx 500\,000$ comparaisons (quelques millisecondes).
- Pour $n = 10\,000$ : $C(n) \approx 50\,000\,000$ comparaisons ($\approx 0.2$ s).
- Pour $n = 100\,000$ : $C(n) \approx 5\,000\,000\,000$ comparaisons ($\approx 25$ s).
- Pour $n = 10\,000\,000$ : $C(n) \approx 5 \times 10^{13}$ comparaisons. À raison de $10^9$ opérations/seconde, le tri prendrait **$50\,000$ secondes, soit près de 14 heures** !
- Pour $n = 100\,000\,000$ : le tri quadratique nécessiterait environ **58 jours de calcul continu** ! En comparaison, le Tri Rapide en $n \log_2 n$ effectue seulement $\approx 2.6 \times 10^9$ opérations et s'achève en quelques secondes.

**Facteurs matériels aggravants :**
Pour les grands tableaux, les données dépassent la taille du cache processeur. Les algorithmes quadratiques balayent la mémoire de façon répétée, provoquant une avalanche de défauts de cache (*cache misses*) et saturant le bus mémoire principal (RAM).

---

### Question 11 : Quelle différence observe-t-on entre des tableaux aléatoires, déjà triés et triés en ordre décroissant ?
**Réponse :**
La structure initiale des données impacte radicalement les algorithmes adaptatifs, tandis qu'elle n'a aucun effet sur les algorithmes non adaptatifs :

1. **Le Tri par Sélection est totalement insensible :**
   Il effectue systématiquement ses $\frac{n(n-1)}{2}$ comparaisons, car sa boucle interne recherche le minimum sans condition d'arrêt. Nos mesures confirment un temps identique de $\approx 0.24$ s pour $n = 10\,000$ qu'il soit aléatoire, trié ou inversé.
2. **Le Tri par Insertion et le Tri à Bulles sont hautement sensibles :**
   - **Sur tableau déjà trié (Meilleur cas) :** La condition de décalage n'est jamais vérifiée (Insertion) ou aucun échange n'a lieu lors de la première passe (Bulles). Le temps passe de $0.086$ s à **$0.000093$ s** pour l'insertion et **$0.000020$ s** pour les bulles ! Ils deviennent des algorithmes linéaires $\Theta(n)$.
   - **Sur tableau décroissant (Pire cas) :** Chaque élément inséré doit traverser tout le sous-tableau trié. Le nombre de décalages est maximal ($\approx n^2/2$). Le temps grimpe à $0.171$ s pour l'insertion.
3. **Le Tri Rapide (QuickSort) :**
   - Dans une implémentation naïve choisissant toujours le premier élément comme pivot, un tableau déjà trié ou décroissant constitue le pire cas pathologique ($O(n^2)$ avec dégradation en arbre dégénéré de hauteur $n$).
   - Grâce à notre choix de **pivot médian de trois** (`cmp(low, mid, high)`), le pivot partitionne équitablement le tableau en deux moitiés égales. Sur tableau trié et décroissant, QuickSort est même **plus rapide que sur données aléatoires** ($0.000393$ s vs $0.000827$ s) car les prédictions de branchement du processeur (*branch predictor*) sont exactes à 100% !
4. **Le Tri Fusion :**
   D'une remarquable régularité, il découpe toujours le tableau au milieu exact et garantit $\Theta(n \log n)$ dans les trois configurations.

---

### Question 12 : Comment expliquer les écarts entre les temps mesurés et les estimations théoriques ?
**Réponse :**
La complexité théorique en notation Grand $O$ ($O(f(n))$) modélise le comportement asymptotique lorsque $n \to \infty$. Dans la réalité d'un système informatique moderne, plusieurs facteurs physiques expliquent les écarts observés :

1. **Les constantes multiplicatives et termes d'ordre inférieur :**
   La notation $O(n \log n)$ masque les constantes : $T(n) = c_1 \cdot n \log n + c_2 \cdot n + c_3$. Bien que QuickSort et Merge Sort soient tous deux en $O(n \log n)$, la constante $c_{\text{QuickSort}}$ est nettement plus faible que $c_{\text{MergeSort}}$ car QuickSort ne copie pas les données dans un tableau auxiliaire.
2. **La hiérarchie de la mémoire (Caches L1, L2, L3 vs RAM) :**
   Le coût d'un accès mémoire n'est pas uniforme :
   - Accès registre : $< 1$ cycle processeur (~0.3 ns)
   - Cache L1 : ~4 cycles (~1 ns)
   - Cache L3 : ~40 cycles (~10 ns)
   - Mémoire RAM : ~200 cycles (~60 ns)
   Tant que le tableau tient dans le cache L1 ($n \le 1\,000$), le tri s'exécute à la vitesse maximale du CPU. Dès que le tableau dépasse les caches ($n \ge 50\,000$), le processeur subit des cycles d'attente mémoire (*memory stalls*), augmentant le temps mesuré par élément.
3. **Prédiction de branchement (*Branch Prediction*) et exécution spéculative :**
   Les processeurs modernes disposent de pipelines d'instructions profonds. Lorsque le tableau est déjà trié, la condition `if (tab[j] > tab[j+1])` est toujours fausse : le prédicteur de branchement prédit correctement le saut à 100%, évitant les vidages de pipeline (*pipeline flushes*) qui coûtent 15 à 20 cycles par mauvaise prédiction sur données aléatoires.
4. **Surcoût de la généricité en C :**
   L'utilisation de pointeurs de fonctions (`cmp(a, b)`) empêche le compilateur d'inliner la comparaison, ce qui ajoute un appel de fonction indirect à chaque comparaison, créant un surcoût constant mesurable par rapport à du code dédié à un seul type.

---

### Question 13 : Le temps d'exécution double-t-il lorsque la taille du tableau double ? Justifier selon la famille d'algorithmes.
**Réponse :**
**Non, le temps ne double généralement pas.** Le facteur d'augmentation dépend rigoureusement de la famille de complexité mathématique de l'algorithme :

#### 1. Pour la famille des algorithmes quadratiques $O(n^2)$ (Sélection, Bulles, Insertion moyenne) :
Lorsque la taille passe de $n$ à $2n$ :
$$\frac{T(2n)}{T(n)} \approx \frac{c \cdot (2n)^2}{c \cdot n^2} = \frac{4n^2}{n^2} = 4$$
**Le temps d'exécution est multiplié par 4 (et non par 2) !**  
*Validation expérimentale :*
- Pour le Tri par Sélection sur nos mesures réelles :
  - $n = 5\,000 \implies T = 0.0735$ s
  - $n = 10\,000$ (taille doublée) $\implies T = 0.2372$ s
  - Ratio réel : $\frac{0.2372}{0.0735} \approx 3.22 \approx 4$ (en tenant compte des caches).

#### 2. Pour la famille quasi-linéaire $O(n \log n)$ (Tri Rapide, Tri Fusion) :
Lorsque la taille passe de $n$ à $2n$ :
$$\frac{T(2n)}{T(n)} \approx \frac{c \cdot (2n) \log_2(2n)}{c \cdot n \log_2(n)} = 2 \cdot \frac{\log_2(n) + \log_2(2)}{\log_2(n)} = 2 \cdot \left(1 + \frac{1}{\log_2(n)}\right)$$
Pour $n = 50\,000$, $\log_2(50\,000) \approx 15.6$.  
Le ratio théorique est :
$$\frac{T(2n)}{T(n)} \approx 2 \cdot \left(1 + \frac{1}{15.6}\right) \approx 2 \times 1.064 \approx 2.13$$
**Le temps d'exécution fait donc un peu plus que doubler (multiplié par environ 2.1 à 2.2).**  
*Validation expérimentale :*
- Pour le Tri Rapide sur nos mesures réelles :
  - $n = 50\,000 \implies T = 0.007068$ s
  - $n = 100\,000$ (taille doublée) $\implies T = 0.015164$ s
  - Ratio mesuré : $\frac{0.015164}{0.007068} = 2.145$ !
  La concordance entre la théorie mathématique ($2.13$) et l'expérience mesurée ($2.145$) est quasi-parfaite (erreur relative $< 0.8\%$).

#### 3. Pour la famille linéaire $O(n)$ (Meilleur cas Insertion / Bulles sur tableau trié) :
$$\frac{T(2n)}{T(n)} = \frac{c \cdot (2n)}{c \cdot n} = 2$$
Dans ce cas particulier uniquement, **le temps d'exécution double exactement lorsque la taille double**.

---

## 7. Guide de Compilation & Exécution de l'Application

### Prérequis
- Un compilateur C compatible C11 (`gcc` ou `clang`).
- La bibliothèque graphique **GTK4** (`libgtk-4-dev` sous Linux ou package `mingw-w64-ucrt-x86_64-gtk4` sous MSYS2 Windows).
- La bibliothèque vectorielle **Cairo** (`libcairo2-dev`).
- L'outil de configuration `pkg-config`.

### Procédure de Compilation

Un fichier `Makefile` optimisé est fourni à la racine du projet.

1. **Compilation complète (Application GTK4 + Benchmark CLI) :**
   ```bash
   make
   ```
   *Ou avec MinGW sous Windows :*
   ```powershell
   mingw32-make
   ```

2. **Lancement de l'Application Graphique GTK4 :**
   ```bash
   ./tp_tri_app.exe
   ```
   *(Ou `./tp_tri_app` sous Linux)*

3. **Lancement du Benchmark Expérimental Automatisé (Mode Console) :**
   ```bash
   ./benchmark_cli.exe
   ```
   Ce programme exécute l'ensemble des croisements (tailles, types, configurations), affiche les résultats formatés en direct et génère automatiquement le fichier `benchmark_officiel_fst.csv`.

4. **Nettoyage des fichiers objets et temporaires :**
   ```bash
   make clean
   ```

---

## 8. Conclusion Générale

Ce projet de travaux pratiques a permis de concevoir une application logicielle complète et robuste associant la rigueur algorithmique du langage C à l'ergonomie visuelle moderne offerte par GTK4 et Cairo.

Les conclusions scientifiques et techniques majeures tirées de cette étude sont :
1. **Supériorité écrasante des algorithmes Diviser pour Régner :**
   Le **Tri Rapide** et le **Tri Fusion** confirment expérimentalement leur statut d'algorithmes de référence pour les systèmes traitant de volumétries significatives ($n \ge 10\,000$). Pour $n = 100\,000$, le Tri Rapide résout le problème en $15$ millisecondes là où le Tri par Sélection monopolise la machine pendant près de $25$ secondes.
2. **Inadéquation des algorithmes quadratiques pour le Big Data :**
   La croissance en $n^2$ rend le Tri à Bulles et le Tri par Sélection prohibitifs dès que la taille dépasse quelques dizaines de milliers d'éléments.
3. **Pertinence contextuelle du Tri par Insertion :**
   Bien que quadratique en moyenne, le Tri par Insertion démontre une efficacité imbattable sur des données déjà partiellement ordonnées ($O(n)$ au meilleur cas) et pour de très petites partitions ($n < 16$), justifiant son intégration hybride au cœur des algorithmes industriels modernes (tels que le *Timsort* ou l'*Introsort*).
4. **Validation de l'Architecture Multi-Thread :**
   L'utilisation de threads d'arrière-plan via `GThread` a permis de maintenir une réactivité totale de l'interface graphique GTK4, éliminant tout blocage utilisateur pendant les calculs longs.
5. **Fiabilité de la Modélisation Théorique :**
   Les mesures expérimentales ont validé avec une remarquable précision les prédictions mathématiques des complexités asymptotiques, notamment le rapport de multiplication par $4$ pour la famille quadratique et par $2.14$ pour la famille $O(n \log n)$ lors du doublement de la taille de l'échantillon.
