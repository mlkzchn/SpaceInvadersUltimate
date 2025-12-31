/**
 * @file utils.h
 * @brief Fonctions utilitaires génériques (temps, système).
 */

#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>

/**
 * @brief Récupère le temps système actuel en millisecondes.
 * * Utilisé pour la boucle de jeu et les mesures de temps.
 * * @return uint64_t Timestamp en ms.
 */
uint64_t get_time_ms(void);

/**
 * @brief Met le thread en pause pendant une durée donnée.
 * * @param ms Durée de la pause en millisecondes.
 */
void sleep_ms(uint64_t ms);

#endif