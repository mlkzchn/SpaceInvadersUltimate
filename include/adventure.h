/**
 * @file adventure.h
 * @brief Gestion du mode Aventure, de la progression, des niveaux et des boss.
 * Ce module gère la logique spécifique au mode histoire : enchaînement des niveaux,
 * sauvegarde de la progression, comportements des boss et cinématiques.
 */

#ifndef ADVENTURE_H
#define ADVENTURE_H

#include <stdbool.h>
#include <stdint.h>

// --- CONSTANTES ---
#define MAX_ADVENTURE_LEVELS 15  /**< Nombre total de niveaux dans le mode aventure. */
#define WORLDS_COUNT 5           /**< Nombre de mondes différents (thèmes). */
#define LEVELS_PER_WORLD 3       /**< Nombre de niveaux par monde (2 normaux + 1 boss). */

// --- DÉCLARATIONS ANTICIPÉES ---
typedef struct GameModel GameModel;

// --- ENUMS ---

/**
 * @brief Thèmes visuels des mondes.
 * Définit l'ambiance graphique et sonore de chaque étape du voyage.
 */
typedef enum {
    WORLD_EARTH,    /**< La Terre (Départ). */
    WORLD_MOON,     /**< La Lune. */
    WORLD_ASTEROID, /**< Champ d'astéroïdes. */
    WORLD_PORTAL,   /**< Portail dimensionnel. */
    WORLD_VOID      /**< Le Néant (Monde final). */
} WorldTheme;

/**
 * @brief Types de Boss rencontrés.
 * Chaque boss possède une IA et des patterns d'attaque spécifiques.
 */
typedef enum {
    BOSS_COMMANDER, /**< Le Commandant : Premier boss */
    BOSS_EXTRACTOR, /**< L'Extracteur. */
    BOSS_DESTROYER, /**< Le Destructeur */
    BOSS_GUARDIAN,  /**< Le Gardien : Protège le portail avec des boucliers. */
    BOSS_EMPEROR    /**< L'Empereur : Boss final utilisant toutes les capacités. */
} BossType;

/**
 * @brief Capacités spéciales des boss (Flags binaires).
 * Permet de combiner plusieurs pouvoirs pour un même boss.
 */
typedef enum {
    BOSS_ABILITY_NONE = 0,            /**< Aucune capacité spéciale. */
    BOSS_ABILITY_RAPID_FIRE = 1 << 0, /**< Tir rapide temporaire. */
    BOSS_ABILITY_SHIELD = 1 << 1,     /**< Bouclier temporaire invulnérable. */
    BOSS_ABILITY_TELEPORT = 1 << 2,   /**< Téléportation aléatoire sur l'écran. */
    BOSS_ABILITY_SUMMON = 1 << 3,     /**< Invoque des sbires (minions). */
    BOSS_ABILITY_LASER = 1 << 4,      /**< Tir laser continu ou à balayage. */
} BossAbility;

/**
 * @brief Types de cinématiques scénarisées.
 * Identifie la séquence narrative à jouer entre les niveaux.
 */
typedef enum {
    CINEMATIC_NONE,        /**< Pas de cinématique en cours. */
    CINEMATIC_OPENING,     /**< Introduction du jeu. */
    CINEMATIC_TO_MOON,     /**< Transition Terre -> Lune. */
    CINEMATIC_TO_ASTEROID, /**< Transition Lune -> Astéroïdes. */
    CINEMATIC_TO_PORTAL,   /**< Transition Astéroïdes -> Portail. */
    CINEMATIC_TO_VOID,     /**< Transition Portail -> Néant. */
    CINEMATIC_VICTORY      /**< Cinématique de fin de jeu. */
} CinematicType;

// --- STRUCTURES ---

/**
 * @brief Configuration statique d'un niveau.
 * Contient toutes les constantes d'équilibrage pour un niveau donné.
 */
typedef struct AdventureLevel {
    int level_number;           /**< Numéro du niveau (1 à MAX_ADVENTURE_LEVELS). */
    WorldTheme world;           /**< Thème visuel du niveau. */
    bool is_boss_level;         /**< true si le niveau se termine par un boss. */
    BossType boss_type;         /**< Le type de boss (si is_boss_level est true). */
    int boss_abilities;         /**< Masque de bits des capacités du boss. */
    int enemy_rows;             /**< Nombre de rangées d'ennemis standards. */
    int enemy_cols;             /**< Nombre de colonnes d'ennemis standards. */
    float enemy_speed_mult;     /**< Multiplicateur de vitesse des ennemis (base 1.0). */
    float enemy_fire_rate_mult; /**< Multiplicateur de fréquence de tir des ennemis. */
    int score_multiplier;       /**< Facteur de score pour ce niveau. */
    float powerup_chance_mult;  /**< Multiplicateur de chance d'apparition des bonus. */
} AdventureLevel;

/**
 * @brief État de progression du joueur (sauvegardable).
 * Structure sérialisée pour sauvegarder/charger la partie.
 */
