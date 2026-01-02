/**
 * @file model.c
 * @brief Implémentation du Modèle (Logique métier).
 * Contient la physique des déplacements, la détection des collisions,
 * la gestion des tirs et l'orchestration des états du jeu.
 */

#include "model.h"
#include <stdlib.h>
#include <string.h>
#include "adventure.h"
#include <stdio.h>
#include <math.h>

// Dimensions physiques logiques du joueur pour les collisions
#define PLAYER_WIDTH 3.0f
#define PLAYER_HEIGHT 2.0f

// ============================================================
// PARAMÈTRES DE DIFFICULTÉ
// ============================================================

/**
 * @brief Configuration préfinie pour les niveaux de difficulté.
 * Tableau indexé par l'enum Difficulty (EASY, NORMAL, HARD).
 */
static const DifficultySettings DIFFICULTY_PRESETS[3] = {
    // FACILE
    {
        .enemy_speed_mult = 0.6f,
        .projectile_speed_mult = 0.5f,
        .shoot_chance_mult = 0.4f,
        .shoot_accuracy = 0.2f,
        .enemy_rows = 3,
        .enemy_cols = 8,
        .boss_health_mult = 80,
        .boss_speed_mult = 0.7f,
        .powerup_drop_chance = 0.5f,
        .powerup_duration_mult = 150,
        .player_starting_lives = 5
    },
    // NORMAL
    {
        .enemy_speed_mult = 1.0f,
        .projectile_speed_mult = 0.7f,
        .shoot_chance_mult = 1.0f,
        .shoot_accuracy = 0.4f,
        .enemy_rows = 3,
        .enemy_cols = 10,
        .boss_health_mult = 100,
        .boss_speed_mult = 1.0f,
        .powerup_drop_chance = 0.3f,
        .powerup_duration_mult = 100,
        .player_starting_lives = 4
    },
    // DIFFICILE
    {
        .enemy_speed_mult = 1.5f,
        .projectile_speed_mult = 1.0f,
        .shoot_chance_mult = 1.5f,
        .shoot_accuracy = 0.6f,
        .enemy_rows = 4,
        .enemy_cols = 10,
        .boss_health_mult = 120,
        .boss_speed_mult = 1.3f,
        .powerup_drop_chance = 0.2f,
        .powerup_duration_mult = 80,
        .player_starting_lives = 3
    }
};

// ============================================================
// CRÉATION / DESTRUCTION
// ============================================================

/**
 * @brief Alloue et initialise la structure principale GameModel.
 * @return Pointeur vers la structure allouée, ou NULL si échec.
 */
GameModel* model_create(void) {
    GameModel *m = calloc(1,sizeof(GameModel));
    if (!m) return NULL;
    model_init(m);
    return m;
}

/**
 * @brief Libère la mémoire allouée pour le modèle et ses sous-structures.
 * @param m Le modèle à détruire.
 */
void model_destroy(GameModel *m) {
    if (!m) return;
    
    // Libération explicite de la structure AdventureMode
    if (m->adventure) {
        free(m->adventure);
        m->adventure = NULL;
    }
    
    free(m);
}

/**
 * @brief Initialise les valeurs par défaut pour une nouvelle session de jeu.
 * Gère la réallocation propre du mode aventure et les paramètres par défaut
 * (vies, position des joueurs, boucliers, état du menu).
 * @param m Le modèle à initialiser.
 */
void model_init(GameModel *m) {
    if (!m) return;

    // Préservation de l'allocation adventure si elle existe déjà pour éviter fuites/réallocations inutiles
    AdventureMode *kept_adventure = m->adventure;

    // Remise à zéro de la mémoire principale
    memset(m, 0, sizeof(GameModel));

    // Restauration ou allocation de la structure aventure
    if (kept_adventure != NULL) {
        m->adventure = kept_adventure;
    } else {
        m->adventure = malloc(sizeof(AdventureMode));
    }

    if (m->adventure) {
        memset(m->adventure, 0, sizeof(AdventureMode));
        m->adventure->enabled = false;
    }
    
    // Configuration par défaut (Normal)
    m->difficulty = DIFFICULTY_NORMAL;
    m->difficulty_settings = DIFFICULTY_PRESETS[DIFFICULTY_NORMAL];
    
    // Initialisation Joueur 1
    m->player.pos.x = PLAYER_START_X - 8;
    m->player.pos.y = PLAYER_START_Y;
    m->player.lives = m->difficulty_settings.player_starting_lives;
    m->player.skin = SKIN_CLASSIC;

    // Initialisation Joueur 2
    m->player2.pos.x = PLAYER_START_X + 8;
    m->player2.pos.y = PLAYER_START_Y;
    m->player2.lives = m->difficulty_settings.player_starting_lives;
    m->player2.skin = SKIN_CLASSIC;
    
    m->skin_selection = 0;

    m->state = GAME_MENU;
    m->level = 1;
    m->menu_selection = 0;
    m->mode_2D = false;
    m->num_players = 1;

    m->volume = 0.5f;
    
    // Initialisation des boucliers
    for (int i = 0; i < NUM_SHIELDS; i++) {
        float spacing = GAME_WIDTH / (float)(NUM_SHIELDS + 1);
        
        m->shields[i].pos.x = spacing * (i + 1) - SHIELD_WIDTH / 2;
        m->shields[i].pos.y = SHIELD_Y;
        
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
                    m->shields[i].health[y][x] = 0;
                } else {
                    m->shields[i].health[y][x] = SHIELD_HEALTH;
                }
            }
        }
    }
    
    model_reset_level(m);
}

/**
 * @brief Réinitialise les entités pour le début d'un niveau.
 * Place les ennemis ou le boss selon le numéro de niveau.
 * Nettoie les projectiles et explosions restants.
 * @param m Le modèle du jeu.
 */
void model_reset_level(GameModel *m) {
    if (!m) return;
    
    // Niveau multiple de 3 = Boss
    bool is_boss_level = (m->level % 3 == 0);
    
    if (is_boss_level) {
        // Configuration Combat de Boss
        // On ne change pas l'état si on est dans un menu de configuration
        if (m->state != GAME_MENU && m->state != GAME_MODE_SELECT && m->state != GAME_DIFFICULTY_SELECT) {
            m->state = GAME_BOSS_FIGHT;
        }
        
        m->boss.alive = true;
        m->boss.active = true;
        
        // Scaling des PV du boss : Base + Bonus niveau
        int base_health = (BOSS_HEALTH * m->difficulty_settings.boss_health_mult) / 100;
        m->boss.health = base_health + (m->level * 5);
        m->boss.max_health = m->boss.health;
        
        // Placement initial
        m->boss.pos.x = GAME_WIDTH / 2.0f - BOSS_WIDTH / 2.0f;
        m->boss.pos.y = 4.0f;
        m->boss.direction = 1;
        m->boss.phase = 0;
        m->boss.animation_frame = 0;
        m->enemies_alive = 0;
    } else {
        // Configuration Niveau Standard
        if (m->state != GAME_MENU && m->state != GAME_MODE_SELECT && m->state != GAME_DIFFICULTY_SELECT) {
            m->state = GAME_RUNNING;
        }
        
        m->boss.alive = false;
        m->boss.active = false;
        
        m->enemies_alive = 0;
        m->enemy_direction = 1;
        // La vitesse augmente légèrement à chaque niveau
        m->enemy_speed = (1.0f + (m->level - 1) * 0.1f) * m->difficulty_settings.enemy_speed_mult;
        m->last_enemy_move = 0;
        m->enemy_should_descend = false;
        
        int rows = m->difficulty_settings.enemy_rows;
        int cols = m->difficulty_settings.enemy_cols;
        float start_x = (GAME_WIDTH - (cols - 1) * ENEMY_SPACING_X) / 2.0f;
        
        // Placement de la grille d'ennemis
        for (int r = 0; r < ENEMY_ROWS; r++) {
            for (int c = 0; c < ENEMY_COLS; c++) {
                if (r < rows && c < cols) {
                    // Type d'ennemi varie selon la rangée (Plus fort en haut)
                    EnemyType type = (r == 0) ? ENEMY_TYPE_1 : (r < 2 ? ENEMY_TYPE_2 : ENEMY_TYPE_3);
                    m->enemies[r][c].pos.x = start_x + c * ENEMY_SPACING_X;
                    m->enemies[r][c].pos.y = ENEMY_START_Y + r * ENEMY_SPACING_Y;
                    m->enemies[r][c].alive = true;
                    m->enemies[r][c].type = type;
                    m->enemies[r][c].animation_frame = 0;
                    m->enemies_alive++;
                } else {
                    m->enemies[r][c].alive = false;
                }
            }
        }
    }
    
    // Nettoyage des entités dynamiques pour éviter les "tirs fantômes"
    for (int i = 0; i < MAX_PROJECTILES; i++) m->projectiles[i].active = false;
    for (int i = 0; i < MAX_EXPLOSIONS; i++) m->explosions[i].active = false;
    for (int i = 0; i < MAX_POWERUPS; i++) m->powerups[i].active = false;
    
    // Reset des flags d'événements audio/visuels
    memset(&m->events, 0, sizeof(m->events));
}
/**
 * @brief Vérifie si la position cible du joueur est valide.
 * Prend en compte les limites de l'écran et les boucliers (bunkers).
 * * @param m Le modèle.
 * @param target_x Coordonnée X désirée.
 * @param target_y Coordonnée Y désirée.
 * @return true si la position est libre, false si collision.
 */
