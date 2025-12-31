/**
 * @file view_ncurses.c
 * @brief Implémentation de la Vue pour terminaux (Ncurses).
 * Gère l'affichage en caractères ASCII, les couleurs du terminal,
 * les menus et les effets visuels rétro.
 */

#include "view.h"
#include "config.h"
#include <ncurses.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "keybindings.h"
#include "adventure.h" 

/**
 * @brief Structure interne contenant les données spécifiques à Ncurses.
 * Cette structure est stockée dans le pointeur opaque `view->data`.
 */
typedef struct {
    WINDOW *game_win;           /**< Fenêtre principale du jeu (Zone d'action) */
    WINDOW *info_win;           /**< Fenêtre du bas (HUD: Score, Vies, Info) */
    NCursesKeyBindings keybindings; /**< Mapping des touches chargé depuis fichier */
    
    // Gestion du remapping de touches
    bool waiting_for_keybind;   /**< Flag : true si on attend une touche pour configurer */
    int pending_key;            /**< Code de la dernière touche brute capturée */
    bool keybind_ready;         /**< Flag : true si pending_key contient une nouvelle touche */
} NCursesData;

// ============================================================
// FONCTIONS UTILITAIRES DE DESSIN
// ============================================================

/**
 * @brief Dessine une bordure double autour d'une fenêtre ncurses.
 * Utilise les caractères graphiques étendus (ACS_*) pour un rendu propre.
 * @param win La fenêtre cible.
 * @param y Position Y du coin haut-gauche.
 * @param x Position X du coin haut-gauche.
 * @param h Hauteur de la boîte.
 * @param w Largeur de la boîte.
 */
static void draw_double_border(WINDOW *win, int y, int x, int h, int w) {
    // Coins
    mvwaddch(win, y, x, ACS_ULCORNER);
    mvwaddch(win, y, x + w - 1, ACS_URCORNER);
    mvwaddch(win, y + h - 1, x, ACS_LLCORNER);
    mvwaddch(win, y + h - 1, x + w - 1, ACS_LRCORNER);
    
    // Lignes horizontales
    for (int i = 1; i < w - 1; i++) {
        mvwaddch(win, y, x + i, ACS_HLINE);
        mvwaddch(win, y + h - 1, x + i, ACS_HLINE);
    }
    
    // Lignes verticales
    for (int i = 1; i < h - 1; i++) {
        mvwaddch(win, y + i, x, ACS_VLINE);
        mvwaddch(win, y + i, x + w - 1, ACS_VLINE);
    }
}

/**
 * @brief Affiche une barre de progression visuelle.
 * Format : [====      ]
 * @param win Fenêtre cible.
 * @param y, x Position de début.
 * @param width Largeur totale de la barre (en caractères).
 * @param progress Pourcentage de remplissage (0.0 à 1.0).
 * @param color_pair ID de la couleur ncurses à utiliser.
 */
static void draw_progress_bar(WINDOW *win, int y, int x, int width, float progress, int color_pair) {
    int filled = (int)(progress * width);
    if (filled > width) filled = width;
    
    mvwaddch(win, y, x, '[');
    
    // Partie remplie
    if (has_colors()) wattron(win, COLOR_PAIR(color_pair) | A_BOLD);
    for (int i = 0; i < filled; i++) {
        mvwaddch(win, y, x + 1 + i, '=');
    }
    if (has_colors()) wattroff(win, COLOR_PAIR(color_pair) | A_BOLD);
    
    // Partie vide
    for (int i = filled; i < width; i++) {
        mvwaddch(win, y, x + 1 + i, ' ');
    }
    
    mvwaddch(win, y, x + width + 1, ']');
}

/**
 * @brief Affiche un texte centré horizontalement.
 * @param win Fenêtre cible.
 * @param y Ligne où afficher le texte.
 * @param text Chaîne à afficher.
 * @param attr Attributs ncurses (Gras, Souligné, etc.) ou 0.
 */
static void draw_centered_text(WINDOW *win, int y, const char *text, int attr) {
    int max_x = getmaxx(win);
    int len = strlen(text);
    int x = (max_x - len) / 2;
    if (x < 0) x = 0;
    
    if (attr) wattron(win, attr);
    mvwprintw(win, y, x, "%s", text);
    if (attr) wattroff(win, attr);
}

// ============================================================
// ÉCRANS SPÉCIFIQUES (CINÉMATIQUES, MENUS)
// ============================================================

/**
 * @brief Affiche l'écran de cinématique (Intro/Transition).
 * Affiche le titre, le sous-titre et une barre de progression de style "chargement".
 * @param win Fenêtre principale.
 * @param cin Données de la cinématique en cours.
 */
static void render_cinematic_screen(WINDOW *win, const SpaceCinematic *cin) {
    werase(win);
    box(win, 0, 0); // Bordure simple
    
    int max_y, max_x;
    getmaxyx(win, max_y, max_x);
    
    // Affichage des textes seulement s'ils sont visibles (alpha > 50)
    // Note : Ncurses ne gère pas la vraie transparence, on simule par on/off ou dimming
    if (cin->text_alpha > 50) { 
        if (has_colors()) wattron(win, COLOR_PAIR(3) | A_BOLD | A_UNDERLINE);
        draw_centered_text(win, max_y / 3, cin->title, 0);
        if (has_colors()) wattroff(win, COLOR_PAIR(3) | A_BOLD | A_UNDERLINE);
        
        if (has_colors()) wattron(win, COLOR_PAIR(5));
        draw_centered_text(win, max_y / 3 + 3, cin->subtitle, 0);
        if (has_colors()) wattroff(win, COLOR_PAIR(5));
    }
    
    // Barre de progression en bas
    draw_progress_bar(win, max_y - 4, (max_x - 40)/2, 38, cin->progress, 4);
    
    // Message clignotant
    if (has_colors()) wattron(win, COLOR_PAIR(5));
    draw_centered_text(win, max_y - 2, "TRANSMISSION INCOMING...", A_BLINK);
    if (has_colors()) wattroff(win, COLOR_PAIR(5));
    
    wrefresh(win);
}