typedef struct AdventureProgress {
    int current_level;                          /**< Niveau actuel (bloqué à MAX_ADVENTURE_LEVELS). */
    int highest_level_reached;                  /**< Niveau max atteint dans cette sauvegarde. */
    int total_score;                            /**< Score cumulé sur l'aventure. */
    bool level_completed[MAX_ADVENTURE_LEVELS]; /**< Tableau des niveaux terminés. */
    int total_enemies_killed;                   /**< Statistique : total ennemis tués. */
    int total_bosses_defeated;                  /**< Statistique : total boss vaincus. */
    int total_deaths;                           /**< Statistique : nombre de morts. */
    int score;                                  /**< Score de la session courante. */
    int lives;                                  /**< Vies restantes. */
    bool game_completed;                        /**< true si le jeu a été fini une fois. */
} AdventureProgress;

/**
 * @brief Gestion de l'animation de transition entre les mondes.
 * Gère l'effet visuel "Warp Speed" ou changement de décor.
 */
typedef struct WorldTransition {
    bool active;           /**< true si une transition est en cours. */
    WorldTheme from_world; /**< Monde d'origine. */
    WorldTheme to_world;   /**< Monde de destination. */
    int frame;             /**< Compteur de frames actuel de l'animation. */
    int max_frames;        /**< Durée totale de l'animation en frames. */
    float progress;        /**< Progression normalisée (0.0 à 1.0). */
} WorldTransition;

/**
 * @brief Données dynamiques d'un boss actif.
 * Étend la structure Boss standard avec des données spécifiques à l'aventure.
 */
typedef struct AdventureBoss {
    Boss base;                    /**< Structure de base (position, vie) héritée de model.h. */
    BossType type;                /**< Type du boss actuel. */
    int abilities;                /**< Masque de bits des capacités actives. */
    bool shield_active;           /**< true si le bouclier est actif. */
    int shield_health;            /**< Points de vie du bouclier. */
    uint64_t last_teleport;       /**< Timestamp de la dernière téléportation. */
    uint64_t last_summon;         /**< Timestamp de la dernière invocation. */
    uint64_t last_laser;          /**< Timestamp du dernier tir laser. */
    int active_minions;           /**< Nombre de sbires actuellement en vie. */
    Position minion_positions[10];/**< Positions des sbires invoqués. */
    bool minion_alive[10];        /**< État de vie des sbires. */
    int minion_health[10];        /**< PV des sbires. */
    int timer_ability;            /**< Timer général pour les compétences cycliques. */
    int attack_pattern;           /**< Index du pattern d'attaque en cours. */
    int pattern_phase;            /**< Phase dans le pattern actuel. */
} AdventureBoss;

/**
 * @brief État global du mode Aventure.
 * Conteneur principal pour toutes les données du module Aventure.
 */
typedef struct AdventureMode {
    bool enabled;                    /**< true si le jeu est en mode Aventure. */
    AdventureProgress progress;      /**< Données de progression du joueur. */
    AdventureLevel current_level_config; /**< Configuration du niveau en cours. */
    AdventureBoss boss;              /**< Données du boss (si niveau boss). */
    WorldTransition transition;      /**< État de la transition de monde. */
    WorldTheme current_world;        /**< Thème du monde actuel. */
    float world_animation_offset;    /**< Décalage pour le scrolling du fond. */
    int level_transition_timer;      /**< Timer avant de passer au niveau suivant. */
    int next_level;                  /**< Numéro du prochain niveau à charger. */
} AdventureMode;

/**
 * @brief Données pour le rendu des cinématiques.
 * Structure intermédiaire passée à la Vue pour afficher les cutscenes.
 */
typedef struct SpaceCinematic{
    bool active;            /**< true si une cinématique doit être affichée. */
    CinematicType type;     /**< Type de la cinématique. */
    int frame;              /**< Frame actuelle de la cinématique. */
    int max_frames;         /**< Durée totale. */
    float progress;         /**< Progression (0.0 à 1.0). */
    float camera_zoom;      /**< Niveau de zoom de la caméra virtuelle. */
    float camera_rotation;  /**< Rotation de la caméra. */
    float camera_x, camera_y; /**< Position de la caméra. */
    float planet_x, planet_y; /**< Position de la planète dans la scène. */
    float planet_rotation;  /**< Rotation de la planète. */
    float planet_scale;     /**< Échelle de la planète. */
    float particle_density; /**< Densité des étoiles/particules. */
    float warp_effect;      /**< Intensité de l'effet de vitesse lumière. */
    char title[64];         /**< Titre principal affiché (ex: "THE MOON"). */
    char subtitle[128];     /**< Sous-titre ou texte narratif. */
    int text_alpha;         /**< Transparence du texte (0-255). */
} SpaceCinematic;

// --- FONCTIONS ---

/**
 * @brief Initialise le mode aventure avec les valeurs par défaut.
 * Prépare la structure pour une nouvelle session (ne charge pas la sauvegarde).
 * @param adv Pointeur vers la structure AdventureMode à initialiser.
 */
void adventure_init(AdventureMode *adv);

