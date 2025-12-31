/**
 * @file model.h
 * @brief Définition du Modèle (MVC) : Structures de données et logique métier du jeu.
 * * Ce fichier contient toutes les structures représentant l'état du jeu (Joueurs, Ennemis, 
 * Projectiles, Bonus, etc.) ainsi que les prototypes des fonctions permettant de 
 * manipuler cet état. Le modèle ne dépend d'aucune bibliothèque graphique.
 */

#ifndef MODEL_H
#define MODEL_H

#include "config.h"
#include <stdbool.h>
#include <stdint.h>
#include "keybindings.h"

// --- CONSTANTES ET MACROS ---

#ifndef MAX_EXPLOSIONS
/** @brief Nombre maximum d'explosions simultanées. */
#define MAX_EXPLOSIONS 20
#endif

#ifndef EXPLOSION_DURATION
/** @brief Durée d'affichage d'une explosion (en frames). */
#define EXPLOSION_DURATION 15
#endif

/** @brief Nombre de meilleurs scores conservés. */
#define MAX_HIGH_SCORES 10

// --- CONSTANTES POUR KEYBINDINGS (Indices de tableau) ---
#define KB_P1_LEFT 0
#define KB_P1_RIGHT 1
#define KB_P1_UP 2
#define KB_P1_DOWN 3
#define KB_P1_SHOOT 4
#define KB_P2_LEFT 5
#define KB_P2_RIGHT 6
#define KB_P2_UP 7
#define KB_P2_DOWN 8
#define KB_P2_SHOOT 9
#define KB_PAUSE 10
#define KB_RESTART 11
#define KB_QUIT 12
#define KB_BACK 13

// --- STRUCTURES DE BASE ---

/**
 * @brief Représente une position 2D (x, y).
 */
typedef struct {
    float x, y;
} Position;

/**
 * @brief Représente un vecteur vitesse 2D.
 */
typedef struct {
    float vx, vy;
} Velocity;

/**
 * @brief Statistiques de la partie en cours.
 */
typedef struct {
    int total_shots;        /**< Nombre total de tirs effectués */
    int hits;               /**< Nombre de tirs ayant touché une cible */
    int enemies_killed;     /**< Nombre d'ennemis détruits */
    int powerups_collected; /**< Nombre de bonus ramassés */
} GameStats;

/**
 * @brief Niveaux de difficulté globaux.
 */
typedef enum {
    DIFFICULTY_EASY = 0,
    DIFFICULTY_NORMAL = 1,
    DIFFICULTY_HARD = 2
} Difficulty;

/**
 * @brief Paramètres ajustables selon la difficulté choisie.
 */
typedef struct {
    float enemy_speed_mult;      /**< Multiplicateur de vitesse des ennemis */
    float projectile_speed_mult; /**< Multiplicateur de vitesse des tirs */
    float shoot_chance_mult;     /**< Multiplicateur de fréquence de tir ennemi */
    float shoot_accuracy;        /**< Précision des tirs ennemis (non utilisé actuellement) */
    int enemy_rows;              /**< Nombre de rangées d'ennemis */
    int enemy_cols;              /**< Nombre de colonnes d'ennemis */
    int boss_health_mult;        /**< Pourcentage de vie du boss (ex: 100, 150) */
    float boss_speed_mult;       /**< Vitesse du boss */
    float powerup_drop_chance;   /**< Chance d'apparition des bonus */
    int powerup_duration_mult;   /**< Durée des bonus (%) */
    int player_starting_lives;   /**< Vies de départ */
} DifficultySettings;

/**
 * @brief Représente une explosion active.
 */
typedef struct {
    Position pos;
    int timer;      /**< Compteur décrémenté à chaque frame */
    bool active;    /**< Si false, l'emplacement est libre */
} Explosion;

/**
 * @brief Représente une particule (système SDL).
 */
typedef struct {
    Position pos;
    Velocity vel;
    int lifetime;   /**< Durée de vie restante */
    bool active;
    uint8_t r, g, b; /**< Couleur de la particule */
} Particle;

