/**
 * @file adventure.c
 * @brief Gestion du mode Aventure (Campagne, Niveaux, Boss, Cinématiques).
 * Contient la logique de progression, la configuration des vagues d'ennemis
 * et les scripts comportementaux des Boss.
 */

#include "model.h"
#include "audio.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "utils.h"
#include "adventure.h"

// ============================================================
// CONFIGURATION DES NIVEAUX
// ============================================================

/** * @brief Configuration statique de tous les niveaux du mode aventure.
 * Tableau constant définissant les paramètres de chaque niveau :
 * - Numéro, Monde (Thème), Boss (Oui/Non), Type de Boss
 * - Capacités du Boss (Flags)
 * - Grille d'ennemis (Lignes, Colonnes)
 * - Multiplicateurs de difficulté (Vitesse, Cadence de tir, Score, Drop rate)
 */
static const AdventureLevel LEVEL_CONFIGS[MAX_ADVENTURE_LEVELS] = {
    // MONDE 1 : TERRE (Boss: Commandant)
    // Nv 1 : Intro facile
    {1, WORLD_EARTH, false, BOSS_COMMANDER, 0, 3, 8, 0.8f, 0.6f, 1, 1.0f},
    // Nv 2 : Plus d'ennemis
    {2, WORLD_EARTH, false, BOSS_COMMANDER, 0, 4, 9, 1.0f, 0.8f, 1, 1.0f},
    // Nv 3 : BOSS (Tir Rapide)
    {3, WORLD_EARTH, true, BOSS_COMMANDER, BOSS_ABILITY_RAPID_FIRE, 0, 0, 1.0f, 1.0f, 2, 1.2f},
    
    // MONDE 2 : LUNE (Boss: Extracteur)
    {4, WORLD_MOON, false, BOSS_EXTRACTOR, 0, 4, 10, 1.1f, 1.0f, 2, 1.1f},
    {5, WORLD_MOON, false, BOSS_EXTRACTOR, 0, 5, 10, 1.2f, 1.2f, 2, 1.1f},
    // Nv 6 : BOSS (Bouclier)
    {6, WORLD_MOON, true, BOSS_EXTRACTOR, BOSS_ABILITY_SHIELD, 0, 0, 1.1f, 1.0f, 3, 1.3f},
    
    // MONDE 3 : ASTEROIDES (Boss: Destroyer)
    {7, WORLD_ASTEROID, false, BOSS_DESTROYER, 0, 5, 11, 1.3f, 1.3f, 3, 1.2f},
    {8, WORLD_ASTEROID, false, BOSS_DESTROYER, 0, 5, 12, 1.4f, 1.5f, 3, 1.2f},
    // Nv 9 : BOSS (Tir Rapide + Téléportation)
    {9, WORLD_ASTEROID, true, BOSS_DESTROYER, BOSS_ABILITY_RAPID_FIRE | BOSS_ABILITY_TELEPORT, 0, 0, 1.4f, 1.2f, 4, 1.4f},
    
    // MONDE 4 : PORTAIL (Boss: Gardien)
    {10, WORLD_PORTAL, false, BOSS_GUARDIAN, 0, 6, 12, 1.5f, 1.6f, 4, 1.3f},
    {11, WORLD_PORTAL, false, BOSS_GUARDIAN, 0, 6, 13, 1.6f, 1.8f, 4, 1.3f},
    // Nv 12 : BOSS (Invocation Sbires + Bouclier)
    {12, WORLD_PORTAL, true, BOSS_GUARDIAN, BOSS_ABILITY_SUMMON | BOSS_ABILITY_SHIELD, 0, 0, 1.5f, 1.3f, 5, 1.5f},
    
    // MONDE 5 : VIDE (Boss: Empereur)
    {13, WORLD_VOID, false, BOSS_EMPEROR, 0, 6, 13, 1.7f, 2.0f, 5, 1.4f},
    {14, WORLD_VOID, false, BOSS_EMPEROR, 0, 6, 13, 1.8f, 2.2f, 5, 1.4f},
    // Nv 15 : BOSS FINAL (Toutes capacités)
    {15, WORLD_VOID, true, BOSS_EMPEROR, BOSS_ABILITY_RAPID_FIRE | BOSS_ABILITY_SHIELD | BOSS_ABILITY_TELEPORT | BOSS_ABILITY_LASER, 0, 0, 1.6f, 1.5f, 10, 2.0f}
};

// === NOMS ET COULEURS ===

/** @brief Noms des mondes affichés lors des transitions. */
static const char* WORLD_NAMES[] = {
    "DEFENSE TERRESTRE",
    "BATAILLE LUNAIRE",
    "CHAMP D'ASTEROIDES",
    "PORTAIL GALACTIQUE",
    "L'AFFRONTEMENT FINAL"
};

/** @brief Noms des boss affichés dans l'interface HUD. */
static const char* BOSS_NAMES[] = {
    "CMDR D'ESCADRE",
    "EXTRACTEUR TITANESQUE",
    "DESTROYER LOURD",
    "GARDIEN DU PORTAIL",
    "EMPEREUR SUPREME"
};

/** @brief Palette de couleurs d'ambiance (RGB) pour chaque monde. */
static const int WORLD_COLORS[WORLDS_COUNT][3] = {
    {0, 10, 30},    // Terre (Bleu nuit)
    {5, 5, 10},     // Lune (Gris)
    {30, 20, 10},   // Astéroïde (Marron)
    {10, 0, 30},    // Portail (Violet)
    {5, 0, 0}       // Vide (Rouge sang)
};

// === SYSTÈME DE CINÉMATIQUES ===

/** @brief État interne de la cinématique en cours de lecture. */
static SpaceCinematic current_cinematic = {0};

// Prototypes des fonctions internes (private)
static void cinematic_init(CinematicType type);
static void cinematic_update(void);
static bool cinematic_is_active(void);
static void cinematic_get_render_data(SpaceCinematic *out);

// ============================================================
// CINÉMATIQUES
// ============================================================

/**
 * @brief Initialise les paramètres d'une cinématique spécifique.
 * Configure le texte, le zoom initial, la densité de particules et l'échelle des planètes.
 * @param type L'identifiant de la scène à jouer (Intro, Transition, Fin).
 */