static bool is_valid_player_position(GameModel *m, float target_x, float target_y) {

    // Marges pour la collision
    float margin = 0.06f; 

    // Calcul de la Hitbox cible du joueur
    float test_x_min = target_x + margin;
    float test_x_max = target_x + PLAYER_WIDTH - margin;
    
    float test_y_min = target_y + margin;
    float test_y_max = target_y + PLAYER_HEIGHT - margin;
    
    // Collision avec les boucliers
    for (int s = 0; s < NUM_SHIELDS; s++) {
        float sx = m->shields[s].pos.x;
        float sy = m->shields[s].pos.y;
        
        // Optimisation : AABB check rapide (si on est loin du bouclier, on passe)
        if (test_x_max < sx || test_x_min > sx + SHIELD_WIDTH ||
            test_y_max < sy || test_y_min > sy + SHIELD_HEIGHT) {
            continue;
        }

        // Collision précise bloc par bloc (Pixel-perfect like)
        int start_col = (int)(test_x_min - sx);
        int end_col   = (int)(test_x_max - sx);
        int start_row = (int)(test_y_min - sy);
        int end_row   = (int)(test_y_max - sy);

        // Clampage des indices
        if (start_col < 0) start_col = 0;
        if (end_col >= SHIELD_WIDTH) end_col = SHIELD_WIDTH - 1;
        if (start_row < 0) start_row = 0;
        if (end_row >= SHIELD_HEIGHT) end_row = SHIELD_HEIGHT - 1;

        // Vérification si un bloc "vivant" est touché
        for (int r = start_row; r <= end_row; r++) {
            for (int c = start_col; c <= end_col; c++) {
                if (m->shields[s].health[r][c] > 0) {
                    return false; // Collision détectée
                }
            }
        }
    }
    
    // Limites de l'écran
    if (test_x_min < 0) return false;
    if (test_x_max > GAME_WIDTH) return false;

    return true;
}



// ============================================================
// HELPER FUNCTIONS (Optimisation DRY)
// ============================================================

/**
 * @brief Helper interne pour gérer le déplacement d'une entité joueur.
 * Centralise la logique de vitesse, de bonus et de limites d'écran.
 * @param m Le modèle du jeu.
 * @param p Le joueur à déplacer.
 * @param dx Direction X.
 * @param dy Direction Y.
 */
static void move_entity(GameModel *m, Player *p, float dx, float dy) {
    if (p->lives <= 0) return;

    float speed_mult = p->has_speed_boost ? 1.8f : 1.0f;
    float next_x = p->pos.x + dx * PLAYER_SPEED * speed_mult;
    float next_y = p->pos.y + (m->mode_2D ? (dy * PLAYER_SPEED * speed_mult) : 0);
    
    // Contraintes de déplacement (Standardisées pour tous les joueurs)
    if (next_x < 1.0f) next_x = 1.0f;
    if (next_x >= GAME_WIDTH - 4.0f) next_x = GAME_WIDTH - 4.0f;
    
    float h_max = GAME_HEIGHT * 0.6f;
    if (next_y < h_max) next_y = h_max;
    if (next_y >= GAME_HEIGHT - 3.0f) next_y = GAME_HEIGHT - 3.0f;

    // Validation physique
    if (is_valid_player_position(m, next_x, p->pos.y)) {
        p->pos.x = next_x;
    }
    if (is_valid_player_position(m, p->pos.x, next_y)) {
        p->pos.y = next_y;
    }
}

/**
 * @brief Helper interne pour gérer le tir d'un joueur.
 * @param m Le modèle du jeu.
 * @param p Le joueur qui tire.
 * @param current_time Temps actuel.
 * @return true si le tir a réussi.
 */
static bool perform_shoot(GameModel *m, Player *p, uint64_t current_time) {
    if (p->lives <= 0) return false;

    int cooldown = p->has_rapid_fire ? PLAYER_SHOOT_COOLDOWN / 3 : PLAYER_SHOOT_COOLDOWN;
    if (current_time - p->last_shot_time < (uint64_t)cooldown) return false;
    
    p->last_shot_time = current_time;
    m->stats.total_shots++;
    m->events.shoot_player = true; // Événement global "un joueur a tiré"
    
    int count = p->has_multi_shot ? 3 : 1;
    
    for(int k=0; k < count; k++) {
        for(int i=0; i < MAX_PROJECTILES; i++) {
            if(!m->projectiles[i].active) {
                m->projectiles[i].active = true;
                m->projectiles[i].pos.y = p->pos.y - 1;
                m->projectiles[i].from_player = true;
                m->projectiles[i].from_boss = false;
                
                // Calcul de la position X (Centré si tir unique, étalé si multi)
                if(count == 1) 
                    m->projectiles[i].pos.x = p->pos.x + 1.5f;
                else 
                    m->projectiles[i].pos.x = p->pos.x + 1.5f + (k-1)*1.5f;
            
                break;
            }
        }
    }
    return true;
}

// ============================================================
// LOGIQUE JOUEUR (PUBLIQUE)
// ============================================================

/**
 * @brief Déplace le joueur 1.
 * Appelle le helper interne `move_entity`.
 * @param m Le modèle.
 * @param dx Direction X.
 * @param dy Direction Y.
 */
void model_move_player(GameModel *m, float dx, float dy) {
    if (!m || (m->state != GAME_RUNNING && m->state != GAME_BOSS_FIGHT)) return;
    move_entity(m, &m->player, dx, dy);
}

/**
 * @brief Déplace le joueur 2 (Coop).
 * Appelle le helper interne `move_entity`.
 * @param m Le modèle.
 * @param dx Direction X.
 * @param dy Direction Y.
 */
void model_move_player2(GameModel *m, float dx, float dy) {
    if (!m || (m->state != GAME_RUNNING && m->state != GAME_BOSS_FIGHT)) return;
    if (m->num_players < 2) return;
    move_entity(m, &m->player2, dx, dy);
}

/**
 * @brief Tente d'effectuer un tir pour le joueur 1.
 * Appelle le helper interne `perform_shoot`.
 * @param m Le modèle du jeu.
 * @param current_time Le temps actuel.
 * @return true si le tir a réussi.
 */
bool model_player_shoot(GameModel *m, uint64_t current_time) {
    if (!m || (m->state != GAME_RUNNING && m->state != GAME_BOSS_FIGHT)) return false;
    return perform_shoot(m, &m->player, current_time);
}

/**
 * @brief Tente d'effectuer un tir pour le joueur 2.
 * Appelle le helper interne `perform_shoot`.
 * @param m Le modèle du jeu.
 * @param current_time Le temps actuel.
 * @return true si le tir a réussi.
 */