// ============================================================
// INITIALISATION
// ============================================================

/**
 * @brief Initialise le mode Ncurses.
 * Configure le terminal (pas d'écho, mode raw, curseur invisible).
 * Alloue les fenêtres et charge les keybindings.
 * @param view L'objet vue appelant.
 * @return true si succès, false si échec (ex: terminal trop petit).
 */
static bool ncurses_init(View *view) {
    NCursesData *data = malloc(sizeof(NCursesData));
    if (!data) return false;
    
    view->data = data;
    
    // Initialisation standard ncurses
    initscr();
    if (getenv("ESCDELAY") == NULL) set_escdelay(0); // Supprime le délai de la touche ESC

    cbreak();             // Pas de buffering de ligne
    noecho();             // Ne pas afficher les touches pressées
    keypad(stdscr, TRUE); // Activer les flèches et touches spéciales
    nodelay(stdscr, TRUE);// Lecture non bloquante
    curs_set(0);          // Masquer le curseur
    
    // Vérification de la taille du terminal
    int max_y, max_x;
    getmaxyx(stdscr, max_y, max_x);
    
    if (max_y < GAME_HEIGHT + 5 || max_x < GAME_WIDTH + 2) {
        endwin();
        fprintf(stderr, "Terminal trop petit. Minimum : %dx%d\n", GAME_WIDTH + 2, GAME_HEIGHT + 5);
        free(data);
        return false;
    }
    
    // Initialisation des couleurs
    if (has_colors()) {
        start_color();
        init_pair(1, COLOR_GREEN, COLOR_BLACK);   // Joueur / Gentils
        init_pair(2, COLOR_RED, COLOR_BLACK);     // Ennemis / Danger
        init_pair(3, COLOR_YELLOW, COLOR_BLACK);  // Or / Sélection
        init_pair(4, COLOR_CYAN, COLOR_BLACK);    // Titres / Glace
        init_pair(5, COLOR_WHITE, COLOR_BLACK);   // Texte standard
        init_pair(6, COLOR_MAGENTA, COLOR_BLACK); // Boss / Spécial
        init_pair(7, COLOR_BLUE, COLOR_BLACK);    // Fond / Décor
    }
    
    // Création des fenêtres
    data->game_win = newwin(GAME_HEIGHT, GAME_WIDTH, 0, 0);
    data->info_win = newwin(4, GAME_WIDTH, GAME_HEIGHT, 0); // HUD en bas
    
    if (!data->game_win || !data->info_win) {
        endwin();
        free(data);
        return false;
    }

    // Chargement de la config clavier
    ncurses_keybindings_load(&data->keybindings);
    return true;
}

// ============================================================
// RENDU DES MENUS
// ============================================================

/**
 * @brief Dessine le menu principal.
 * Affiche le titre et la liste des options.
 * @param win Fenêtre de jeu.
 * @param selection Index de l'option actuellement sélectionnée.
 */
static void render_main_menu(WINDOW *win, int selection) {
    werase(win);
    box(win, 0, 0);
    
    // Titre
    if (has_colors()) wattron(win, COLOR_PAIR(4) | A_BOLD);
    draw_centered_text(win, 3, "=========================", 0);
    draw_centered_text(win, 4, " SPACE INVADERS ULTIMATE ", 0);
    draw_centered_text(win, 5, "=========================", 0);
    if (has_colors()) wattroff(win, COLOR_PAIR(4) | A_BOLD);
    
    if (has_colors()) wattron(win, COLOR_PAIR(5));
    draw_centered_text(win, 6, "Terminal Edition", 0);
    if (has_colors()) wattroff(win, COLOR_PAIR(5));
    
    // Options
    const char *opts[] = {
        "ADVENTURE MODE", 
        "ARCADE MODE", 
        "HIGH SCORES", 
        "CONTROLS", 
        "VOLUME (N/A in Text)", 
        "SHIP SKINS",           
        "QUIT"                  
    };
    int num_opts = 7; 
    
    int start_y = 10;
    for(int i = 0; i < num_opts; i++) {
        int y = start_y + i * 2;
        
        // Surbrillance de la sélection
        if(i == selection) {
            wattron(win, A_REVERSE | A_BOLD);
            if (has_colors()) wattron(win, COLOR_PAIR(3));
        } else if (i == 4) { 
             // Option grisée (Volume inutile en mode texte pur)
             if (has_colors()) wattron(win, A_DIM);
        }
        
        draw_centered_text(win, y, opts[i], 0);
        
        if(i == selection) {
            wattroff(win, A_REVERSE | A_BOLD);
            if (has_colors()) wattroff(win, COLOR_PAIR(3));
        } else if (i == 4) {
             if (has_colors()) wattroff(win, A_DIM);
        }
    }
    
    // Pied de page
    if (has_colors()) wattron(win, COLOR_PAIR(5));
    draw_centered_text(win, GAME_HEIGHT - 3, "Arrows: Navigate  |  Space/Enter: Select", 0);
    if (has_colors()) wattroff(win, COLOR_PAIR(5));
    
    wrefresh(win);
}

/**
 * @brief Dessine le menu de sélection Aventure.
 * Affiche la progression actuelle (Niveau, Score).
 * @param win Fenêtre de jeu.
 * @param selection Index sélectionné.
 * @param progress Données de sauvegarde chargées.
 */
