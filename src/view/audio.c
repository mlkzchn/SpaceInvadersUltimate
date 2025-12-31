/**
 * @file audio.c
 * @brief Implémentation du système audio via SDL3.
 * * Gère l'initialisation du mixer, le chargement des ressources (WAV, MP3, OGG),
 * le réglage du volume et la lecture des sons/musiques.
 * * @note Architecture MVC Strict : Ce module représente la sortie sonore (Output). 
 * Il est piloté par la Vue pour synchroniser le matériel avec l'état du Modèle.
 */

#include "audio.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

// --- CONSTANTES DE DURÉE (POUR LE BOUCLAGE MANUEL) ---
#define BOSS_MUSIC_DURATION_MS 1600 
#define BG_MUSIC_DURATION_MS   160000 
#define MENU_MUSIC_DURATION_MS 8000
#define CINEMATIC_MUSIC_DURATION_MS 6500 

// --- DÉCLARATIONS OPAQUES SDL_MIXER ---
typedef struct MIX_Mixer MIX_Mixer;
typedef struct MIX_Audio MIX_Audio;

// Flags d'initialisation pour les formats audio
#define MIX_INIT_FLAC 0x00000001
#define MIX_INIT_MOD  0x00000002
#define MIX_INIT_MP3  0x00000008
#define MIX_INIT_OGG  0x00000010

// --- PROTOTYPES EXTERNES SDL_MIXER (BINDINGS MANUELS) ---
extern void SDLCALL MIX_StopAllTracks(MIX_Mixer *mixer);
extern void SDLCALL MIX_SetMasterGain(MIX_Mixer *mixer, float gain);
extern bool SDLCALL MIX_Init(int flags);
extern void SDLCALL MIX_Quit(void);
extern MIX_Mixer* SDLCALL MIX_CreateMixerDevice(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec);
extern void SDLCALL MIX_DestroyMixer(MIX_Mixer *mixer);
extern MIX_Audio* SDLCALL MIX_LoadAudio(MIX_Mixer *mixer, const char *file, bool predecode);
extern void SDLCALL MIX_DestroyAudio(MIX_Audio *audio);
extern bool SDLCALL MIX_PlayAudio(MIX_Mixer *mixer, MIX_Audio *audio);

// --- VARIABLES GLOBALES INTERNES (STATIC) ---

static MIX_Mixer *mixer = NULL;

// Pointeurs vers les musiques
static MIX_Audio *music_bg = NULL;
static MIX_Audio *music_boss = NULL;
static MIX_Audio *music_menu = NULL;       
static MIX_Audio *music_cinematic = NULL;

// Pointeurs vers les effets sonores
static MIX_Audio *snd_shoot_player = NULL;
static MIX_Audio *snd_shoot_alien = NULL;
static MIX_Audio *snd_shoot_boss = NULL;
static MIX_Audio *snd_alien_dead = NULL;
static MIX_Audio *snd_player_dead = NULL;
static MIX_Audio *snd_boss_dead = NULL;
static MIX_Audio *snd_level_complete = NULL;
static MIX_Audio *snd_game_over = NULL;
static MIX_Audio *snd_nuke_spawn = NULL;
static MIX_Audio *snd_nuke_explosion = NULL;
static MIX_Audio *snd_life = NULL;
static MIX_Audio *snd_shield = NULL;
static MIX_Audio *snd_rapid = NULL;
static MIX_Audio *snd_multi = NULL;
static MIX_Audio *snd_repair = NULL;
static MIX_Audio *snd_menu_move = NULL;    
static MIX_Audio *snd_menu_select = NULL; 
static MIX_Audio *snd_alien_move = NULL; 
static MIX_Audio *snd_speed = NULL;

// État du lecteur audio
static MusicType current_music_type = MUSIC_NONE;
static uint64_t last_music_start_time = 0; 
static float current_volume = 0.5f; /**< Volume matériel actuel (0.0 à 1.0) */

// --- GESTION DU VOLUME ---

/**
 * @brief Règle le volume global (Master Gain) du périphérique audio.
 * @details Cette fonction est appelée par la Vue pour synchroniser le volume 
 * matériel avec la donnée stockée dans le Modèle.
 * @param volume Valeur flottante entre 0.0 (muet) et 1.0 (max).
 */
void audio_set_volume(float volume) {
    // Clamping de sécurité
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    
    current_volume = volume;

    // Application au mixer via le binding personnalisé
    if (mixer) {
        MIX_SetMasterGain(mixer, current_volume);
    }
}

