/**
 * @file controller.c
 * @brief Implémentation du Contrôleur (Logique d'interaction).
 * * Ce module gère la logique de contrôle du jeu, en faisant le lien entre
 * les entrées utilisateur (abstraites) et les actions sur le modèle.
 * * @note Architecture MVC Strict : Ce fichier n'inclut PAS "view.h".
 * Il utilise l'injection de dépendances (callbacks) pour interagir avec la vue
 * lorsque nécessaire (ex: récupération des touches brutes pour le remapping).
 */

#include "controller.h"
#include <stdlib.h>
#include "adventure.h"

// ============================================================
// DÉFINITION DE LA STRUCTURE OPAQUE
// ============================================================

/**
 * @brief Structure interne représentant l'état du contrôleur.
 * * Cette structure encapsule toutes les données nécessaires au fonctionnement
 * du contrôleur, y compris les références vers le modèle, la vue (opaque),
 * et les callbacks pour l'interaction inversée.
 */
struct Controller {
    GameModel *model;               /**< Pointeur vers le modèle de jeu (Logique métier). */
    bool running;                   /**< État d'exécution de la boucle de jeu (true = continue, false = quit). */
    float speed_multiplier;         /**< Facteur de vitesse pour normaliser le mouvement (indépendant du framerate/vue). */
    void *view;                     /**< Pointeur générique (void*) vers la Vue active (contexte pour les callbacks). */
    ViewType current_view_type;     /**< Identifiant du type de vue active (SDL ou NCURSES). */

    // --- Callbacks (Injection de dépendances) ---
    GetKeyCallback get_pending_key_fn; /**< Pointeur de fonction pour lire une touche brute depuis la vue. */
    SetKeyCallback set_keybinding_fn;  /**< Pointeur de fonction pour appliquer un remapping de touche dans la vue. */
};

// ============================================================
// FONCTIONS UTILITAIRES INTERNES (STATIC)
// ============================================================

/**
 * @brief Vérifie si une action peut être déclenchée (Anti-rebond / Debounce).
 * * Permet de limiter la fréquence de répétition d'une action, utile pour
 * la navigation dans les menus afin d'éviter que le curseur ne défile trop vite.
 * * @param current Temps actuel en millisecondes.
 * @param last Pointeur vers le timestamp de la dernière exécution de l'action.
 * @param delay Délai minimum requis entre deux actions (en ms).
 * @return true Si l'action est autorisée (délai écoulé).
 * @return false Si l'action est bloquée (délai non écoulé).
 */
static bool check_debounce(uint64_t current, uint64_t *last, uint64_t delay) {
    if (current - *last > delay) {
        *last = current;
        return true;
    }
    return false;
}

/**
 * @brief Gère la logique de navigation standard (Haut/Bas) dans les menus.
 * * Cette fonction factorise le code de déplacement du curseur utilisé dans
 * plusieurs écrans (Menu principal, Sélection difficulté, etc.).
 * * @param ctrl Pointeur vers le contrôleur.
 * @param cmd La commande reçue de l'utilisateur.
 * @param time Le temps actuel en millisecondes.
 * @param last_move Pointeur vers le timer de debounce pour le mouvement.
 */
static void handle_menu_navigation(Controller *ctrl, Command cmd, uint64_t time, uint64_t *last_move) {
    // Navigation vers le HAUT
    if ((cmd == CMD_MOVE_UP || cmd == CMD_MENU_UP) && check_debounce(time, last_move, 150)) {
        model_menu_navigate(ctrl->model, -1);
    }
    // Navigation vers le BAS
    else if ((cmd == CMD_MOVE_DOWN || cmd == CMD_MENU_DOWN) && check_debounce(time, last_move, 150)) {
        model_menu_navigate(ctrl->model, 1);
    }
}

// ============================================================
// GESTION SYSTÈME
// ============================================================

/**
 * @brief Nettoie les événements de la frame précédente.
 * * Appelle la fonction de nettoyage du modèle pour réinitialiser les flags
 * d'événements "one-shot" (ex: son de tir, impact).
 * * @param ctrl Pointeur vers le contrôleur.
 */
void controller_clear_events(Controller *ctrl) {
    if (!ctrl || !ctrl->model) return;
    model_clear_events(ctrl->model);
}

/**
 * @brief Point d'entrée pour les mises à jour spécifiques à la Vue.
 * * @note En architecture MVC Strict, cette fonction ne fait rien directement,
 * car la Vue gère ses propres sorties (Audio/Graphisme) en observant le modèle.
 * Elle est conservée pour la compatibilité de l'interface publique.
 * * @param ctrl Pointeur vers le contrôleur.
 */