/**
 * @brief Charge la progression depuis un fichier ou la mémoire persistante.
 * @param progress Pointeur vers la structure où charger les données.
 */
void adventure_load_progress(AdventureProgress *progress);

/**
 * @brief Sauvegarde la progression actuelle.
 * Écrit l'état complet dans le fichier de sauvegarde.
 * @param progress Pointeur vers les données à sauvegarder.
 */
void adventure_save_progress(const AdventureProgress *progress);

/**
 * @brief Récupère la configuration d'un niveau spécifique.
 * @param level Numéro du niveau (1-15).
 * @return Pointeur constant vers la configuration du niveau (table statique).
 */
const AdventureLevel* adventure_get_level_config(int level);

/**
 * @brief Obtient le thème du monde associé à un niveau.
 * @param level Numéro du niveau.
 * @return Le thème (WORLD_EARTH, WORLD_MOON, etc.).
 */
WorldTheme adventure_get_world_for_level(int level);

/**
 * @brief Vérifie si un niveau est un combat de boss.
 * @param level Numéro du niveau.
 * @return true si c'est un niveau boss, false sinon.
 */
bool adventure_is_boss_level(int level);

/**
 * @brief Configure le modèle pour démarrer un niveau spécifique.
 * Initialise les ennemis, le boss (si nécessaire) et le décor.
 * @param model Le modèle du jeu.
 * @param level Le numéro du niveau à lancer.
 */
void adventure_start_level(GameModel *model, int level);

/**
 * @brief Marque le niveau actuel comme terminé et prépare le suivant.
 * Met à jour la progression et déclenche les transitions.
 * @param model Le modèle du jeu.
 */
void adventure_complete_level(GameModel *model);

/**
 * @brief Initialise une structure de boss pour le combat.
 * @param boss Pointeur vers le boss à initialiser.
 * @param type Le type de boss.
 * @param level Le niveau de difficulté ou niveau de jeu associé (pour scaling).
 */
void adventure_boss_init(AdventureBoss *boss, BossType type, int level);

/**
 * @brief Met à jour l'IA et les actions du boss.
 * Gère les mouvements, tirs et capacités spéciales.
 * @param model Le modèle du jeu contenant le boss.
 * @param current_time Temps actuel en millisecondes.
 */
void adventure_boss_update(GameModel *model, uint64_t current_time);

/**
 * @brief Applique des dégâts au boss actif.
 * @param model Le modèle du jeu.
 * @param damage Quantité de dégâts à infliger.
 */
void adventure_boss_take_damage(GameModel *model, int damage);

/**
 * @brief Démarre une transition visuelle entre deux mondes.
 * @param model Le modèle du jeu.
 * @param to_world Le monde de destination.
 */
void adventure_start_transition(GameModel *model, WorldTheme to_world);

/**
 * @brief Met à jour l'animation de transition.
 * Doit être appelé à chaque frame durant une transition.
 * @param model Le modèle du jeu.
 */
void adventure_update_transition(GameModel *model);

/**
 * @brief Vérifie si une transition de monde est en cours.
 * @param model Le modèle du jeu.
 * @return true si une transition est active.
 */
bool adventure_is_transitioning(const GameModel *model);

/**
 * @brief Mise à jour générale du mode aventure (appelée à chaque frame).
 * Orchestre les updates de boss, de transitions et de cinématiques.
 * @param model Le modèle du jeu.
 * @param current_time Temps actuel en ms.
 */
void adventure_update(GameModel *model, uint64_t current_time);

/**
 * @brief Récupère les couleurs dominantes d'un monde.
 * Utile pour adapter l'interface ou les effets de particules au thème.
 * @param world Le thème du monde.
 * @param[out] r Pointeur vers la composante rouge (0-255).
 * @param[out] g Pointeur vers la composante verte (0-255).
 * @param[out] b Pointeur vers la composante bleue (0-255).
 */
void adventure_get_world_colors(WorldTheme world, int *r, int *g, int *b);

/**
 * @brief Retourne le nom lisible d'un monde.
 * @param world Le thème du monde.
 * @return Chaîne de caractères du nom (ex: "The Moon").
 */
const char* adventure_get_world_name(WorldTheme world);

/**
 * @brief Retourne le nom lisible d'un boss.
 * @param type Le type de boss.
 * @return Chaîne de caractères du nom.
 */
const char* adventure_get_boss_name(BossType type);

/**
 * @brief Déclenche la cinématique d'ouverture du jeu.
 * @param model Le modèle du jeu.
 */
void adventure_trigger_opening_cinematic(GameModel *model);

/**
 * @brief Vérifie si une cinématique est en cours de lecture.
 * @note Cette fonction vérifie l'état global, indépendamment d'un modèle spécifique.
 * @return true si une cinématique est active.
 */
bool adventure_is_cinematic_active(void);

/**
 * @brief Récupère les données de rendu de la cinématique en cours.
 * @param out Pointeur vers la structure SpaceCinematic à remplir.
 * @return true si les données ont été récupérées, false si aucune cinématique active.
 */
bool adventure_get_cinematic_data(SpaceCinematic *out);

#endif // ADVENTURE_H