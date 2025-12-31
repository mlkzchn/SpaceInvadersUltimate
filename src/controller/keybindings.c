/**
 * @file keybindings.c
 * @brief Implémentation de la gestion des contrôles (Clavier/Manette).
 * Gère la sauvegarde et le chargement des configurations de touches pour 
 * les deux interfaces (SDL et Ncurses) via des fichiers de configuration distincts.
 */

#include "keybindings.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// ============================================================
// INCLUSIONS CONDITIONNELLES
// ============================================================
// Ces headers ne sont inclus que si la cible de compilation le demande.
// Cela permet de compiler la version Ncurses même si SDL n'est pas installée.

#ifdef USE_SDL
    #include <SDL3/SDL.h>
#endif

#ifdef USE_NCURSES
    #include <ncurses.h>
    #include <ctype.h> // Pour toupper()
#endif


// ============================================================
// SECTION SDL (Uniquement compilée avec make run-sdl)
// ============================================================
#ifdef USE_SDL

/**
 * @brief Initialise les contrôles SDL avec des valeurs par défaut.
 * Utilise les Scancodes SDL (position physique des touches) pour éviter
 * les problèmes liés aux layouts (AZERTY/QWERTY).
 * * @param kb Pointeur vers la structure KeyBindings à remplir.
 */
void keybindings_init_default(KeyBindings *kb) {
    // Joueur 1 - Flèches + Espace
    kb->p1_left = SDL_SCANCODE_LEFT;
    kb->p1_right = SDL_SCANCODE_RIGHT;
    kb->p1_up = SDL_SCANCODE_UP;
    kb->p1_down = SDL_SCANCODE_DOWN;
    kb->p1_shoot = SDL_SCANCODE_SPACE;
    
    // Joueur 2 - ZQSD + E (Map sur les touches physiques WASD du Qwerty pour compatibilité universelle)
    kb->p2_left = SDL_SCANCODE_A;   // Correspond physiquement à 'Q' sur Azerty
    kb->p2_right = SDL_SCANCODE_D;
    kb->p2_up = SDL_SCANCODE_W;     // Correspond physiquement à 'Z' sur Azerty
    kb->p2_down = SDL_SCANCODE_S;
    kb->p2_shoot = SDL_SCANCODE_E;
    
    // Système
    kb->pause = SDL_SCANCODE_P;
    kb->restart = SDL_SCANCODE_R;
    kb->quit = SDL_SCANCODE_ESCAPE;
}

/**
 * @brief Sauvegarde la configuration SDL dans un fichier texte.
 * Le format est simple : cle=valeur (où valeur est l'entier du scancode).
 * * @param kb Structure contenant les bindings à sauvegarder.
 */
void keybindings_save(const KeyBindings *kb) {
    FILE *f = fopen("assets/keybindings.cfg", "w");
    if (!f) return; // Échec silencieux si dossier assets/ inexistant ou droits insuffisants
    
    fprintf(f, "p1_left=%d\n", kb->p1_left);
    fprintf(f, "p1_right=%d\n", kb->p1_right);
    fprintf(f, "p1_up=%d\n", kb->p1_up);
    fprintf(f, "p1_down=%d\n", kb->p1_down);
    fprintf(f, "p1_shoot=%d\n", kb->p1_shoot);
    
    fprintf(f, "p2_left=%d\n", kb->p2_left);
    fprintf(f, "p2_right=%d\n", kb->p2_right);
    fprintf(f, "p2_up=%d\n", kb->p2_up);
    fprintf(f, "p2_down=%d\n", kb->p2_down);
    fprintf(f, "p2_shoot=%d\n", kb->p2_shoot);
    
    fprintf(f, "pause=%d\n", kb->pause);
    fprintf(f, "restart=%d\n", kb->restart);
    fprintf(f, "quit=%d\n", kb->quit);
    
    fclose(f);
}

/**
 * @brief Charge la configuration SDL depuis le fichier.
 * Parse le fichier ligne par ligne. Si le fichier n'existe pas ou est corrompu,
 * les valeurs par défaut sont chargées.
 * * @param kb Pointeur vers la structure à remplir.
 * @return true si le fichier a été lu, false si utilisation des défauts.
 */