static void cinematic_init(CinematicType type) {
    // Réinitialisation complète de la structure
    memset(&current_cinematic, 0, sizeof(SpaceCinematic));
    current_cinematic.active = true;
    current_cinematic.type = (int)type;
    current_cinematic.frame = 0;
    current_cinematic.max_frames = 420; // Durée standard (~7 secondes à 60 FPS)
    current_cinematic.progress = 0.0f;
    
    switch(type) {
        case CINEMATIC_OPENING:
            strcpy(current_cinematic.title, "L INVASION");
            strcpy(current_cinematic.subtitle, "Les aliens arrivent en masse vers la Terre");
            current_cinematic.camera_zoom = 1.5f;
            current_cinematic.planet_scale = 1.2f;
            current_cinematic.particle_density = 3.0f;
            break;
            
        case CINEMATIC_TO_MOON:
            strcpy(current_cinematic.title, "BATAILLE LUNAIRE");
            strcpy(current_cinematic.subtitle, "Une base alien detectee sur la face cachee,   allons la detruire");
            current_cinematic.camera_zoom = 1.0f;
            current_cinematic.planet_scale = 0.8f;
            current_cinematic.particle_density = 0.5f;
            break;
            
        case CINEMATIC_TO_ASTEROID:
            strcpy(current_cinematic.title, "CHAMP D ASTEROIDES");
            strcpy(current_cinematic.subtitle, "Leur source d energie detectee dans ce champ d asteroides  Sabotage requis");
            current_cinematic.camera_zoom = 0.8f;
            current_cinematic.planet_scale = 0.3f;
            current_cinematic.particle_density = 2.0f;
            break;
            
        case CINEMATIC_TO_PORTAL:
            strcpy(current_cinematic.title, "PORTAIL GALACTIQUE");
            strcpy(current_cinematic.subtitle, "Signal detecte   Ils viennent d une autre galaxie  Suivons les");
            current_cinematic.camera_zoom = 2.0f;
            current_cinematic.planet_scale = 1.5f;
            current_cinematic.particle_density = 3.0f;
            break;
            
        case CINEMATIC_TO_VOID:
            strcpy(current_cinematic.title, "LA BATAILLE FINALE ");
            strcpy(current_cinematic.subtitle, "Le portail est ferme  Leur chef nous attend pour l affrontement final");
            current_cinematic.camera_zoom = 0.5f;
            current_cinematic.planet_scale = 0.0f;
            current_cinematic.particle_density = 0.2f;
            current_cinematic.warp_effect = 1.0f; // Effet visuel de distorsion
            break;
            
        case CINEMATIC_VICTORY:
            strcpy(current_cinematic.title, "VICTOIRE");
            strcpy(current_cinematic.subtitle, "La Terre est sauvee");
            current_cinematic.camera_zoom = 1.0f;
            current_cinematic.planet_scale = 1.2f;
            current_cinematic.particle_density = 5.0f;
            current_cinematic.max_frames = 600; // Plus long pour la victoire
            break;
            
        default: 
            current_cinematic.active = false; 
            break;
    }
}

/**
 * @brief Met à jour l'état de la cinématique (Appelée à chaque frame).
 * Calcule l'interpolation des valeurs (zoom, position, alpha) basée sur des courbes d'animation.
 */
static void cinematic_update(void) {
    if (!current_cinematic.active) return;
    
    current_cinematic.frame++;
    // Calcul de la progression normalisée (0.0 à 1.0)
    current_cinematic.progress = (float)current_cinematic.frame / (float)current_cinematic.max_frames;
    
    // --- Phases d'animation ---
    // Phase 1 : Entrée (0% à 30%)
    float phase1 = current_cinematic.progress * 3.33f;
    if (phase1 > 1.0f) phase1 = 1.0f;
    
    // Phase 2 : Action principale (30% à 70%)
    float phase2 = (current_cinematic.progress - 0.3f) * 2.5f;
    if (phase2 < 0.0f) phase2 = 0.0f;
    if (phase2 > 1.0f) phase2 = 1.0f;
    
    // Phase 3 : Sortie (70% à 100%)
    float phase3 = (current_cinematic.progress - 0.7f) * 3.33f;
    if (phase3 < 0.0f) phase3 = 0.0f;
    
    // Mise à jour spécifique selon le type de scène
    switch(current_cinematic.type) {
        case CINEMATIC_OPENING:
            // Zoom arrière progressif et descente vers la planète
            current_cinematic.camera_zoom = 1.5f - phase2 * 0.5f;
            current_cinematic.planet_x = 0;
            current_cinematic.planet_y = -50.0f + phase2 * 50.0f;
            current_cinematic.particle_density = 3.0f + phase2 * 5.0f;
            current_cinematic.planet_rotation = 5.0f + current_cinematic.frame * 0.005f;
            break;
            
        case CINEMATIC_TO_MOON:
            // Zoom avant vers la lune
            current_cinematic.camera_zoom = 1.0f + phase2 * 1.5f;
            current_cinematic.planet_x = -20.0f + phase2 * 40.0f;
            current_cinematic.planet_y = 20.0f;
            current_cinematic.planet_rotation = current_cinematic.frame * 0.01f;
            // Fondu du texte pour révéler la scène
            if (phase2 > 0.5f) current_cinematic.text_alpha -= 10;
            break;
            
        case CINEMATIC_TO_ASTEROID:
            // Effet de vitesse (Warp)
            current_cinematic.camera_zoom = 1.0f - phase2 * 0.1f;
            current_cinematic.warp_effect = phase2 * 1.5f;
            current_cinematic.planet_rotation = 0;
            break;
            
        case CINEMATIC_TO_PORTAL:
            // Rotation de la caméra (Vrille) et zoom dans le portail
            current_cinematic.camera_zoom = 2.0f - phase2 * 1.5f;
            current_cinematic.camera_rotation = phase2 * 360.0f;
            current_cinematic.planet_rotation = phase2 * 180.0f;
            current_cinematic.planet_scale = 0.5f + phase2 * 2.0f;
            current_cinematic.particle_density = 3.0f + phase2 * 5.0f;
            break;
            
        case CINEMATIC_TO_VOID:
            // Effet psychédélique pour la dimension finale
            current_cinematic.warp_effect = phase2 * 5.0f;
            // Zoom pulsatile (Sinus)
            current_cinematic.camera_zoom = 0.5f + sin(phase2 * 6.28f * 3.0f) * 0.3f;
            current_cinematic.camera_rotation = phase2 * 720.0f;
            current_cinematic.particle_density = 0.2f - phase2 * 0.15f;
            // Mouvement orbital
            current_cinematic.planet_x = sin(phase2 * 12.56f) * 50.0f;
            current_cinematic.planet_y = cos(phase2 * 12.56f) * 50.0f;
            break;

        case CINEMATIC_VICTORY:
            // Planète Terre qui remonte sereinement
            current_cinematic.camera_zoom = 1.0f;
            if (current_cinematic.progress > 0.5f) {
                float earth_anim = (current_cinematic.progress - 0.5f) / 0.5f;
                current_cinematic.planet_y = 100.0f - earth_anim * 20.0f;
                float rot_offset = 3.8f - ((float)current_cinematic.max_frames / 2.0f) * 0.005f;
                current_cinematic.planet_rotation = rot_offset + current_cinematic.frame * 0.005f;
            }
            break;
            
        default:
            break;
    }
    
    // Gestion de la transparence du texte (Fade In -> Hold -> Fade Out)
    if (current_cinematic.progress < 0.15f) {
        current_cinematic.text_alpha = (int)(phase1 * 255.0f * 6.66f);
    } else if (current_cinematic.progress > 0.85f) {
        current_cinematic.text_alpha = (int)((1.0f - phase3) * 255.0f);
    } else {
        current_cinematic.text_alpha = 255;
    }
    
    // Fin de la cinématique
    if (current_cinematic.frame >= current_cinematic.max_frames) {
        current_cinematic.active = false;
    }
}