/**
 * @brief Représente un bonus (PowerUp) au sol ou en chute.
 */
typedef struct {
    Position pos;
    bool active;
    PowerUpType type;    /**< Type de bonus (Vitesse, Bouclier, etc.) */
    uint64_t spawn_time; /**< Timestamp d'apparition */
} PowerUp;

/**
 * @brief Structure complète d'un joueur.
 */
typedef struct {
    Position pos;
    int lives;                  /**< Vies restantes */
    uint64_t last_shot_time;    /**< Timestamp du dernier tir (cooldown) */
    
    // États des bonus actifs
    bool has_rapid_fire;
    uint64_t rapid_fire_end;
    bool has_shield;
    uint64_t shield_end;
    bool has_multi_shot;
    uint64_t multi_shot_end;
    bool has_speed_boost;
    uint64_t speed_boost_end;
    
    PlayerSkin skin;            /**< Apparence visuelle sélectionnée */
} Player;

/**
 * @brief Représente un ennemi standard (Alien).
 */
typedef struct {
    Position pos;
    bool alive;
    EnemyType type;         /**< Type d'ennemi (score, sprite) */
    int animation_frame;    /**< État de l'animation (bras levés/baissés) */
} Enemy;

/**
 * @brief Représente un Boss.
 */
typedef struct {
    Position pos;
    bool active;            /**< Le boss est-il présent dans le niveau ? */
    bool alive;
    int health;
    int max_health;
    int direction;          /**< Direction de déplacement horizontal */
    int phase;              /**< Phase de combat (patterns d'attaque) */
    int animation_frame;
    uint64_t last_shot_time;
} Boss;

typedef struct AdventureMode AdventureMode;

/**
 * @brief Représente un projectile (Laser).
 */
typedef struct {
    Position pos;
    bool active;
    bool from_player;       /**< true = tir du joueur, false = tir ennemi */
    bool from_boss;         /**< true = tir du boss (souvent plus gros/rapide) */
} Projectile;

/**
 * @brief Représente un bouclier destructible (Bunker).
 */
typedef struct {
    Position pos;
    int health[SHIELD_HEIGHT][SHIELD_WIDTH]; /**< Matrice de vie des blocs du bouclier */
} Shield;

/**
 * @brief Liste des événements survenus durant la frame courante.
 * Utilisé par la Vue et l'Audio pour déclencher des sons ou des effets visuels.
 */
typedef struct {
    bool shoot_player;
    bool shoot_alien;
    bool shoot_boss;
    bool alien_dead;
    bool boss_dead;
    bool player_dead;
    bool level_complete;
    bool game_over;
    bool spawn_nuke;
    bool pickup_nuke;
    bool pickup_life;
    bool pickup_shield;
    bool pickup_rapid;
    bool pickup_multi;
    bool pickup_repair;
    bool pickup_speed;
    bool menu_move;
    bool menu_select;
    bool alien_move;
} GameEvents;

/**
 * @brief Structure principale (Racine) du Modèle.
 * Contient l'intégralité de l'état du jeu.
 */
