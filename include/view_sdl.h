/**
 * @file view_sdl.h
 * @brief Constructeur pour l'implémentation SDL de la Vue.
 */
#ifndef VIEW_SDL_H
#define VIEW_SDL_H

#include "view.h"

/**
 * @brief Crée et initialise une instance de vue utilisant SDL3.
 * @return Pointeur vers l'objet View (Interface) ou NULL.
 */
View* create_sdl_view(void);

/**
 * @brief Détruit spécifiquement une vue SDL (Wrapper).
 * @param view La vue à détruire.
 */
void destroy_sdl_view(View *view);

#endif // VIEW_SDL_H