bool model_player2_shoot(GameModel *m, uint64_t current_time) {
    if (!m || (m->state != GAME_RUNNING && m->state != GAME_BOSS_FIGHT)) return false;
    if (m->num_players < 2) return false;
    return perform_shoot(m, &m->player2, current_time);
}



/**
 * @brief Génère des particules visuelles.
 * Cherche des slots libres dans le tableau de particules.
 * @param count Nombre de particules à émettre.
 * @param r, g, b Couleur RGB.
 */
void model_spawn_particles(GameModel *m, float x, float y, int count, uint8_t r, uint8_t g, uint8_t b) {
    int spawned = 0;
    for (int i = 0; i < MAX_PARTICLES && spawned < count; i++) {
        if (!m->particles[i].active) {
            m->particles[i].active = true;
            m->particles[i].pos.x = x;
            m->particles[i].pos.y = y;
            
            // Vélocité aléatoire radiale
            float angle = ((float)rand() / RAND_MAX) * 2.0f * 3.14159f;
            float speed = 0.5f + ((float)rand() / RAND_MAX) * 2.0f;
            m->particles[i].vel.vx = cos(angle) * speed;
            m->particles[i].vel.vy = sin(angle) * speed;
            
            m->particles[i].lifetime = PARTICLE_LIFETIME;
            m->particles[i].r = r; m->particles[i].g = g; m->particles[i].b = b;
            spawned++;
        }
    }
}

/**
 * @brief Crée une explosion visuelle à une position donnée.
 * Combine un objet explosion (sprite) et des particules (éclats).
 */
void model_spawn_explosion(GameModel *m, float x, float y) {
    // Création de l'objet explosion
    for (int i = 0; i < MAX_EXPLOSIONS; i++) {
        if (!m->explosions[i].active) {
            m->explosions[i].active = true;
            m->explosions[i].pos.x = x;
            m->explosions[i].pos.y = y;
            m->explosions[i].timer = EXPLOSION_DURATION;
            break;
        }
    }
    // Ajout de particules de feu
    model_spawn_particles(m, x, y, 15, 255, 100, 0);
}

/**
 * @brief Tente de faire apparaître un bonus aléatoire.
 * Appelé lorsqu'un ennemi meurt.
 */
void model_spawn_powerup(GameModel *m, float x, float y) {
    // Test de probabilité
    if (((float)rand() / RAND_MAX) > m->difficulty_settings.powerup_drop_chance) return;
    
    // Recherche d'un slot libre
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (!m->powerups[i].active) {
            m->powerups[i].active = true;
            m->powerups[i].pos.x = x;
            m->powerups[i].pos.y = y;
            
            // Sélection aléatoire du type de bonus (pondérée)
            int r = rand() % 100;
            if (r < 15)      m->powerups[i].type = POWERUP_LIFE;
            else if (r < 30) m->powerups[i].type = POWERUP_SHIELD;
            else if (r < 45) m->powerups[i].type = POWERUP_REPAIR;
            else if (r < 60) m->powerups[i].type = POWERUP_RAPID_FIRE;
            else if (r < 75) m->powerups[i].type = POWERUP_MULTI_SHOT;
            else if (r < 90) m->powerups[i].type = POWERUP_SPEED;
            else             m->powerups[i].type = POWERUP_NUKE;
            
            // Effet sonore immédiat si c'est une Nuke (Alerte)
            if (m->powerups[i].type == POWERUP_NUKE) m->events.spawn_nuke = true; 
            break;
        }
    }
}

/**
 * @brief Applique un niveau de difficulté au modèle.
 * Met à jour les statistiques globales et réinitialise les vies.
 */
void model_set_difficulty(GameModel *m, Difficulty diff) {
    if (!m || diff < 0 || diff > 2) return;
    m->difficulty = diff;
    m->difficulty_settings = DIFFICULTY_PRESETS[diff];
    // Réinitialise les vies selon la difficulté
    m->player.lives = m->difficulty_settings.player_starting_lives;
    m->player2.lives = m->difficulty_settings.player_starting_lives;
}

/**
 * @brief Applique l'effet d'un bonus ramassé à un joueur.
 * @param target Le joueur qui a ramassé le bonus.
 * @param p Le powerup collecté.
 */
static void collect_powerup(GameModel *m, Player *target, PowerUp *p, uint64_t current_time) {
    m->stats.powerups_collected++;
    switch (p->type) {
        case POWERUP_LIFE:
            if (target->lives < 5) target->lives++;
            m->events.pickup_life = true;
            break;
        case POWERUP_RAPID_FIRE:
            target->has_rapid_fire = true;
            target->rapid_fire_end = current_time + POWERUP_DURATION;
            m->events.pickup_rapid = true;
            break;
        case POWERUP_SHIELD:
            target->has_shield = true;
            target->shield_end = current_time + POWERUP_DURATION;
            m->events.pickup_shield = true;
            break;
        case POWERUP_MULTI_SHOT:
            target->has_multi_shot = true;
            target->multi_shot_end = current_time + POWERUP_DURATION;
            m->events.pickup_multi = true;
            break;
        case POWERUP_SPEED:
            target->has_speed_boost = true;
            target->speed_boost_end = current_time + POWERUP_DURATION;
            m->events.pickup_speed = true;
            break;
        case POWERUP_REPAIR:
            for (int i = 0; i < NUM_SHIELDS; i++) {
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

                        if (!is_empty) {
                            m->shields[i].health[y][x] = SHIELD_HEALTH;
                        }
                    }
                }
            }
            m->events.pickup_repair = true;
            break;
        case POWERUP_NUKE:
            // Effet visuel "Nuke" (Flash + Shake)
            m->flash_timer = 45; 
            m->shake_timer = 45; 
            m->shake_intensity = 15.0f;
            m->mushroom_timer = 100; 
            m->mushroom_scale = 0.1f;
            // Supprime les autres bonus au sol
            for (int i = 0; i < MAX_POWERUPS; i++) m->powerups[i].active = false;
            
            // Destruction de tous les ennemis standards
            int killed_enemies = 0;
            for (int r = 0; r < ENEMY_ROWS; r++) {
                for (int c = 0; c < ENEMY_COLS; c++) {
                    if (m->enemies[r][c].alive) {
                        m->enemies[r][c].alive = false;
                        killed_enemies++;
                        m->score += m->enemies[r][c].type;
                        model_spawn_explosion(m, m->enemies[r][c].pos.x, m->enemies[r][c].pos.y);
                    }
                }
            }
            m->enemies_alive -= killed_enemies; 
            
            // Dégâts majeurs au boss (30 PV)
            if (m->boss.alive && m->boss.active) {
                if (m->adventure->enabled) {
                    adventure_boss_take_damage(m, 30);
                } else {
                    m->boss.health -= 30;
                    if(m->boss.health <= 0) {
                        m->boss.alive = false;
                        m->boss.health = 0;
                        m->score += SCORE_BOSS_KILL;
                        m->events.boss_dead = true;
                        model_spawn_explosion(m, m->boss.pos.x + BOSS_WIDTH/2, m->boss.pos.y + BOSS_HEIGHT/2);
                    }
                }
            }
            m->events.pickup_nuke = true;
            break;
        default: break;
    }
    p->active = false; // Consomme le bonus
}

/**
 * @brief Met à jour l'état du boss (déplacement, tir).
 * Logique basique pour le mode Arcade (hors aventure).
 */