bool keybindings_load(KeyBindings *kb) {
    if (!kb) return false; 
    
    FILE *f = fopen("assets/keybindings.cfg", "r");
    if (!f) {
        // Fichier introuvable : on charge les défauts
        keybindings_init_default(kb);
        return false;
    }
    
    char line[128];
    // Lecture ligne par ligne
    while (fgets(line, sizeof(line), f)) {
        char key[32];
        int value;
        // Parsing format "cle=valeur"
        if (sscanf(line, "%31[^=]=%d", key, &value) == 2) {
            // Comparaison des clés et assignation
            if (strcmp(key, "p1_left") == 0) kb->p1_left = value;
            else if (strcmp(key, "p1_right") == 0) kb->p1_right = value;
            else if (strcmp(key, "p1_up") == 0) kb->p1_up = value;
            else if (strcmp(key, "p1_down") == 0) kb->p1_down = value;
            else if (strcmp(key, "p1_shoot") == 0) kb->p1_shoot = value;
            else if (strcmp(key, "p2_left") == 0) kb->p2_left = value;
            else if (strcmp(key, "p2_right") == 0) kb->p2_right = value;
            else if (strcmp(key, "p2_up") == 0) kb->p2_up = value;
            else if (strcmp(key, "p2_down") == 0) kb->p2_down = value;
            else if (strcmp(key, "p2_shoot") == 0) kb->p2_shoot = value;
            else if (strcmp(key, "pause") == 0) kb->pause = value;
            else if (strcmp(key, "restart") == 0) kb->restart = value;
            else if (strcmp(key, "quit") == 0) kb->quit = value;
        }
    }
    
    fclose(f);
    return true;
}

/**
 * @brief Convertit un Scancode SDL en nom de touche lisible.
 * Tente d'abord d'obtenir le nom localisé (Keycode), sinon le nom physique (Scancode).
 * * @param code Le code SDL de la touche (SDL_Scancode).
 * @return Chaîne de caractères constante (ex: "Espace", "A").
 */
const char* keybindings_scancode_to_string(int code) {
    // SDL_Scancode est compatible avec int, mais on cast pour être propre
    SDL_Scancode scancode = (SDL_Scancode)code;

    // Essaie d'obtenir le code touche mappé (ex: 'a' sur clavier fr au lieu de 'q')
    SDL_Keycode key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
    const char *name = SDL_GetKeyName(key);
    
    if (name && strlen(name) > 0) return name;
    
    // Fallback sur le nom physique si le nom logique échoue
    return SDL_GetScancodeName(scancode);
}

#endif // Fin SECTION SDL


// ============================================================
// SECTION NCURSES (Uniquement compilée avec make run-ncurses)
// ============================================================
#ifdef USE_NCURSES

/**
 * @brief Initialise les contrôles Ncurses par défaut.
 * Utilise les constantes KEY_* de ncurses ou les caractères ASCII.
 * * @param kb Pointeur vers la structure NCursesKeyBindings.
 */
void ncurses_keybindings_init_default(NCursesKeyBindings *kb) {
    // Joueur 1 - Flèches + Espace
    kb->p1_left = KEY_LEFT;
    kb->p1_right = KEY_RIGHT;
    kb->p1_up = KEY_UP;
    kb->p1_down = KEY_DOWN;
    kb->p1_shoot = ' ';
    
    // Joueur 2 - QZSD + E (Configuration par défaut type Azerty)
    kb->p2_left = 'q';
    kb->p2_right = 'd';
    kb->p2_up = 'z';
    kb->p2_down = 's';
    kb->p2_shoot = 'e';
    
    // Système
    kb->pause = 'p';
    kb->restart = 'r';
    kb->quit = 27; // Code ASCII pour ESCAPE
}

/**
 * @brief Sauvegarde la configuration Ncurses.
 * Utilise un fichier séparé 'keybindings_ncurses.cfg' pour ne pas entrer en conflit avec SDL.
 * * @param kb Configuration à sauvegarder.
 */