static void render_adventure_select(WINDOW *win, int selection, const AdventureProgress *progress) {
    werase(win);
    box(win, 0, 0);
    
    // Titre
    if (has_colors()) wattron(win, COLOR_PAIR(3) | A_BOLD);
    draw_centered_text(win, 2, "*** ADVENTURE MODE ***", 0);
    if (has_colors()) wattroff(win, COLOR_PAIR(3) | A_BOLD);
    
    // Informations de progression
    int info_y = 5;
    mvwprintw(win, info_y, 5, "Current Progress:");
    mvwprintw(win, info_y + 1, 8, "Level:  %d/15", progress->current_level);
    mvwprintw(win, info_y + 2, 8, "Score:  %d", progress->total_score);
    mvwprintw(win, info_y + 3, 8, "Bosses: %d/5", progress->total_bosses_defeated);
    
    // Barre de progression visuelle des niveaux
    if (has_colors()) wattron(win, COLOR_PAIR(1));
    float prog = (float)progress->current_level / 15.0f;
    draw_progress_bar(win, info_y + 5, 8, 30, prog, 1);
    if (has_colors()) wattroff(win, COLOR_PAIR(1));
    
    // Options
    const char *opts[] = {"CONTINUE", "NEW GAME", "BACK"};
    int start_y = 15;
    
    for(int i = 0; i < 3; i++) {
        int y = start_y + i * 2;
        if(i == selection) {
            wattron(win, A_REVERSE | A_BOLD);
            // Option "New Game" en rouge pour avertir
            if (i == 1 && has_colors()) wattron(win, COLOR_PAIR(2));
        }
        draw_centered_text(win, y, opts[i], 0);
        if(i == selection) {
            wattroff(win, A_REVERSE | A_BOLD);
            if (i == 1 && has_colors()) wattroff(win, COLOR_PAIR(2));
        }
    }
    
    // Avertissement pour Nouvelle Partie
    if (selection == 1) {
        if (has_colors()) wattron(win, COLOR_PAIR(2) | A_BOLD);
        draw_centered_text(win, start_y + 7, "! Warning: Progress will be lost !", 0);
        if (has_colors()) wattroff(win, COLOR_PAIR(2) | A_BOLD);
    }
    
    wrefresh(win);
}



/**
 * @brief Affiche le menu de sélection de la difficulté.
 * Propose trois niveaux (Easy, Normal, Hard) avec description.
 * @param win Fenêtre de jeu.
 * @param selection Index de la difficulté survolée.
 */
static void render_difficulty_select(WINDOW *win, int selection) {
    werase(win);
    box(win, 0, 0);
    draw_centered_text(win, 3, "SELECT DIFFICULTY", A_BOLD);
    
    const char *difficulties[] = {"EASY", "NORMAL", "HARD"};
    const char *desc1[] = {
        "5 Lives | 50% Powerups | Slower Enemies",
        "3 Lives | 25% Powerups | Standard Speed",
        "2 Lives | 12% Powerups | Fast & Accurate"
    };
    int colors[] = {1, 3, 2}; // Vert, Jaune, Rouge
    
    int start_y = 8;
    for(int i = 0; i < 3; i++) {
        int y = start_y + i * 5;
        
        // Cadre autour de la sélection
        if(i == selection) draw_double_border(win, y - 1, 10, 4, 60);
        
        // Nom de la difficulté coloré
        if (has_colors()) wattron(win, COLOR_PAIR(colors[i]) | A_BOLD);
        draw_centered_text(win, y, difficulties[i], 0);
        if (has_colors()) wattroff(win, COLOR_PAIR(colors[i]) | A_BOLD);
        
        // Description en blanc/gris
        if (has_colors()) wattron(win, COLOR_PAIR(5));
        draw_centered_text(win, y + 1, desc1[i], 0);
        if (has_colors()) wattroff(win, COLOR_PAIR(5));
    }
    wrefresh(win);
}

/**
 * @brief Affiche le menu de sélection des apparences (Skins).
 * @param win Fenêtre de jeu.
 * @param selection Index du skin sélectionné.
 */
static void render_skin_select(WINDOW *win, int selection) {
    werase(win);
    box(win, 0, 0);
    draw_centered_text(win, 3, "CHOOSE YOUR STARSHIP", A_BOLD);
    
    const char *skin_names[] = {"CLASSIC (A)", "STRIKER (V)", "DEFENDER (H)", "PHANTOM (W)", "REPTILE (M)", "R TO BACK"};
    int num_skins = 6;
    
    int start_y = 10;
    for(int i = 0; i < num_skins; i++) {
        int y = start_y + i * 2;
        if(i == selection) wattron(win, A_REVERSE | A_BOLD);
        draw_centered_text(win, y, skin_names[i], 0);
        if(i == selection) wattroff(win, A_REVERSE | A_BOLD);
    }
    wrefresh(win);
}

// ============================================================
// RENDU DU JEU (IN-GAME)
// ============================================================

/**
 * @brief Fonction principale de rendu de la partie en cours.
 * Dessine toutes les entités du modèle (Joueurs, Ennemis, Boss, Projectiles, HUD) en ASCII.
 * @param game_win Fenêtre principale (Zone de jeu).
 * @param info_win Fenêtre HUD (Score, Vies).
 * @param model Le modèle contenant l'état du jeu.
 */