static void update_boss(GameModel *m, uint64_t current_time) {
    if (!m->boss.alive) return;
    Boss *b = &m->boss;
    
    float speed = BOSS_MOVE_SPEED * m->difficulty_settings.boss_speed_mult;
    b->pos.x += b->direction * speed;
    
    // Rebond sur les bords
    if (b->pos.x <= 2 || b->pos.x >= GAME_WIDTH - BOSS_WIDTH - 2) b->direction *= -1;
    
    // Tir du boss (Triple tir vers le bas)
    if (current_time - b->last_shot_time > BOSS_SHOOT_COOLDOWN) {
        b->last_shot_time = current_time; m->events.shoot_boss = true;
        for(int k=-1; k<=1; k++) {
            for (int i = 0; i < MAX_PROJECTILES; i++) {
                if (!m->projectiles[i].active) {
                    m->projectiles[i].active = true; 
                    m->projectiles[i].pos.x = b->pos.x + BOSS_WIDTH/2 + (k*2);
                    m->projectiles[i].pos.y = b->pos.y + BOSS_HEIGHT; 
                    m->projectiles[i].from_player = false;
                    m->projectiles[i].from_boss = true; 
                    break;
                }
            }
        }
    }
}


/**
 * @brief Met à jour les bonus (chute, collisions).
 * Vérifie si un joueur ramasse un powerup.
 * @param m Le modèle du jeu.
 * @param current_time Temps actuel en ms (pour gérer les durées d'effets).
 */
static void update_powerups(GameModel *m, uint64_t current_time) {
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (m->powerups[i].active) {
            // Gravité : Le bonus tombe vers le bas
            m->powerups[i].pos.y += POWERUP_FALL_SPEED;
                        
            // Collision avec le Joueur 1
            if (m->player.lives > 0 &&
                m->powerups[i].pos.x >= m->player.pos.x - 1 && m->powerups[i].pos.x <= m->player.pos.x + 4 &&
                m->powerups[i].pos.y >= m->player.pos.y - 1 && m->powerups[i].pos.y <= m->player.pos.y + 3) {
                collect_powerup(m, &m->player, &m->powerups[i], current_time); 
            }
            // Collision avec le Joueur 2 (si actif)
            else if (m->num_players >= 2 && m->player2.lives > 0 && m->powerups[i].active &&
                     m->powerups[i].pos.x >= m->player2.pos.x - 1 && m->powerups[i].pos.x <= m->player2.pos.x + 4 &&
                     m->powerups[i].pos.y >= m->player2.pos.y - 1 && m->powerups[i].pos.y <= m->player2.pos.y + 3) {
                collect_powerup(m, &m->player2, &m->powerups[i], current_time);
            }

            // Désactivation si le bonus sort de l'écran
            if (m->powerups[i].pos.y > GAME_HEIGHT) m->powerups[i].active = false;
        }
    }
}

/**
 * @brief Met à jour la physique des particules (Mouvement, Durée de vie).
 * Gère l'évolution de la position selon la vélocité et décrémente la vie.
 * @param m Le modèle du jeu.
 */
static void update_particles(GameModel *m) {
    for(int i=0; i<MAX_PARTICLES; i++) {
        if(m->particles[i].active) {
            // Application du vecteur vitesse
            m->particles[i].pos.x += m->particles[i].vel.vx; 
            m->particles[i].pos.y += m->particles[i].vel.vy;
            
            // Gestion de la durée de vie
            m->particles[i].lifetime--; 
            if(m->particles[i].lifetime <= 0) m->particles[i].active = false;
        }
    }
}

/**
 * @brief Met à jour les explosions (Animation).
 * Décrémente le timer d'affichage des explosions.
 * @param m Le modèle du jeu.
 */
static void update_explosions(GameModel *m) {
    for(int i=0; i<MAX_EXPLOSIONS; i++) {
        if(m->explosions[i].active) {
            m->explosions[i].timer--; 
            if(m->explosions[i].timer <= 0) m->explosions[i].active = false;
        }
    }
}

/**
 * @brief Logique de mouvement des ennemis (Space Invaders classique).
 * Gère le déplacement horizontal en groupe et la descente quand un bord est atteint.
 * @param m Le modèle du jeu.
 * @param current_time Temps actuel en ms.
 */
static void update_enemies(GameModel *m, uint64_t current_time) {
    // 1. Calcul de la vitesse adaptative (Rage mode)
    // On utilise les macros ENEMY_ROWS/COLS définies dans config.h
    float total = (float)(ENEMY_ROWS * ENEMY_COLS);
    float ratio = (float)m->enemies_alive / total;
    float rage_multiplier = 1.0f + (1.0f - ratio) * 3.0f;

    // Gestion du délai de déplacement
    if (current_time - m->last_enemy_move < (ENEMY_MOVE_DELAY / (m->enemy_speed * rage_multiplier))) return;
    
    m->last_enemy_move = current_time;
    m->events.alien_move = true; // Déclenche le son de marche
    
    // 2. Animation des sprites
    for(int r=0; r<ENEMY_ROWS; r++) {
        for(int c=0; c<ENEMY_COLS; c++) {
            if(m->enemies[r][c].alive) {
                m->enemies[r][c].animation_frame = 1 - m->enemies[r][c].animation_frame;
            }
        }
    }
    
    // 3. Phase de Descente
    if (m->enemy_should_descend) {
        for(int r=0; r<ENEMY_ROWS; r++)
            for(int c=0; c<ENEMY_COLS; c++)
                if(m->enemies[r][c].alive) m->enemies[r][c].pos.y += 1.0f;
        
        m->enemy_should_descend = false; 
        m->enemy_direction *= -1;
        return;
    }
    
    // 4. Phase de Déplacement Horizontal + Collisions Joueurs
    bool descend = false;
    for(int r=0; r<ENEMY_ROWS; r++) {
        for(int c=0; c<ENEMY_COLS; c++) {
            if(m->enemies[r][c].alive) {
                // Déplacement
                m->enemies[r][c].pos.x += m->enemy_direction;
                
                float alien_x = m->enemies[r][c].pos.x;
                float alien_y = m->enemies[r][c].pos.y;

                // --- GESTION COLLISION JOUEUR 1 ---
                // On vérifie collision SEULEMENT si le joueur est vivant
                if (m->player.lives > 0 && alien_y >= m->player.pos.y - 2) {
                    if (m->player.has_shield) {
                        m->enemies[r][c].alive = false; 
                        m->enemies_alive--; 
                        m->events.alien_dead = true;
                        model_spawn_explosion(m, alien_x, alien_y); 
                    } else {
                        // Le joueur meurt, mais pas Game Over immédiat
                        m->player.lives = 0; 
                        model_spawn_explosion(m, m->player.pos.x, m->player.pos.y);
                        m->events.player_dead = true;
                    }
                }

                // --- GESTION COLLISION JOUEUR 2 ---
                // CORRECTION ICI : On utilise 'num_players' au lieu de 'mode'
                if (m->num_players == 2 && m->player2.lives > 0 && alien_y >= m->player2.pos.y - 2) {
                    if (m->player2.has_shield) {
                        m->enemies[r][c].alive = false; 
                        m->enemies_alive--; 
                        m->events.alien_dead = true;
                        model_spawn_explosion(m, alien_x, alien_y); 
                    } else {
                        // Le joueur 2 meurt
                        m->player2.lives = 0;
                        model_spawn_explosion(m, m->player2.pos.x, m->player2.pos.y);
                        m->events.player_dead = true;
                    }
                }

                // Détection des bords
                if(m->enemy_direction > 0 && alien_x >= GAME_WIDTH - 4) descend = true;
                if(m->enemy_direction < 0 && alien_x <= 1.0f) descend = true;
            }
        }
    }
    m->enemy_should_descend = descend;

    // 5. Vérification Finale du GAME OVER
    // Est-ce que le J1 est mort ?
    bool p1_dead = (m->player.lives <= 0);
    
    // Est-ce que le J2 est mort (ou n'existe pas) ?
    // CORRECTION ICI : On utilise 'num_players' pour savoir si J2 existe
    bool p2_dead = (m->num_players != 2) || (m->player2.lives <= 0);

    // Le jeu s'arrête uniquement si tout le monde est mort
    if (p1_dead && p2_dead) {
        m->state = GAME_OVER;
        m->events.game_over = true;
    }
}

/**
 * @brief Gestion des tirs ennemis aléatoires.
 * Seuls les ennemis en bas de chaque colonne peuvent tirer.
 * @param m Le modèle du jeu.
 */
