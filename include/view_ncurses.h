/**
 * @file view_ncurses.h
 * @brief Constructeur pour l'implémentation Ncurses de la Vue.
 */
#ifndef VIEW_NCURSES_H
#define VIEW_NCURSES_H

#include "view.h"

/**
 * @brief Crée et initialise une instance de vue utilisant Ncurses (Terminal).
 * @return Pointeur vers l'objet View (Interface) ou NULL.
 */
View* create_ncurses_view(void);

#endif