void controller_process_view_updates(Controller *ctrl) {
    (void)ctrl; // Paramètre inutilisé volontairement
}

// ============================================================
// CRÉATION ET DESTRUCTION
// ============================================================

/**
 * @brief Alloue et initialise un nouveau contrôleur.
 * * @param model Pointeur vers le modèle de jeu existant.
 * @param speed_multiplier Facteur d'ajustement de la vitesse (ex: 1.0 pour 60fps).
 * @param view_type Type de la vue utilisée (SDL/NCURSES) pour d'éventuels ajustements spécifiques.
 * @return Controller* Pointeur vers la nouvelle instance ou NULL si échec.
 */
Controller* controller_create(GameModel *model, float speed_multiplier, ViewType view_type) {
    if (!model) return NULL;
    
    Controller *ctrl = malloc(sizeof(Controller));
    if (!ctrl) return NULL;
    
    ctrl->model = model;
    ctrl->running = true;
    ctrl->speed_multiplier = speed_multiplier;
    ctrl->view = NULL;
    ctrl->current_view_type = view_type;
    
    // Initialisation des callbacks à NULL par sécurité
    ctrl->get_pending_key_fn = NULL;
    ctrl->set_keybinding_fn = NULL;
    
    return ctrl;
}

/**
 * @brief Libère la mémoire allouée pour le contrôleur.
 * * @param ctrl Pointeur vers le contrôleur à détruire.
 */
void controller_destroy(Controller *ctrl) {
    if (ctrl) free(ctrl);
}

/**
 * @brief Associe une vue (contexte opaque) au contrôleur.
 * * Ce pointeur 'view' sera passé comme argument 'context' lors de l'appel
 * des callbacks (get_pending_key_fn, etc.).
 * * @param ctrl Pointeur vers le contrôleur.
 * @param view Pointeur générique (void*) vers la vue.
 */
void controller_set_view(Controller *ctrl, void *view) {
    if (ctrl) ctrl->view = view;
}

/**
 * @brief Configure les fonctions de rappel (callbacks) pour la gestion des entrées.
 * * C'est le mécanisme clé du découplage : le contrôleur reçoit des pointeurs de fonctions
 * pour effectuer des actions sur la vue sans connaître la définition de la vue.
 * * @param ctrl Pointeur vers le contrôleur.
 * @param get_fn Fonction pour récupérer une touche brute pressée.
 * @param set_fn Fonction pour enregistrer une nouvelle configuration de touche.
 */
void controller_set_keybinding_callbacks(Controller *ctrl, GetKeyCallback get_fn, SetKeyCallback set_fn) {
    if (ctrl) {
        ctrl->get_pending_key_fn = get_fn;
        ctrl->set_keybinding_fn = set_fn;
    }
}

/**
 * @brief Vérifie si le jeu doit continuer à s'exécuter.
 * * @param ctrl Pointeur vers le contrôleur.
 * @return true Si la boucle de jeu doit continuer.
 * @return false Si l'utilisateur a demandé à quitter.
 */
bool controller_is_running(const Controller *ctrl) {
    if (!ctrl) return false;
    return ctrl->running;
}

// ============================================================
// LOGIQUE DE TRAITEMENT DES COMMANDES
// ============================================================

/**
 * @brief Traite une commande utilisateur et met à jour le modèle en conséquence.
 * * C'est le cœur logique du contrôleur. Il contient une machine à états qui
 * détermine l'action à effectuer selon l'état actuel du jeu (Menu, Jeu, Pause...).
 * * @param ctrl Pointeur vers le contrôleur.
 * @param cmd La commande abstraite reçue (ex: CMD_MOVE_LEFT).
 * @param current_time Le temps actuel en millisecondes (pour la gestion des délais).
 */