/**
 * @brief Vérifie si une cinématique est en cours de lecture.
 * @return true si une cinématique est active, false sinon.
 */
static bool cinematic_is_active(void) {
    return current_cinematic.active;
}

/**
 * @brief Récupère les données de rendu de la cinématique en cours.
 * Copie l'état interne de la cinématique vers la structure de sortie.
 * @param out Pointeur vers la structure SpaceCinematic à remplir.
 */
static void cinematic_get_render_data(SpaceCinematic *out) {
    if (out) {
        *out = current_cinematic;
    }
}

// ============================================================
// INITIALISATION
// ============================================================

/**
 * @brief Initialise le mode aventure.
 * Remet à zéro l'état du mode aventure et tente de charger une progression existante.
 * Si aucune sauvegarde n'est trouvée ou si elle est corrompue, une nouvelle partie est créée.
 * @param adv Pointeur vers la structure AdventureMode à initialiser.
 */
void adventure_init(AdventureMode *adv) {
    if (!adv) return;
    
    // Reset complet de la mémoire
    memset(adv, 0, sizeof(AdventureMode));
    adv->enabled = false;
    adv->current_world = WORLD_EARTH;
    
    // Tentative de chargement de la sauvegarde
    adventure_load_progress(&adv->progress);
    
    // Vérification et correction des valeurs chargées (Robustesse)
    if (adv->progress.current_level < 1) {
        adv->progress.current_level = 1;
    }
    if (adv->progress.current_level > MAX_ADVENTURE_LEVELS) {
        adv->progress.current_level = MAX_ADVENTURE_LEVELS;
    }
    if (adv->progress.highest_level_reached < 1) {
        adv->progress.highest_level_reached = 1;
    }
    
    // Initialisation du Boss par défaut (inactif)
    adv->boss.base.alive = false;
    adv->boss.base.active = false;
    adv->boss.type = BOSS_COMMANDER;
}

/**
 * @brief Charge la progression du joueur depuis un fichier binaire.
 * Lit le fichier 'assets/adventure_progress.dat'.
 * Si le fichier n'existe pas ou est illisible, initialise des valeurs par défaut.
 * @param progress Pointeur vers la structure AdventureProgress où stocker les données chargées.
 */
void adventure_load_progress(AdventureProgress *progress) {
    if (!progress) return;
    
    FILE *f = fopen("assets/adventure_progress.dat", "rb");
    if (!f) {
        // Pas de sauvegarde trouvée : Initialisation d'une nouvelle partie
        memset(progress, 0, sizeof(AdventureProgress));
        progress->current_level = 1;
        progress->highest_level_reached = 1;
        progress->score = 0;
        progress->lives = 3;
        printf("Nouvelle partie créée (pas de sauvegarde trouvée)\n");
        return;
    }
    
    // Lecture des données brutes
    size_t read = fread(progress, sizeof(AdventureProgress), 1, f);
    
    if (read != 1) {
        // Erreur de lecture : Fichier corrompu
        fprintf(stderr, "Fichier de sauvegarde corrompu, réinitialisation...\n");
        fclose(f);  
        
        memset(progress, 0, sizeof(AdventureProgress));
        progress->current_level = 1;
        progress->highest_level_reached = 1;
        return;
    }
    
    fclose(f);
    
    // Validation post-chargement
    if (progress->current_level < 1 || progress->current_level > MAX_ADVENTURE_LEVELS) {
        fprintf(stderr, "Niveau invalide dans la sauvegarde (%d), correction à 1\n", 
                progress->current_level);
        progress->current_level = 1;
    }
}

/**
 * @brief Sauvegarde la progression actuelle dans un fichier binaire.
 * Écrit l'état complet dans 'assets/adventure_progress.dat'.
 * @param progress Pointeur vers la structure AdventureProgress contenant les données à sauvegarder.
 */
void adventure_save_progress(const AdventureProgress *progress) {
    if (!progress) return;
    
    FILE *f = fopen("assets/adventure_progress.dat", "wb");
    if (!f) {
        fprintf(stderr, "Impossible d'ouvrir le fichier de sauvegarde\n");
        return;
    }
    
    size_t written = fwrite(progress, sizeof(AdventureProgress), 1, f);
    
    if (written != 1) {
        fprintf(stderr, "Erreur lors de l'écriture de la sauvegarde\n");
    }
    
    fclose(f);
}

// ============================================================
// GESTION DES NIVEAUX
// ============================================================

/**
 * @brief Récupère la configuration statique d'un niveau donné.
 * @param level Le numéro du niveau (1-based index).
 * @return Pointeur constant vers la structure AdventureLevel correspondante, ou NULL si invalide.
 */
const AdventureLevel* adventure_get_level_config(int level) {
    if (level < 1 || level > MAX_ADVENTURE_LEVELS) return NULL;
    return &LEVEL_CONFIGS[level - 1];
}

/**
 * @brief Détermine le monde (thème visuel) associé à un niveau.
 * @param level Le numéro du niveau.
 * @return Le thème WorldTheme (Terre, Lune, etc.).
 */
