/**
 * @file utils.c
 * @brief Fonctions utilitaires pour la gestion du temps (Time/Sleep).
 * Fournit une couche d'abstraction pour récupérer le temps système et 
 * mettre en pause l'exécution, nécessaire pour réguler la boucle de jeu (FPS).
 */

#include "utils.h"
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/**
 * @brief Récupère le temps système actuel en millisecondes.
 * Utilise `gettimeofday` (POSIX) pour une précision à la microseconde,
 * puis convertit le résultat en millisecondes.
 * * * Utile pour :
 * - Calculer le delta time (temps écoulé entre deux frames).
 * - Gérer les cooldowns (tirs, bonus).
 * - Mesurer les durées.
 * * @return uint64_t Le temps actuel en ms (entier non signé 64 bits).
 */
uint64_t get_time_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    // Conversion : Secondes * 1000 + Microsecondes / 1000
    return (uint64_t)(tv.tv_sec) * 1000 + (uint64_t)(tv.tv_usec) / 1000;
}

/**
 * @brief Met le thread principal en pause pour une durée précise.
 * Utilise `nanosleep` qui est plus précis que `usleep` ou `sleep` sur les systèmes POSIX.
 * * * Utile pour :
 * - Limiter le framerate (FPS Cap).
 * - Libérer le CPU si la frame est calculée trop vite.
 * * @param ms Durée de la pause en millisecondes.
 */
void sleep_ms(uint64_t ms) {
    struct timespec ts;
    // Conversion en format timespec (Secondes + Nanosecondes)
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000;
    
    nanosleep(&ts, NULL);
}