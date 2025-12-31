/**
 * @file audio.h
 * @brief Système audio : gestion des bruitages et musiques via SDL_Mixer.
 * * Ce fichier assure l'interface entre la logique de jeu et le matériel audio.
 * Il gère la compatibilité binaire : 
 * - Si USE_SDL est défini : utilise les fonctions réelles d'audio.c.
 * - Sinon : utilise des fonctions "bouchons" (stubs) pour la version Ncurses.
 * * @note Architecture MVC Strict : En mode SDL, ces fonctions sont pilotées 
 * par la Vue pour synchroniser le matériel avec l'état du Modèle.
 */

#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>

/**
 * @brief Identifiants des effets sonores (SFX).
 */
typedef enum {
    SOUND_SHOOT_PLAYER,
    SOUND_SHOOT_ALIEN,
    SOUND_SHOOT_BOSS,
    SOUND_ALIEN_DEAD,
    SOUND_PLAYER_DEAD,
    SOUND_BOSS_DEAD,
    SOUND_LEVEL_COMPLETE,
    SOUND_GAME_OVER,
    SOUND_NUKE_SPAWN,
    SOUND_NUKE_EXPLOSION,
    SOUND_PICKUP_LIFE,
    SOUND_PICKUP_SHIELD,
    SOUND_PICKUP_RAPID,
    SOUND_PICKUP_MULTI,
    SOUND_PICKUP_REPAIR,
    SOUND_PICKUP_SPEED,
    SOUND_MENU_MOVE,
    SOUND_MENU_SELECT,
    SOUND_ALIEN_MOVE
} SoundType;

/**
 * @brief Identifiants des pistes musicales.
 */
typedef enum {
    MUSIC_NONE,
    MUSIC_BACKGROUND,
    MUSIC_BOSS,
    MUSIC_MENU,
    MUSIC_CINEMATIC
} MusicType;

// ============================================================
// COMPILATION AVEC SDL (Interface vers audio.c)
// ============================================================
#ifdef USE_SDL

/**
 * @brief Initialise le sous-système audio (SDL_Mixer et périphériques).
 * @return true si succès, false si le driver ou les fichiers sont manquants.
 */
bool audio_init(void);

/**
 * @brief Libère les ressources audio (musiques, sons) et ferme le mixer.
 */
void audio_cleanup(void);

/**
 * @brief Joue un effet sonore ponctuel (One-shot).
 * @param type L'identifiant du son défini dans SoundType.
 */
void audio_play_sound(SoundType type);

/**
 * @brief Gère la lecture, le changement et le bouclage de la musique.
 * @param type L'identifiant de la piste défini dans MusicType.
 */
void audio_play_music(MusicType type);

/**
 * @brief Règle le volume matériel global (Master Gain).
 * @details En MVC Strict, cette fonction est appelée par la Vue pour appliquer 
 * au mixer la valeur numérique stockée dans le Modèle.
 * @param volume Valeur normalisée entre 0.0f (muet) et 1.0f (max).
 */
void audio_set_volume(float volume);

/**
 * @brief Récupère le volume actuel du matériel audio.
 * @return Volume courant sous forme de flottant (0.0f à 1.0f).
 */
float audio_get_volume(void);

/**
 * @brief Augmente le volume matériel de 10%.
 * @deprecated Préférer la modification du volume dans le Modèle via le Contrôleur.
 */
void audio_increase_volume(void);

/**
 * @brief Diminue le volume matériel de 10%.
 * @deprecated Préférer la modification du volume dans le Modèle via le Contrôleur.
 */
void audio_decrease_volume(void);

// ============================================================
// COMPILATION SANS SDL (Fonctions "bouchons" / Stubs)
// ============================================================
#else

/**
 * @brief Stubs pour la version Ncurses.
 * Ces fonctions inline ne font rien et permettent au reste du code (Contrôleur)
 * de rester identique sans inclure de dépendances SDL.
 */

static inline bool audio_init(void) { return true; }
static inline void audio_cleanup(void) {}
static inline void audio_play_sound(SoundType type) { (void)type; }
static inline void audio_play_music(MusicType type) { (void)type; }
static inline void audio_set_volume(float volume) { (void)volume; }
static inline float audio_get_volume(void) { return 0.0f; }


#endif // USE_SDL

#endif // AUDIO_H