/**
 * @brief Récupère le volume matériel actuel.
 * @return Volume actuel entre 0.0 et 1.0.
 */
float audio_get_volume(void) { 
    return current_volume; 
}



// --- INITIALISATION ET CHARGEMENT ---

/**
 * @brief Initialise le moteur audio et charge les ressources.
 * @return true si succès, false en cas d'erreur.
 */
bool audio_init(void) {
    if (mixer != NULL) return true; 

    if (!SDL_Init(SDL_INIT_AUDIO)) return false;

    int flags = MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_FLAC;
    MIX_Init(flags);

    SDL_AudioSpec spec;
    spec.freq = 44100;
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;

    mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    if (!mixer) return false;

    // Chargement des musiques
    music_bg            = MIX_LoadAudio(mixer, "assets/sounds/fond.wav", false);
    music_boss          = MIX_LoadAudio(mixer, "assets/sounds/boss_here.wav", true);
    music_menu          = MIX_LoadAudio(mixer, "assets/sounds/menu_sound.wav", true); 
    music_cinematic     = MIX_LoadAudio(mixer, "assets/sounds/cinematics.wav", true);
    
    // Chargement des bruitages
    snd_shoot_player    = MIX_LoadAudio(mixer, "assets/sounds/vaisseau_shoot.wav", true);
    snd_shoot_alien     = MIX_LoadAudio(mixer, "assets/sounds/alien_shoot.wav", true);
    snd_shoot_boss      = MIX_LoadAudio(mixer, "assets/sounds/bossshoot.wav", true);
    snd_alien_dead      = MIX_LoadAudio(mixer, "assets/sounds/aliendead.wav", true);
    snd_player_dead     = MIX_LoadAudio(mixer, "assets/sounds/dead.wav", true);
    snd_boss_dead       = MIX_LoadAudio(mixer, "assets/sounds/bossdead.wav", true);
    snd_level_complete  = MIX_LoadAudio(mixer, "assets/sounds/nextlevel.wav", true);
    snd_game_over       = MIX_LoadAudio(mixer, "assets/sounds/gameover.wav", true);
    snd_nuke_spawn      = MIX_LoadAudio(mixer, "assets/sounds/nuke_spawn.ogg", true);
    snd_nuke_explosion  = MIX_LoadAudio(mixer, "assets/sounds/nuke_explosion.mp3", true);
    snd_life            = MIX_LoadAudio(mixer, "assets/sounds/newlife.wav", true);
    snd_shield          = MIX_LoadAudio(mixer, "assets/sounds/shield.flac", true);
    snd_rapid           = MIX_LoadAudio(mixer, "assets/sounds/rapidfire.wav", true);
    snd_multi           = MIX_LoadAudio(mixer, "assets/sounds/3shoots.wav", true);
    snd_repair          = MIX_LoadAudio(mixer, "assets/sounds/repair.wav", true);
    snd_alien_move      = MIX_LoadAudio(mixer, "assets/sounds/alien_move.wav", true);    
    snd_menu_move       = MIX_LoadAudio(mixer, "assets/sounds/menu_choix.wav", true);
    snd_menu_select     = MIX_LoadAudio(mixer, "assets/sounds/valide_choix_menu.wav", true);
    snd_speed           = MIX_LoadAudio(mixer, "assets/sounds/speed.wav", true);
    
    // Application du volume initial par défaut
    if (mixer) MIX_SetMasterGain(mixer, current_volume);
    
    return true;
}

// --- NETTOYAGE ---

/**
 * @brief Libère un objet audio et réinitialise le pointeur.
 * @param audio_ptr Adresse du pointeur vers l'objet audio.
 */
static void destroy_and_null(MIX_Audio **audio_ptr) {
    if (audio_ptr && *audio_ptr) {
        MIX_DestroyAudio(*audio_ptr);
        *audio_ptr = NULL;
    }
}

/**
 * @brief Libère toutes les ressources et ferme le mixer.
 */