static void enemy_shoot(GameModel *m) {
    float total = (float)(ENEMY_ROWS * ENEMY_COLS);
    float ratio = (float)m->enemies_alive / total;
    // Les ennemis deviennent plus agressifs quand ils sont moins nombreux
    float aggression = 1.0f + (1.0f - ratio) * 2.0f;
    float chance = ENEMY_SHOOT_CHANCE * aggression * m->difficulty_settings.shoot_chance_mult;

    for(int c=0; c<ENEMY_COLS; c++) {
        // Recherche de l'ennemi le plus bas de la colonne (le tireur)
        int bottom = -1;
        for(int r=ENEMY_ROWS-1; r>=0; r--) if(m->enemies[r][c].alive) { bottom = r; break; }
        
        // Tir aléatoire si un ennemi est trouvé
        if(bottom >= 0 && ((float)rand()/RAND_MAX) < chance) {
            float shoot_x = m->enemies[bottom][c].pos.x;
            m->events.shoot_alien = true;
            
            // Création du projectile
            for(int i=0; i<MAX_PROJECTILES; i++) {
                if(!m->projectiles[i].active) {
                    m->projectiles[i].active = true; 
                    m->projectiles[i].pos.x = shoot_x; 
                    m->projectiles[i].pos.y = m->enemies[bottom][c].pos.y + 1; 
                    m->projectiles[i].from_player = false;
                    m->projectiles[i].from_boss = false; 
                    break;
                }
            }
        }
    }
}

/**
 * @brief Met à jour la position des projectiles actifs.
 * Gère le déplacement vertical et la suppression hors écran.
 * @param m Le modèle du jeu.
 */
static void update_projectiles(GameModel *m) {
    for(int i=0; i<MAX_PROJECTILES; i++) {
        if(!m->projectiles[i].active) continue;
        
        float speed = PROJECTILE_SPEED;
        // Ajustement de la vitesse selon la difficulté pour les tirs ennemis
        if (!m->projectiles[i].from_player) {
            speed *= m->difficulty_settings.projectile_speed_mult;
        }
        
        // Déplacement (Haut pour joueur, Bas pour ennemis)
        m->projectiles[i].pos.y += m->projectiles[i].from_player ? -speed : speed;
        
        // Désactivation si le projectile sort de l'écran
        if(m->projectiles[i].pos.y < 0 || m->projectiles[i].pos.y > GAME_HEIGHT) m->projectiles[i].active = false;
    }
}

/**
 * @brief Applique des dégâts au joueur et gère la mort/game over.
 * @param m Le modèle du jeu.
 * @param p Le joueur touché.
 */
static void player_take_damage(GameModel *m, Player *p) {
    if (p->lives <= 0) return;
    if (p->has_shield) return; // Invulnérable sous bouclier

    p->lives--;
    m->events.player_dead = true;
    model_spawn_explosion(m, p->pos.x, p->pos.y);

    // Vérification de la condition de défaite (Game Over)
    if (m->num_players == 1) {
        if (m->player.lives <= 0) {
            m->state = GAME_OVER;
            m->events.game_over = true;
        }
    } else {
        // En coop, Game Over seulement si les deux sont morts
        if (m->player.lives <= 0 && m->player2.lives <= 0) {
            m->state = GAME_OVER;
            m->events.game_over = true;
        }
    }
}

/**
 * @brief Détection et résolution des collisions (Moteur physique).
 * Gère les interactions : Tir <-> Ennemi, Tir <-> Joueur, Tir <-> Boss, Tir <-> Bouclier.
 * @param m Le modèle du jeu.
 */
static void check_collisions(GameModel *m) {
    bool trigger = false; // Flag pour déclencher le changement de niveau
    
    // Tableau temporaire pour itérer sur les joueurs actifs
    Player *active_players[2] = { &m->player, &m->player2 };
    int max_p = (m->num_players >= 2) ? 2 : 1;
    
    for(int i = 0; i < MAX_PROJECTILES; i++) {
        if(!m->projectiles[i].active) continue;
        
        float px = m->projectiles[i].pos.x; 
        float py = m->projectiles[i].pos.y; 
        bool hit = false; 
        
        if(m->projectiles[i].from_player) {
            // --- CAS 1 : Tir Joueur touche Ennemi ---
            for(int r = 0; r < ENEMY_ROWS; r++) {
                for(int c = 0; c < ENEMY_COLS; c++) {
                    if(!m->enemies[r][c].alive) continue;
                    float ex = m->enemies[r][c].pos.x; 
                    float ey = m->enemies[r][c].pos.y;
                    
                    // Hitbox Ennemi
                    float hit_w = 3.0f; 
                    float hit_h = 1.0f; 
                    
                    if(px >= ex - 2.0f && px < ex + hit_w - 0.8f && 
                       py >= ey - 0.5f && py < ey + hit_h + 0.5f) {
                        
                        m->enemies[r][c].alive = false; 
                        hit = true; 
                        m->score += (m->enemies[r][c].type + 1) * 10;
                        m->enemies_alive--; 
                        m->events.alien_dead = true;
                        model_spawn_explosion(m, ex, ey); 
                        model_spawn_powerup(m, ex, ey);

                        if(m->enemies_alive <= 0) trigger = true;
                        goto end; // On sort de la boucle ennemi pour ce projectile
                    }
                }
            }

            // --- CAS 2 : Tir Joueur touche Boss ---
            if(m->boss.alive && m->boss.active) {
                if(px >= m->boss.pos.x && px <= m->boss.pos.x + BOSS_WIDTH && 
                   py >= m->boss.pos.y && py <= m->boss.pos.y + BOSS_HEIGHT) {
                    
                    hit = true; 
                    model_spawn_particles(m, px, py, 5, 255, 50, 50);

                    if (m->adventure->enabled) {
                        adventure_boss_take_damage(m, 1);
                    } else {
                        // Mode Arcade
                        m->boss.health--; 
                        if(m->boss.health <= 0) {
                            m->boss.alive = false; 
                            m->score += SCORE_BOSS_KILL; 
                            m->events.boss_dead = true;
                            model_spawn_explosion(m, m->boss.pos.x + BOSS_WIDTH/2, m->boss.pos.y + BOSS_HEIGHT/2); 
                            trigger = true;
                        }
                    }
                    goto end;
                }
            }
            
            // --- CAS 3 : Tir Joueur touche Minion (Boss Adventure) ---
            if (m->adventure->enabled && m->adventure->boss.abilities & BOSS_ABILITY_SUMMON) {
                AdventureBoss *boss = &m->adventure->boss;
                for (int minion_idx = 0; minion_idx < 10; minion_idx++) {
                    if (!boss->minion_alive[minion_idx]) continue;
                    float mx = boss->minion_positions[minion_idx].x;
                    float my = boss->minion_positions[minion_idx].y;
                    
                    if (px >= mx - 0.5f && px <= mx + 2.5f && py >= my - 0.5f && py <= my + 2.5f) {
                        boss->minion_alive[minion_idx] = false;
                        boss->active_minions--;
                        m->score += 50; 
                        m->events.alien_dead = true; 
                        model_spawn_explosion(m, mx + 1.0f, my + 1.0f); 
                        hit = true;
                        goto end;
                    }
                }
            }

            // --- CAS 4 : Friendly Fire (Normal et Difficile) ---
            if (m->difficulty > 0 && m->num_players >= 2) {
                for (int j = 0; j < max_p; j++) {
                    Player *p = active_players[j];
                    if (p->lives > 0 && 
                        px >= p->pos.x && px <= p->pos.x + PLAYER_WIDTH &&
                        py >= p->pos.y && py <= p->pos.y + PLAYER_HEIGHT) {
                        
                        player_take_damage(m, p);
                        hit = true;
                        model_spawn_explosion(m, px, py);
                        goto end;
                    }
                }
            }
        } 
        else {
            // --- CAS 5 : Tir Ennemi touche Joueur  ---
            for (int j = 0; j < max_p; j++) {
                Player *p = active_players[j];
                if (p->lives > 0 && 
                    px >= p->pos.x && px <= p->pos.x + PLAYER_WIDTH && 
                    py >= p->pos.y && py <= p->pos.y + PLAYER_HEIGHT) {
                    
                    hit = true; 
                    player_take_damage(m, p);
                    goto end;
                }
            }
        }

        // --- CAS 6 : Collisions Boucliers (Destructibles) ---
        for(int s = 0; s < NUM_SHIELDS; s++) {
            float sx = m->shields[s].pos.x; 
            float sy = m->shields[s].pos.y;
            
            // Check global AABB bouclier
            if(px >= sx - 0.2f && px < sx + SHIELD_WIDTH + 0.2f && 
               py >= sy - 2.0f && py < sy + SHIELD_HEIGHT + 2.0f) {
                
                int lx = (int)(px - sx + 0.01f);
                if (px < sx) lx = -1;

                if (lx >= 0 && lx < SHIELD_WIDTH) {
                    if (m->projectiles[i].from_player) {
                        // Tir venant du bas : détruit par le bas
                        for (int ly = SHIELD_HEIGHT - 1; ly >= 0; ly--) {
                            if (py <= sy + ly + 1.0f && m->shields[s].health[ly][lx] > 0) {
                                m->shields[s].health[ly][lx] = 0; 
                                if (ly - 1 >= 0) m->shields[s].health[ly-1][lx] = 0; // Dégâts de zone verticaux
                                hit = true; 
                                goto end;
                            }
                        }
                    } else {
                        // Tir venant du haut : détruit par le haut
                        for (int ly = 0; ly < SHIELD_HEIGHT; ly++) {
                            if (py >= sy + ly && m->shields[s].health[ly][lx] > 0) {
                                m->shields[s].health[ly][lx] = 0; 
                                if (ly + 1 < SHIELD_HEIGHT) m->shields[s].health[ly+1][lx] = 0;
                                hit = true; 
                                goto end;
                            }
                        }
                    }
                }
            }
        }
        
        end: 
        if(hit) m->projectiles[i].active = false;
    }
    
    // Si tous les ennemis sont morts (Mode classique), passage au niveau suivant
    if (trigger && !m->adventure->enabled) {
        if (m->mushroom_timer > 0) return; // Attente fin animation Nuke
        m->level++; 
        m->score += SCORE_LEVEL_COMPLETE; 
        model_reset_level(m); 
        m->events.level_complete = true; 
    }
}


