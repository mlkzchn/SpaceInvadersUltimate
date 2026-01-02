/**
 * @file config.h
 * @brief Fichier de configuration global du jeu.
 * Contient les constantes, les dimensions, les paramètres de gameplay
 * et les définitions de types partagés (Enums, Commandes).
 */

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================
// DIMENSIONS ET AFFICHAGE
// ============================================================

/** @brief Largeur logique du jeu (en unités grille/ncurses). */
#define GAME_WIDTH 80

/** @brief Hauteur logique du jeu (en unités grille/ncurses). */
#define GAME_HEIGHT 35

/** @brief Largeur de la fenêtre en pixels (pour SDL). */
#define SCREEN_WIDTH 1024

/** @brief Hauteur de la fenêtre en pixels (pour SDL). */
#define SCREEN_HEIGHT 768

// ============================================================
// PARAMÈTRES DU JOUEUR
// ============================================================

/** @brief Position X de départ du joueur. */
#define PLAYER_START_X (GAME_WIDTH / 2)

/** @brief Position Y de départ du joueur. */
#define PLAYER_START_Y (GAME_HEIGHT - 4)

/** @brief Nombre de vies par défaut au démarrage. */
#define PLAYER_LIVES 3

/** @brief Vitesse de déplacement du joueur. */
#define PLAYER_SPEED 0.2f

/** @brief Temps de recharge entre deux tirs (en ms). */
#define PLAYER_SHOOT_COOLDOWN 350

// ============================================================
// PARAMÈTRES DES ENNEMIS
// ============================================================

/** @brief Nombre de rangées d'ennemis. */
#define ENEMY_ROWS 4

/** @brief Nombre de colonnes d'ennemis. */
#define ENEMY_COLS 10

/** @brief Position Y de départ de la première rangée. */
#define ENEMY_START_Y 2

/** @brief Espacement horizontal entre les ennemis. */
#define ENEMY_SPACING_X 7

/** @brief Espacement vertical entre les ennemis. */
#define ENEMY_SPACING_Y 3

/** @brief Délai initial de déplacement des ennemis (ms). */
#define ENEMY_MOVE_DELAY 600

/** @brief Probabilité qu'un ennemi tire à chaque frame. */
#define ENEMY_SHOOT_CHANCE 0.002f

// ============================================================
// BOSS
// ============================================================

/** @brief Points de vie par défaut du boss. */
#define BOSS_HEALTH 5

/** @brief Largeur physique du boss. */
#define BOSS_WIDTH 10.0f

/** @brief Hauteur physique du boss. */
#define BOSS_HEIGHT 7.0f

/** @brief Temps de recharge du tir du boss (ms). */
#define BOSS_SHOOT_COOLDOWN 2700

/** @brief Vitesse de déplacement du boss. */
#define BOSS_MOVE_SPEED 0.18f

// ============================================================
// SYSTÈMES DE JEU
// ============================================================

/** @brief Nombre maximum de projectiles actifs simultanément. */
#define MAX_PROJECTILES 100

/** @brief Vitesse des projectiles. */
#define PROJECTILE_SPEED 0.8f

/** @brief Nombre de boucliers de protection. */
#define NUM_SHIELDS 4

/** @brief Largeur d'un bouclier (en blocs). */
#define SHIELD_WIDTH 10

/** @brief Hauteur d'un bouclier (en blocs). */
#define SHIELD_HEIGHT 5

/** @brief Position Y des boucliers. */
#define SHIELD_Y (GAME_HEIGHT - 9)

/** @brief Points de vie d'un bloc de bouclier. */
#define SHIELD_HEALTH 20

// ============================================================
// BONUS (POWER-UPS)
// ============================================================

/** @brief Nombre maximum de bonus au sol. */
#define MAX_POWERUPS 3

/** @brief Chance qu'un ennemi lâche un bonus (0.0 à 1.0). */
#define POWERUP_DROP_CHANCE 0.90f

/** @brief Durée d'effet d'un bonus (ms). */
#define POWERUP_DURATION 8000

/** @brief Vitesse de chute des bonus. */
#define POWERUP_FALL_SPEED 0.1f

// ============================================================
// EFFETS VISUELS
// ============================================================

/** @brief Nombre maximum de particules actives. */
#define MAX_PARTICLES 300

/** @brief Durée de vie d'une particule (frames). */
#define PARTICLE_LIFETIME 40

/** @brief Nombre maximum d'explosions actives. */
#define MAX_EXPLOSIONS 20

/** @brief Durée d'une explosion (frames). */
#define EXPLOSION_DURATION 20