typedef struct GameModel {
    Player player;
    Player player2;                     /**< Second joueur (si num_players > 1) */
    Enemy enemies[ENEMY_ROWS][ENEMY_COLS];
    Projectile projectiles[MAX_PROJECTILES];
    Shield shields[NUM_SHIELDS];
    int num_players;                    /**< 1 ou 2 */
    
    // Effets visuels gérés par le modèle
    Explosion explosions[MAX_EXPLOSIONS];
    Particle particles[MAX_PARTICLES];
    int flash_timer;                    /**< Flash blanc écran (dégâts) */
    int shake_timer;                    /**< Tremblement écran (explosions) */
    float shake_intensity;
    int mushroom_timer;                 /**< Effet visuel "Nuke" */
    float mushroom_scale;
    
    PowerUp powerups[MAX_POWERUPS];
    Boss boss;
    GameEvents events;                  /**< Flags d'événements pour l'audio/vue */
    GameStats stats;
    
    int score;
    int level;
    int enemies_alive;
    
    // Gestion du mouvement de groupe des ennemis
    int enemy_direction;                /**< 1 (droite) ou -1 (gauche) */
    float enemy_speed;
    uint64_t last_enemy_move;
    bool enemy_should_descend;
    
    bool mode_2D;                       /**< false = Classique, true = Mouvements libres XY */
    GameState state;                    /**< État global (MENU, JEU, etc.) */
    int menu_selection;                 /**< Index de l'option sélectionnée dans le menu */
    uint64_t game_start_time;
    
    Difficulty difficulty;
    DifficultySettings difficulty_settings;
    
    AdventureMode *adventure;           /**< Pointeur vers les données du mode Aventure */
    
    // Gestion du menu de configuration des touches
    KeyBindings keybindings;
    int keybind_selection;
    bool waiting_for_key;
    int skin_selection;

    float volume;
} GameModel;

// --- FONCTIONS DU MODÈLE (model.c) ---

// ============================================================
// CRÉATION ET INITIALISATION
// ============================================================

/**
 * @brief Alloue et initialise un nouveau modèle de jeu.
 * @return Pointeur vers le GameModel créé.
 */
GameModel* model_create(void);

/**
 * @brief Libère toute la mémoire associée au modèle.
 * @param model Le modèle à détruire.
 */
void model_destroy(GameModel *model);

/**
 * @brief Initialise (ou réinitialise) les données du jeu pour une nouvelle partie.
 * @param model Le modèle à initialiser.
 */
void model_init(GameModel *model);

/**
 * @brief Prépare le niveau suivant (réinitialise ennemis et projectiles, garde le score).
 * @param model Le modèle.
 */
void model_reset_level(GameModel *model);

// ============================================================
// BOUCLE PRINCIPALE (UPDATE)
// ============================================================

/**
 * @brief Met à jour la logique du jeu pour une frame.
 * @param model Le modèle.
 * @param current_time Temps actuel en millisecondes.
 */
void model_update(GameModel *model, uint64_t current_time);

/**
 * @brief Déplace le joueur 1.
 * @param model Le modèle.
 * @param dx Déplacement en X (-1.0 à 1.0).
 * @param dy Déplacement en Y (-1.0 à 1.0).
 */
void model_move_player(GameModel *model, float dx, float dy);

/**
 * @brief Déplace le joueur 2.
 * @param model Le modèle.
 * @param dx Déplacement en X.
 * @param dy Déplacement en Y.
 */
void model_move_player2(GameModel *model, float dx, float dy);

/**
 * @brief Tente de faire tirer le joueur 1.
 * @param model Le modèle.
 * @param current_time Temps actuel (pour le cooldown).
 * @return true si le tir est parti, false sinon (cooldown ou limite atteinte).
 */
bool model_player_shoot(GameModel *model, uint64_t current_time);
/**
 * @brief Tente de faire tirer le joueur 2.
 * @param model Le modèle du jeu.
 * @param current_time Le temps actuel en millisecondes (pour gérer le cooldown).
 * @return true si le tir a été effectué, false sinon (cooldown actif ou joueur mort).
 */
bool model_player2_shoot(GameModel *model, uint64_t current_time);

// ============================================================
// SPAWNERS (GÉNÉRATEURS D'OBJETS)
// ============================================================

/**
 * @brief Crée une explosion visuelle à une position donnée.
 * @param model Le modèle du jeu.
 * @param x Position X de l'explosion.
 * @param y Position Y de l'explosion.
 */
void model_spawn_explosion(GameModel *model, float x, float y);

/**
 * @brief Génère un groupe de particules colorées.
 * @param model Le modèle du jeu.
 * @param x Position X d'émission.
 * @param y Position Y d'émission.
 * @param count Nombre de particules à générer.
 * @param r Composante Rouge (0-255).
 * @param g Composante Verte (0-255).
 * @param b Composante Bleue (0-255).
 */