// ============================================================
// BOUCLE PRINCIPALE (UPDATE)
// ============================================================

/**
 * @brief Boucle principale de mise à jour du modèle (appelée à chaque frame).
 * Gère l'intégralité de la logique de jeu : physique, collisions, timers, 
 * mode aventure, changements d'état.
 * * @param m Pointeur vers le modèle de jeu à mettre à jour.
 * @param current_time Timestamp actuel en millisecondes (pour la gestion du temps).
 */
void model_update(GameModel *m, uint64_t current_time) {
    if (!m) return;
    if (m->state == GAME_OVER || m->state == GAME_VICTORY) return;
    
    // Logique spécifique au Mode Aventure
    if (m->adventure->enabled) {
        if (m->adventure->level_transition_timer > 0) {
            m->adventure->level_transition_timer--;
            if (m->adventure->level_transition_timer == 0) {
                if (m->adventure->next_level == -1) {
                    m->state = GAME_VICTORY;
                    return;
                }
                adventure_start_level(m, m->adventure->next_level);
                return;
            }
            return;
        }
        adventure_update(m, current_time);
        if (adventure_is_cinematic_active()) return;
        if (adventure_is_transitioning(m)) return;
    }

    if (m->state == GAME_PAUSED) return;

    // Mise à jour des timers d'effets visuels
    if (m->flash_timer > 0) m->flash_timer--;
    if (m->shake_timer > 0) {
        m->shake_timer--;
        if (m->shake_intensity > 0.0f) m->shake_intensity *= 0.92f;
    } else {
        m->shake_intensity = 0.0f;
    }
    if (m->mushroom_timer > 0) {
         m->mushroom_timer--; 
         if (m->mushroom_scale < 12.0f) m->mushroom_scale += (12.0f - m->mushroom_scale) * 0.05f;
    }

    // Gestion des Bonus Temporaires (Expiration)
    if (m->player.has_rapid_fire && current_time > m->player.rapid_fire_end) m->player.has_rapid_fire = false;
    if (m->player.has_shield && current_time > m->player.shield_end) m->player.has_shield = false;
    if (m->player.has_multi_shot && current_time > m->player.multi_shot_end) m->player.has_multi_shot = false;
    if (m->player.has_speed_boost && current_time > m->player.speed_boost_end) m->player.has_speed_boost = false;

    if (m->num_players >= 2) {
        if (m->player2.has_rapid_fire && current_time > m->player2.rapid_fire_end) m->player2.has_rapid_fire = false;
        if (m->player2.has_shield && current_time > m->player2.shield_end) m->player2.has_shield = false;
        if (m->player2.has_multi_shot && current_time > m->player2.multi_shot_end) m->player2.has_multi_shot = false;
        if (m->player2.has_speed_boost && current_time > m->player2.speed_boost_end) m->player2.has_speed_boost = false;
    }

    // IA Ennemis / Boss
    if (m->state == GAME_RUNNING) { 
        update_enemies(m, current_time); 
        enemy_shoot(m); 
    }
    else if (m->state == GAME_BOSS_FIGHT) {
        update_boss(m, current_time);
    }
    
    // Mise à jour physique
    if (m->state == GAME_RUNNING || m->state == GAME_BOSS_FIGHT) {
        update_projectiles(m); 
        check_collisions(m);
        update_powerups(m, current_time);
        update_particles(m); 
        update_explosions(m);
        
        // Vérification fin de niveau
        if (m->adventure->enabled) {
            const AdventureLevel *cfg = &m->adventure->current_level_config;
            if (m->mushroom_timer > 0) return;
            if (!cfg->is_boss_level && m->enemies_alive <= 0) {
                adventure_complete_level(m);
            }
        } else {
            if (m->state == GAME_RUNNING && m->enemies_alive <= 0) {
                if (m->mushroom_timer > 0) return; 
                m->level++; 
                m->score += SCORE_LEVEL_COMPLETE; 
                model_reset_level(m); 
                m->events.level_complete = true;
            }
        }
    }
}

/**
 * @brief Accesseur pour le volume global.
 * @param m Le modèle.
 * @return Le volume actuel (0.5f par défaut si le modèle est NULL).
 */
float model_get_volume(const GameModel *m) {
    if (!m) return 0.5f;
    return m->volume;
}

/**
 * @brief Mutateur pour le volume global avec sécurisation des bornes.
 * @param m Le modèle.
 * @param vol Nouvelle valeur de volume.
 */
void model_set_volume(GameModel *m, float vol) {
    if (!m) return;

    m->volume = vol;

    // Clamp (Bornage) : Empêche le volume de sortir des limites mathématiques [0, 1]
    if (m->volume < 0.0f) m->volume = 0.0f;
    if (m->volume > 1.0f) m->volume = 1.0f;
}


// Wrappers de changement d'état
void model_pause(GameModel *m) { if(m && (m->state==GAME_RUNNING || m->state==GAME_BOSS_FIGHT)) m->state=GAME_PAUSED; }
void model_resume(GameModel *m) { if(m && m->state==GAME_PAUSED) m->state = m->boss.alive ? GAME_BOSS_FIGHT : GAME_RUNNING; }
void model_restart(GameModel *m) { if(m) model_init(m); }

/**
 * @brief Navigation dans les menus (Déplacement du curseur).
 * * @param m Le modèle du jeu.
 * @param dir La direction (-1 pour Haut/Gauche, 1 pour Bas/Droite).
 */
