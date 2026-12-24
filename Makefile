# Makefile — StructC (GTK4 + Cairo + C générique)
# FST Mohammedia — Université Hassan II de Casablanca

CC       ?= gcc
CFLAGS   ?= -O2 -Wall -Wextra -std=c11 -D_USE_MATH_DEFINES -pthread

GTK_CFLAGS := $(shell pkg-config --cflags gtk4)
GTK_LIBS   := $(shell pkg-config --libs gtk4) -lm -pthread

ifeq ($(OS),Windows_NT)
  GTK_LIBS += -lwinmm
  EXE_EXT   = .exe
  RUN_TEST  = tests\\test_logic.exe
else
  EXE_EXT   =
  RUN_TEST  = ./tests/test_logic
endif

# Sources du cœur logique (sans GTK)
SRCS_CORE = validation.c tris.c donnees.c listes.c arbres.c graphes.c export.c

# Sources de l'interface GTK4
SRCS_GUI  = i18n.c gui_util.c gui_trilab.c gui_accueil.c gui_listes.c gui_arbres.c gui_graphes.c main.c

OBJS_CORE    = $(SRCS_CORE:.c=.o)
OBJS_GUI     = $(SRCS_GUI:.c=.o)

TARGET       = tp_tri_app.exe
BENCH_TARGET = benchmark_cli.exe
TEST_TARGET  = tests/test_logic$(EXE_EXT)

# Détection automatique du support ASan/UBSan
ASAN_PATH  := $(shell $(CC) -print-file-name=libasan.a)
UBSAN_PATH := $(shell $(CC) -print-file-name=libubsan.a)
ifeq ($(findstring /,$(ASAN_PATH))$(findstring \,$(ASAN_PATH)),)
  TEST_SAN_FLAGS :=
else ifeq ($(findstring /,$(UBSAN_PATH))$(findstring \,$(UBSAN_PATH)),)
  TEST_SAN_FLAGS :=
else
  TEST_SAN_FLAGS := -fsanitize=address,undefined
endif

TEST_CFLAGS := -g -O2 -Wall -Wextra -std=c11 -D_USE_MATH_DEFINES -pthread -I. $(TEST_SAN_FLAGS)
TEST_SRCS   := tests/test_logic.c validation.c tris.c donnees.c listes.c arbres.c graphes.c

all: $(TARGET) $(BENCH_TARGET)

# Application GTK4 StructC
$(TARGET): $(OBJS_CORE) $(OBJS_GUI)
	$(CC) $(CFLAGS) -o $@ $^ $(GTK_LIBS)

# Outil de benchmark CLI
$(BENCH_TARGET): benchmark_cli.c validation.c tris.c donnees.c
	$(CC) $(CFLAGS) -o $@ $^ -lm -pthread

# Suite de tests unitaires pure C (sans GTK)
$(TEST_TARGET): $(TEST_SRCS)
	$(CC) $(TEST_CFLAGS) -o $@ $^ -lm -pthread

test: $(TEST_TARGET)
	$(RUN_TEST)

%.o: %.c
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -c $< -o $@

clean:
	rm -f *.o $(TARGET) $(BENCH_TARGET) $(TEST_TARGET) test_tris.exe test_donnees.exe \
	      *.csv *.png generer_graphique_png.exe

.PHONY: all test clean