void ncurses_keybindings_save(const NCursesKeyBindings *kb) {
    FILE *f = fopen("assets/keybindings_ncurses.cfg", "w");
    if (!f) return;
    
    fprintf(f, "p1_left=%d\n", kb->p1_left);
    fprintf(f, "p1_right=%d\n", kb->p1_right);
    fprintf(f, "p1_up=%d\n", kb->p1_up);
    fprintf(f, "p1_down=%d\n", kb->p1_down);
    fprintf(f, "p1_shoot=%d\n", kb->p1_shoot);
    
    fprintf(f, "p2_left=%d\n", kb->p2_left);
    fprintf(f, "p2_right=%d\n", kb->p2_right);
    fprintf(f, "p2_up=%d\n", kb->p2_up);
    fprintf(f, "p2_down=%d\n", kb->p2_down);
    fprintf(f, "p2_shoot=%d\n", kb->p2_shoot);
    
    fprintf(f, "pause=%d\n", kb->pause);
    fprintf(f, "restart=%d\n", kb->restart);
    fprintf(f, "quit=%d\n", kb->quit);
    
    fclose(f);
}

/**
 * @brief Charge la configuration Ncurses.
 * * @param kb Structure à remplir.
 * @return true si succès, false si chargement défaut.
 */
bool ncurses_keybindings_load(NCursesKeyBindings *kb) {
    FILE *f = fopen("assets/keybindings_ncurses.cfg", "r");
    if (!f) {
        ncurses_keybindings_init_default(kb);
        return false;
    }
    
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        char key[32];
        int value;
        if (sscanf(line, "%31[^=]=%d", key, &value) == 2) {
            if (strcmp(key, "p1_left") == 0) kb->p1_left = value;
            else if (strcmp(key, "p1_right") == 0) kb->p1_right = value;
            else if (strcmp(key, "p1_up") == 0) kb->p1_up = value;
            else if (strcmp(key, "p1_down") == 0) kb->p1_down = value;
            else if (strcmp(key, "p1_shoot") == 0) kb->p1_shoot = value;
            else if (strcmp(key, "p2_left") == 0) kb->p2_left = value;
            else if (strcmp(key, "p2_right") == 0) kb->p2_right = value;
            else if (strcmp(key, "p2_up") == 0) kb->p2_up = value;
            else if (strcmp(key, "p2_down") == 0) kb->p2_down = value;
            else if (strcmp(key, "p2_shoot") == 0) kb->p2_shoot = value;
            else if (strcmp(key, "pause") == 0) kb->pause = value;
            else if (strcmp(key, "restart") == 0) kb->restart = value;
            else if (strcmp(key, "quit") == 0) kb->quit = value;
        }
    }
    
    fclose(f);
    return true;
}

/**
 * @brief Convertit un code touche Ncurses en chaîne lisible.
 * Gère les touches spéciales (Flèches, Echap) et les caractères alphanumériques.
 * * @param key Code entier de la touche.
 * @return Chaîne statique contenant le nom.
 */
const char* ncurses_key_to_string(int key) {
    static char buffer[32];
    
    // Touches spéciales Ncurses
    if (key == KEY_LEFT) return "LEFT";
    if (key == KEY_RIGHT) return "RIGHT";
    if (key == KEY_UP) return "UP";
    if (key == KEY_DOWN) return "DOWN";
    if (key == 27) return "ESC";
    if (key == ' ') return "SPACE";
    if (key == '\n' || key == '\r') return "ENTER";
    
    // Lettres minuscules -> majuscules pour affichage
    if (key >= 'a' && key <= 'z') {
        snprintf(buffer, sizeof(buffer), "%c", key - 32); // 'a' - 32 = 'A'
        return buffer;
    }
    // Lettres majuscules
    if (key >= 'A' && key <= 'Z') {
        snprintf(buffer, sizeof(buffer), "%c", key);
        return buffer;
    }
    // Chiffres
    if (key >= '0' && key <= '9') {
        snprintf(buffer, sizeof(buffer), "%c", key);
        return buffer;
    }
    
    // Fallback pour touches inconnues
    snprintf(buffer, sizeof(buffer), "Key_%d", key);
    return buffer;
}

#endif // Fin SECTION NCURSES