void model_menu_navigate(GameModel *m, int dir) {
    if (!m) return;
    int old_selection = m->menu_selection;
    
    if (m->state == GAME_MENU) {
        m->menu_selection += dir;
        if (m->menu_selection < 0) m->menu_selection = 0;

        if (m->menu_selection > 6) m->menu_selection = 6;
    }
    else if (m->state == GAME_ADVENTURE_SELECT) {
        m->menu_selection += dir;
        if (m->menu_selection < 0) m->menu_selection = 0;
        if (m->menu_selection > 2) m->menu_selection = 2;
    }
    else if (m->state == GAME_MODE_SELECT) {
        m->menu_selection += dir;
        if (m->menu_selection < 0) m->menu_selection = 0;
        if (m->menu_selection > 3) m->menu_selection = 3;
    }
    else if (m->state == GAME_DIFFICULTY_SELECT) {
        m->menu_selection += dir;
        if (m->menu_selection < 0) m->menu_selection = 0;
        if (m->menu_selection > 2) m->menu_selection = 2;
    }
    else if (m->state == GAME_SKIN_SELECT) {
        m->skin_selection += dir;
        if (m->skin_selection < 0) m->skin_selection = 0;
        if (m->skin_selection > SKIN_COUNT) m->skin_selection = SKIN_COUNT;
    }
    else if (m->state == GAME_KEYBINDINGS) {
        m->keybind_selection += dir;
        if (m->keybind_selection < 0) m->keybind_selection = 0;
        if (m->keybind_selection > KB_BACK) m->keybind_selection = KB_BACK;
    }

    if (m->menu_selection != old_selection || m->keybind_selection != old_selection) {
        m->events.menu_move = true;
    }
}

/**
 * @brief Validation d'une option de menu.
 * Exécute l'action associée à la sélection courante.
 * * @param m Le modèle du jeu.
 */
void model_menu_select(GameModel *m) {
    if (!m) return;
    m->events.menu_select = true;

    if (m->state == GAME_MENU) {
        if (m->menu_selection == 0) {
            if (m->adventure) {
                adventure_init(m->adventure);
                m->adventure->enabled = true;
                m->state = GAME_ADVENTURE_SELECT;
                m->menu_selection = 0;
            }
        }
        else if (m->menu_selection == 1) {
            m->adventure->enabled = false;
            m->state = GAME_DIFFICULTY_SELECT;
            m->menu_selection = 1;
        }
        else if (m->menu_selection == 2) {
            m->state = GAME_HIGH_SCORES;
        }
        else if (m->menu_selection == 3) {
            m->state = GAME_KEYBINDINGS;
            m->keybind_selection = 0;
            m->waiting_for_key = false;
        }
        else if (m->menu_selection == 4) { 
            m->state = GAME_VOLUME_SETTINGS;
        }
        else if (m->menu_selection == 5) {
            m->state = GAME_SKIN_SELECT;
            m->skin_selection = m->player.skin;
        }
        else if (m->menu_selection == 6) { 
        }
        return;
    }

    if (m->state == GAME_ADVENTURE_SELECT) {
        if (m->menu_selection == 0) {
            m->state = GAME_DIFFICULTY_SELECT;
            m->menu_selection = 1;
        }
        else if (m->menu_selection == 1) {
            memset(&m->adventure->progress, 0, sizeof(AdventureProgress));
            m->adventure->progress.current_level = 1;
            m->adventure->progress.highest_level_reached = 1;
            adventure_save_progress(&m->adventure->progress);
            extern void adventure_trigger_opening_cinematic(GameModel *model);
            adventure_trigger_opening_cinematic(m);
            m->state = GAME_DIFFICULTY_SELECT;
            m->menu_selection = 1;
        }
        else if (m->menu_selection == 2) {
            m->state = GAME_MENU;
            m->menu_selection = 0;
        }
        return;
    }

    if (m->state == GAME_SKIN_SELECT) {
        if (m->skin_selection == SKIN_COUNT) {
            m->state = GAME_MENU;
            m->menu_selection = 0;
        } else {
            m->player.skin = (PlayerSkin)m->skin_selection;
            m->player2.skin = (PlayerSkin)m->skin_selection;
            m->state = GAME_MENU;
            m->menu_selection = 0;
        }
        return;
    }

    if (m->state == GAME_DIFFICULTY_SELECT) {
        model_set_difficulty(m, (Difficulty)m->menu_selection);
        m->state = GAME_MODE_SELECT;
        m->menu_selection = 0; 
        return; 
    }

    if (m->state == GAME_MODE_SELECT) {
        if (m->menu_selection <= 1) {
            m->num_players = 1;
            m->mode_2D = (m->menu_selection == 1);
        } else {
            m->num_players = 2;
            m->mode_2D = (m->menu_selection == 3);
        }
        
        if (m->adventure->enabled) {
            int start_level = m->adventure->progress.current_level;
            if (start_level < 1) start_level = 1;
            adventure_start_level(m, start_level);
        } else {
            m->state = GAME_RUNNING;
            model_reset_level(m);
        }
        return;
    }
}

// Accesseurs (Getters)
int model_get_score(const GameModel *m) { return m ? m->score : 0; }
int model_get_lives(const GameModel *m) { return m ? m->player.lives : 0; }
int model_get_level(const GameModel *m) { return m ? m->level : 0; }
GameState model_get_state(const GameModel *m) { return m ? m->state : GAME_OVER; }
const GameStats* model_get_stats(const GameModel *m) { return m ? &m->stats : NULL; }

static int compare_scores_desc(const void *a, const void *b) {
    return (*(int*)b - *(int*)a);
}

/**
 * @brief Sauvegarde le score dans le fichier local.
 * @param score Le score à sauvegarder.
 */
void model_save_score(int score) {
    FILE *f = fopen("assets/scores.txt", "a");
    if (f) {
        fprintf(f, "%d\n", score);
        fclose(f);
    }
}

/**
 * @brief Charge le meilleur score enregistré.
 * @return Le score le plus élevé trouvé.
 */
int model_load_high_score(void) { 
    FILE *f = fopen("assets/scores.txt","r"); 
    int h=0, s; 
    if(f) {
        while(fscanf(f,"%d",&s)==1) {
            if(s > h) h = s;
        }
        fclose(f);
    } 
    return h; 
}



/**
 * @brief Crée un projectile générique.
 * * @param m Le modèle.
 * @param x Position X.
 * @param y Position Y.
 * @param from_player true si tiré par un joueur.
 * @param from_boss true si tiré par un boss.
 */
void model_spawn_projectile(GameModel *m, float x, float y, bool from_player, bool from_boss) {
    if (!m) return;
    
    for(int i = 0; i < MAX_PROJECTILES; i++) {
        if(!m->projectiles[i].active) {
            m->projectiles[i].active = true;
            m->projectiles[i].pos.x = x;
            m->projectiles[i].pos.y = y;
            m->projectiles[i].from_player = from_player;
            m->projectiles[i].from_boss = from_boss; 
            return;
        }
    }
}

/**
 * @brief Récupère les meilleurs scores triés.
 * * @param scores Tableau alloué (taille MAX_HIGH_SCORES) à remplir.
 */
void model_get_top_scores(int *scores) {
    if (!scores) return;  
    
    for(int i=0; i<MAX_HIGH_SCORES; i++) {
        scores[i] = 0;
    }
    
    FILE *f = fopen("assets/scores.txt", "r");
    if (!f) return;

    int count = 0;
    int temp;
    while (fscanf(f, "%d", &temp) == 1) {
        count++;
    }
    rewind(f);

    if (count == 0) { 
        fclose(f);  
        return; 
    }

    int *all_scores = malloc(sizeof(int) * count);
    if (!all_scores) { 
        fprintf(stderr, "Erreur d'allocation mémoire dans model_get_top_scores\n");
        fclose(f);  
        return; 
    }

    int i = 0;
    while (fscanf(f, "%d", &all_scores[i]) == 1 && i < count) {
        i++;
    }
    fclose(f);  

    qsort(all_scores, count, sizeof(int), compare_scores_desc);
    
    for(int k=0; k<MAX_HIGH_SCORES && k<count; k++) {
        scores[k] = all_scores[k];
    }
    
    free(all_scores);
}

