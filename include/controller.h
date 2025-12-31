/**
 * @file controller.h
 * @brief Définition du Contrôleur (Logique d'interaction).
 * * Le contrôleur fait le pont entre la Vue (entrées utilisateur) et le Modèle (logique métier).
 * Il traduit les commandes abstraites en actions sur le modèle et gère les effets de bord.
 * * @note Architecture MVC Strict : Ce fichier définit des types de callbacks pour
 * permettre au contrôleur d'interagir avec la vue (ex: keybinding) sans inclure "view.h".
 */

#ifndef CONTROLLER_H
#define CONTROLLER_H

#include "model.h"
#include "config.h"

/**
 * @enum ViewType
 * @brief Identifie l'implémentation graphique utilisée.
 * * Permet au contrôleur d'adapter sa logique de mise à jour (ex: gestion du son
 * uniquement pour SDL, ou timing spécifique pour Ncurses).
 */
typedef enum {
    VIEW_UNKNOWN, /**< Type non défini ou erreur. */
    VIEW_NCURSES, /**< Interface en mode texte (Terminal). */
    VIEW_SDL      /**< Interface graphique haute définition (SDL3). */
} ViewType;

/**
 * @struct Controller
 * @brief Structure opaque représentant le contrôleur.
 * * L'implémentation détaillée se trouve dans controller.c pour encapsuler les données
 * et masquer les détails internes.
 */
typedef struct Controller Controller;

// ============================================================
// DÉFINITIONS POUR L'INJECTION DE DÉPENDANCES (CALLBACKS)
// ============================================================

/**
 * @brief Type de fonction (Callback) pour récupérer une touche brute depuis la vue.
 * * Permet au contrôleur de demander "Quelle touche vient d'être pressée ?" sans
 * dépendre de l'implémentation spécifique de la vue (SDL_Scancode ou int Ncurses).
 * * @param context Pointeur générique vers la vue (le contexte).
 * @return Le code de la touche pressée (int).
 */
typedef int (*GetKeyCallback)(void *context);

/**
 * @brief Type de fonction (Callback) pour définir une nouvelle assignation de touche.
 * * Permet au contrôleur de demander à la vue de sauvegarder un nouveau binding.
 * * @param context Pointeur générique vers la vue (le contexte).
 * @param action L'index de l'action à modifier (ex: KB_P1_LEFT).
 * @param key Le nouveau code de touche à assigner.
 */
typedef void (*SetKeyCallback)(void *context, int action, int key);

// ============================================================
// FONCTIONS PUBLIQUES DU CONTRÔLEUR
// ============================================================

/**
 * @brief Alloue et initialise un nouveau contrôleur.
 * * @param model Pointeur vers le modèle de jeu à manipuler.
 * @param speed_multiplier Facteur de vitesse pour compenser les différences de rafraîchissement entre les vues.
 * @param view_type Le type de vue (SDL ou Ncurses) pour activer les fonctionnalités spécifiques.
 * @return Controller* Pointeur vers l'instance créée, ou NULL en cas d'échec d'allocation.
 */
Controller* controller_create(GameModel *model, float speed_multiplier, ViewType view_type);

/**
 * @brief Détruit l'instance du contrôleur et libère les ressources associées.
 * * @param ctrl Le pointeur vers le contrôleur à détruire.
 */
void controller_destroy(Controller *ctrl);

/**
 * @brief Associe une vue au contrôleur (Contexte opaque).
 * * Cette référence est stockée sous forme de `void*` et renvoyée comme contexte
 * lors de l'appel des callbacks.
 * * @param ctrl Le contrôleur.
 * @param view Pointeur générique (void*) vers l'instance de la vue.
 */
void controller_set_view(Controller *ctrl, void *view);

/**
 * @brief Configure les fonctions de rappel (callbacks) pour la gestion des touches.
 * * C'est la fonction clé du découplage MVC Strict : elle permet au Main d'injecter
 * les fonctions de la Vue dans le Contrôleur.
 * * @param ctrl Le contrôleur.
 * @param get_fn Pointeur vers la fonction de lecture de touche de la vue.
 * @param set_fn Pointeur vers la fonction de sauvegarde de touche de la vue.
 */
void controller_set_keybinding_callbacks(Controller *ctrl, GetKeyCallback get_fn, SetKeyCallback set_fn);

/**
 * @brief Traite une commande utilisateur abstraite.
 * * Traduit les commandes comme CMD_MOVE_LEFT ou CMD_SHOOT en modifications d'état
 * dans le modèle, en tenant compte des cooldowns, de l'état actuel du jeu (Menu/Jeu)
 * et des règles métier.
 * * @param ctrl Le contrôleur.
 * @param cmd La commande extraite de l'entrée utilisateur.
 * @param current_time Timestamp actuel en millisecondes (utilisé pour les délais et le debouncing).
 */
void controller_process_command(Controller *ctrl, Command cmd, uint64_t current_time);

/**
 * @brief Point d'entrée pour les mises à jour spécifiques à la Vue (Audio/Système).
 * * @note En architecture MVC Strict, cette fonction ne fait plus rien directement,
 * car la Vue gère ses propres sorties. Elle est conservée pour la compatibilité de l'API.
 * * @param ctrl Le contrôleur.
 */
void controller_process_view_updates(Controller *ctrl);

/**
 * @brief Réinitialise la file d'événements "one-shot" du modèle.
 * * Doit être appelée impérativement à la fin de chaque frame pour éviter
 * que des événements (comme le son d'un tir) ne se répètent indéfiniment.
 * * @param ctrl Le contrôleur.
 */
void controller_clear_events(Controller *ctrl);

/**
 * @brief Indique si l'application doit continuer à s'exécuter.
 * * @param ctrl Le contrôleur.
 * @return true si le jeu est en cours d'exécution.
 * @return false si l'utilisateur a demandé à quitter l'application.
 */
bool controller_is_running(const Controller *ctrl);

#endif // CONTROLLER_H