static void render_game(WINDOW *game_win, WINDOW *info_win, const GameModel *model) {
    werase(game_win);
    box(game_win, 0, 0);

    // Effet de flash (écran blanc) lors d'un impact critique (Nuke)
    if (model->flash_timer > 0) wbkgd(game_win, COLOR_PAIR(5) | A_REVERSE);
    else wbkgd(game_win, COLOR_PAIR(0));

    // --- 1. Affichage du Boss (HUD spécifique) ---
    if (model->boss.alive && model->boss.active) {
        int bar_y = 1; 
        if (model->adventure->enabled && has_colors()) {
            wattron(game_win, COLOR_PAIR(6) | A_BOLD);
            const char *boss_name = adventure_get_boss_name(model->adventure->boss.type);
            mvwprintw(game_win, bar_y, 2, "BOSS: %s", boss_name);
            wattroff(game_win, COLOR_PAIR(6) | A_BOLD);
            bar_y++;
        }
        
        // Barre de vie du boss en haut de l'écran
        float hp_ratio = (float)model->boss.health / (float)model->boss.max_health;
        int bar_width = GAME_WIDTH - 10;
        mvwprintw(game_win, bar_y, 2, "HP:");
        draw_progress_bar(game_win, bar_y, 5, bar_width, hp_ratio, 2);
        mvwprintw(game_win, bar_y, bar_width + 8, "%d/%d", model->boss.health, model->boss.max_health);
        
        // Indicateur de bouclier invulnérable
        if (model->adventure->enabled && model->adventure->boss.shield_active) {
            if (has_colors()) wattron(game_win, COLOR_PAIR(4) | A_BOLD | A_BLINK);
            mvwprintw(game_win, bar_y + 1, GAME_WIDTH/2 - 9, "[SHIELD ACTIVE]");
            if (has_colors()) wattroff(game_win, COLOR_PAIR(4) | A_BOLD | A_BLINK);
        }
    }

    // --- 2. Préparation des Skins Joueurs ---
    char p1_char = 'A';
    switch(model->player.skin) {
        case 1: p1_char = 'V'; break;
        case 2: p1_char = 'H'; break;
        case 3: p1_char = 'W'; break;
        case 4: p1_char = 'M'; break;
        default: p1_char = 'A'; break;
    }

    char p2_char = 'A';
    if (model->num_players >= 2) {
        switch(model->player2.skin) {
            case 1: p2_char = 'V'; break;
            case 2: p2_char = 'H'; break;
            case 3: p2_char = 'W'; break;
            case 4: p2_char = 'M'; break;
            default: p2_char = 'A'; break;
        }
    }

    // --- 3. Affichage Joueur 1 ---
    if (model->player.lives > 0) {
        int px = (int)model->player.pos.x + 1; 
        int py = (int)model->player.pos.y + 1;
        
        // Effet visuel bouclier
        if (model->player.has_shield) {
            if (has_colors()) wattron(game_win, COLOR_PAIR(4) | A_BOLD);
            mvwaddch(game_win, py, px - 2, '('); mvwaddch(game_win, py, px + 2, ')'); 
            if (has_colors()) wattroff(game_win, COLOR_PAIR(4) | A_BOLD);
        }
        // Vaisseau
        if (has_colors()) wattron(game_win, COLOR_PAIR(1) | A_BOLD);
        mvwaddch(game_win, py, px, p1_char); mvwaddch(game_win, py, px - 1, '/'); mvwaddch(game_win, py, px + 1, '\\');
        if (has_colors()) wattroff(game_win, COLOR_PAIR(1) | A_BOLD);
    }

    // --- 4. Affichage Joueur 2 ---
    if (model->num_players >= 2 && model->player2.lives > 0) {
        int p2x = (int)model->player2.pos.x + 1; 
        int p2y = (int)model->player2.pos.y + 1;
        if (model->player2.has_shield) {
            if (has_colors()) wattron(game_win, COLOR_PAIR(4) | A_BOLD);
            mvwaddch(game_win, p2y, p2x - 2, '('); mvwaddch(game_win, p2y, p2x + 2, ')'); 
            if (has_colors()) wattroff(game_win, COLOR_PAIR(4) | A_BOLD);
        }
        if (has_colors()) wattron(game_win, COLOR_PAIR(2) | A_BOLD);
        mvwaddch(game_win, p2y, p2x, p2_char); mvwaddch(game_win, p2y, p2x - 1, '/'); mvwaddch(game_win, p2y, p2x + 1, '\\');
        if (has_colors()) wattroff(game_win, COLOR_PAIR(2) | A_BOLD);
    }
    
    // --- 5. Affichage Ennemis ---
    if (has_colors()) wattron(game_win, COLOR_PAIR(2));
    for (int row = 0; row < ENEMY_ROWS; row++) {
        for (int col = 0; col < ENEMY_COLS; col++) {
            if (model->enemies[row][col].alive) {
                int ex = (int)model->enemies[row][col].pos.x + 1; 
                int ey = (int)model->enemies[row][col].pos.y + 1;
                // Caractère selon le type, case selon l'animation (bras levés/baissés)
                char enemy_char = (model->enemies[row][col].type == ENEMY_TYPE_1) ? 'W' : (model->enemies[row][col].type == ENEMY_TYPE_2 ? 'X' : 'Y');
                if (model->enemies[row][col].animation_frame == 1) enemy_char = tolower(enemy_char);
                mvwaddch(game_win, ey, ex, enemy_char);
            }
        }
    }
    if (has_colors()) wattroff(game_win, COLOR_PAIR(2));
    
    // --- 6. Affichage Boss ---
    if (model->boss.alive && model->boss.active) {
        int bx = (int)model->boss.pos.x + 1; 
        int by = (int)model->boss.pos.y + 1;
        
        // Bouclier visuel boss
        if (model->adventure->enabled && model->adventure->boss.shield_active) {
            if (has_colors()) wattron(game_win, COLOR_PAIR(4) | A_BOLD);
            for (int i = 0; i <= 10; i++) { mvwaddch(game_win, by - 1, bx + i, '='); mvwaddch(game_win, by + 6, bx + i, '='); }
            for (int i = 0; i < 6; i++) { mvwaddch(game_win, by + i, bx - 1, '|'); mvwaddch(game_win, by + i, bx + 11, '|'); }
            if (has_colors()) wattroff(game_win, COLOR_PAIR(4) | A_BOLD);
        }
        
        // Sprite ASCII Boss (multi-lignes)
        if (has_colors()) wattron(game_win, COLOR_PAIR(6) | A_BOLD);
        mvwprintw(game_win, by,     bx, "<========>");
        mvwprintw(game_win, by + 1, bx, "|_O____O_|");
        mvwprintw(game_win, by + 2, bx, "|_O____O_|");
        mvwprintw(game_win, by + 3, bx, "|_O____O_|");
        mvwprintw(game_win, by + 4, bx, "|_O____O_|");
        mvwprintw(game_win, by + 5, bx, " \\_V__V_/ ");
        if (has_colors()) wattroff(game_win, COLOR_PAIR(6) | A_BOLD);
        
        // Sbires (Minions)
        if (model->adventure->enabled && (model->adventure->boss.abilities & BOSS_ABILITY_SUMMON)) {
            if (has_colors()) wattron(game_win, COLOR_PAIR(7));
            for (int i = 0; i < 10; i++) {
                if (model->adventure->boss.minion_alive[i]) {
                    int mx = (int)model->adventure->boss.minion_positions[i].x + 1;
                    int my = (int)model->adventure->boss.minion_positions[i].y + 1;
                    if (mx >= 1 && mx < GAME_WIDTH - 1 && my >= 1 && my < GAME_HEIGHT - 1) mvwaddch(game_win, my, mx, 'm');
                }
            }
            if (has_colors()) wattroff(game_win, COLOR_PAIR(7));
        }
    }

    // --- 7. Affichage Bonus (Powerups) ---
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (model->powerups[i].active) {
            int pux = (int)model->powerups[i].pos.x + 1; 
            int puy = (int)model->powerups[i].pos.y + 1;
            char symbol = '?'; int color = 5;
            
            switch(model->powerups[i].type) {
                case POWERUP_LIFE: symbol = '+'; color = 2; break;
                case POWERUP_REPAIR: symbol = 'R'; color = 1; break;
                case POWERUP_NUKE: symbol = 'N'; color = 2; break;
                case POWERUP_SHIELD: symbol = 'S'; color = 4; break;
                case POWERUP_RAPID_FIRE: symbol = 'F'; color = 3; break;
                case POWERUP_MULTI_SHOT: symbol = 'M'; color = 3; break;
                case POWERUP_SPEED: symbol = 'V'; color = 4; break;
                default: break;
            }
            if (has_colors()) wattron(game_win, COLOR_PAIR(color) | A_BOLD);
            mvwaddch(game_win, puy, pux, symbol);
            if (has_colors()) wattroff(game_win, COLOR_PAIR(color) | A_BOLD);
        }
    }
    
    // --- 8. Affichage Projectiles ---
    if (has_colors()) wattron(game_win, COLOR_PAIR(3));
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (model->projectiles[i].active) {
            // '|' pour le joueur, '*' pour les ennemis
            mvwaddch(game_win, (int)model->projectiles[i].pos.y + 1, (int)model->projectiles[i].pos.x + 1, model->projectiles[i].from_player ? '|' : '*');
        }
    }
    if (has_colors()) wattroff(game_win, COLOR_PAIR(3));
    
    // --- 9. Affichage Boucliers (Bunkers) ---
    if (has_colors()) wattron(game_win, COLOR_PAIR(4));
    for (int s = 0; s < NUM_SHIELDS; s++) {
        int sx = (int)model->shields[s].pos.x + 1; 
        int sy = (int)model->shields[s].pos.y + 1; 
        for (int y = 0; y < SHIELD_HEIGHT; y++) {
            for (int x = 0; x < SHIELD_WIDTH; x++) {
                if (model->shields[s].health[y][x] > 0) {
                    // Aspect dégradé selon les PV restants
                    mvwaddch(game_win, sy + y, sx + x, (model->shields[s].health[y][x] < SHIELD_HEALTH / 2) ? '.' : '#');
                }
            }
        }
    }
    if (has_colors()) wattroff(game_win, COLOR_PAIR(4));
    
    // --- 10. Overlays (Pause, Game Over, Victoire) ---
    if (model->state == GAME_PAUSED || model->state == GAME_OVER || model->state == GAME_VICTORY) {
        int center_y = GAME_HEIGHT / 2;
        if (model->state == GAME_PAUSED) {
            draw_centered_text(game_win, center_y - 2, "   GAME PAUSED     ", A_BOLD);
            draw_centered_text(game_win, center_y + 1, "P: Resume  R: Restart  ESC: Quit", 0);
        } else if (model->state == GAME_OVER) {
            if (has_colors()) wattron(game_win, COLOR_PAIR(2) | A_BOLD | A_BLINK);
            draw_centered_text(game_win, center_y - 1, "*** GAME OVER ***", 0);
            if (has_colors()) wattroff(game_win, COLOR_PAIR(2) | A_BOLD | A_BLINK);
            draw_centered_text(game_win, center_y + 1, "Press R to Restart", 0);
        } else if (model->state == GAME_VICTORY) {
            if (has_colors()) wattron(game_win, COLOR_PAIR(1) | A_BOLD);
            draw_centered_text(game_win, center_y - 1, "*** VICTORY ***", 0);
            if (has_colors()) wattroff(game_win, COLOR_PAIR(1) | A_BOLD);
            draw_centered_text(game_win, center_y + 1, "Press R to Continue", 0);
        }
    }
    
    wrefresh(game_win);
    
    // --- 11. HUD (Info Window) ---
    werase(info_win); box(info_win, 0, 0);
    int hud_y = 1;
    if (model->adventure->enabled) {
        const AdventureLevel *cfg = &model->adventure->current_level_config;
        if (cfg->is_boss_level) mvwprintw(info_win, hud_y, 2, "BOSS FIGHT");
        else mvwprintw(info_win, hud_y, 2, "Lvl %d", cfg->level_number);
    } else {
        mvwprintw(info_win, hud_y, 2, "Lvl %d", model->level);
    }
    mvwprintw(info_win, hud_y, 15, "Score: %d", model->score);
    
    // Vies J1
    mvwprintw(info_win, hud_y, 40, "P1:");
    if (has_colors()) wattron(info_win, COLOR_PAIR(1) | A_BOLD);
    for(int i=0; i < model->player.lives; i++) waddch(info_win, 'I');
    if (has_colors()) wattroff(info_win, COLOR_PAIR(1) | A_BOLD);

    // Vies J2
    if (model->num_players >= 2) {
        mvwprintw(info_win, hud_y, 55, "P2:");
        if (has_colors()) wattron(info_win, COLOR_PAIR(2) | A_BOLD);
        for(int i=0; i < model->player2.lives; i++) waddch(info_win, 'I');
        if (has_colors()) wattroff(info_win, COLOR_PAIR(2) | A_BOLD);
    }

    // Indicateurs de bonus actifs (Ligne 2 du HUD)
    hud_y++;
    mvwprintw(info_win, hud_y, 2, "P1: ");
    int x_p1 = 12;
    if (model->player.has_rapid_fire) { wattron(info_win, COLOR_PAIR(3)); mvwprintw(info_win, hud_y, x_p1, "[FIRE]"); wattroff(info_win, COLOR_PAIR(3)); x_p1 += 7; }
    if (model->player.has_shield) { wattron(info_win, COLOR_PAIR(4)); mvwprintw(info_win, hud_y, x_p1, "[SHLD]"); wattroff(info_win, COLOR_PAIR(4)); x_p1 += 7; }
    if (model->player.has_multi_shot) { wattron(info_win, COLOR_PAIR(3)); mvwprintw(info_win, hud_y, x_p1, "[MULT]"); wattroff(info_win, COLOR_PAIR(3)); x_p1 += 7; }
    if (model->player.has_speed_boost) { wattron(info_win, COLOR_PAIR(1)); mvwprintw(info_win, hud_y, x_p1, "[SPD]"); wattroff(info_win, COLOR_PAIR(1)); x_p1 += 6; }

    if (model->num_players >= 2) {
        int x_p2 = 45; mvwprintw(info_win, hud_y, x_p2 - 4, "P2: ");
        if (model->player2.has_rapid_fire) { wattron(info_win, COLOR_PAIR(3)); mvwprintw(info_win, hud_y, x_p2, "[FIRE]"); wattroff(info_win, COLOR_PAIR(3)); x_p2 += 7; }
        if (model->player2.has_shield) { wattron(info_win, COLOR_PAIR(4)); mvwprintw(info_win, hud_y, x_p2, "[SHLD]"); wattroff(info_win, COLOR_PAIR(4)); x_p2 += 7; }
        if (model->player2.has_multi_shot) { wattron(info_win, COLOR_PAIR(3)); mvwprintw(info_win, hud_y, x_p2, "[MULT]"); wattroff(info_win, COLOR_PAIR(3)); x_p2 += 7; }
        if (model->player2.has_speed_boost) { wattron(info_win, COLOR_PAIR(1)); mvwprintw(info_win, hud_y, x_p2, "[SPD]"); wattroff(info_win, COLOR_PAIR(1)); x_p2 += 6; }
    }
    
    wrefresh(info_win);
}


