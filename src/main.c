/**
 * @file main.c
 * @brief Point d'entrée du jeu Space Invaders Ultimate.
 * Gère l'initialisation des composants MVC (Modèle, Vue, Contrôleur),
 * l'injection des dépendances (callbacks), l'analyse des arguments
 * et la boucle de jeu principale.
 */

#include "model.h"
#include "controller.h"
#include "view.h" // Interface générique de la vue
#include "utils.h"
#include "config.h"
#include "audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Inclusion conditionnelle des en-têtes de vue spécifiques selon la compilation
#ifdef USE_NCURSES
#include "view_ncurses.h"
#endif

#ifdef USE_SDL
#include "view_sdl.h"
#endif

// ============================================================
// WRAPPERS POUR LES CALLBACKS (MVC STRICT)
// ============================================================

/**
 * @brief Wrapper pour permettre au contrôleur de récupérer une touche pressée.
 * * Adapte la signature générique (void*) attendue par le contrôleur
 * vers la signature spécifique (View*) de la vue.
 * * @param context Pointeur générique vers la vue (fourni par le contrôleur).
 * @return Le code de la touche (int).
 */
int wrapper_get_key(void *context) {
    View *view = (View*)context;
    if (view && view->get_pending_key) {
        return view->get_pending_key(view);
    }
    return 0;
}

/**
 * @brief Wrapper pour permettre au contrôleur de définir un keybinding.
 * * @param context Pointeur générique vers la vue.
 * @param action L'action à remapper.
 * @param key La nouvelle touche.
 */
void wrapper_set_key(void *context, int action, int key) {
    View *view = (View*)context;
    if (view && view->set_keybinding) {
        view->set_keybinding(view, action, key);
    }
}

// ============================================================
// FONCTIONS UTILITAIRES
// ============================================================

/**
 * @brief Affiche l'aide et les options de lancement.
 * @param prog Le nom de l'exécutable (argv[0]).
 */
static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n", prog);
    printf("Options:\n");
    printf("  --ncurses    Lance le jeu avec l'interface ncurses (Terminal)\n");
    printf("  --sdl        Lance le jeu avec l'interface SDL (Graphique)\n");
    printf("  --help       Affiche cette aide\n");
}

// ============================================================
// FONCTION PRINCIPALE
// ============================================================

/**
 * @brief Fonction principale du programme.
 * 1. Analyse les arguments de ligne de commande.
 * 2. Initialise le Modèle, la Vue et le Contrôleur.
 * 3. Configure les liaisons (callbacks) entre Vue et Contrôleur.
 * 4. Exécute la boucle de jeu (Input -> Update -> Render).
 * 5. Nettoie la mémoire à la fermeture.
 */