WorldTheme adventure_get_world_for_level(int level) {
    if (level < 1) return WORLD_EARTH;
    if (level > MAX_ADVENTURE_LEVELS) return WORLD_VOID;
    return LEVEL_CONFIGS[level - 1].world;
}

/**
 * @brief Vérifie si un niveau est un niveau de Boss.
 * Dans cette configuration, chaque 3ème niveau est un Boss.
 * @param level Le numéro du niveau.
 * @return true si c'est un boss, false sinon.
 */
bool adventure_is_boss_level(int level) {
    return (level % 3 == 0 && level <= MAX_ADVENTURE_LEVELS);
}

/**
 * @brief Prépare le modèle de jeu pour démarrer un niveau spécifique du mode Aventure.
 * Cette fonction configure tout : joueur, ennemis, boss, décors, bonus.
 * C'est le point d'entrée principal pour lancer un niveau.
 * @param model Pointeur vers le modèle de jeu global.
 * @param level Le numéro du niveau à charger (1-15).
 */
void adventure_start_level(GameModel *model, int level) {
    // Vérification des bornes
    if (!model || level < 1 || level > MAX_ADVENTURE_LEVELS) return;

    memset(&current_cinematic, 0, sizeof(SpaceCinematic));
    
    const AdventureLevel *config = adventure_get_level_config(level);
    if (!config) {
        return;
    }

    if (config->level_number != level) {
        return; // Sécurité incohérence config
    }

    // 1. Mise à jour de l'état global Aventure
    model->adventure->enabled = true;
    model->adventure->progress.current_level = level;
    model->adventure->current_level_config = *config;
    model->adventure->current_world = config->world;
    model->level = level;
    
    model->adventure->level_transition_timer = 0;
    
    // 2. Réinitialisation et placement du Joueur 1
    float spawn_y = GAME_HEIGHT - 3.0f;
    model->player.pos.x = (GAME_WIDTH / 2) - 5;
    model->player.pos.y = spawn_y;
    
    // Reset des vies au tout début de l'aventure
    if (level == 1) {
        model->player.lives = model->difficulty_settings.player_starting_lives;
    }
    
    // Reset des bonus actifs
    model->player.has_shield = false;
    model->player.has_rapid_fire = false;
    model->player.has_multi_shot = false;
    model->player.has_speed_boost = false;
    
    // 3. Gestion du Joueur 2 (Coop)
    if (model->num_players >= 2) {
        // Réanimation du J2 au début ou s'il était mort
        if (level == 1 || model->player2.lives <= 0) {
            model->player2.lives = model->difficulty_settings.player_starting_lives;
        }
        model->player2.pos.x = (GAME_WIDTH / 2) + 5;
        model->player2.pos.y = spawn_y;
        
        model->player2.has_shield = false;
        model->player2.has_rapid_fire = false;
        model->player2.has_multi_shot = false;
        model->player2.has_speed_boost = false;
    }
    
    // 4. Initialisation des Boucliers 
    float shield_y = GAME_HEIGHT - 8.0f;
    float shield_spacing = GAME_WIDTH / (NUM_SHIELDS + 1.0f);
    for (int s = 0; s < NUM_SHIELDS; s++) {
        model->shields[s].pos.x = shield_spacing * (s + 1) - (SHIELD_WIDTH / 2.0f);
        model->shields[s].pos.y = shield_y;

        for (int y = 0; y < SHIELD_HEIGHT; y++) {
            for (int x = 0; x < SHIELD_WIDTH; x++) {
                bool is_empty = false;

                if (y == 0 && (x < 2 || x >= SHIELD_WIDTH - 2)) is_empty = true;
                if (y == 1 && (x < 1 || x >= SHIELD_WIDTH - 1)) is_empty = true;

                if (y >= SHIELD_HEIGHT - 2) {
                    if (x >= 3 && x < SHIELD_WIDTH - 3) {
                        is_empty = true;
                    }
                }

                if (is_empty) {
                    model->shields[s].health[y][x] = 0;
                } else {
                    model->shields[s].health[y][x] = SHIELD_HEALTH;
                }
            }
        }
    }
    
    // 5. Gestion de la transition visuelle (si changement de monde)
    if (level > 1) {
        WorldTheme prev_world = adventure_get_world_for_level(level - 1);
        if (prev_world != config->world) {
            adventure_start_transition(model, config->world);
        }
    }
    
    // 6. Configuration des Ennemis (Boss ou Vague classique)
    if (config->is_boss_level) {
        // --- Configuration Boss ---
        model->state = GAME_BOSS_FIGHT;
        adventure_boss_init(&model->adventure->boss, config->boss_type, level);
        
        // Ajustement des PV du boss selon la difficulté globale
        float hp_mult = (float)model->difficulty_settings.boss_health_mult / 100.0f;
        model->adventure->boss.base.health = (int)(model->adventure->boss.base.health * hp_mult);
        model->adventure->boss.base.max_health = model->adventure->boss.base.health;

        // Copie vers le modèle principal pour compatibilité vue
        model->boss = model->adventure->boss.base;
        model->boss.active = true;
        model->boss.alive = true;
        
        // Pas d'ennemis normaux pendant un boss (sauf invocations)
        model->enemies_alive = 0;
        for(int r=0; r<ENEMY_ROWS; r++) 
            for(int c=0; c<ENEMY_COLS; c++) 
                model->enemies[r][c].alive = false;
    } else {
        // --- Configuration Vague Classique ---
        model->state = GAME_RUNNING;
        model->boss.alive = false;
        model->boss.active = false;
        
        model->enemies_alive = 0;
        // Centrage du bloc d'ennemis
        float total_width = (config->enemy_cols - 1) * ENEMY_SPACING_X;
        float start_x = (GAME_WIDTH - total_width) / 2.0f;
        
        for (int r = 0; r < ENEMY_ROWS; r++) {
            for (int c = 0; c < ENEMY_COLS; c++) {
                if (r < config->enemy_rows && c < config->enemy_cols) {
                    // Types d'ennemis par rangée (3=bas, 2=milieu, 1=haut)
                    EnemyType type = ENEMY_TYPE_1;
                    if (r >= 1 && r < 3) type = ENEMY_TYPE_2;
                    if (r >= 3) type = ENEMY_TYPE_3;
                    
                    model->enemies[r][c].pos.x = start_x + c * ENEMY_SPACING_X;
                    model->enemies[r][c].pos.y = ENEMY_START_Y + r * ENEMY_SPACING_Y;
                    model->enemies[r][c].alive = true;
                    model->enemies[r][c].type = type;
                    model->enemies[r][c].animation_frame = 0;
                    model->enemies_alive++;
                } else {
                    model->enemies[r][c].alive = false;
                }
            }
        }
        
        // Paramètres de mouvement de groupe
        model->enemy_speed = config->enemy_speed_mult * model->difficulty_settings.enemy_speed_mult;
        model->enemy_direction = 1;
        model->enemy_should_descend = false;
    }
    
    // 7. Nettoyage final (Projectiles, Explosions, Particules)
    for (int i = 0; i < MAX_PROJECTILES; i++) model->projectiles[i].active = false;
    for (int i = 0; i < MAX_POWERUPS; i++) model->powerups[i].active = false;
    for (int i = 0; i < MAX_EXPLOSIONS; i++) model->explosions[i].active = false;
    for (int i = 0; i < MAX_PARTICLES; i++) model->particles[i].active = false;
}