/**
 * @brief Point d'entrée du rendu Ncurses.
 * Dispatch le rendu vers la fonction appropriée selon l'état actuel du jeu (Menu, Jeu, etc.).
 * @param view Pointeur vers l'objet View.
 * @param model Pointeur vers le modèle en lecture seule.
 */
static void ncurses_render(View *view, const GameModel *model) {
    if (!view || !view->data || !model) return;
    NCursesData *data = (NCursesData *)view->data;

    // Met à jour l'état local pour la gestion des inputs (remapping)
    data->waiting_for_keybind = model->waiting_for_key;

    // Priorité 1 : Cinématiques (Mode Aventure)
    SpaceCinematic cin_data;
    if (adventure_get_cinematic_data(&cin_data)) {
        render_cinematic_screen(data->game_win, &cin_data);
        return; 
    }

    // Dispatch selon l'état du jeu
    switch(model->state) {
        case GAME_MENU:
            render_main_menu(data->game_win, model->menu_selection);
            break;
            
        case GAME_ADVENTURE_SELECT:
            render_adventure_select(data->game_win, model->menu_selection, &model->adventure->progress);
            break;
        
        case GAME_SKIN_SELECT:
            render_skin_select(data->game_win, model->skin_selection);
            break;
            
        case GAME_DIFFICULTY_SELECT:
            render_difficulty_select(data->game_win, model->menu_selection);
            break;

        case GAME_VOLUME_SETTINGS: 
            werase(data->game_win); box(data->game_win, 0, 0);
            if(has_colors()) wattron(data->game_win, COLOR_PAIR(2) | A_BOLD);
            draw_centered_text(data->game_win, 8, "AUDIO SETTINGS", 0);
            if(has_colors()) wattroff(data->game_win, COLOR_PAIR(2) | A_BOLD);
            
            // Note : Pas de contrôle de volume réel en Ncurses
            draw_centered_text(data->game_win, 11, "Volume control is not available", 0);
            draw_centered_text(data->game_win, 12, "in text mode interface.", 0);
            
            if(has_colors()) wattron(data->game_win, A_BLINK);
            draw_centered_text(data->game_win, 15, "Press SPACE/ENTER to return", 0);
            if(has_colors()) wattroff(data->game_win, A_BLINK);
            wrefresh(data->game_win);
            break;
            
        case GAME_MODE_SELECT: {
            werase(data->game_win); box(data->game_win, 0, 0);
            draw_centered_text(data->game_win, 3, "SELECT GAME MODE", A_BOLD);
            const char *modes[] = {"1D Mode (Classic)", "2D Mode (Free)", "--- 2 PLAYERS ---", "1D Mode (Classic)", "2D Mode (Free)"};
            int y_pos[] = {9, 11, 15, 17, 19};
            for(int i = 0; i < 5; i++) {
                if(i == 2) { draw_centered_text(data->game_win, y_pos[i], modes[i], A_BOLD); continue; }
                
                // Calcul de l'index logique pour la sélection
                int idx = (i > 2) ? i - 1 : i;
                if(idx == model->menu_selection) wattron(data->game_win, A_REVERSE);
                draw_centered_text(data->game_win, y_pos[i], modes[i], 0);
                if(idx == model->menu_selection) wattroff(data->game_win, A_REVERSE);
            }
            wrefresh(data->game_win);
            break;
        }
            
        case GAME_HIGH_SCORES: {
            werase(data->game_win); box(data->game_win, 0, 0);
            draw_centered_text(data->game_win, 3, "--- HALL OF FAME ---", A_BOLD);
            
            int scores[10]; 
            model_get_top_scores(scores);
            
            for(int i = 0; i < 10; i++) {
                int y = 7 + i * 2;
                // Couleurs podium (Or, Argent, Bronze)
                int color = 5;
                if(i==0) color=3; else if(i==1) color=5; else if(i==2) color=2;
                
                if(has_colors()) wattron(data->game_win, COLOR_PAIR(color));
                if(scores[i]>0) mvwprintw(data->game_win, y, GAME_WIDTH/2 - 8, "#%2d  %8d", i+1, scores[i]);
                else mvwprintw(data->game_win, y, GAME_WIDTH/2 - 8, "#%2d  --------", i+1);
                if(has_colors()) wattroff(data->game_win, COLOR_PAIR(color));
            }
            draw_centered_text(data->game_win, GAME_HEIGHT - 3, "Press Space to Return", 0);
            wrefresh(data->game_win);
            break;
        }
            
        case GAME_KEYBINDINGS: {
            werase(data->game_win);
            box(data->game_win, 0, 0);
            
            if (has_colors()) wattron(data->game_win, COLOR_PAIR(3) | A_BOLD);
            draw_centered_text(data->game_win, 2, "CONFIGURE CONTROLS", 0);
            if (has_colors()) wattroff(data->game_win, COLOR_PAIR(3) | A_BOLD);
            
            // Affichage état "Attente de touche"
            if (model->waiting_for_key) {
                if (has_colors()) wattron(data->game_win, A_BLINK);
                draw_centered_text(data->game_win, 4, "PRESS A KEY...", 0);
                if (has_colors()) wattroff(data->game_win, A_BLINK);
            } else {
                draw_centered_text(data->game_win, 4, "Use ARROWS to select, SPACE to modify", 0);
            }
            
            int col1_x = 6;                    
            int col2_x = GAME_WIDTH / 2 + 6;   
            int start_y = 7;
            
            // En-têtes Joueurs
            if (has_colors()) wattron(data->game_win, COLOR_PAIR(1) | A_BOLD);
            mvwprintw(data->game_win, start_y, col1_x, "PLAYER 1");
            if (has_colors()) wattroff(data->game_win, COLOR_PAIR(1) | A_BOLD);
            
            if (has_colors()) wattron(data->game_win, COLOR_PAIR(2) | A_BOLD);
            mvwprintw(data->game_win, start_y, col2_x, "PLAYER 2");
            if (has_colors()) wattroff(data->game_win, COLOR_PAIR(2) | A_BOLD);
            
            const char *labels[] = {"Left", "Right", "Up", "Down", "Shoot"};
            int keys_p1[] = {data->keybindings.p1_left, data->keybindings.p1_right, data->keybindings.p1_up, data->keybindings.p1_down, data->keybindings.p1_shoot};
            int keys_p2[] = {data->keybindings.p2_left, data->keybindings.p2_right, data->keybindings.p2_up, data->keybindings.p2_down, data->keybindings.p2_shoot};
            
            // Affichage grille touches Joueurs
            for (int i = 0; i < 5; i++) {
                int y = start_y + 2 + i;
                
                int idx1 = KB_P1_LEFT + i;
                if (model->keybind_selection == idx1) wattron(data->game_win, A_REVERSE);
                mvwprintw(data->game_win, y, col1_x, "%-6s: %-8s", labels[i], ncurses_key_to_string(keys_p1[i]));
                if (model->keybind_selection == idx1) wattroff(data->game_win, A_REVERSE);
                
                int idx2 = KB_P2_LEFT + i;
                if (model->keybind_selection == idx2) wattron(data->game_win, A_REVERSE);
                mvwprintw(data->game_win, y, col2_x, "%-6s: %-8s", labels[i], ncurses_key_to_string(keys_p2[i]));
                if (model->keybind_selection == idx2) wattroff(data->game_win, A_REVERSE);
            }
            
            // Affichage touches Système
            int sys_y = start_y + 8;
            if (has_colors()) wattron(data->game_win, COLOR_PAIR(5) | A_BOLD);
            draw_centered_text(data->game_win, sys_y, "--- SYSTEM ---", 0);
            if (has_colors()) wattroff(data->game_win, COLOR_PAIR(5) | A_BOLD);
            
            const char *sys_labels[] = {"Pause", "Restart", "Quit"};
            int sys_keys[] = {data->keybindings.pause, data->keybindings.restart, data->keybindings.quit};
            
            int sys_start_x = GAME_WIDTH / 2 - 20; 
            for (int i = 0; i < 3; i++) {
                int idx = KB_PAUSE + i;
                int x = sys_start_x + (i * 15); 
                
                if (model->keybind_selection == idx) wattron(data->game_win, A_REVERSE);
                mvwprintw(data->game_win, sys_y + 2, x, "%s: %s", sys_labels[i], ncurses_key_to_string(sys_keys[i]));
                if (model->keybind_selection == idx) wattroff(data->game_win, A_REVERSE);
            }
            
            // Bouton Retour
            if (model->keybind_selection == KB_BACK) wattron(data->game_win, A_REVERSE);
            draw_centered_text(data->game_win, GAME_HEIGHT - 2, "[ BACK TO MENU ]", 0);
            if (model->keybind_selection == KB_BACK) wattroff(data->game_win, A_REVERSE);
            
            wrefresh(data->game_win);
            break;
        }
            
        case GAME_RUNNING:
        case GAME_BOSS_FIGHT:
        case GAME_PAUSED:
        case GAME_OVER:
        case GAME_VICTORY:
            render_game(data->game_win, data->info_win, model);
            break;
            
        default: break;
    }
}