int main(int argc, char *argv[]) {
    ViewType view_type = VIEW_UNKNOWN;

    // Définition de la vue par défaut selon les flags de compilation
    #ifdef USE_NCURSES
        view_type = VIEW_NCURSES;
    #elif defined(USE_SDL)
        view_type = VIEW_SDL;
    #endif

    // --- PHASE 1 : ANALYSE DES ARGUMENTS ---
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--ncurses") == 0) {
            #ifdef USE_NCURSES
                view_type = VIEW_NCURSES;
            #else
                fprintf(stderr, "Erreur: Version ncurses non compilée\n");
                return 1;
            #endif
        } else if (strcmp(argv[i], "--sdl") == 0) {
            #ifdef USE_SDL
                view_type = VIEW_SDL;
            #else
                fprintf(stderr, "Erreur: Version SDL non compilée\n");
                return 1;
            #endif
        } else if (strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Option inconnue: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (view_type == VIEW_UNKNOWN) {
        fprintf(stderr, "Erreur: Aucune interface graphique compilée (ni SDL, ni Ncurses)\n");
        return 1;
    }

    // Initialisation du générateur aléatoire pour les ennemis/particules
    srand(time(NULL));

    // --- PHASE 2 : INITIALISATION MVC ---
    
    // 1. Création du Modèle (Données et Logique pure)
    GameModel *model = model_create();
    if (!model) {
        fprintf(stderr, "Erreur: impossible de créer le modèle\n");
        return 1;
    }

    // 2. Création du Contrôleur (Gestion des entrées)
    // La vitesse est adaptée selon la vue (Ncurses est plus "lent" en résolution)
    float movement_speed = (view_type == VIEW_NCURSES) ? 5.0f : 1.0f;
    Controller *controller = controller_create(model, movement_speed, view_type);
    if (!controller) {
        fprintf(stderr, "Erreur: impossible de créer le contrôleur\n");
        model_destroy(model);
        return 1;
    }

    // 3. Création de la Vue (Affichage)
    View *view = NULL;

    #ifdef USE_NCURSES
    if (view_type == VIEW_NCURSES) {
        printf("Lancement avec l'interface ncurses...\n");
        view = create_ncurses_view();
    }
    #endif
    
    #ifdef USE_SDL
    if (view_type == VIEW_SDL) {
        printf("Lancement avec l'interface SDL...\n");
        view = create_sdl_view();
    }
    #endif

    // Vérification de l'allocation de la vue
    if (!view) {
        fprintf(stderr, "Erreur: échec de l'allocation de la vue\n");
        controller_destroy(controller);
        model_destroy(model);
        return 1;
    }

    // Initialisation graphique (ouverture fenêtre ou terminal)
    if (!view->init(view)) {
        fprintf(stderr, "Erreur: échec de l'initialisation graphique\n");
        free(view);
        controller_destroy(controller);
        model_destroy(model);
        return 1;
    }

    // --- PHASE 2.5 : LIAISON (WIRING) ---
    // C'est ici que l'on connecte le Contrôleur à la Vue sans les coupler fortement.
    
    // 1. On donne au contrôleur une référence opaque vers la vue (pour le contexte)
    controller_set_view(controller, view);
    
    // 2. On injecte les fonctions wrappers comme callbacks dans le contrôleur
    // Le contrôleur appellera wrapper_get_key(view) sans savoir que 'view' est une struct View
    controller_set_keybinding_callbacks(controller, wrapper_get_key, wrapper_set_key);

    // --- PHASE 3 : BOUCLE DE JEU (GAME LOOP) ---
    
    uint64_t last_frame_time = get_time_ms();

    while (controller_is_running(controller)) {
        // Gestion du temps et limitation des FPS
        uint64_t current_time = get_time_ms();
        uint64_t delta_time = current_time - last_frame_time;

        if (delta_time < FRAME_TIME) {
            sleep_ms(FRAME_TIME - delta_time);
            current_time = get_time_ms();
        }
        last_frame_time = current_time;

        // A. INPUT (Vue -> Contrôleur)
        // On récupère toutes les commandes en attente (clavier/event loop)
        Command cmd;
        int max_cmds = 10; // Sécurité anti-boucle infinie
        while ((cmd = view->get_input(view)) != CMD_NONE && max_cmds-- > 0) {
            controller_process_command(controller, cmd, current_time);
        }
        
        // Si le contrôleur a reçu l'ordre de quitter, on sort de la boucle
        if (!controller_is_running(controller)) break;

        // B. UPDATE (Modèle)
        // Mise à jour de la logique métier (déplacements, collisions)
        model_update(model, current_time);

        // C. RENDER (Vue)
        // Dessin de l'état actuel du modèle
        view->render(view, model);
        
        // D. AUDIO & SYSTÈME
        // Traitement des sons et musiques (spécifique SDL, géré en interne par la vue en MVC strict)
        controller_process_view_updates(controller);
        
        // E. CLEANUP FRAME
        // Reset des événements one-shot (ex: son 'explosion' joué une seule fois)
        controller_clear_events(controller);
    }

    // --- PHASE 4 : NETTOYAGE ET FERMETURE ---
    
    // Gestion des scores
    int final_score = model_get_score(model);
    int high_score = 0;
    
    if (final_score > 0) {
        model_save_score(final_score);
        high_score = model_load_high_score();
    }

    // Destruction de la Vue
    if (view) {
        #ifdef USE_SDL
        // SDL nécessite un destructeur spécifique pour ses pointeurs internes
        if (view_type == VIEW_SDL) {
            destroy_sdl_view(view); 
            view = NULL;
        }
        #endif

        // Nettoyage générique si la vue existe encore (cas Ncurses ou générique)
        if (view) { 
            if (view->cleanup) view->cleanup(view);
            free(view);
            view = NULL;
        }
    }

    // Affichage console des résultats finaux (après fermeture graphique)
    if (final_score > 0) {
        printf("\n=== FIN DE PARTIE ===\n");
        printf("Score final: %d\n", final_score);
        printf("Meilleur score: %d\n", high_score);
        if (final_score >= high_score) {
            printf("🎉 NOUVEAU RECORD ! 🎉\n");
        }
    }

    // Libération du Contrôleur
    if (controller) {
        controller_destroy(controller);
        controller = NULL;
    }

    // Libération du Modèle
    if (model) {
        model_destroy(model);
        model = NULL;
    }

    return 0;
}
