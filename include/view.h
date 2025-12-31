/**
 * @file view.h
 * @brief Interface polymorphique pour les Vues (Ncurses / SDL).
 */

#ifndef VIEW_H
#define VIEW_H

#include "model.h"
#include "controller.h"
#include <stdint.h>
#include "config.h"

// Interface générique d'une vue
typedef struct View View;

/**
 * @brief Structure définissant le contrat d'une Vue (Interface).
 * Contient des pointeurs de fonctions pour simuler le polymorphisme en C.
 */
struct View {
    /**
     * @brief Initialise les ressources graphiques de la vue.
     * @param view Instance de la vue.
     * @return true si initialisation réussie.
     */
    bool (*init)(View *view);
    
    /**
     * @brief Dessine l'état actuel du jeu.
     * @param view Instance de la vue.
     * @param model Le modèle à afficher (en lecture seule).
     */
    void (*render)(View *view, const GameModel *model);
    
    /**
     * @brief Récupère les entrées utilisateur non bloquantes.
     * @param view Instance de la vue.
     * @return Une commande abstraite (CMD_...) ou CMD_NONE.
     */
    Command (*get_input)(View *view);
    
    /**
     * @brief Libère toutes les ressources (fenêtres, textures).
     * @param view Instance de la vue.
     */
    void (*cleanup)(View *view);
    
    /**
     * @brief Récupère la dernière touche brute pressée (pour le remapping).
     * Appelée par le Contrôleur après réception de CMD_KEYBIND_INPUT.
     * @param view Instance de la vue.
     * @return Code de la touche brute.
     */
    int (*get_pending_key)(View *view);
    
    /**
     * @brief Applique une nouvelle configuration de touche.
     * @param view Instance de la vue.
     * @param binding_index Index de l'action à modifier.
     * @param key_value Nouvelle valeur de la touche.
     */
    void (*set_keybinding)(View *view, int binding_index, int key_value);
    
    /** @brief Données internes spécifiques à l'implémentation (void*). */
    void *data;
};

/**
 * @brief Helper pour détruire proprement une vue SDL depuis l'extérieur.
 * @param view La vue à détruire.
 */
void destroy_sdl_view(View *view);

#endif