/**
 * @brief Gère la fin d'un niveau réussi.
 * Met à jour la progression, sauvegarde et déclenche la transition vers le niveau suivant.
 * @param model Le modèle du jeu.
 */
void adventure_complete_level(GameModel *model) {
    if (!model || !model->adventure->enabled) return;
    
    int level = model->adventure->progress.current_level;
    
    // Marquer le niveau comme complété
    model->adventure->progress.level_completed[level - 1] = true;
    
    // Mettre à jour le record de niveau atteint
    if (level > model->adventure->progress.highest_level_reached) {
        model->adventure->progress.highest_level_reached = level;
    }
    
    // Nettoyage visuel immédiat
    for (int i = 0; i < MAX_PROJECTILES; i++) model->projectiles[i].active = false;
    for (int i = 0; i < MAX_EXPLOSIONS; i++) model->explosions[i].active = false;
    for (int i = 0; i < MAX_PARTICLES; i++) model->particles[i].active = false;
    
    // Cas : Fin du jeu (Victoire finale)
    if (level >= MAX_ADVENTURE_LEVELS) {
        cinematic_init(CINEMATIC_VICTORY);
        model->adventure->progress.game_completed = true;
        adventure_save_progress(&model->adventure->progress);
        model->adventure->next_level = -1; // -1 indique l'écran de fin
        return;
    }
    
    // Cas : Passage au niveau suivant
    if (level < MAX_ADVENTURE_LEVELS) {
        bool is_world_transition = false;
        CinematicType cinematic_type = CINEMATIC_NONE;
        
        // Déclenche une cinématique si on change de monde (tous les 3 niveaux)
        if (level == 3) {
            is_world_transition = true;
            cinematic_type = CINEMATIC_TO_MOON;
        } else if (level == 6) {
            is_world_transition = true;
            cinematic_type = CINEMATIC_TO_ASTEROID;
        } else if (level == 9) {
            is_world_transition = true;
            cinematic_type = CINEMATIC_TO_PORTAL;
        } else if (level == 12) {
            is_world_transition = true;
            cinematic_type = CINEMATIC_TO_VOID;
        }
        
        if (is_world_transition) {
            cinematic_init(cinematic_type);
            model->adventure->level_transition_timer = 0; // La cinématique gère le temps
        } else {
            model->adventure->level_transition_timer = 60; // Petit délai avant le niveau suivant
        }
        
        model->adventure->next_level = level + 1;
    }
    
    // Sauvegarde automatique
    adventure_save_progress(&model->adventure->progress);
}


// ============================================================
// BOSS - FONCTIONS UTILITAIRES
// ============================================================

/**
 * @brief Gère le déplacement basique d'un boss (Aller-retour horizontal).
 * Le boss rebondit automatiquement sur les bords de l'écran.
 * @param boss Pointeur vers la structure de base du boss.
 * @param speed Vitesse de déplacement.
 */
static void boss_common_movement(Boss *boss, float speed) {
    boss->pos.x += boss->direction * speed;
    
    // Rebond sur les bords (Gauche / Droite)
    if (boss->pos.x <= 2 || boss->pos.x >= GAME_WIDTH - BOSS_WIDTH - 2) {
        boss->direction *= -1;
    }
}

/**
 * @brief Tire un projectile unique depuis le boss.
 * Recherche un slot libre dans le tableau de projectiles du modèle.
 * @param model Le modèle du jeu.
 * @param shoot_x Position X de départ du tir.
 * @param shoot_y Position Y de départ du tir.
 */
static void boss_simple_shoot(GameModel *model, float shoot_x, float shoot_y) {
    for (int p = 0; p < MAX_PROJECTILES; p++) {
        if (!model->projectiles[p].active) {
            model->projectiles[p].active = true;
            model->projectiles[p].pos.x = shoot_x;
            model->projectiles[p].pos.y = shoot_y;
            model->projectiles[p].from_player = false;
            model->projectiles[p].from_boss = true;
            break;
        }
    }
}

/**
 * @brief Tire une rafale de plusieurs projectiles en éventail.
 * @param model Le modèle du jeu.
 * @param center_x Position X centrale de la rafale.
 * @param center_y Position Y de départ.
 * @param count Nombre de projectiles à tirer.
 */
static void boss_multi_shoot(GameModel *model, float center_x, float center_y, int count) {
    for (int i = 0; i < count; i++) {
        // Calcule le décalage pour centrer la rafale
        float offset = (i - count/2) * 2.0f;
        boss_simple_shoot(model, center_x + offset, center_y);
    }
}

// ============================================================
// BOSS 1 : COMMANDER (TERRE)
// ============================================================

/**
 * @brief IA du Boss "Commander".
 * Comportement simple : déplacement latéral et tir régulier.
 * @param model Modèle du jeu.
 * @param current_time Temps actuel.
 */
static void boss_commander_update(GameModel *model, uint64_t current_time) {
    AdventureBoss *boss = &model->adventure->boss;
    
    // Mouvement standard
    boss_common_movement(&boss->base, 0.8f);
    
    // Cadence de tir selon capacité
    uint64_t fire_rate = (boss->abilities & BOSS_ABILITY_RAPID_FIRE) ? 800 : 1500;
    
    if (current_time - boss->base.last_shot_time > fire_rate) {
        boss->base.last_shot_time = current_time;
        
        float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
        float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
        
        boss_simple_shoot(model, shoot_x, shoot_y);
        model->events.shoot_boss = true;
    }
    
    // Mise à jour de l'état public
    model->boss = boss->base;
}