// ============================================================
// SYSTÈME TECHNIQUE & AUDIO
// ============================================================

/** @brief Images par seconde cibles. */
#define FPS 60

/** @brief Durée d'une frame en ms. */
#define FRAME_TIME (1000 / FPS)

/** @brief Fréquence d'échantillonnage audio (Hz). */
#define AUDIO_FREQUENCY 44100

/** @brief Nombre de canaux audio (2 = Stéréo). */
#define AUDIO_CHANNELS 2

/** @brief Taille du buffer audio. */
#define AUDIO_CHUNK_SIZE 2048

// ============================================================
// SCORING
// ============================================================

#define SCORE_ENEMY_HIT 10
#define SCORE_LEVEL_COMPLETE 100
#define SCORE_BOSS_KILL 1000

// ============================================================
// ÉNUMÉRATIONS ET TYPES
// ============================================================

/**
 * @brief Valeurs en points associées aux types d'ennemis.
 */
typedef enum {
    ENEMY_TYPE_1 = 30, /**< Ennemi le plus fort/loin */
    ENEMY_TYPE_2 = 20, /**< Ennemi moyen */
    ENEMY_TYPE_3 = 10  /**< Ennemi faible/proche */
} EnemyType;

/**
 * @brief Types de bonus ramassables.
 */
typedef enum {
    POWERUP_RAPID_FIRE,   /**< Augmente la cadence de tir */
    POWERUP_SHIELD,       /**< Ajoute un bouclier temporaire au vaisseau */
    POWERUP_MULTI_SHOT,   /**< Tir triple */
    POWERUP_NUKE,         /**< Détruit tous les ennemis à l'écran */
    POWERUP_LIFE,         /**< Donne une vie supplémentaire */
    POWERUP_REPAIR,       /**< Répare les boucliers au sol */
    POWERUP_SPEED,        /**< Augmente la vitesse de déplacement */
    POWERUP_COUNT         /**< Nombre total de types de powerups */
} PowerUpType;

/**
 * @brief États possibles de la machine à états du jeu.
 */
typedef enum {
    GAME_MENU,              /**< Menu principal */
    GAME_MODE_SELECT,       /**< Sélection du mode (1 ou 2 joueurs) */
    GAME_KEYBINDINGS,       /**< Configuration des touches */
    GAME_DIFFICULTY_SELECT, /**< Sélection de la difficulté */
    GAME_HIGH_SCORES,       /**< Tableau des scores */
    GAME_ADVENTURE_SELECT,  /**< Sélection du niveau aventure */
    GAME_VOLUME_SETTINGS,   /**< Réglage du volume */
    GAME_RUNNING,           /**< En cours de jeu (Niveau classique) */
    GAME_BOSS_FIGHT,        /**< Combat de boss en cours */
    GAME_PAUSED,            /**< Jeu en pause */
    GAME_OVER,              /**< Écran de fin de partie (Défaite) */
    GAME_VICTORY,           /**< Écran de victoire */
    GAME_SKIN_SELECT        /**< Sélection de l'apparence du vaisseau */
} GameState;

/**
 * @brief Commandes abstraites générées par les Vues et traitées par le Contrôleur.
 * Indépendantes du périphérique d'entrée (Clavier, Manette).
 */
typedef enum {
    CMD_NONE,
    
    // Commandes Joueur 1
    CMD_MOVE_LEFT,
    CMD_MOVE_RIGHT,
    CMD_MOVE_UP,
    CMD_MOVE_DOWN,
    CMD_SHOOT,

    // Commandes Joueur 2
    CMD_P2_MOVE_LEFT,
    CMD_P2_MOVE_RIGHT,
    CMD_P2_MOVE_UP,
    CMD_P2_MOVE_DOWN,
    CMD_P2_SHOOT,

    // Commandes Système
    CMD_PAUSE,
    CMD_QUIT,
    CMD_RESTART,
    
    // Navigation Menu
    CMD_MENU_UP,
    CMD_MENU_DOWN,
    CMD_MENU_SELECT,
    
    // Commandes spéciales pour le remapping des touches
    CMD_KEYBIND_INPUT_SDL,      /**< La Vue SDL a capturé une touche brute */
    CMD_KEYBIND_INPUT_NCURSES   /**< La Vue Ncurses a capturé une touche brute */
} Command;


/**
 * @brief Skins disponibles pour le vaisseau du joueur.
 */
typedef enum {
    SKIN_CLASSIC = 0,
    SKIN_HEAVY,
    SKIN_STEALTH,
    SKIN_ALIEN,
    SKIN_COUNT
} PlayerSkin;


#endif // CONFIG_H