void model_spawn_particles(GameModel *model, float x, float y, int count, uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Fait apparaître un bonus à la position donnée.
 * @param model Le modèle du jeu.
 * @param x Position X du bonus.
 * @param y Position Y du bonus.
 */
void model_spawn_powerup(GameModel *model, float x, float y);

/**
 * @brief Crée un projectile.
 * @param model Le modèle du jeu.
 * @param x Position X de départ.
 * @param y Position Y de départ.
 * @param from_player true si tiré par un joueur, false sinon.
 * @param from_boss true si tiré par le boss, false sinon.
 */
void model_spawn_projectile(GameModel *model, float x, float y, bool from_player, bool from_boss);

// ============================================================
// MENUS ET NAVIGATION
// ============================================================

/**
 * @brief Déplace la sélection dans les menus.
 * @param model Le modèle du jeu.
 * @param direction -1 pour haut, 1 pour bas.
 */
void model_menu_navigate(GameModel *model, int direction);

/**
 * @brief Valide l'option sélectionnée dans le menu courant.
 * Déclenche l'action associée à l'option (changement d'écran, etc.).
 * @param model Le modèle du jeu.
 */
void model_menu_select(GameModel *model);

/**
 * @brief Met le jeu en pause.
 * @param model Le modèle du jeu.
 */
void model_pause(GameModel *model);

/**
 * @brief Reprend le jeu (enlève la pause).
 * @param model Le modèle du jeu.
 */
void model_resume(GameModel *model);

/**
 * @brief Redémarre une partie complète (retour au niveau 1).
 * @param model Le modèle du jeu.
 */
void model_restart(GameModel *model);

/**
 * @brief Change la difficulté et met à jour les paramètres associés.
 * @param m Le modèle du jeu.
 * @param diff La nouvelle difficulté (DIFFICULTY_EASY, NORMAL, HARD).
 */
void model_set_difficulty(GameModel *m, Difficulty diff);

// ============================================================
// PERSISTANCE (SCORES)
// ============================================================

/**
 * @brief Sauvegarde un nouveau score dans le fichier de high scores.
 * @param score Le score à ajouter.
 */
void model_save_score(int score);

/**
 * @brief Charge le meilleur score enregistré.
 * @return Le score le plus élevé trouvé dans le fichier.
 */
int model_load_high_score(void);

/**
 * @brief Récupère la liste des meilleurs scores.
 * @param scores Tableau d'entiers (taille MAX_HIGH_SCORES) à remplir par la fonction.
 */
void model_get_top_scores(int *scores);

// ============================================================
// GESTION ÉVÉNEMENTS & CONFIG
// ============================================================

/**
 * @brief Efface les flags d'événements de la frame précédente.
 * Cette fonction doit être appelée à la fin de chaque boucle de jeu.
 * @param model Le modèle du jeu.
 */
void model_clear_events(GameModel *model);

/**
 * @brief Navigue dans le menu de configuration des touches.
 * @param m Le modèle du jeu.
 * @param direction -1 pour monter, 1 pour descendre.
 */
void model_navigate_keybinding(GameModel *m, int direction);

/**
 * @brief Sélectionne l'action à reconfigurer.
 * Passe le modèle en mode "attente de touche".
 * @param m Le modèle du jeu.
 */
void model_select_keybinding(GameModel *m);

/**
 * @brief Quitte le menu de configuration des touches et revient au menu principal.
 * @param m Le modèle du jeu.
 */
void model_back_from_keybindings(GameModel *m);

/**
 * @brief Définit l'état d'attente d'une touche (pour le remapping).
 * @param m Le modèle du jeu.
 * @param waiting true si le jeu attend une pression de touche brute, false sinon.
 */
void model_set_waiting_for_key(GameModel *m, bool waiting);


/**
 * @brief Charge la configuration des touches depuis le fichier de sauvegarde.
 * @param model Le modèle du jeu.
 */
void model_load_keybindings(GameModel *model);

/**
 * @brief Sauvegarde la configuration actuelle des touches.
 * @param model Le modèle du jeu contenant la configuration à sauver.
 */
void model_save_keybindings(const GameModel *model);

/**
 * @brief Assigne une nouvelle touche à une action spécifique.
 * @param model Le modèle du jeu.
 * @param index L'index de l'action (voir constantes KB_*).
 * @param key Le code de la nouvelle touche (Scancode).
 */
void model_set_keybinding(GameModel *model, int index, int key);


// ============================================================
// ACCESSEURS (LECTURE SEULE)
// ============================================================

/**
 * @brief Récupère le score actuel.
 * @param model Le modèle.
 * @return Le score entier.
 */
int model_get_score(const GameModel *model);

/**
 * @brief Récupère le nombre de vies du joueur 1.
 * @param model Le modèle.
 * @return Le nombre de vies restantes.
 */
int model_get_lives(const GameModel *model);

/**
 * @brief Récupère le numéro du niveau actuel (Mode Arcade).
 * @param model Le modèle.
 * @return Le niveau (1, 2, 3...).
 */
int model_get_level(const GameModel *model);

/**
 * @brief Récupère l'état global du jeu (Menu, Jeu, Pause, etc.).
 * @param model Le modèle.
 * @return L'état courant (GameState).
 */
GameState model_get_state(const GameModel *model);

/**
 * @brief Récupère les statistiques de la partie.
 * @param model Le modèle.
 * @return Un pointeur constant vers la structure GameStats.
 */
const GameStats* model_get_stats(const GameModel *model);

/**
 * @brief Récupère le nombre de joueurs actifs (1 ou 2).
 * @param model Le modèle.
 * @return Le nombre de joueurs.
 */
int model_get_num_players(const GameModel *model);

/**
 * @brief Vérifie si le mode de déplacement libre 2D est activé.
 * @param model Le modèle.
 * @return true si mode 2D, false si mode classique (1D).
 */
bool model_is_2d_mode(const GameModel *model);

/**
 * @brief Récupère l'index du skin sélectionné dans le menu.
 * @param model Le modèle.
 * @return L'index du skin.
 */
int model_get_skin_selection(const GameModel *model);

/**
 * @brief Récupère les vies du Joueur 1 (Alias explicite).
 * @param model Le modèle.
 * @return Vies restantes du J1.
 */
int model_get_player_lives(const GameModel *model);

/**
 * @brief Récupère les vies du Joueur 2.
 * @param model Le modèle.
 * @return Vies restantes du J2.
 */
int model_get_player2_lives(const GameModel *model);

// Adventure Accessors

/**
 * @brief Vérifie si le mode Aventure est activé.
 * @param m Le modèle.
 * @return true si actif, false sinon.
 */
bool model_is_adventure_mode(const GameModel *m);

/**
 * @brief Récupère le niveau actuel dans la progression Aventure.
 * @param m Le modèle.
 * @return Le numéro de niveau aventure.
 */
int model_get_adventure_current_level(const GameModel *m);

/**
 * @brief Vérifie si une transition entre deux mondes est en cours.
 * @param m Le modèle.
 * @return true si une transition est active.
 */
bool model_is_adventure_transitioning(const GameModel *m);

/**
 * @brief Récupère le temps restant pour la transition de niveau.
 * @param m Le modèle.
 * @return Le timer en frames.
 */
int model_get_adventure_transition_timer(const GameModel *m);

/**
 * @brief Récupère le décalage d'animation du monde (pour le scrolling).
 * @param m Le modèle.
 * @return L'offset float.
 */
float model_get_adventure_world_offset(const GameModel *m);

/**
 * @brief Récupère l'identifiant du monde actuel (Terre, Lune, etc.).
 * @param m Le modèle.
 * @return L'entier correspondant à l'enum WorldTheme.
 */
int model_get_adventure_current_world(const GameModel *m);

/**
 * @brief Extrait la structure de progression aventure.
 * @param m Le modèle.
 * @param out Pointeur générique (void*) vers la structure de destination.
 */
void model_get_adventure_progress(const GameModel *m, void *out);

// Keybindings Accessors

/**
 * @brief Vérifie si le jeu attend une saisie de touche pour le remapping.
 * @param m Le modèle.
 * @return true si en attente d'input.
 */
bool model_is_waiting_for_key(const GameModel *m);

/**
 * @brief Récupère l'index de l'action sélectionnée dans le menu des contrôles.
 * @param m Le modèle.
 * @return L'index de l'action (KB_*).
 */
int model_get_keybind_selection(const GameModel *m);

// Event Accessors (pour l'Audio et les Vues)

/**
 * @brief Vérifie si le joueur a tiré durant cette frame.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_shoot_player(const GameModel *m);

/**
 * @brief Vérifie si un ennemi a tiré durant cette frame.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_shoot_alien(const GameModel *m);

/**
 * @brief Vérifie si le boss a tiré durant cette frame.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_shoot_boss(const GameModel *m);

/**
 * @brief Vérifie si un alien est mort durant cette frame.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_alien_dead(const GameModel *m);

/**
 * @brief Vérifie si le boss est mort durant cette frame.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_boss_dead(const GameModel *m);

/**
 * @brief Vérifie si un joueur est mort durant cette frame.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_player_dead(const GameModel *m);

/**
 * @brief Vérifie si le niveau vient d'être complété.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_level_complete(const GameModel *m);

/**
 * @brief Vérifie si la partie est terminée (Game Over).
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_game_over(const GameModel *m);

/**
 * @brief Vérifie si une bombe nucléaire est apparue.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_spawn_nuke(const GameModel *m);

/**
 * @brief Vérifie si une bombe nucléaire a été ramassée.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_pickup_nuke(const GameModel *m);

/**
 * @brief Vérifie si une vie supplémentaire a été ramassée.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_pickup_life(const GameModel *m);

/**
 * @brief Vérifie si un bouclier a été ramassé.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_pickup_shield(const GameModel *m);

/**
 * @brief Vérifie si le tir rapide a été ramassé.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_pickup_rapid(const GameModel *m);

/**
 * @brief Vérifie si le tir multiple a été ramassé.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_pickup_multi(const GameModel *m);

/**
 * @brief Vérifie si une réparation de bouclier a été ramassée.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_pickup_repair(const GameModel *m);

/**
 * @brief Vérifie si un boost de vitesse a été ramassé.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_pickup_speed(const GameModel *m);

/**
 * @brief Vérifie si le curseur du menu a bougé.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_menu_move(const GameModel *m);

/**
 * @brief Vérifie si une sélection de menu a été validée.
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_menu_select(const GameModel *m);

/**
 * @brief Vérifie si les aliens ont bougé (pour le son de marche).
 * @param m Le modèle.
 * @return true si événement actif.
 */
bool model_has_event_alien_move(const GameModel *m);

/**
 * @brief Récupère le volume global stocké dans le modèle.
 * * Cette fonction est utilisée par la Vue pour savoir quel niveau 
 * de gain appliquer au matériel audio (SDL_Mixer).
 * * @param m Pointeur vers le modèle (const pour garantir la lecture seule).
 * @return float Le niveau de volume entre 0.0f (muet) et 1.0f (max).
 */
float model_get_volume(const GameModel *m);

/**
 * @brief Définit le volume global dans le modèle avec bornage de sécurité.
 * * Cette fonction assure que la valeur reste dans l'intervalle [0.0, 1.0].
 * Elle ne communique pas avec la carte son ; elle met simplement à jour la donnée.
 * * @param m Pointeur vers le modèle à modifier.
 * @param vol La nouvelle valeur de volume (typiquement calculée par le contrôleur).
 */
void model_set_volume(GameModel *m, float vol);

#endif // MODEL_H