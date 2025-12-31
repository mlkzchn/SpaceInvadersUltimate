# --- CONFIGURATION ---
CC = gcc

CFLAGS_COMMON = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -Iinclude -MMD -MP -g

# Dossiers
SRC_DIR = src
BUILD_DIR = build
BIN_DIR = bin

# --- SOURCES COMMUNES ---
COMMON_SRCS = $(SRC_DIR)/main.c \
              $(SRC_DIR)/utils.c \
              $(SRC_DIR)/model/model.c \
              $(SRC_DIR)/model/adventure.c \
              $(SRC_DIR)/controller/controller.c \
              $(SRC_DIR)/controller/keybindings.c

# --- SOURCES SPECIFIQUES ---
SDL_SRCS     = $(SRC_DIR)/view/view_sdl.c $(SRC_DIR)/view/audio.c
NCURSES_SRCS = $(SRC_DIR)/view/view_ncurses.c

# --- DETECTION DES LIBRAIRIES ---
# SDL3 (Graphique + Audio)
SDL_FLAGS := $(shell pkg-config --cflags sdl3 SDL3_mixer 2>/dev/null)
SDL_LIBS  := $(shell pkg-config --libs sdl3 SDL3_mixer 2>/dev/null || echo "-lSDL3 -lSDL3_mixer") -lm

# Ncurses (Terminal)
NCURSES_FLAGS := $(shell pkg-config --cflags ncurses 2>/dev/null)
NCURSES_LIBS  := $(shell pkg-config --libs ncurses 2>/dev/null || echo "-lncurses") -lm

# --- CALCUL DES OBJETS ---
# On separe les fichiers objets dans build/sdl et build/ncurses pour eviter les conflits
OBJ_SDL     = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/sdl/%.o, $(COMMON_SRCS) $(SDL_SRCS))
OBJ_NCURSES = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/ncurses/%.o, $(COMMON_SRCS) $(NCURSES_SRCS))

# Noms des executables
EXE_SDL     = $(BIN_DIR)/space_invaders_sdl
EXE_NCURSES = $(BIN_DIR)/space_invaders_ncurses

# ==============================================================================
#  CIBLES PRINCIPALES
# ==============================================================================

.PHONY: all clean distclean directories run-sdl run-ncurses valgrind valgrind-sdl valgrind-ncurses help

# "make" tout court compile les deux versions
all: directories $(EXE_SDL) $(EXE_NCURSES)

# Cible demandee par le sujet : Lancer la version graphique
run-sdl: $(EXE_SDL)
	@echo "Lancement de la version SDL..."
	./$(EXE_SDL) --sdl

# Cible demandee par le sujet : Lancer la version texte
run-ncurses: $(EXE_NCURSES)
	@echo "Lancement de la version Ncurses..."
	./$(EXE_NCURSES) --ncurses

# --- ANALYSE VALGRIND ---

# Lance les deux analyses l'une apres l'autre
valgrind: valgrind-ncurses valgrind-sdl

valgrind-ncurses: $(EXE_NCURSES)
	@echo "Analyse Valgrind (Version Ncurses)..."
	@echo "Instruction : Jouez quelques secondes puis quittez proprement."
	valgrind --leak-check=full \
	         --show-leak-kinds=all \
	         --track-origins=yes \
	         --log-file=valgrind-ncurses.txt \
	         ./$(EXE_NCURSES) --ncurses
	@echo "Rapport genere : valgrind-ncurses.txt"

valgrind-sdl: $(EXE_SDL)
	@echo "Analyse Valgrind (Version SDL)..."
	@echo "Note : Utilisation de sdl_valgrind.supp pour filtrer les fuites SDL."
	valgrind --leak-check=full \
	         --show-leak-kinds=all \
	         --track-origins=yes \
	         --suppressions=sdl_valgrind.supp \
	         --log-file=valgrind-sdl.txt \
	         ./$(EXE_SDL) --sdl
	@echo "Rapport genere : valgrind-sdl.txt"

# ==============================================================================
#  REGLES DE COMPILATION
# ==============================================================================

directories:
	@mkdir -p $(BIN_DIR)
	@mkdir -p $(BUILD_DIR)/sdl/model $(BUILD_DIR)/sdl/view $(BUILD_DIR)/sdl/controller
	@mkdir -p $(BUILD_DIR)/ncurses/model $(BUILD_DIR)/ncurses/view $(BUILD_DIR)/ncurses/controller

# --- VERSION SDL ---
$(EXE_SDL): $(OBJ_SDL)
	@echo "Edition de liens (SDL) -> $@"
	@$(CC) $^ -o $@ $(SDL_LIBS)

$(BUILD_DIR)/sdl/%.o: $(SRC_DIR)/%.c
	@echo "Compiling (SDL) $<"
	@$(CC) $(CFLAGS_COMMON) $(SDL_FLAGS) -DUSE_SDL -c $< -o $@

# --- VERSION NCURSES ---
$(EXE_NCURSES): $(OBJ_NCURSES)
	@echo "Edition de liens (Ncurses) -> $@"
	@$(CC) $^ -o $@ $(NCURSES_LIBS)

$(BUILD_DIR)/ncurses/%.o: $(SRC_DIR)/%.c
	@echo "Compiling (Ncurses) $<"
	@$(CC) $(CFLAGS_COMMON) $(NCURSES_FLAGS) -DUSE_NCURSES -c $< -o $@

# ==============================================================================
#  NETTOYAGE
# ==============================================================================

clean:
	@echo "Nettoyage des fichiers temporaires..."
	@rm -rf $(BUILD_DIR) $(BIN_DIR)
	@rm -f valgrind-ncurses.txt valgrind-sdl.txt

distclean: clean
	@echo "Nettoyage complet..."
	@rm -f assets/scores.txt
	@rm -f assets/*.cfg

help:
	@echo "=== SPACE INVADERS MAKEFILE ==="
	@echo "  make                 : Compile tout (SDL + Ncurses)"
	@echo "  make run-sdl         : Lance la version graphique"
	@echo "  make run-ncurses     : Lance la version terminal"
	@echo "  make valgrind        : Genere les rapports memoire (.txt) pour les 2 versions"
	@echo "  make clean           : Supprime les fichiers temporaires"

# Inclusion des fichiers de dependances (.d) generes par gcc
-include $(OBJ_SDL:.o=.d)
-include $(OBJ_NCURSES:.o=.d)