// ============================================================
// GESTION DES INPUTS ET CONFIGURATION
// ============================================================

/**
 * @brief Récupère la dernière touche capturée lors du mode remapping.
 * Vide le buffer de touche après lecture.
 * @param view La vue Ncurses.
 * @return Le code de la touche capturée.
 */
static int ncurses_get_pending_key(View *view) {
    if (!view || !view->data) return 0;
    NCursesData *data = (NCursesData *)view->data;
    
    int key = data->pending_key;
    data->pending_key = 0;
    data->keybind_ready = false;
    
    return key;
}

/**
 * @brief Met à jour une touche dans la configuration et sauvegarde.
 * @param view La vue Ncurses.
 * @param binding_index L'index de l'action à modifier (KB_...).
 * @param key_value Le nouveau code de touche.
 */
static void ncurses_set_keybinding(View *view, int binding_index, int key_value) {
    if (!view || !view->data) return;
    NCursesData *data = (NCursesData *)view->data;
    
    switch (binding_index) {
        // Joueur 1
        case KB_P1_LEFT:   data->keybindings.p1_left = key_value; break;
        case KB_P1_RIGHT:  data->keybindings.p1_right = key_value; break;
        case KB_P1_UP:     data->keybindings.p1_up = key_value; break;
        case KB_P1_DOWN:   data->keybindings.p1_down = key_value; break;
        case KB_P1_SHOOT:  data->keybindings.p1_shoot = key_value; break;
        
        // Joueur 2
        case KB_P2_LEFT:   data->keybindings.p2_left = key_value; break;
        case KB_P2_RIGHT:  data->keybindings.p2_right = key_value; break;
        case KB_P2_UP:     data->keybindings.p2_up = key_value; break;
        case KB_P2_DOWN:   data->keybindings.p2_down = key_value; break;
        case KB_P2_SHOOT:  data->keybindings.p2_shoot = key_value; break;
        
        // Système (Pause, Restart, Quit sont généralement hardcodés ou gérés ici)
        default: break;
    }
    
    // Sauvegarde immédiate dans le fichier .cfg
    ncurses_keybindings_save(&data->keybindings);
}