// Getters / Helpers (sans logique complexe)
// ============================================================
// GESTION DU MENU DE CONFIGURATION (KEYBINDINGS)
// ============================================================

/**
 * @brief Vérifie si le jeu attend une pression de touche pour le remapping.
 * @return true si le contrôleur doit capturer la prochaine touche brute.
 */
bool model_is_waiting_for_key(const GameModel *m) {
    return m ? m->waiting_for_key : false;
}

/**
 * @brief Récupère l'index de l'action actuellement sélectionnée dans le menu.
 * @return L'index (voir les defines KB_*) ou 0 par défaut.
 */
int model_get_keybind_selection(const GameModel *m) {
    return m ? m->keybind_selection : 0;
}

/**
 * @brief Navigue dans la liste des actions à configurer.
 * Gère le défilement cyclique (Haut/Bas) dans le menu des contrôles.
 * @param m Le modèle.
 * @param direction -1 pour monter, +1 pour descendre.
 */
void model_navigate_keybinding(GameModel *m, int direction) {
    if (!m) return;
    
    // Logique de boucle : Si on monte depuis le haut, on va en bas, et inversement
    if (direction > 0 && m->keybind_selection == KB_P2_SHOOT) {
        m->keybind_selection = KB_BACK; // Saut vers le bouton "Retour"
    } else if (direction < 0 && m->keybind_selection == KB_BACK) {
        m->keybind_selection = KB_P2_SHOOT;
    } else {
        m->keybind_selection += direction;
        
        // Sécurité aux bornes
        if (m->keybind_selection < 0) m->keybind_selection = 0;
        if (m->keybind_selection > KB_BACK) m->keybind_selection = KB_BACK;
    }
    
    m->events.menu_move = true;
}

/**
 * @brief Sélectionne l'action en surbrillance.
 * Si c'est une action de jeu, passe en mode "Attente de touche".
 * Si c'est "Retour", revient au menu principal.
 */
void model_select_keybinding(GameModel *m) {
    if (!m) return;
    
    if (m->keybind_selection == KB_BACK) {
        m->state = GAME_MENU;
        m->menu_selection = 0;
    } else {
        m->waiting_for_key = true; // Le contrôleur interceptera la prochaine input
    }
    m->events.menu_select = true;
}

/**
 * @brief Annule la configuration et retourne au menu.
 */
void model_back_from_keybindings(GameModel *m) {
    if (!m) return;
    m->state = GAME_MENU;
    m->menu_selection = 0;
    m->events.menu_select = true;
}

/**
 * @brief Définit manuellement l'état d'attente de touche.
 * Utilisé par le contrôleur une fois la touche capturée pour débloquer le modèle.
 */
void model_set_waiting_for_key(GameModel *m, bool waiting) {
    if (!m) return;
    m->waiting_for_key = waiting;
}

// ============================================================
// ACCESSEURS D'ÉVÉNEMENTS
// Ces fonctions permettent de savoir si un événement s'est produit 
// durant la frame courante (One-shot).
// ============================================================

bool model_has_event_shoot_player(const GameModel *m) { return m ? m->events.shoot_player : false; }
bool model_has_event_shoot_alien(const GameModel *m) { return m ? m->events.shoot_alien : false; }
bool model_has_event_shoot_boss(const GameModel *m) { return m ? m->events.shoot_boss : false; }
bool model_has_event_alien_dead(const GameModel *m) { return m ? m->events.alien_dead : false; }
bool model_has_event_boss_dead(const GameModel *m) { return m ? m->events.boss_dead : false; }
bool model_has_event_player_dead(const GameModel *m) { return m ? m->events.player_dead : false; }
bool model_has_event_level_complete(const GameModel *m) { return m ? m->events.level_complete : false; }
bool model_has_event_game_over(const GameModel *m) { return m ? m->events.game_over : false; }
bool model_has_event_spawn_nuke(const GameModel *m) { return m ? m->events.spawn_nuke : false; }
bool model_has_event_pickup_nuke(const GameModel *m) { return m ? m->events.pickup_nuke : false; }
bool model_has_event_pickup_life(const GameModel *m) { return m ? m->events.pickup_life : false; }
bool model_has_event_pickup_shield(const GameModel *m) { return m ? m->events.pickup_shield : false; }
bool model_has_event_pickup_rapid(const GameModel *m) { return m ? m->events.pickup_rapid : false; }
bool model_has_event_pickup_multi(const GameModel *m) { return m ? m->events.pickup_multi : false; }
bool model_has_event_pickup_repair(const GameModel *m) { return m ? m->events.pickup_repair : false; }
bool model_has_event_pickup_speed(const GameModel *m) { return m ? m->events.pickup_speed : false; }
bool model_has_event_menu_move(const GameModel *m) { return m ? m->events.menu_move : false; }
bool model_has_event_menu_select(const GameModel *m) { return m ? m->events.menu_select : false; }
bool model_has_event_alien_move(const GameModel *m) { return m ? m->events.alien_move : false; }

// ============================================================
// ACCESSEURS D'ÉTAT GÉNÉRAL
// ============================================================

int model_get_num_players(const GameModel *m) { return m ? m->num_players : 1; }
bool model_is_2d_mode(const GameModel *m) { return m ? m->mode_2D : false; }
int model_get_skin_selection(const GameModel *m) { return m ? m->skin_selection : 0; }
int model_get_player_lives(const GameModel *m) { return m ? m->player.lives : 0; }
int model_get_player2_lives(const GameModel *m) { return m ? m->player2.lives : 0; }

// ============================================================
// ACCESSEURS MODE AVENTURE
// ============================================================

bool model_is_adventure_mode(const GameModel *m) {
    return (m && m->adventure && m->adventure->enabled);
}

int model_get_adventure_current_level(const GameModel *m) {
    if (!m || !m->adventure) return 1;
    return m->adventure->progress.current_level;
}

bool model_is_adventure_transitioning(const GameModel *m) {
    if (!m || !m->adventure) return false;
    return m->adventure->transition.active;
}

int model_get_adventure_transition_timer(const GameModel *m) {
    if (!m || !m->adventure) return 0;
    return m->adventure->level_transition_timer;
}

float model_get_adventure_world_offset(const GameModel *m) {
    if (!m || !m->adventure) return 0.0f;
    return m->adventure->world_animation_offset;
}

int model_get_adventure_current_world(const GameModel *m) {
    if (!m || !m->adventure) return 0;
    return (int)m->adventure->current_world;
}

/**
 * @brief Copie la progression actuelle vers une structure externe.
 * Permet à la vue ou à la sauvegarde de lire les données sans accès direct.
 * @param m Le modèle.
 * @param out Pointeur générique (void*) casté en AdventureProgress*.
 */
void model_get_adventure_progress(const GameModel *m, void *out) {
    if (!m || !m->adventure || !out) return;
    
    AdventureProgress *prog = (AdventureProgress *)out;
    *prog = m->adventure->progress;
}

// ============================================================
// NETTOYAGE FIN DE FRAME
// ============================================================

/**
 * @brief Réinitialise tous les flags d'événements à false.
 * Doit être appelé par le contrôleur à la toute fin de la boucle de jeu,
 * une fois que l'audio et l'affichage ont traité les événements.
 * @param m Le modèle.
 */
void model_clear_events(GameModel *m) {
    if (!m) return;
    
    m->events.shoot_player = false;
    m->events.shoot_alien = false;
    m->events.shoot_boss = false;
    m->events.alien_dead = false;
    m->events.boss_dead = false;
    m->events.player_dead = false;
    m->events.level_complete = false;
    m->events.game_over = false;
    m->events.spawn_nuke = false;
    m->events.pickup_nuke = false;
    m->events.pickup_life = false;
    m->events.pickup_shield = false;
    m->events.pickup_rapid = false;
    m->events.pickup_multi = false;
    m->events.pickup_repair = false;
    m->events.pickup_speed = false;
    m->events.menu_move = false;
    m->events.menu_select = false;
    m->events.alien_move = false;
}