void audio_cleanup(void) {
    if (!mixer) return;
    
    MIX_StopAllTracks(mixer);
    
    destroy_and_null(&music_bg);
    destroy_and_null(&music_boss);
    destroy_and_null(&music_menu);
    destroy_and_null(&music_cinematic);
    
    destroy_and_null(&snd_shoot_player);
    destroy_and_null(&snd_shoot_alien);
    destroy_and_null(&snd_shoot_boss);
    destroy_and_null(&snd_alien_dead);
    destroy_and_null(&snd_player_dead);
    destroy_and_null(&snd_boss_dead);
    destroy_and_null(&snd_level_complete);
    destroy_and_null(&snd_game_over);
    destroy_and_null(&snd_nuke_spawn);
    destroy_and_null(&snd_nuke_explosion);
    destroy_and_null(&snd_life);
    destroy_and_null(&snd_shield);
    destroy_and_null(&snd_rapid);
    destroy_and_null(&snd_multi);
    destroy_and_null(&snd_repair);
    destroy_and_null(&snd_menu_move);
    destroy_and_null(&snd_menu_select);
    destroy_and_null(&snd_alien_move);
    destroy_and_null(&snd_speed);
    
    MIX_DestroyMixer(mixer);
    mixer = NULL;
    
    MIX_Quit();
}

// --- LECTURE ---

/**
 * @brief Joue un effet sonore ponctuel.
 * @param type Identifiant du son.
 */
void audio_play_sound(SoundType type) {
    MIX_Audio *a = NULL;
    switch(type) {
        case SOUND_SHOOT_PLAYER:   a = snd_shoot_player; break;
        case SOUND_SHOOT_ALIEN:    a = snd_shoot_alien; break;
        case SOUND_SHOOT_BOSS:     a = snd_shoot_boss; break;
        case SOUND_ALIEN_DEAD:     a = snd_alien_dead; break;
        case SOUND_PLAYER_DEAD:    a = snd_player_dead; break;
        case SOUND_BOSS_DEAD:      a = snd_boss_dead; break;
        case SOUND_LEVEL_COMPLETE: a = snd_level_complete; break;
        case SOUND_GAME_OVER:      a = snd_game_over; break;
        case SOUND_NUKE_SPAWN:     a = snd_nuke_spawn; break;
        case SOUND_NUKE_EXPLOSION: a = snd_nuke_explosion; break;
        case SOUND_PICKUP_LIFE:    a = snd_life; break;
        case SOUND_PICKUP_SHIELD:  a = snd_shield; break;
        case SOUND_PICKUP_RAPID:   a = snd_rapid; break;
        case SOUND_PICKUP_MULTI:   a = snd_multi; break;
        case SOUND_PICKUP_REPAIR:  a = snd_repair; break;
        case SOUND_PICKUP_SPEED:   a = snd_speed; break;
        case SOUND_MENU_MOVE:      a = snd_menu_move; break;   
        case SOUND_MENU_SELECT:    a = snd_menu_select; break; 
        case SOUND_ALIEN_MOVE:     a = snd_alien_move; break;
        default: break;
    }
    if (a && mixer) MIX_PlayAudio(mixer, a);
}

/**
 * @brief Gère la lecture et le bouclage de la musique.
 * @param type Identifiant de la piste.
 */
void audio_play_music(MusicType type) {
    uint64_t current_time = SDL_GetTicks();

    if (type == MUSIC_NONE) {
        if (current_music_type != MUSIC_NONE && mixer) MIX_StopAllTracks(mixer); 
        current_music_type = MUSIC_NONE;
        return;
    }

    if (current_music_type != type) {
        if (mixer) MIX_StopAllTracks(mixer); 
        current_music_type = type;
        last_music_start_time = current_time;
        
        if (mixer) {
            if (type == MUSIC_BACKGROUND && music_bg) MIX_PlayAudio(mixer, music_bg);
            else if (type == MUSIC_BOSS && music_boss) MIX_PlayAudio(mixer, music_boss);
            else if (type == MUSIC_MENU && music_menu) MIX_PlayAudio(mixer, music_menu);
            else if (type == MUSIC_CINEMATIC && music_cinematic) MIX_PlayAudio(mixer, music_cinematic);
        }
    } 
    else {
        if (type == MUSIC_CINEMATIC) return; 

        uint64_t elapsed = current_time - last_music_start_time;
        uint64_t duration = BG_MUSIC_DURATION_MS; 
        if (type == MUSIC_BOSS) duration = BOSS_MUSIC_DURATION_MS;
        else if (type == MUSIC_MENU) duration = MENU_MUSIC_DURATION_MS;

        if (elapsed > duration && mixer) {
            MIX_StopAllTracks(mixer); 
            if (type == MUSIC_BOSS && music_boss) MIX_PlayAudio(mixer, music_boss);
            else if (type == MUSIC_BACKGROUND && music_bg) MIX_PlayAudio(mixer, music_bg);
            else if (type == MUSIC_MENU && music_menu) MIX_PlayAudio(mixer, music_menu);
            last_music_start_time = current_time;
        }
    }
}