/**
 * @brief Capture les entrées clavier et les convertit en commandes de jeu.
 * Gère le buffering pour ne pas perdre d'inputs si la boucle est trop rapide.
 * @param view La vue Ncurses.
 * @return Une commande abstraite (CMD_*) ou CMD_NONE.
 */
static Command ncurses_get_input(View *view) {
    if (!view || !view->data) return CMD_NONE;
    NCursesData *data = (NCursesData *)view->data;
    
    static Command cmd_buffer[10];
    static int buffer_size = 0;
    static int buffer_index = 0;
    
    // Si le buffer contient encore des commandes, on les dépile
    if (buffer_index < buffer_size) return cmd_buffer[buffer_index++];
    buffer_size = 0; 
    buffer_index = 0;
    
    int ch;
    // Lecture de toutes les touches en attente dans le buffer Ncurses
    while ((ch = getch()) != ERR && buffer_size < 10) {

        // Mode Configuration : On capture la touche brute
        if (data->waiting_for_keybind) {
            // Sécurité : 'R' force la sortie du mode si bloqué (Optionnel)
            if (ch == 'R' || ch == 'r') {
                data->waiting_for_keybind = false;
                continue;
            }
            
            data->pending_key = ch;
            data->keybind_ready = true;
            data->waiting_for_keybind = false;
            
            // Envoie une commande spéciale au contrôleur
            cmd_buffer[buffer_size++] = CMD_KEYBIND_INPUT_NCURSES;
            continue;
        }

        // Mode Jeu : Traduction Touche -> Commande
        Command cmd = CMD_NONE;
        if (ch == data->keybindings.p1_left || ch == KEY_LEFT) cmd = CMD_MOVE_LEFT;
        else if (ch == data->keybindings.p1_right || ch == KEY_RIGHT) cmd = CMD_MOVE_RIGHT;
        else if (ch == data->keybindings.p1_up || ch == KEY_UP) cmd = CMD_MOVE_UP;
        else if (ch == data->keybindings.p1_down || ch == KEY_DOWN) cmd = CMD_MOVE_DOWN;
        else if (ch == data->keybindings.p1_shoot) cmd = CMD_SHOOT;
        
        else if (ch == data->keybindings.p2_left) cmd = CMD_P2_MOVE_LEFT;
        else if (ch == data->keybindings.p2_right) cmd = CMD_P2_MOVE_RIGHT;
        else if (ch == data->keybindings.p2_up) cmd = CMD_P2_MOVE_UP;
        else if (ch == data->keybindings.p2_down) cmd = CMD_P2_MOVE_DOWN;
        else if (ch == data->keybindings.p2_shoot) cmd = CMD_P2_SHOOT;
        
        else if (ch == data->keybindings.pause || ch == 'p' || ch == 'P') cmd = CMD_PAUSE;
        else if (ch == data->keybindings.restart || ch == 'r' || ch == 'R') cmd = CMD_RESTART;
        else if (ch == data->keybindings.quit || ch == 27) cmd = CMD_QUIT;
        else if (ch == 10 || ch == 13 || ch == KEY_ENTER) cmd = CMD_MENU_SELECT;
        
        if (cmd != CMD_NONE) cmd_buffer[buffer_size++] = cmd;
    }
    
    if (buffer_size > 0) { 
        buffer_index = 1; 
        return cmd_buffer[0]; 
    }
    return CMD_NONE;
}