// ============================================================
// BOSS 2 : EXTRACTOR (LUNE)
// ============================================================

/**
 * @brief IA du Boss "Extractor".
 * Comportement : Mouvement flottant, bouclier temporaire.
 * @param model Le modèle du jeu.
 * @param current_time Temps actuel en millisecondes.
 */
static void boss_extractor_update(GameModel *model, uint64_t current_time) {
    AdventureBoss *boss = &model->adventure->boss;
    
    boss_common_movement(&boss->base, 0.5f);
    
    // Mouvement vertical oscillant (Lévitation)
    float float_y = sin(current_time * 0.002f) * 2.0f;
    boss->base.pos.y = 5.0f + float_y;
    
    // Gestion du Bouclier (Actif 3s / Inactif 3s)
    if (boss->abilities & BOSS_ABILITY_SHIELD) {
        uint64_t cycle = current_time % 6000;
        boss->shield_active = (cycle < 3000);
    }
    
    // Tir principal (Triple tir)
    if (current_time - boss->base.last_shot_time > 1200) {
        boss->base.last_shot_time = current_time;
        
        float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
        float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
        
        boss_multi_shoot(model, shoot_x, shoot_y, 3);
        model->events.shoot_boss = true;
    }
    
    
    model->boss = boss->base;
}

// ============================================================
// BOSS 3 : DESTROYER (ASTEROIDES)
// ============================================================

/**
 * @brief IA du Boss "Destroyer".
 * Comportement agressif : Déplacement rapide et téléportation.
 * @param model Le modèle du jeu.
 * @param current_time Temps actuel en millisecondes.
 */
static void boss_destroyer_update(GameModel *model, uint64_t current_time) {
    AdventureBoss *boss = &model->adventure->boss;
    
    boss_common_movement(&boss->base, 2.0f); // Très rapide
    
    // Téléportation aléatoire (toutes les 3s)
    if (boss->abilities & BOSS_ABILITY_TELEPORT) {
        if (current_time - boss->last_teleport > 3000) {
            boss->base.pos.x = 5.0f + (rand() % (int)(GAME_WIDTH - BOSS_WIDTH - 10));
            boss->base.pos.y = 3.0f + (rand() % 5); // Change aussi de hauteur
            boss->last_teleport = current_time;
            
            // Effet de particules à l'arrivée de la téléportation
            model_spawn_particles(model, boss->base.pos.x + BOSS_WIDTH/2, 
                                 boss->base.pos.y + BOSS_HEIGHT/2, 20, 255, 0, 255);
        }
    }
    
    uint64_t fire_rate = (boss->abilities & BOSS_ABILITY_RAPID_FIRE) ? 600 : 1200;
    
    if (current_time - boss->base.last_shot_time > fire_rate) {
        boss->base.last_shot_time = current_time;
        
        float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
        float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
        
        boss_simple_shoot(model, shoot_x, shoot_y);
        model->events.shoot_boss = true;
    }
    
    model->boss = boss->base;
}

// ============================================================
// BOSS 4 : GUARDIAN (PORTAIL)
// ============================================================

/**
 * @brief IA du Boss "Guardian".
 * Comportement défensif : Mouvement lent, invoque des sbires orbitaux.
 * @param model Le modèle du jeu.
 * @param current_time Temps actuel en millisecondes.
 */
static void boss_guardian_update(GameModel *model, uint64_t current_time) {
    AdventureBoss *boss = &model->adventure->boss;
    
    boss_common_movement(&boss->base, 0.3f); // Lent
    
    // Bouclier longue durée (4s actif / 4s inactif)
    if (boss->abilities & BOSS_ABILITY_SHIELD) {
        uint64_t cycle = current_time % 8000;
        boss->shield_active = (cycle < 4000);
    }
    
    // Invocation de sbire (Minion)
    if ((boss->abilities & BOSS_ABILITY_SUMMON) && !boss->minion_alive[0]) {
        if (boss->timer_ability <= 0) {
            boss->minion_alive[0] = true;
            boss->minion_health[0] = 10;
            boss->active_minions = 1;
            boss->timer_ability = 300; // Cooldown (frames) après mort du sbire
        }
    }
    
    if (boss->timer_ability > 0) boss->timer_ability--;
    
    // Gestion du sbire actif (Mouvement Orbital)
    if (boss->minion_alive[0]) {
        float center_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
        float center_y = boss->base.pos.y + BOSS_HEIGHT / 2.0f;
        
        float radius_x = 9.0f; 
        float radius_y = 3.5f; 
        
        // Le sbire tourne plus vite si le boss est blessé (< 50% HP)
        float health_pct = (float)boss->base.health / (float)boss->base.max_health;
        float speed = (health_pct > 0.5f) ? 0.004f : 0.012f;
        float angle = current_time * speed;
        
        // Calcul position orbitale
        boss->minion_positions[0].x = center_x + cosf(angle) * radius_x - 1.0f;
        boss->minion_positions[0].y = center_y + sinf(angle) * radius_y - 1.0f;
        
        if (boss->minion_positions[0].y < 1.0f) {
            boss->minion_positions[0].y = 1.0f; // Empêche de sortir en haut de l'écran
        }
        
        // Le sbire tire parfois (3% de chance par frame)
        if (rand() % 100 < 3) {
            boss_simple_shoot(model, boss->minion_positions[0].x + 1.0f, 
                            boss->minion_positions[0].y + 2.0f);
        }
    }
    
    // Tir principal du boss
    if (current_time - boss->base.last_shot_time > 1000) {
        boss->base.last_shot_time = current_time;
        float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
        float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
        boss_simple_shoot(model, shoot_x, shoot_y);
        model->events.shoot_boss = true;
    }
    
    model->boss = boss->base;
}

// ============================================================
// BOSS 5 : EMPEROR (VIDE - FINAL)
// ============================================================

/**
 * @brief IA du Boss Final "Emperor".
 * Boss complexe à 3 phases distinctes selon ses points de vie restants.
 * @param model Le modèle du jeu.
 * @param current_time Temps actuel en millisecondes.
 */