void controller_process_command(Controller *ctrl, Command cmd, uint64_t current_time) {
    if (!ctrl || !ctrl->model) return;
    GameModel *m = ctrl->model;

    // --- CAS SPÉCIAL : RECONFIGURATION DES TOUCHES (KEYBINDING) ---
    // Si le modèle est en attente d'une touche pour reconfigurer une commande
    if ((cmd == CMD_KEYBIND_INPUT_SDL || cmd == CMD_KEYBIND_INPUT_NCURSES) && model_is_waiting_for_key(m)) {
        
        // MVC STRICT : On utilise les callbacks injectés au lieu d'appeler la vue directement.
        if (ctrl->get_pending_key_fn && ctrl->set_keybinding_fn) {
            
            // 1. On demande à la vue la touche brute qui a été pressée via le callback
            // On passe le contexte "ctrl->view" qui est opaque ici
            int key = ctrl->get_pending_key_fn(ctrl->view);
            
            // 2. On demande à la vue de sauvegarder cette nouvelle association via le callback
            // Action (ex: P1_LEFT) récupérée du modèle, Touche (ex: SDLK_LEFT) récupérée ci-dessus
            ctrl->set_keybinding_fn(ctrl->view, model_get_keybind_selection(m), key);
        }
        
        // On sort du mode d'attente (la configuration est finie)
        model_set_waiting_for_key(m, false);
        return;
    }
    
    // --- CAS SPÉCIAL : CINÉMATIQUES ---
    // Pendant une cinématique (mode aventure), on ignore tout sauf la commande Quitter
    if (model_is_adventure_mode(m) && adventure_is_cinematic_active()) {
        if (cmd == CMD_QUIT) ctrl->running = false;
        return; 
    }

    // Timers statiques pour le debouncing (variables persistantes entre les appels)
    static uint64_t last_move = 0;
    static uint64_t last_select = 0;
    static uint64_t input_lock_until = 0; 

    GameState state = model_get_state(m);

    // Vérification du verrouillage global des entrées (ex: délai après transition)
    if (current_time < input_lock_until && cmd != CMD_QUIT) return;

    // Commande globale : Quitter le jeu
    if (cmd == CMD_QUIT) {
        ctrl->running = false;
        return;
    }

    // Gestion de la sortie depuis le menu principal (Option "Quitter" sélectionnée)
    if (state == GAME_MENU && (cmd == CMD_MENU_SELECT || cmd == CMD_SHOOT)) {
        if (m->menu_selection == 6) { // 6 = Index de l'option Quitter
            ctrl->running = false;
            return;
        }
    }

    // Commande globale : Redémarrer (Touche 'R')
    if (cmd == CMD_RESTART) {
        // Si on est en jeu, pause ou game over -> redémarrage immédiat
        if (state == GAME_PAUSED || state == GAME_OVER || state == GAME_VICTORY) {
            int score = model_get_score(m);
            if (score > 0) model_save_score(score); // Sauvegarde du score avant reset
            model_restart(m);
            input_lock_until = current_time + 500; // Petit délai pour éviter le spam
            return;
        }
        
        // Si on est dans un sous-menu, retour au menu principal
        if (state != GAME_RUNNING && state != GAME_BOSS_FIGHT) {
            m->state = GAME_MENU;
            m->menu_selection = (state == GAME_VOLUME_SETTINGS) ? 4 : 0;
            m->events.menu_select = true;
            input_lock_until = current_time + 300;
            return;
        }
    }

    // Commande globale : Pause (Touche 'P')
    if (cmd == CMD_PAUSE && check_debounce(current_time, &last_select, 300)) {
        if (state == GAME_RUNNING || state == GAME_BOSS_FIGHT) model_pause(m);
        else if (state == GAME_PAUSED) model_resume(m);
        return;
    }

    // --- LOGIQUE PAR ÉTAT DE JEU ---
    switch (state) {
        // --- MENUS DE NAVIGATION (Logique commune) ---
        case GAME_MENU:
        case GAME_DIFFICULTY_SELECT:
        case GAME_MODE_SELECT:
        case GAME_SKIN_SELECT:
        case GAME_ADVENTURE_SELECT:
            handle_menu_navigation(ctrl, cmd, current_time, &last_move);
            
            // Validation d'une option
            if ((cmd == CMD_MENU_SELECT || cmd == CMD_SHOOT) && check_debounce(current_time, &last_select, 300)) {
                GameState old_s = m->state;
                model_menu_select(m);
                // Si l'état a changé, on verrouille les inputs brièvement pour éviter les doubles validations
                if (old_s != m->state) input_lock_until = current_time + 500;
            }
            break;

        // --- MENU DE CONFIGURATION DES TOUCHES ---
        case GAME_KEYBINDINGS:
            if (model_is_waiting_for_key(m)) return; // On attend une touche brute (géré plus haut)

            // Navigation dans la liste des actions
            if ((cmd == CMD_MOVE_UP || cmd == CMD_MENU_UP) && check_debounce(current_time, &last_move, 150)) {
                model_navigate_keybinding(m, -1);
            }
            else if ((cmd == CMD_MOVE_DOWN || cmd == CMD_MENU_DOWN) && check_debounce(current_time, &last_move, 150)) {
                model_navigate_keybinding(m, 1);
            }
            // Sélectionner une action à remapper (Active le mode "waiting for key")
            else if ((cmd == CMD_MENU_SELECT || cmd == CMD_SHOOT) && check_debounce(current_time, &last_select, 300)) {
                model_select_keybinding(m);
            }
            break;

        // --- TABLEAU DES SCORES ---
        case GAME_HIGH_SCORES:
            // N'importe quelle touche de validation pour revenir au menu
            if ((cmd == CMD_MENU_SELECT || cmd == CMD_SHOOT || cmd == CMD_PAUSE) && check_debounce(current_time, &last_select, 300)) {
                m->state = GAME_MENU;
                m->menu_selection = 0;
                m->events.menu_select = true;
            }
            break;

        // --- RÉGLAGE VOLUME ---
        case GAME_VOLUME_SETTINGS:
            // On utilise les commandes de menu ou de mouvement pour régler
            if ((cmd == CMD_MOVE_LEFT || cmd == CMD_MENU_DOWN) && check_debounce(current_time, &last_move, 100)) {
                model_set_volume(m, model_get_volume(m) - 0.1f);
            }
            if ((cmd == CMD_MOVE_RIGHT || cmd == CMD_MENU_UP) && check_debounce(current_time, &last_move, 100)) {
                model_set_volume(m, model_get_volume(m) + 0.1f);
            }
            
            // Retour au menu principal
            if (cmd == CMD_MENU_SELECT || cmd == CMD_SHOOT) {
                m->state = GAME_MENU;
                m->events.menu_select = true;
            }
            break;

        case GAME_PAUSED:
            // Permettre de régler le son même en pause
            if (cmd == CMD_MOVE_LEFT && check_debounce(current_time, &last_move, 100)) {
                model_set_volume(m, model_get_volume(m) - 0.1f);
            }
            if (cmd == CMD_MOVE_RIGHT && check_debounce(current_time, &last_move, 100)) {
                model_set_volume(m, model_get_volume(m) + 0.1f);
            }
            break;
            
        // --- ÉCRANS DE FIN (GAME OVER / VICTOIRE) ---
        case GAME_OVER:
        case GAME_VICTORY:
            if (cmd == CMD_QUIT) ctrl->running = false;
            if (cmd == CMD_RESTART) model_restart(m);
            break;



        // --- JEU ACTIF (RUNNING / BOSS) ---
        case GAME_RUNNING:
        case GAME_BOSS_FIGHT: {
            // Calcul de la vitesse effective du joueur
            float speed = ctrl->speed_multiplier;
            // Application du bonus de vitesse si actif
            if (model_get_player_lives(m) > 0 && m->player.has_speed_boost) speed *= 1.5f;

            switch (cmd) {
                // --- Contrôles Joueur 1 ---
                case CMD_MOVE_LEFT:  model_move_player(m, -1.0f * speed, 0.0f); break;
                case CMD_MOVE_RIGHT: model_move_player(m, 1.0f * speed, 0.0f); break;
                // Déplacement vertical autorisé uniquement en mode 2D
                case CMD_MOVE_UP:    if (model_is_2d_mode(m)) model_move_player(m, 0.0f, -1.0f * speed); break;
                case CMD_MOVE_DOWN:  if (model_is_2d_mode(m)) model_move_player(m, 0.0f, 1.0f * speed); break;
                case CMD_SHOOT:      model_player_shoot(m, current_time); break;
                
                // --- Contrôles Joueur 2 (Mode Coop) ---
                case CMD_P2_MOVE_LEFT:  model_move_player2(m, -1.0f * speed, 0.0f); break;
                case CMD_P2_MOVE_RIGHT: model_move_player2(m, 1.0f * speed, 0.0f); break;
                case CMD_P2_MOVE_UP:    if (model_is_2d_mode(m)) model_move_player2(m, 0.0f, -1.0f * speed); break;
                case CMD_P2_MOVE_DOWN:  if (model_is_2d_mode(m)) model_move_player2(m, 0.0f, 1.0f * speed); break;
                case CMD_P2_SHOOT:      model_player2_shoot(m, current_time); break;
                
                default: break;
            }
            break;
        }
    }
}