// ============================================================
// NETTOYAGE
// ============================================================

/**
 * @brief Libère les ressources Ncurses et restaure le terminal.
 */
static void ncurses_cleanup(View *view) {
    if (!view || !view->data) return;
    NCursesData *data = (NCursesData *)view->data;
    
    if (data->game_win) delwin(data->game_win);
    if (data->info_win) delwin(data->info_win);
    
    clear(); 
    refresh(); 
    endwin();
    
    // Restaure le curseur et la couleur du shell
    printf("\033[0m"); 
    printf("\033[?25h"); 
    fflush(stdout);
    
    free(data);
    view->data = NULL;
}

// ============================================================
// CONSTRUCTEUR
// ============================================================

/**
 * @brief Crée et configure l'instance de la vue Ncurses.
 * Remplit la table des pointeurs de fonction (V-Table).
 */
View* create_ncurses_view(void) {
    View *view = malloc(sizeof(View));
    if (!view) return NULL;
    
    view->init = ncurses_init;
    view->render = ncurses_render;
    view->get_input = ncurses_get_input;
    view->cleanup = ncurses_cleanup;
    
    // Callbacks spécifiques pour le keybinding
    view->get_pending_key = ncurses_get_pending_key;
    view->set_keybinding = ncurses_set_keybinding;
    
    view->data = NULL;
    return view;
}