static void boss_emperor_update(GameModel *model, uint64_t current_time) {
    AdventureBoss *boss = &model->adventure->boss;
    
    float health_pct = (float)boss->base.health / (float)boss->base.max_health;
    
    // --- PHASE 1 (> 60% PV) : Standard ---
    if (health_pct > 0.6f) {
        boss_common_movement(&boss->base, 1.5f);
        
        if (current_time - boss->base.last_shot_time > 700) {
            boss->base.last_shot_time = current_time;
            float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
            float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
            boss_multi_shoot(model, shoot_x, shoot_y, 3);
            model->events.shoot_boss = true;
        }
    }
    // --- PHASE 2 (30% - 60% PV) : Téléportation + Bouclier ---
    else if (health_pct > 0.3f) {
        boss_common_movement(&boss->base, 1.0f);
        
        // Bouclier intermittent
        uint64_t cycle = current_time % 5000;
        boss->shield_active = (cycle < 2500);
        
        // Téléportation
        if (current_time - boss->last_teleport > 2000) {
            boss->base.pos.x = 5.0f + (rand() % (int)(GAME_WIDTH - BOSS_WIDTH - 10));
            boss->last_teleport = current_time;
            model_spawn_particles(model, boss->base.pos.x + BOSS_WIDTH/2, 
                                 boss->base.pos.y + BOSS_HEIGHT/2, 15, 150, 0, 255);
        }
        
        if (current_time - boss->base.last_shot_time > 1000) {
            boss->base.last_shot_time = current_time;
            float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
            float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
            boss_simple_shoot(model, shoot_x, shoot_y); // Tir plus lent mais plus imprévisible
            model->events.shoot_boss = true;
        }
    }
    // --- PHASE 3 (< 30% PV) : Enragé (Bullet Hell) ---
    else {
        boss_common_movement(&boss->base, 2.0f); // Très rapide
        
        uint64_t cycle = current_time % 4000;
        boss->shield_active = (cycle < 3000); // Bouclier actif 75% du temps
        
        if (current_time - boss->last_teleport > 1500) {
            boss->base.pos.x = 5.0f + (rand() % (int)(GAME_WIDTH - BOSS_WIDTH - 10));
            boss->last_teleport = current_time;
        }
        
        // Attaque spéciale Laser (Barrage de 5 tirs)
        if (current_time - boss->last_laser > 3000) {
            float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
            float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
            boss_multi_shoot(model, shoot_x, shoot_y, 5);
            boss->last_laser = current_time;
            model->events.shoot_boss = true;
        }
        
        // Tir standard rapide (3 tirs)
        if (current_time - boss->base.last_shot_time > 500) {
            boss->base.last_shot_time = current_time;
            float shoot_x = boss->base.pos.x + BOSS_WIDTH / 2.0f;
            float shoot_y = boss->base.pos.y + BOSS_HEIGHT;
            boss_multi_shoot(model, shoot_x, shoot_y, 3);
        }
    }
    
    model->boss = boss->base;
}

// ============================================================
// FONCTION PRINCIPALE BOSS UPDATE
// ============================================================

/**
 * @brief Point d'entrée pour la mise à jour de l'IA du boss actif.
 * Redirige vers la fonction spécifique selon le type de boss (Polymorphisme statique).
 * @param model Modèle du jeu.
 * @param current_time Timestamp actuel en millisecondes.
 */
void adventure_boss_update(GameModel *model, uint64_t current_time) {
    if (!model || !model->adventure->enabled) return;
    
    AdventureBoss *boss = &model->adventure->boss;
    if (!boss || !boss->base.alive) return;
    
    switch (boss->type) {
        case BOSS_COMMANDER:
            boss_commander_update(model, current_time);
            break;
            
        case BOSS_EXTRACTOR:
            boss_extractor_update(model, current_time);
            break;
            
        case BOSS_DESTROYER:
            boss_destroyer_update(model, current_time);
            break;
            
        case BOSS_GUARDIAN:
            boss_guardian_update(model, current_time);
            break;
            
        case BOSS_EMPEROR:
            boss_emperor_update(model, current_time);
            break;
    }
}

// ============================================================
// DÉGÂTS BOSS
// ============================================================

/**
 * @brief Applique des dégâts au boss.
 * Gère l'invulnérabilité (bouclier), la mort et l'attribution du score.
 * @param model Le modèle du jeu.
 * @param damage Quantité de dégâts à infliger.
 */
void adventure_boss_take_damage(GameModel *model, int damage) {
    if (!model || !model->adventure->enabled) return;
    
    AdventureBoss *boss = &model->adventure->boss;
    if (!boss->base.alive) return;
    
    if (boss->shield_active) {
        return; // Invulnérable si bouclier actif
    }
    
    boss->base.health -= damage;
    
    if (boss->base.health <= 0) {
        boss->base.health = 0;
        boss->base.alive = false;
        model->score += 500 * model->level;
        model->events.boss_dead = true;
        
        model_spawn_explosion(model, boss->base.pos.x + BOSS_WIDTH/2, 
                             boss->base.pos.y + BOSS_HEIGHT/2);
        
        adventure_complete_level(model);
    }
    
    model->boss = boss->base;
}

// ============================================================
// INITIALISATION BOSS
// ============================================================

/**
 * @brief Prépare un boss pour le combat (PV, Position, Capacités).
 * Configure les points de vie selon le niveau, active les capacités spéciales
 * définies dans la configuration du niveau, et place le boss en haut de l'écran.
 * @param boss Pointeur vers la structure AdventureBoss à initialiser.
 * @param type Le type d'ennemi (COMMANDER, EXTRACTOR, etc.).
 * @param level Le niveau actuel (pour le scaling des PV).
 */
void adventure_boss_init(AdventureBoss *boss, BossType type, int level) {
    if (!boss) return;
    
    // Remise à zéro de la mémoire du boss
    memset(boss, 0, sizeof(AdventureBoss));
    boss->type = type;
    
    // Récupération des capacités spéciales via la config du niveau
    const AdventureLevel *config = adventure_get_level_config(level);
    boss->abilities = config ? config->boss_abilities : 0;
    
    // Initialisation de l'entité physique de base
    boss->base.alive = true;
    boss->base.active = true;
    // Centrage horizontal
    boss->base.pos.x = GAME_WIDTH / 2.0f - BOSS_WIDTH / 2.0f;
    boss->base.pos.y = 4.0f;
    boss->base.direction = 1;
    boss->base.phase = 0;
    
    // Reset des sbires (Minions)
    boss->active_minions = 0;
    for (int i = 0; i < 10; i++) boss->minion_alive[i] = false;

    // Formule de scaling des PV : Base + (Niveau * 2)
    int base_health = 5 + (level * 2);

    // Ajustements spécifiques selon le type de Boss
    switch (type) {
        case BOSS_COMMANDER:
            boss->base.health = (int)(base_health);
            break;
        case BOSS_EXTRACTOR:    
            boss->base.health = (int)(base_health * 1.2f); 
            boss->shield_active = true;                    
            boss->shield_health = boss->base.health / 5;
            break;
        case BOSS_DESTROYER:
            boss->base.health = (int)(base_health * 1.3f); 
            break;
        case BOSS_GUARDIAN:
            boss->base.health = (int)(base_health * 1.3f);
            break;
        case BOSS_EMPEROR:
            boss->base.health = (int)(base_health * 1.5f);
    }
}

