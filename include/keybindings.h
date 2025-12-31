/**
 * @file keybindings.h
 * @brief Gestion de la configuration des touches (persistance et mapping).
 * Définit les structures et fonctions pour gérer les contrôles SDL et Ncurses
 * de manière indépendante.
 */

#ifndef KEYBINDINGS_H
#define KEYBINDINGS_H

#include <stdbool.h>

// On n'inclut PAS SDL3/SDL.h ici pour que ce fichier soit lisible par la version Ncurses.
// Si on a besoin de types SDL spécifiques, on utilise des forward declarations ou des int.

// ============================================================
// STRUCTURES DE DONNÉES
// ============================================================

/**
 * @brief Mapping des touches pour l'interface SDL.
 * Stocke les Scancodes SDL sous forme d'entiers (int) pour éviter 
 * la dépendance directe au header SDL dans le Modèle.
 */
typedef struct {
    int p1_left;
    int p1_right;
    int p1_up;
    int p1_down;
    int p1_shoot;
    
    int p2_left;
    int p2_right;
    int p2_up;
    int p2_down;
    int p2_shoot;
    
    int pause;
    int restart;
    int quit;
} KeyBindings;

/**
 * @brief Mapping des touches pour l'interface Ncurses (Codes ASCII/KEY_*).
 * Structure séparée car les codes touches ne sont pas compatibles.
 */
typedef struct {
    int p1_left;
    int p1_right;
    int p1_up;
    int p1_down;
    int p1_shoot;
    
    int p2_left;
    int p2_right;
    int p2_up;
    int p2_down;
    int p2_shoot;
    
    int pause;
    int restart;
    int quit;
} NCursesKeyBindings;


// ============================================================
// FONCTIONS SDL (Actives uniquement avec USE_SDL)
// ============================================================
#ifdef USE_SDL

/**
 * @brief Initialise les contrôles SDL avec les valeurs par défaut.
 * @param kb Pointeur vers la structure à initialiser.
 */
void keybindings_init_default(KeyBindings *kb);

/**
 * @brief Sauvegarde la configuration SDL dans un fichier 'keybindings.cfg'.
 * @param kb Configuration à sauvegarder.
 */
void keybindings_save(const KeyBindings *kb);

/**
 * @brief Charge la configuration SDL depuis le fichier.
 * @param kb Structure où charger les données.
 * @return true si le chargement a réussi, false sinon (défauts chargés).
 */
bool keybindings_load(KeyBindings *kb);

/**
 * @brief Convertit un scancode SDL (int) en nom lisible.
 * @param code Le code de la touche.
 * @return Chaîne de caractères (ex: "SPACE", "A").
 */
const char* keybindings_scancode_to_string(int code);

#endif // USE_SDL


// ============================================================
// FONCTIONS NCURSES (Actives uniquement avec USE_NCURSES)
// ============================================================
#ifdef USE_NCURSES

/**
 * @brief Initialise les contrôles Ncurses avec les valeurs par défaut.
 * @param kb Pointeur vers la structure à initialiser.
 */
void ncurses_keybindings_init_default(NCursesKeyBindings *kb);

/**
 * @brief Sauvegarde la configuration Ncurses dans 'keybindings_ncurses.cfg'.
 * @param kb Configuration à sauvegarder.
 */
void ncurses_keybindings_save(const NCursesKeyBindings *kb);

/**
 * @brief Charge la configuration Ncurses.
 * @param kb Structure où charger les données.
 * @return true si succès.
 */
bool ncurses_keybindings_load(NCursesKeyBindings *kb);

/**
 * @brief Convertit un code touche Ncurses en nom lisible.
 * @param key Le code de la touche.
 * @return Chaîne de caractères (ex: "LEFT", "ESC").
 */
const char* ncurses_key_to_string(int key);

#endif // USE_NCURSES

#endif // KEYBINDINGS_H