// ============================================================
// TRANSITIONS ENTRE MONDES
// ============================================================

/**
 * @brief Démarre l'animation de transition entre deux mondes (ex: Terre -> Lune).
 * @param model Le modèle du jeu.
 * @param to_world Le monde de destination.
 */
void adventure_start_transition(GameModel *model, WorldTheme to_world) {
    if (!model) return;
    
    model->adventure->transition.active = true;
    model->adventure->transition.from_world = model->adventure->current_world;
    model->adventure->transition.to_world = to_world;
    model->adventure->transition.frame = 0;
    model->adventure->transition.max_frames = 120; // Durée : ~2 secondes à 60 FPS
    model->adventure->transition.progress = 0.0f;
}

/**
 * @brief Met à jour la progression de la transition visuelle.
 * Une fois terminée, change effectivement le monde courant dans le modèle.
 * @param model Le modèle du jeu.
 */
void adventure_update_transition(GameModel *model) {
    if (!model || !model->adventure->transition.active) return;

    WorldTransition *trans = &model->adventure->transition;
    trans->frame++;
    // Calcul du pourcentage d'avancement (0.0 à 1.0)
    trans->progress = (float)trans->frame / (float)trans->max_frames;

    // Fin de la transition
    if (trans->frame >= trans->max_frames) {
        trans->active = false;
        model->adventure->current_world = trans->to_world;
    }
}

// ============================================================
// UPDATE GÉNÉRAL (BOUCLE AVENTURE)
// ============================================================

/**
 * @brief Boucle principale de mise à jour du mode aventure.
 * Gère les timers, les cinématiques, les transitions de niveau et l'IA des boss.
 * Appelée par `model_update` si le mode aventure est actif.
 * @param model Le modèle du jeu.
 * @param current_time Temps actuel en millisecondes.
 */
void adventure_update(GameModel *model, uint64_t current_time) {
    if (!model || !model->adventure->enabled) return;
    
    // Animation du background (défilement infini / Parallax)
    model->adventure->world_animation_offset += 0.5f;
    if (model->adventure->world_animation_offset > 100.0f) {
        model->adventure->world_animation_offset = 0.0f;
    }
    
    // 1. Gestion des Cinématiques (Prioritaire)
    if (cinematic_is_active()) {
        cinematic_update();

        // Si la cinématique vient de se terminer
        if (!cinematic_is_active()) {
            // Fin du jeu (Victoire)
            if (model->adventure->next_level == -1 && model->adventure->progress.game_completed) {
                model->state = GAME_VICTORY;
                return;
            }
            
            // Lancement du niveau suivant
            if (model->adventure->next_level > 0) {
                adventure_start_level(model, model->adventure->next_level);
            }
        }
    }
    
    // 2. Gestion de la transition visuelle (Fade/Warp)
    if (model->adventure->transition.active) {
        adventure_update_transition(model);
    }
    
    // 3. Mise à jour de l'IA du Boss (si combat en cours)
    if (model->state == GAME_BOSS_FIGHT && model->adventure->boss.base.alive) {
        adventure_boss_update(model, current_time);
    }
}

// ============================================================
// UTILITAIRES ET GETTERS
// ============================================================

/**
 * @brief Vérifie si une transition visuelle de monde est en cours.
 * Utilisé par la Vue pour dessiner l'effet de transition.
 * @param model Le modèle du jeu.
 * @return true si une transition est active, false sinon.
 */
bool adventure_is_transitioning(const GameModel *model) {
    return model && model->adventure->transition.active;
}

/**
 * @brief Récupère les données de la cinématique pour l'affichage.
 * @param out Pointeur vers la structure SpaceCinematic à remplir.
 * @return true si une cinématique est active et que les données sont valides.
 */
bool adventure_get_cinematic_data(SpaceCinematic *out) {
    if (!cinematic_is_active()) return false;
    cinematic_get_render_data(out);
    return true;
}

/**
 * @brief Obtient les couleurs dominantes d'un monde (RGB).
 * @param world L'ID du monde (enum WorldTheme).
 * @param[out] r Pointeur vers la composante rouge.
 * @param[out] g Pointeur vers la composante verte.
 * @param[out] b Pointeur vers la composante bleue.
 */
void adventure_get_world_colors(WorldTheme world, int *r, int *g, int *b) {
    if (world < 0 || world >= WORLDS_COUNT) world = WORLD_EARTH;
    if (r) *r = WORLD_COLORS[world][0];
    if (g) *g = WORLD_COLORS[world][1];
    if (b) *b = WORLD_COLORS[world][2];
}

/**
 * @brief Retourne le nom lisible d'un monde (ex: "DEFENSE TERRESTRE").
 * @param world Le thème du monde.
 * @return Chaîne de caractères constante contenant le nom.
 */
const char* adventure_get_world_name(WorldTheme world) {
    if (world < 0 || world >= WORLDS_COUNT) return "UNKNOWN";
    return WORLD_NAMES[world];
}

/**
 * @brief Retourne le nom lisible d'un boss.
 * @param type Le type de boss.
 * @return Chaîne de caractères constante contenant le nom.
 */
const char* adventure_get_boss_name(BossType type) {
    if (type < 0 || type >= 5) return "UNKNOWN";
    return BOSS_NAMES[type];
}

/**
 * @brief Force le lancement de la cinématique d'ouverture (Nouvelle Partie).
 * @param model Le modèle du jeu.
 */
void adventure_trigger_opening_cinematic(GameModel *model) {
    if (!model) return;
        
    cinematic_init(CINEMATIC_OPENING);
    // next_level = 0 permet d'attendre la fin de l'intro avant de lancer le niveau 1
    model->adventure->next_level = 0; 
}

/**
 * @brief Wrapper public pour vérifier l'état des cinématiques.
 * @return true si une cinématique est en cours de lecture.
 */
bool adventure_is_cinematic_active(void) {
    return cinematic_is_active();
}