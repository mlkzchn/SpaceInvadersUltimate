/**
 * @file view_sdl.c
 * @brief Implémentation de la Vue graphique avec SDL3.
 * Gère le rendu haute définition, les sprites en pixel art,
 * les effets de lumière (glow), les particules et les entrées (Clavier/Manette).
 */

#include "view.h"
#include "config.h"
#include "audio.h"
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <math.h> 
#include "adventure.h"

#include "keybindings.h"

// ============================================================
// SYSTÈME DE PARTICULES & VISUELS
// ============================================================

#define MAX_TRAILS 500

#define MAX_VISUAL_PARTICLES 1000
#define MAX_VISUAL_EXPLOSIONS 50


/** * @brief Structure pour une traînée de particule.
 * Utilisée pour créer des effets de mouvement fluides.
 */
typedef struct {
    float x, y;         /**< Position actuelle */
    float vx, vy;       /**< Vecteur vitesse */
    int lifetime;       /**< Durée de vie restante (en frames) */
    int max_lifetime;   /**< Durée de vie initiale (pour calcul alpha) */
    uint8_t r, g, b;    /**< Couleur de la particule */
    float size;         /**< Taille en pixels */
} Trail;

typedef struct {
    float x, y;
    float vx, vy;
    float life;
    float decay;
    uint8_t r, g, b;
    bool active;
} VisualParticle;

typedef struct {
    float x, y;
    int timer;
    int intensity;
    bool active;
    int max_frames;
    int frame;

} VisualExplosion;


#define MAX_GLOWS 100

/** * @brief Structure pour un effet de lueur (Glow) autour des objets.
 */
typedef struct {
    float x, y;         /**< Centre du halo */
    float radius;       /**< Rayon du halo */
    int lifetime;       /**< Durée de vie */
    uint8_t r, g, b;    /**< Couleur de la lumière */
    float intensity;    /**< Intensité (Facteur alpha) */
} Glow;

// ============================================================
// SPRITES PIXEL ART (Hardcodés)
// ============================================================

// MONDE 3 : ASTEROID (Sprite Rocher)
static const uint8_t SPRITE_ROCKS[8][11] = {
    {0,0,0,1,1,1,1,0,0,0,0}, 
    {0,0,1,1,1,1,1,1,1,0,0},
    {0,1,1,1,1,1,1,1,1,1,0},
    {1,1,1,0,0,1,1,1,1,1,1},
    {1,1,1,0,0,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,0,0,1,1}, 
    {0,1,1,1,1,1,1,1,1,1,0},
    {0,0,1,1,1,1,1,1,0,0,0}  
};

// MONDE 3 : ASTEROID F2 (Animation Frame 2)
static const uint8_t SPRITE_ROCKS_F2[8][11] = {
    {0,0,0,0,1,1,1,1,0,0,0},
    {0,0,1,1,1,1,1,1,1,0,0},
    {0,1,1,1,1,1,1,1,1,1,0},
    {1,1,1,1,1,1,0,0,1,1,1},
    {1,1,0,0,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1},
    {0,1,1,1,1,1,1,1,1,1,0},
    {0,0,0,1,1,1,1,0,0,0,0}
};

// --- PROTOTYPES DES FONCTIONS GRAPHIQUES ---
static void draw_simple_text(SDL_Renderer *r, const char *text, float x, float y, float size, int red, int green, int blue);
static void draw_glow(SDL_Renderer *r, float x, float y, float radius, uint8_t r_col, uint8_t g_col, uint8_t b_col, uint8_t alpha);
static void draw_gradient_rect(SDL_Renderer *r, SDL_FRect rect, uint8_t r1, uint8_t g1, uint8_t b1, uint8_t r2, uint8_t g2, uint8_t b2, bool vertical);
static void draw_border_glow(SDL_Renderer *r, SDL_FRect rect, uint8_t r_col, uint8_t g_col, uint8_t b_col);
static void draw_glowing_text(SDL_Renderer *r, const char *text, float x, float y, float size, int red, int green, int blue);

// ... (Définitions des autres sprites: SPRITE_ALIEN1_F1, SPRITE_PLAYER, SPRITE_BOSS, etc.)
// Note: Ces sprites sont définis comme des matrices binaires 0/1 pour faciliter le rendu pixel par pixel.

static const uint8_t SPRITE_ALIEN1_F1[8][11] = {
    {0,0,1,0,0,0,0,0,1,0,0}, {0,0,0,1,0,0,0,1,0,0,0}, {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,0,1,1,1,0,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1}, {1,0,1,1,1,1,1,1,1,0,1}, {1,0,1,0,0,0,0,0,1,0,1}, {0,0,0,1,1,0,1,1,0,0,0}
};

static const uint8_t SPRITE_ALIEN2_F1[8][11] = {
    {0,0,0,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,1,1,1,1,1,1,1,0}, {1,1,0,1,1,1,1,1,0,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, {0,0,1,0,1,1,1,0,1,0,0}, {0,1,0,1,0,0,0,1,0,1,0}, {0,0,1,0,0,0,0,0,1,0,0}
};

static const uint8_t SPRITE_ALIEN3_F1[8][11] = {
    {0,0,0,0,1,1,1,0,0,0,0}, {0,0,0,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,0,1,1,1,0,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1}, {0,0,0,1,0,0,0,1,0,0,0}, {0,0,1,0,1,0,1,0,1,0,0}, {0,1,0,0,0,0,0,0,0,1,0}
};

static const uint8_t SPRITE_PLAYER[8][11] = {
    {0,0,0,0,0,1,0,0,0,0,0}, {0,0,0,0,1,1,1,0,0,0,0}, {0,0,0,0,1,1,1,0,0,0,0}, {0,1,1,1,1,1,1,1,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1,1,1,1}
};

static const uint8_t SPRITE_BOSS[12][16] = {
    {0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0}, {0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0},
    {0,1,1,0,1,1,1,1,1,1,1,1,0,1,1,0}, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}, {1,0,1,1,1,0,0,1,1,0,0,1,1,1,0,1},
    {1,0,1,1,1,0,0,1,1,0,0,1,1,1,0,1}, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}, {0,1,1,1,1,0,1,1,1,1,0,1,1,1,1,0},
    {0,0,1,1,0,0,0,1,1,0,0,0,1,1,0,0}, {0,0,0,0,0,0,1,1,1,1,0,0,0,0,0,0}, {0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0}
};

static const uint8_t SPRITE_MUSHROOM_CLOUD[16][16] = {
    {0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0}, {0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0},
    {0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0}, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0}, {0,0,1,1,1,1,1,0,0,1,1,1,1,1,0,0}, {0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0}, 
    {0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0}, {0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0}, {0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0}, 
    {0,0,0,0,1,1,1,1,1,1,1,1,0,0,0,0}, {0,0,0,1,1,1,1,1,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,1,1,1,1,1,0,0}, 
    {0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0} 
};

// ... (Autres définitions de sprites omises pour brièveté : LUNAR, ROCK, TECH, VOID et leurs animations F2, ainsi que les icônes de powerups)
// Ces tableaux contiennent les matrices de pixels pour chaque type d'ennemi et d'objet.

// MONDE 2 : LUNAR
static const uint8_t SPRITE_LUNAR[8][11] = {
    {0,0,0,1,0,0,0,1,0,0,0},
    {0,0,1,1,1,1,1,1,1,0,0},
    {0,1,1,0,1,1,1,0,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, 
    {0,1,1,1,1,1,1,1,1,1,0}, 
    {0,0,1,0,1,0,1,0,1,0,0}, 
    {0,1,0,0,0,0,0,0,0,1,0}  
};

// MONDE 3 : ASTEROID
static const uint8_t SPRITE_ROCK[8][11] = {
    {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,1,1,1,1,1,1,1,0}, {1,1,0,0,1,1,1,0,0,1,1}, {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, {1,1,0,0,1,1,1,0,0,1,1}, {0,1,1,1,0,0,0,1,1,1,0}, {0,0,1,0,0,0,0,0,1,0,0}
};

// MONDE 4 : GALAXY
static const uint8_t SPRITE_TECH[8][11] = {
    {0,0,0,0,0,1,0,0,0,0,0}, {0,0,0,0,1,1,1,0,0,0,0}, {0,1,1,1,1,1,1,1,1,1,0}, {1,1,0,1,1,1,1,1,0,1,1},
    {1,0,0,1,1,1,1,1,0,0,1}, {1,0,0,0,1,1,1,0,0,0,1}, {0,1,0,0,0,1,0,0,0,1,0}, {0,0,1,0,0,0,0,0,1,0,0}
};

// MONDE 5 : VOID
static const uint8_t SPRITE_VOID[8][11] = {
    {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,1,1,1,1,1,1,1,0}, {1,1,0,1,1,1,1,1,0,1,1}, {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1,1,1,1}, {1,0,1,0,1,0,1,0,1,0,1}, {1,0,0,0,1,0,1,0,0,0,1}
};

// MONDE 2 : LUNAR F2 
static const uint8_t SPRITE_LUNAR_F2[8][11] = {
    {0,0,1,0,0,0,0,0,1,0,0}, 
    {0,0,1,1,1,1,1,1,1,0,0},
    {0,1,1,0,1,1,1,0,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1},
    {0,1,1,1,1,1,1,1,1,1,0},
    {0,0,1,0,0,1,0,0,1,0,0},
    {1,0,0,0,0,0,0,0,0,0,1}
};

// MONDE 3 : ASTEROID F2
static const uint8_t SPRITE_ROCK_F2[8][11] = {
    {0,0,0,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,0,0,1,1,1,0,0,1}, {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, {1,0,0,1,1,1,0,0,1,1,1}, {1,1,1,0,0,0,1,1,1,0,0}, {0,0,1,0,0,0,0,0,1,0,0}
};

// MONDE 4 : GALAXY F2
static const uint8_t SPRITE_TECH_F2[8][11] = {
    {0,0,0,0,0,1,0,0,0,0,0}, {0,0,0,0,1,1,1,0,0,0,0}, {0,0,0,1,1,1,1,1,0,0,0}, {0,0,1,0,1,1,1,0,1,0,0},
    {0,1,0,1,1,1,1,1,0,1,0}, {1,0,0,0,1,1,1,0,0,0,1}, {0,1,0,0,0,1,0,0,0,1,0}, {0,0,1,1,0,0,0,1,1,0,0}
};

// MONDE 5 : VOID F2
static const uint8_t SPRITE_VOID_F2[8][11] = {
    {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,1,1,1,1,1,1,1,0}, {1,1,0,1,1,1,1,1,0,1,1}, {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1,1,1,1}, {0,1,0,1,0,1,0,1,0,1,0}, {0,0,1,0,1,0,1,0,1,0,0}
};


static const uint8_t SPRITE_ALIEN1_F2[8][11] = {
    {0,0,1,0,0,0,0,0,1,0,0}, {1,0,0,1,0,0,0,1,0,0,1}, {1,0,1,1,1,1,1,1,1,0,1}, {1,1,1,0,1,1,1,0,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, {0,1,1,1,1,1,1,1,1,1,0}, {0,0,1,0,0,0,0,0,1,0,0}, {0,1,0,0,0,0,0,0,0,1,0}
};

static const uint8_t SPRITE_ALIEN2_F2[8][11] = {
    {0,0,0,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,1,1,1,1,1,1,1,0}, {1,1,0,1,1,1,1,1,0,1,1},
    {1,1,1,1,1,1,1,1,1,1,1}, {0,0,1,0,1,1,1,0,1,0,0}, {0,1,0,0,0,0,0,0,0,1,0}, {0,0,1,0,0,0,0,0,1,0,0}
};


static const uint8_t SPRITE_ALIEN3_F2[8][11] = {
    {0,0,0,0,1,1,1,0,0,0,0}, {0,0,0,1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,1,1,1,0,0}, {0,1,1,0,1,1,1,0,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1}, {0,0,0,1,0,0,0,1,0,0,0}, {0,0,1,0,1,0,1,0,1,0,0}, {1,0,0,0,0,0,0,0,0,0,1}
};



// Powerups Icons
static const uint8_t ICON_LIFE[8][8] = {{0,1,1,0,0,1,1,0}, {1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1}, {0,1,1,1,1,1,1,0}, {0,0,1,1,1,1,0,0}, {0,0,0,1,1,0,0,0}, {0,0,0,0,0,0,0,0}};
static const uint8_t ICON_REPAIR[8][8] = {{0,1,1,1,0,0,0,0}, {1,1,0,1,1,0,0,0}, {1,1,1,1,1,0,0,0}, {0,0,1,1,1,1,0,0}, {0,0,0,1,1,1,1,0}, {0,0,0,0,1,1,1,1}, {0,0,0,0,0,1,1,1}, {0,0,0,0,0,0,1,1}};
static const uint8_t ICON_NUKE[8][8] = {{0,0,1,1,1,1,0,0}, {0,1,1,1,1,1,1,0}, {1,1,0,1,1,0,1,1}, {1,1,1,1,1,1,1,1}, {1,1,1,1,1,1,1,1}, {0,1,1,1,1,1,1,0}, {0,0,1,1,1,1,0,0}, {0,0,0,1,1,0,0,0}};
static const uint8_t ICON_SPEED[8][8] = {{0,0,0,1,1,0,0,0}, {0,0,1,1,0,0,0,0}, {0,1,1,0,0,0,0,0}, {1,1,1,1,1,1,0,0}, {0,0,0,0,1,1,0,0}, {0,0,0,1,1,0,0,0}, {0,0,1,1,0,0,0,0}, {0,1,1,0,0,0,0,0}};
static const uint8_t ICON_SHIELD[8][8] = {{0,1,1,1,1,1,1,0}, {1,1,0,0,0,0,1,1}, {1,1,0,0,0,0,1,1}, {1,1,0,0,0,0,1,1}, {1,1,0,0,0,0,1,1}, {0,1,1,0,0,1,1,0}, {0,0,1,1,1,1,0,0}, {0,0,0,1,1,0,0,0}};
static const uint8_t ICON_MULTI[8][8] = {{0,0,1,0,0,1,0,0}, {0,1,1,0,1,1,0,0}, {0,0,0,0,0,0,0,0}, {0,0,0,1,1,0,0,0}, {0,0,1,1,1,1,0,0}, {0,0,0,1,1,0,0,0}, {0,0,0,0,0,0,0,0}, {0,0,0,0,0,0,0,0}};
static const uint8_t ICON_RAPID[8][8] = {
    {0,0,0,1,1,0,0,0},
    {0,0,0,1,1,0,0,0}, 
    {0,0,0,0,0,0,0,0}, 
    {0,0,0,1,1,0,0,0}, 
    {0,0,0,1,1,0,0,0}, 
    {0,0,0,0,0,0,0,0}, 
    {0,0,0,1,1,0,0,0},
    {0,0,0,1,1,0,0,0}, 
};




static const uint8_t SPRITE_PLAYER_HEAVY[8][11] = {
    {0,0,0,0,0,1,0,0,0,0,0},
    {0,0,0,0,1,1,1,0,0,0,0},
    {0,0,0,1,1,1,1,1,0,0,0},
    {0,1,1,1,1,1,1,1,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1,1,1,1},
    {1,0,1,1,1,1,1,1,1,0,1}
};

static const uint8_t SPRITE_PLAYER_STEALTH[8][11] = {
    {0,0,0,0,0,1,0,0,0,0,0},
    {0,0,0,0,1,1,1,0,0,0,0},
    {0,0,0,0,1,1,1,0,0,0,0},
    {0,0,0,1,1,1,1,1,0,0,0},
    {0,1,1,1,1,1,1,1,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1},
    {0,1,1,0,1,1,1,0,1,1,0},
    {0,0,0,1,0,0,0,1,0,0,0}
};

static const uint8_t SPRITE_PLAYER_ALIEN[8][11] = {
    {0,0,0,0,1,1,1,0,0,0,0},
    {0,0,0,1,1,1,1,1,0,0,0},
    {0,0,1,1,1,1,1,1,1,0,0},
    {0,1,1,0,1,1,1,0,1,1,0},
    {1,1,1,1,1,1,1,1,1,1,1},
    {1,1,0,1,1,1,1,1,0,1,1},
    {1,0,0,1,1,1,1,1,0,0,1},
    {0,0,1,0,1,0,1,0,1,0,0}
};


// Police de caractères personnalisée (Pixel Art)
static const uint8_t FONT_NUMBERS[10][5][3] = {{{1,1,1},{1,0,1},{1,0,1},{1,0,1},{1,1,1}}, {{0,1,0},{0,1,0},{0,1,0},{0,1,0},{0,1,0}},{{1,1,1},{0,0,1},{1,1,1},{1,0,0},{1,1,1}}, {{1,1,1},{0,0,1},{1,1,1},{0,0,1},{1,1,1}},{{1,0,1},{1,0,1},{1,1,1},{0,0,1},{0,0,1}}, {{1,1,1},{1,0,0},{1,1,1},{0,0,1},{1,1,1}},{{1,1,1},{1,0,0},{1,1,1},{1,0,1},{1,1,1}}, {{1,1,1},{0,0,1},{0,0,1},{0,0,1},{0,0,1}},{{1,1,1},{1,0,1},{1,1,1},{1,0,1},{1,1,1}}, {{1,1,1},{1,0,1},{1,1,1},{0,0,1},{1,1,1}}};
static const uint8_t FONT_LETTERS[26][5][4] = {{{0,1,1,0},{1,0,0,1},{1,1,1,1},{1,0,0,1},{1,0,0,1}}, {{1,1,1,0},{1,0,0,1},{1,1,1,0},{1,0,0,1},{1,1,1,0}}, {{0,1,1,1},{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,1,1,1}}, {{1,1,1,0},{1,0,0,1},{1,0,0,1},{1,0,0,1},{1,1,1,0}}, {{1,1,1,1},{1,0,0,0},{1,1,1,0},{1,0,0,0},{1,1,1,1}}, {{1,1,1,1},{1,0,0,0},{1,1,1,0},{1,0,0,0},{1,0,0,0}}, {{0,1,1,1},{1,0,0,0},{1,0,1,1},{1,0,0,1},{0,1,1,1}}, {{1,0,0,1},{1,0,0,1},{1,1,1,1},{1,0,0,1},{1,0,0,1}}, {{0,1,1,0},{0,0,1,0},{0,0,1,0},{0,0,1,0},{0,1,1,0}}, {{0,0,1,1},{0,0,0,1},{0,0,0,1},{1,0,0,1},{0,1,1,0}}, {{1,0,0,1},{1,0,1,0},{1,1,0,0},{1,0,1,0},{1,0,0,1}}, {{1,0,0,0},{1,0,0,0},{1,0,0,0},{1,0,0,0},{1,1,1,1}}, {{1,0,0,1},{1,1,1,1},{1,0,0,1},{1,0,0,1},{1,0,0,1}}, {{1,0,0,1},{1,1,0,1},{1,0,1,1},{1,0,0,1},{1,0,0,1}}, {{0,1,1,0},{1,0,0,1},{1,0,0,1},{1,0,0,1},{0,1,1,0}}, {{1,1,1,0},{1,0,0,1},{1,1,1,0},{1,0,0,0},{1,0,0,0}}, {{0,1,1,0},{1,0,0,1},{1,0,0,1},{1,0,1,0},{0,1,0,1}}, {{1,1,1,0},{1,0,0,1},{1,1,1,0},{1,0,1,0},{1,0,0,1}}, {{0,1,1,1},{1,0,0,0},{0,1,1,0},{0,0,0,1},{1,1,1,0}}, {{1,1,1,1},{0,0,1,0},{0,0,1,0},{0,0,1,0},{0,0,1,0}}, {{1,0,0,1},{1,0,0,1},{1,0,0,1},{1,0,0,1},{0,1,1,0}}, {{1,0,0,1},{1,0,0,1},{1,0,0,1},{0,1,1,0},{0,0,1,0}}, {{1,0,0,1},{1,0,0,1},{1,0,0,1},{1,1,1,1},{1,0,0,1}}, {{1,0,0,1},{0,1,1,0},{0,0,1,0},{0,1,1,0},{1,0,0,1}}, {{1,0,0,1},{0,1,1,0},{0,0,1,0},{0,0,1,0},{0,0,1,0}}, {{1,1,1,1},{0,0,0,1},{0,0,1,0},{0,1,0,0},{1,1,1,1}}};

#define NUM_STARS 200

/**
 * @brief Structure pour une étoile de l'arrière-plan (Parallax).
 */
typedef struct { float x, y, speed; int size; int brightness; float twinkle; } Star;

/**
 * @brief Structure principale contenant les données SDL.
 * Stockée dans `view->data` pour accès persistant.
 */
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    Star stars[NUM_STARS];      /**< Tableau d'étoiles pour le fond animé */
    Trail trails[MAX_TRAILS];   /**< Particules de traînée */
    Glow glows[MAX_GLOWS];      /**< Effets de lumière */
    SDL_Gamepad *gamepad1;      /**< Manette Joueur 1 */
    SDL_Gamepad *gamepad2;      /**< Manette Joueur 2 */
    KeyBindings keybindings;    /**< Mapping des touches */
    
    // Animation Menu
    uint64_t menu_animation_time;
    float menu_pulse;
    
    // Gestion du remapping de touches
    bool waiting_for_keybind;   
    SDL_Scancode pending_scancode;  
    bool keybind_ready;   
    
    VisualParticle particles[MAX_VISUAL_PARTICLES];
    VisualExplosion explosions[MAX_VISUAL_EXPLOSIONS];
    
    int shake_timer;
    float shake_intensity;
    
    int flash_timer;
    SDL_Color flash_color;

    
    int mushroom_timer;
    float mushroom_x, mushroom_y;
    float mushroom_scale;

} SDLData;

// === FONCTIONS D'EFFETS VISUELS ===

/**
 * @brief Dessine un halo lumineux circulaire (effet de Glow).
 * Utilise le mode de mélange additif (Additive Blending) pour un effet de lumière réaliste.
 * @param r Le renderer SDL.
 * @param x, y Position centrale.
 * @param radius Rayon maximal du halo.
 * @param r_col, g_col, b_col Couleur de la lumière.
 * @param alpha Transparence globale.
 */
static void draw_glow(SDL_Renderer *r, float x, float y, float radius, uint8_t r_col, uint8_t g_col, uint8_t b_col, uint8_t alpha) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    
    // Dessine plusieurs cercles concentriques avec alpha dégressif
    for (int ring = 0; ring < 10; ring++) {
        float ring_radius = radius * (1.0f - ring * 0.1f);
        int ring_alpha = (int)(alpha * (1.0f - ring * 0.1f));
        
        SDL_SetRenderDrawColor(r, r_col, g_col, b_col, ring_alpha);
        
        // Approximation d'un cercle par des points/rects
        for (int angle = 0; angle < 32; angle++) {
            float a = angle * 2.0f * 3.14159f / 32.0f;
            float dx = cos(a) * ring_radius;
            float dy = sin(a) * ring_radius;
            
            SDL_FRect rect = {x + dx - 2, y + dy - 2, 4, 4};
            SDL_RenderFillRect(r, &rect);
        }
    }
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

/**
 * @brief Dessine un rectangle avec un dégradé de couleur.
 * @param r Renderer.
 * @param rect Zone à remplir.
 * @param r1, g1, b1 Couleur de départ.
 * @param r2, g2, b2 Couleur d'arrivée.
 * @param vertical Si true, dégradé Haut->Bas, sinon Gauche->Droite.
 */
static void draw_gradient_rect(SDL_Renderer *r, SDL_FRect rect, uint8_t r1, uint8_t g1, uint8_t b1, uint8_t r2, uint8_t g2, uint8_t b2, bool vertical) {
    int steps = vertical ? (int)rect.h : (int)rect.w;
    
    for (int i = 0; i < steps; i++) {
        float t = (float)i / steps;

        // Interpolation linéaire des couleurs
        uint8_t rc = (uint8_t)(r1 * (1.0f - t) + r2 * t);
        uint8_t gc = (uint8_t)(g1 * (1.0f - t) + g2 * t);
        uint8_t bc = (uint8_t)(b1 * (1.0f - t) + b2 * t);
        
        SDL_SetRenderDrawColor(r, rc, gc, bc, 255);
        
        if (vertical) {
            SDL_FRect line = {rect.x, rect.y + i, rect.w, 1};
            SDL_RenderFillRect(r, &line);
        } else {
            SDL_FRect line = {rect.x + i, rect.y, 1, rect.h};
            SDL_RenderFillRect(r, &line);
        }
    }
}




/**
 * @brief Dessine une lueur autour d'un rectangle (effet de bord brillant).
 * @param r Renderer SDL.
 * @param rect Le rectangle cible.
 * @param r_col, g_col, b_col Couleur du halo.
 */
static void draw_border_glow(SDL_Renderer *r, SDL_FRect rect, uint8_t r_col, uint8_t g_col, uint8_t b_col) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    
    // Dessine 3 couches successives de plus en plus transparentes
    for (int thickness = 0; thickness < 3; thickness++) {
        int alpha = 150 - thickness * 50;
        SDL_SetRenderDrawColor(r, r_col, g_col, b_col, alpha);
        
        SDL_FRect border = {
            rect.x - thickness,
            rect.y - thickness,
            rect.w + thickness * 2,
            rect.h + thickness * 2
        };
        SDL_RenderRect(r, &border);
    }
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}


// ============================================================
// GESTION DU FOND ÉTOILÉ (PARALLAXE)
// ============================================================

/**
 * @brief Initialise le champ d'étoiles pour l'arrière-plan.
 * Configure la position, la vitesse et le scintillement de chaque étoile.
 * Cette fonction prépare également les buffers d'effets visuels (traînées, lueurs).
 * @param data Pointeur vers la structure de données SDL contenant le tableau d'étoiles.
 */
static void init_stars(SDLData *data) {
    for(int i=0; i<NUM_STARS; i++) {
        // Position aléatoire sur une zone plus grande que l'écran pour permettre le scrolling fluide
        data->stars[i].x = (float)(rand() % 2560); 
        data->stars[i].y = (float)(rand() % 1600);
        
        // Vitesse variable pour effet de profondeur (Parallaxe)
        // Les étoiles plus rapides semblent plus proches
        data->stars[i].speed = 0.2f + ((float)rand() / RAND_MAX) * 3.0f;
        
        // Attributs visuels aléatoires
        data->stars[i].size = (rand() % 3) + 1;
        data->stars[i].brightness = 100 + (rand() % 155);
        data->stars[i].twinkle = (float)rand() / RAND_MAX * 6.28f; // Phase initiale scintillement
    }
    
    // Reset des buffers d'effets visuels pour éviter les artefacts
    memset(data->trails, 0, sizeof(data->trails));
    memset(data->glows, 0, sizeof(data->glows));
}

// ============================================================
// SYSTÈME DE PARTICULES (TRAILS)
// ============================================================

/**
 * @brief Met à jour la position et la vie des traînées (réacteurs/explosions).
 * Parcourt le tableau de particules et met à jour celles qui sont actives.
 * @param data Pointeur vers les données SDL contenant les particules.
 */
static void update_trails(SDLData *data) {
    for (int i = 0; i < MAX_TRAILS; i++) {
        if (data->trails[i].lifetime > 0) {
            // Application de la vitesse
            data->trails[i].x += data->trails[i].vx;
            data->trails[i].y += data->trails[i].vy;
            // Décrémentation de la vie
            data->trails[i].lifetime--;
        }
    }
}

// Prototype nécessaire pour la compilation croisée (fonction définie plus bas)
static void render_adventure_progress(SDL_Renderer *r, int w, int h, const GameModel *model);

/**
 * @brief Affiche les traînées actives.
 * Utilise le mélange additif (Additive Blending) pour un effet lumineux.
 * @param r Le renderer SDL.
 * @param data Pointeur vers les données contenant les particules à dessiner.
 */
static void render_trails(SDL_Renderer *r, SDLData *data) {
    // Active le mode additif pour que les particules s'illuminent en se superposant
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    
    for (int i = 0; i < MAX_TRAILS; i++) {
        if (data->trails[i].lifetime > 0) {
            // Calcul de la transparence en fonction de la vie restante (Fade out)
            float alpha_factor = (float)data->trails[i].lifetime / data->trails[i].max_lifetime;
            uint8_t alpha = (uint8_t)(255 * alpha_factor);
            
            SDL_SetRenderDrawColor(r, 
                data->trails[i].r, 
                data->trails[i].g, 
                data->trails[i].b, 
                alpha);
            
            // Particule carrée centrée sur sa position
            SDL_FRect rect = {
                data->trails[i].x - data->trails[i].size / 2,
                data->trails[i].y - data->trails[i].size / 2,
                data->trails[i].size,
                data->trails[i].size
            };
            SDL_RenderFillRect(r, &rect);
        }
    }
    
    // Retour au mode de mélange standard
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}



// ============================================================
// LOGIQUE VISUELLE (SPAWN & UPDATE)
// ============================================================

static void view_spawn_particle(SDLData *data, float x, float y, uint8_t r, uint8_t g, uint8_t b, int count) {
    int spawned = 0;
    for(int i=0; i<MAX_VISUAL_PARTICLES && spawned < count; i++) {
        if(!data->particles[i].active) {
            data->particles[i].active = true;
            data->particles[i].x = x;
            data->particles[i].y = y;
            
            // Vitesse aléatoire (Explosion)
            float angle = ((float)rand()/RAND_MAX) * 6.28f; // 2*PI
            float speed = 0.5f + ((float)rand()/RAND_MAX) * 3.0f;
            
            data->particles[i].vx = cosf(angle) * speed;
            data->particles[i].vy = sinf(angle) * speed;
            
            data->particles[i].r = r;
            data->particles[i].g = g;
            data->particles[i].b = b;
            
            data->particles[i].life = 1.0f;
            data->particles[i].decay = 0.02f + ((float)rand()/RAND_MAX) * 0.03f; // Durée variable
            spawned++;
        }
    }
}

static void view_spawn_explosion(SDLData *data, float x, float y, int intensity) {
    for(int i=0; i<MAX_VISUAL_EXPLOSIONS; i++) {
        if(!data->explosions[i].active) {
            data->explosions[i].active = true;
            data->explosions[i].x = x;
            data->explosions[i].y = y;
            data->explosions[i].frame = 0;
            data->explosions[i].max_frames = 15; // Durée animation
            data->explosions[i].intensity = intensity;
            break;
        }
    }
}

static void update_visuals(SDLData *data, const GameModel *model) {
    // 1. CONSOMMER LES ÉVÉNEMENTS DU MODÈLE
    
    // Explosions
    for(int i=0; i<model->events.explosion_count; i++) {
        const ExplosionEvent *e = &model->events.explosions[i];
        view_spawn_explosion(data, e->x, e->y, e->intensity);
        
        // On crée aussi des particules pour accompagner l'explosion
        view_spawn_particle(data, e->x, e->y, e->r, e->g, e->b, 10 * e->intensity);
    }
    
    // Particules seules
    for(int i=0; i<model->events.particle_count; i++) {
        const ParticleEvent *p = &model->events.particles[i];
        view_spawn_particle(data, p->x, p->y, p->r, p->g, p->b, p->count);
    }
    
    // Shake
    if (model->events.has_shake) {
        data->shake_timer = model->events.shake.duration;
        data->shake_intensity = model->events.shake.intensity;
    }
    
    // Flash
    if (model->events.has_flash) {
        data->flash_timer = model->events.flash.duration;
        data->flash_color.r = model->events.flash.r;
        data->flash_color.g = model->events.flash.g;
        data->flash_color.b = model->events.flash.b;
    }
    
    // Mushroom (Nuke)
    if (model->events.has_mushroom) {
        data->mushroom_timer = model->events.mushroom.duration;
        data->mushroom_x = model->events.mushroom.x;
        data->mushroom_y = model->events.mushroom.y;
        data->mushroom_scale = 0.1f;
    }

    // 2. MISE A JOUR LOCALE (ANIMATION)
    
    // Particules
    for(int i=0; i<MAX_VISUAL_PARTICLES; i++) {
        if(data->particles[i].active) {
            data->particles[i].x += data->particles[i].vx;
            data->particles[i].y += data->particles[i].vy;
            data->particles[i].life -= data->particles[i].decay;
            if(data->particles[i].life <= 0) data->particles[i].active = false;
        }
    }
    
    // Explosions
    for(int i=0; i<MAX_VISUAL_EXPLOSIONS; i++) {
        if(data->explosions[i].active) {
            data->explosions[i].frame++;
            if(data->explosions[i].frame >= data->explosions[i].max_frames) {
                data->explosions[i].active = false;
            }
        }
    }
    
    // Timers
    if(data->shake_timer > 0) {
        data->shake_timer--;
        if(data->shake_intensity > 0) data->shake_intensity *= 0.9f; // Amortissement
    }
    
    if(data->flash_timer > 0) data->flash_timer--;
    
    if(data->mushroom_timer > 0) {
        data->mushroom_timer--;
        if(data->mushroom_scale < 15.0f) data->mushroom_scale += 0.2f;
    }
}



// ============================================================
// RENDU PROCÉDURAL DES CINÉMATIQUES
// ============================================================

#define CINEMATIC_STARS 300

/** * @brief Structure représentant une étoile 3D pour l'effet de Warp (hyperespace). 
 * Utilisée uniquement lors des cinématiques de transition.
 */
typedef struct {
    float x, y, z;      /**< Coordonnées 3D */
    float vx, vy, vz;   /**< Vélocité (non utilisé actuellement, prévu pour extensions) */
    int brightness;     /**< Luminosité de base */
    int size;           /**< Taille à l'écran */
} CinematicStar;

static CinematicStar cinematic_stars[CINEMATIC_STARS];
static bool cinematic_stars_initialized = false;

/**
 * @brief Initialise les étoiles 3D pour les cinématiques spatiales.
 * Génère des positions aléatoires dans un volume 3D.
 */
static void init_cinematic_stars(void) {
    for (int i = 0; i < CINEMATIC_STARS; i++) {
        cinematic_stars[i].x = (rand() % 2000) - 1000; // Centré autour de 0
        cinematic_stars[i].y = (rand() % 2000) - 1000;
        cinematic_stars[i].z = (rand() % 1000) + 1;    // Profondeur positive
        cinematic_stars[i].vx = 0;
        cinematic_stars[i].vy = 0;
        cinematic_stars[i].vz = 0;
        cinematic_stars[i].brightness = 100 + (rand() % 155);
        cinematic_stars[i].size = 1 + (rand() % 3);
    }
    cinematic_stars_initialized = true;
}

/**
 * @brief Dessine un trou noir avec disque d'accrétion (Monde du Vide).
 * Utilise des calculs de dégradés radiaux pour simuler l'horizon des événements.
 * @param r Le renderer SDL.
 * @param cx Coordonnée X du centre de l'écran.
 * @param cy Coordonnée Y du centre de l'écran.
 * @param scale Facteur de zoom global de l'effet.
 */
static void draw_black_hole(SDL_Renderer *r, float cx, float cy, float scale) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    
    float max_radius = 200.0f * scale;
    float event_horizon = 40.0f * scale;

    // Rendering par scanline du halo (coûteux mais esthétique)
    for (int y = -max_radius; y < max_radius; y++) {
        int width = sqrt(max_radius*max_radius - y*y);
        
        for (int x = -width; x <= width; x++) {
            float dist = sqrt(x*x + y*y);
            // On ne dessine pas à l'intérieur de l'horizon des événements (noir pur)
            if (dist < event_horizon) continue;

            // Calcul du gradient d'intensité
            float t = (dist - event_horizon) / (max_radius - event_horizon);
            
            // Couleur violet/noir typique des représentations de trous noirs
            int red = 255;
            int green = (int)((1.0f - t) * 150);
            int blue = 0;
            int alpha = (int)((1.0f - t) * 200);
            
            if (alpha > 0) {
                SDL_SetRenderDrawColor(r, red, green, blue, alpha);
                SDL_RenderPoint(r, cx + x, cy + y);
            }
        }
    }

    // Disque d'accrétion (ligne horizontale brillante traversant le trou noir)
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    for(int y = -event_horizon; y < event_horizon; y++) {
        int w = sqrt(event_horizon*event_horizon - y*y);
        SDL_RenderLine(r, cx - w, cy + y, cx + w, cy + y);
    }
    
    // Halo lumineux périphérique (Lensing effect)
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    SDL_SetRenderDrawColor(r, 200, 200, 255, 150);
    for(int i=0; i<360; i++) {
        float a = i * 3.14f / 180.0f;
        SDL_RenderPoint(r, cx + cos(a)*event_horizon, cy + sin(a)*event_horizon);
    }

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

/**
 * @brief Dessine l'effet de vitesse lumière (Warp).
 * Génère des lignes fuyantes vers le centre de l'écran pour simuler la vitesse.
 * @param r Le renderer SDL.
 * @param w Largeur de l'écran.
 * @param h Hauteur de l'écran.
 * @param intensity Intensité de l'effet (0.0 à 1.0).
 */
static void draw_warp_effect(SDL_Renderer *r, int w, int h, float intensity) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    
    int lines = 50;
    for (int i = 0; i < lines; i++) {
        float t = (float)i / lines;
        // Calcul des points de départ sur les bords
        int x1 = (int)(w * t);
        int x2 = w - x1;
        
        // Alpha proportionnel à l'intensité
        int alpha = (int)(intensity * 100.0f * (1.0f - t));
        SDL_SetRenderDrawColor(r, 100, 100, 255, alpha);
        
        // Lignes de fuite convergeant vers le centre
        SDL_RenderLine(r, x1, 0, w/2, h/2);
        SDL_RenderLine(r, x2, 0, w/2, h/2);
        SDL_RenderLine(r, x1, h, w/2, h/2);
        SDL_RenderLine(r, x2, h, w/2, h/2);
    }
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

// ============================================================
// RENDU DE LA TERRE (EARTH)
// ============================================================

/** @brief Carte ASCII simplifiée de la Terre pour la texture sphérique. */
static const char *EARTH_MAP_DATA[] = {
    "2222222222222222222222222222222222222222222222222222222222222222",
    "0000000000000000000000000000000000000000000000000000000000000000",
    "0000000000000100000000000000001000000000000000000000000000000000",
    "0000000000001110000000000000011100000000000000000000000000000000",
    "0000000000001111000000000000111110000000000000011111000000000000",
    "0000000000001111100000000001111110000000000000000111110000000000", 
    "0000000000001111100000000011111111000000111000111111100000000000",
    "0000000000000111110000001111111111101111000000111111000000000000", 
    "0000000000000111111000011111111111111110000000000000000000000000", 
    "0000000000000111000000001111111111110011110000000000000000110000", 
    "0000000000001111000000000111001111111100000000000000011100000000", 
    "0000000000011111111110000000111111111111111111111110111110000000",
    "0000000000111111111111000001111111111111111111111111111100000000", 
    "0000000001111111111110000011111111111111111111111111111000000000", 
    "0000000000111111111111000111111111111111111111111111000000000000",
    "0000000000001111000000000011111111111100000000000000000000000000", 
    "0000000000000000000000000000111111110000000000000000000000000000",
    "2222222222222222222222222222222222222222222222222222222222222222" 
};

/**
 * @brief Mappe une coordonnée sphérique (lat/lon) vers un pixel de la texture.
 * Utilise une projection simple pour lire dans EARTH_MAP_DATA.
 * @param lat Latitude en radians.
 * @param lon Longitude en radians.
 * @return Le caractère de la carte ('0'=Eau, '1'=Terre, '2'=Glace).
 */
static char get_earth_pixel(float lat, float lon) {
    int map_h = 18;
    int map_w = 64;
    
    // Projection équirectangulaire inverse
    int y = (int)(((-lat + 1.5708f) / 3.14159f) * map_h);
    int x = (int)(((lon + 3.14159f) / (2 * 3.14159f)) * map_w);
    
    // Clamp et Wrap
    if (y < 0) y = 0;
    if (y >= map_h) y = map_h - 1;
    x = x % map_w;
    if (x < 0) x += map_w;
    
    return EARTH_MAP_DATA[y][x];
}

/**
 * @brief Dessine la planète Terre en 3D simulée (Raycasting simplifié).
 * Gère l'éclairage (jour/nuit), les nuages et l'atmosphère.
 * @param r Le renderer SDL.
 * @param cx Coordonnée X du centre.
 * @param cy Coordonnée Y du centre.
 * @param radius Rayon de la planète.
 * @param rotation Angle de rotation de la planète.
 */
static void draw_earth(SDL_Renderer *r, float cx, float cy, float radius, float rotation) {

    // Palette de couleurs réaliste
    const SDL_Color C_WATER_DEEP  = {20, 50, 120, 255};
    const SDL_Color C_WATER_LIGHT = {60, 140, 220, 255};
    const SDL_Color C_LAND_MAIN   = {34, 160, 34, 255};
    const SDL_Color C_LAND_LIGHT  = {80, 200, 80, 255};
    const SDL_Color C_ICE         = {240, 248, 255, 255};
    const SDL_Color C_CLOUD       = {255, 255, 255, 180};

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    // Parcours de la sphère visible pixel par pixel
    for (int y = -radius; y <= radius; y++) {
        int width_at_y = (int)sqrt(radius * radius - y * y);
        float ny = (float)y / radius; // Normale Y
        float lat = asin(ny);

        for (int x = -width_at_y; x <= width_at_y; x++) {
            float nx = (float)x / radius; // Normale X
            float nz = sqrt(1.0f - nx*nx - ny*ny); // Normale Z (Profondeur)
            
            // Rotation de la planète
            float lon = atan2(nx, nz) + rotation;
            
            char map_val = get_earth_pixel(lat, lon);
            
            // Calcul de l'éclairage directionnel (Soleil fictif)
            float light = -nx * 0.5f - ny * 0.5f + nz * 0.5f; 
            
            SDL_Color pixel_col;

            // Détermination du terrain
            if (map_val == '2') { 
                pixel_col = C_ICE;
            } 
            else if (map_val == '1') {
                if (light > 0.2f) pixel_col = C_LAND_LIGHT;
                else pixel_col = C_LAND_MAIN;
            } 
            else {
                if (light > 0.1f) pixel_col = C_WATER_LIGHT;
                else pixel_col = C_WATER_DEEP;
            }
            
            // Ombrage (Côté nuit)
            if (light < -0.3f) {
                pixel_col.r /= 2; pixel_col.g /= 2; pixel_col.b /= 2;
            }

            // Génération procédurale des nuages (Bruit de Perlin simulé par sinus)
            float cloud_lon = lon + rotation * 0.2f; 
            float cloud_noise = sin(cloud_lon * 5.0f) + cos(lat * 5.0f) + sin((cloud_lon+lat)*10.0f)*0.5f;
            
            if (cloud_noise > 1.3f && map_val != '2') { 
                // Ombre du nuage sur le sol
                SDL_SetRenderDrawColor(r, 0, 0, 0, 40);
                SDL_RenderPoint(r, cx + x + 2, cy + y + 2);
                
                pixel_col = C_CLOUD;
            }

            // Atmosphère brillante sur les bords (Fresnel effect)
            float dist = sqrt(nx*nx + ny*ny);
            if (dist > 0.90f && light > 0.0f) {
                pixel_col.r = (pixel_col.r + 100) / 2;
                pixel_col.g = (pixel_col.g + 200) / 2;
                pixel_col.b = 255;
            }

            SDL_SetRenderDrawColor(r, pixel_col.r, pixel_col.g, pixel_col.b, pixel_col.a);
            SDL_RenderPoint(r, cx + x, cy + y);
        }
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

// Structures pour la génération procédurale de la Lune
typedef struct {
    float lat;   
    float lon;   
    float size;  
} MoonCrater;

typedef struct {
    float lat;   
    float lon;   
    float r;     
    int type;    
} MoonFeature;

/**
 * @brief Fonction d'interpolation douce (pour les dégradés).
 * @param edge0 Seuil bas.
 * @param edge1 Seuil haut.
 * @param x Valeur à interpoler.
 * @return Valeur lissée entre 0.0 et 1.0.
 */
static float smoothstep(float edge0, float edge1, float x) {
    if (x < edge0) return 0.0f;
    if (x >= edge1) return 1.0f;
    x = (x - edge0) / (edge1 - edge0);
    return x * x * (3 - 2 * x);
}


// ============================================================
// RENDU DE LA LUNE (PROCÉDURAL)
// ============================================================

/**
 * @brief Dessine la Lune avec un rendu pseudo-3D procédural.
 * Simule les mers lunaires, les cratères, l'éclairage solaire et la base alien.
 * Utilise un algorithme de raycasting sur une sphère.
 *
 * @param r Le renderer SDL.
 * @param cx Coordonnée X du centre de la lune.
 * @param cy Coordonnée Y du centre de la lune.
 * @param radius Rayon de la lune en pixels.
 * @param rotation Angle de rotation de la lune (en radians).
 */
static void draw_moon(SDL_Renderer *r, float cx, float cy, float radius, float rotation) {
    // Palette de couleurs pour le sol lunaire
    const SDL_Color C_HIGHLAND   = {200, 200, 200, 255}; // Terres hautes (Clair)
    const SDL_Color C_MARE       = {120, 120, 125, 255}; // Mers (Sombre)
    const SDL_Color C_CRATER_RIM = {230, 230, 230, 255}; // Bord de cratère (Brillant)
    const SDL_Color C_SHADOW     = {40, 40, 45, 255};    // Ombre
    
    // Couleurs pour la base alien (objectif)
    const SDL_Color C_BASE_ON    = {255, 30, 30, 255};   // Clignotement allumé
    const SDL_Color C_BASE_OFF   = {100, 10, 10, 255};   // Clignotement éteint

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    // --- CARTOGRAPHIE LUNAIRE (Approximation des vraies positions) ---
    // Définit la position (lat/lon), la taille et le type des caractéristiques géologiques
    const int NUM_FEATURES = 16;
    const MoonFeature features[] = {
        // --- LES MERS (Type 0: Taches sombres) ---
        { 0.3f, -0.5f, 0.35f, 0}, // Mare Imbrium (Mer des Pluies)
        { 0.1f,  0.4f, 0.25f, 0}, // Mare Tranquillitatis
        { 0.4f,  0.3f, 0.22f, 0}, // Mare Serenitatis
        {-0.2f, -0.7f, 0.28f, 0}, // Oceanus Procellarum
        {-0.1f,  0.9f, 0.18f, 0}, // Mare Crisium
        {-0.3f, -0.2f, 0.20f, 0}, // Mare Nubium
        
        // --- LES GRANDS CRATÈRES (Type 1: Anneaux) ---
        {-0.7f, -0.2f, 0.08f, 1}, // Tycho (Sud)
        { 0.15f, -0.35f, 0.06f, 1}, // Copernic
        { 0.1f, -0.6f, 0.05f, 1}, // Kepler
        { 0.8f, -0.1f, 0.07f, 1}, // Platon
        {-0.4f,  2.8f, 0.15f, 1}, // Cratères face cachée...
        { 0.2f,  3.0f, 0.12f, 1}, 
        {-0.1f,  1.5f, 0.09f, 1}, 
        { 0.6f,  2.0f, 0.10f, 1}, 
        {-0.5f, -0.9f, 0.04f, 1}, 
        { 0.4f,  0.8f, 0.04f, 1}  
    };

    // Position de la base alien (Face cachée)
    float base_lon = 3.14159f;
    float base_lat = 0.0f;
    bool blink = (SDL_GetTicks() / 500) % 2 == 0; // Fréquence clignotement

    // Parcours pixel par pixel de la sphère
    for (int y = -radius; y <= radius; y++) {
        int width_at_y = (int)sqrt(radius * radius - y * y);
        float ny = (float)y / radius; // Normale Y
        float lat = asin(ny);         // Latitude

        for (int x = -width_at_y; x <= width_at_y; x++) {
            float nx = (float)x / radius; // Normale X
            float nz = sqrt(1.0f - nx*nx - ny*ny); // Normale Z (Profondeur)
            
            // Calcul de la longitude avec rotation
            float current_lon = atan2(nx, nz) + rotation;
            
            // Normalisation de l'angle [-PI, PI]
            while(current_lon > 3.14159f) current_lon -= 2*3.14159f;
            while(current_lon < -3.14159f) current_lon += 2*3.14159f;

            // Grain de surface (Noise)
            float grain = sin(x * 50.3f) * sin(y * 80.2f) * 0.05f; 
            SDL_Color pixel_col = C_HIGHLAND;
            pixel_col.r = (int)(pixel_col.r * (0.95f + grain));
            pixel_col.g = (int)(pixel_col.g * (0.95f + grain));
            pixel_col.b = (int)(pixel_col.b * (0.95f + grain));

            // Application des caractéristiques (Mers/Cratères)
            for (int i = 0; i < NUM_FEATURES; i++) {
                // Distance angulaire simplifiée
                float d_lon = fabsf(current_lon - features[i].lon);
                if (d_lon > 3.14159f) d_lon = 2*3.14159f - d_lon; // Wrap
                
                float d_lat = lat - features[i].lat;

                // Distance au carré sur la sphère
                float dist_sq = d_lon*d_lon * cos(lat)*cos(lat) + d_lat*d_lat;
                float rad_sq = features[i].r * features[i].r;

                if (dist_sq < rad_sq) {
                    float dist_norm = sqrt(dist_sq) / features[i].r; 
                    
                    if (features[i].type == 0) {
                        // Type 0 : Mer (Tache sombre dégradée)
                        SDL_Color target = C_MARE;
                        float blend = smoothstep(0.8f, 1.0f, dist_norm); 
                        
                        pixel_col.r = (int)(target.r * (1.0f-blend) + pixel_col.r * blend);
                        pixel_col.g = (int)(target.g * (1.0f-blend) + pixel_col.g * blend);
                        pixel_col.b = (int)(target.b * (1.0f-blend) + pixel_col.b * blend);
                    } 
                    else {
                        // Type 1 : Cratère (Anneau avec éclairage directionnel)
                        float rel_x = current_lon - features[i].lon;

                        if (rel_x > 3.0f) { rel_x -= 6.28f; }
                        if (rel_x < -3.0f) { rel_x += 6.28f; }
                        
                        if (dist_norm > 0.7f) { 
                            if (rel_x < 0) pixel_col = C_SHADOW;      // Côté ombre
                            else pixel_col = C_CRATER_RIM;            // Côté lumière
                        } else {
                            pixel_col = C_MARE; // Fond du cratère
                        }
                    }
                }
            }
            
            // Rendu spécifique du cratère Tycho et ses rayons (Stries)
            float d_tycho_lon = fabsf(current_lon - (-0.2f));
            if (d_tycho_lon > 3.14f) d_tycho_lon = 6.28f - d_tycho_lon;
            float d_tycho_lat = lat - (-0.7f);
            float d_tycho = sqrt(d_tycho_lon*d_tycho_lon + d_tycho_lat*d_tycho_lat);
            
            if (d_tycho > 0.08f && d_tycho < 0.6f) { 
                float angle = atan2(d_tycho_lat, (current_lon - (-0.2f)));
                if (sin(angle * 20.0f) > 0.8f) { // 20 rayons
                     pixel_col.r = (pixel_col.r < 230) ? pixel_col.r + 20 : 255;
                     pixel_col.g = (pixel_col.g < 230) ? pixel_col.g + 20 : 255;
                     pixel_col.b = (pixel_col.b < 230) ? pixel_col.b + 20 : 255;
                }
            }

            // Rendu de la Base Alien (Point lumineux sur la face cachée)
            float d_base_lon = fabsf(current_lon - base_lon);
            if (d_base_lon > 3.14159f) d_base_lon = 2*3.14159f - d_base_lon;
            float dist_base = d_base_lon*d_base_lon + (lat - base_lat)*(lat - base_lat);
            
            if (dist_base < 0.005f) { 
                pixel_col = blink ? C_BASE_ON : C_BASE_OFF;
            }

            // Éclairage global (Ombrage de la sphère)
            float light = -nx * 0.8f + nz * 0.2f;
            
            if (light < 0.05f) {
                // Zone d'ombre (Terminateur)
                float shadow = (light + 0.4f) * 2.5f;
                if (shadow < 0.05f) shadow = 0.05f;
                if (shadow > 1.0f) shadow = 1.0f;
                
                // La base brille même dans le noir (émissive)
                if (dist_base < 0.005f) shadow = fmax(shadow, 1.0f); 

                pixel_col.r = (int)(pixel_col.r * shadow);
                pixel_col.g = (int)(pixel_col.g * shadow);
                pixel_col.b = (int)(pixel_col.b * shadow);
            }

            SDL_SetRenderDrawColor(r, pixel_col.r, pixel_col.g, pixel_col.b, 255);
            SDL_RenderPoint(r, cx + x, cy + y);
        }
    }
    
    // Halo atmosphérique très fin (Poussière)
    SDL_SetRenderDrawColor(r, 40, 40, 50, 255);
    for(float a=0; a<6.28; a+=0.02) {
        // Croissant lumineux
        if(cos(a) < 0.2) SDL_RenderPoint(r, cx+cos(a)*radius, cy+sin(a)*radius);
    }
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

// ============================================================
// RENDU GÉNÉRIQUE DE SPRITES
// ============================================================

/**
 * @brief Dessine un sprite "Pixel Art" défini par une matrice binaire.
 * Agrandit chaque "pixel" logique en un rectangle à l'écran.
 *
 * @param r Le renderer SDL.
 * @param x Position X (coin haut-gauche).
 * @param y Position Y (coin haut-gauche).
 * @param w Largeur totale cible.
 * @param h Hauteur totale cible.
 * @param sprite_data Pointeur vers le tableau de données (const uint8_t[][cols]).
 * @param rows Nombre de lignes du sprite.
 * @param cols Nombre de colonnes du sprite.
 * @param red Composante Rouge.
 * @param green Composante Verte.
 * @param blue Composante Bleue.
 */
static void draw_sprite(SDL_Renderer *r, float x, float y, float w, float h, const uint8_t *sprite_data, int rows, int cols, int red, int green, int blue) {
    SDL_SetRenderDrawColor(r, (Uint8)red, (Uint8)green, (Uint8)blue, 255);
    
    // Calcul de la taille d'un pixel logique
    float pw = w / (float)cols;
    float ph = h / (float)rows;
    
    // Cast pour manipuler le tableau plat comme un tableau 2D
    const uint8_t (*sprite)[cols] = (const uint8_t (*)[cols])sprite_data;
    
    for(int row = 0; row < rows; row++) {
        for(int col = 0; col < cols; col++) {
            if(sprite[row][col]) {
                SDL_FRect rect = {x + (float)col * pw, y + (float)row * ph, pw + 0.5f, ph + 0.5f}; // +0.5f pour éviter les gaps
                SDL_RenderFillRect(r, &rect);
            }
        }
    }
}

// ============================================================
// EFFET TUNNEL D'ASTÉROÏDES
// ============================================================

/**
 * @brief Dessine un champ d'astéroïdes en pseudo-3D (Effet Tunnel).
 * Les objets avancent vers le joueur (zoom) et tournent en spirale.
 *
 * @param r Le renderer SDL.
 * @param cx Centre X de fuite.
 * @param cy Centre Y de fuite.
 * @param w Largeur écran (inutilisé, pour compatibilité).
 * @param h Hauteur écran (inutilisé, pour compatibilité).
 * @param progress Avancement temporel de la cinématique.
 */
static void draw_asteroid_tunnel(SDL_Renderer *r, float cx, float cy, float w, float h, float progress) {
    (void)w; (void)h; // Suppression warnings unused parameters

    const int NUM_ROCKS = 40;
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    
    for (int i = 0; i < NUM_ROCKS; i++) {
        // Distribution via le nombre d'or pour éviter les alignements
        float angle = (i * 137.5f) * 3.14159f / 180.0f; 
        float spread = 200.0f + (i * 15.0f); 
        
        float world_x = cos(angle) * spread;
        float world_y = sin(angle) * spread;
        
        // Mouvement en Z (Profondeur)
        float speed = 2000.0f;
        float z_start = 1000.0f + (i * 50.0f);
        // Boucle modulo pour effet infini
        float current_z = fmod(z_start - (progress * speed), 1000.0f);
        if (current_z < 1.0f) current_z += 1000.0f;
        
        // Projection Perspective
        float fov = 300.0f;
        float scale = fov / current_z;
        
        float screen_x = cx + world_x * scale;
        float screen_y = cy + world_y * scale;
        
        float sprite_w = 30.0f * scale;
        float sprite_h = 24.0f * scale;
        
        // Clipping (Ne dessiner que si visible et taille raisonnable)
        if (sprite_w > 0.5f && sprite_w < 300.0f) {
            // Animation (Frame 1 / Frame 2)
            int frame = (int)(progress * 10.0f + i) % 2;
            const uint8_t *sprite = (frame == 0) ? (const uint8_t*)SPRITE_ROCKS : (const uint8_t*)SPRITE_ROCKS_F2;
            
            // Fog (Assombrissement avec la distance)
            int brightness = (int)(255.0f * (1.0f - current_z / 1000.0f));
            if (brightness < 0) brightness = 0;
            
            draw_sprite(r, screen_x - sprite_w/2, screen_y - sprite_h/2, 
                       sprite_w, sprite_h, sprite, 8, 11, 
                       brightness, (int)(brightness * 0.8f), (int)(brightness * 0.6f));
        }
    }
    
    // Dessin de la base spatiale en arrière-plan qui s'éloigne
    float base_z = 2000.0f - (progress * 1500.0f);
    if (base_z > 100.0f) {
        float base_scale = 300.0f / base_z;
        float bw = 120.0f * base_scale;
        float bh = 80.0f * base_scale;
        
        int base_bright = (int)(255.0f * (1.0f - base_z / 2500.0f));
        
        SDL_SetRenderDrawColor(r, 255, 100, 0, base_bright);
        SDL_FRect engine = {cx - bw*0.2f, cy - bh*0.2f, bw*0.4f, bh*0.4f};
        SDL_RenderFillRect(r, &engine);
    }
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

// ============================================================
// RENDU DU PORTAIL DIMENSIONNEL (PORTAL)
// ============================================================

/**
 * @brief Dessine un vortex spiralé avec effet de particules.
 *
 * @param r Le renderer SDL.
 * @param cx Centre X du portail.
 * @param cy Centre Y du portail.
 * @param scale Facteur de zoom.
 * @param rotation Angle de rotation global (animation).
 */
static void draw_dimensional_portal(SDL_Renderer *r, float cx, float cy, float scale, float rotation) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    
    // Fond sombre (Disque noir)
    float base_radius = 200.0f * scale;
    for(int y = -base_radius; y < base_radius; y++) {
        int w = sqrt(base_radius*base_radius - y*y);
        SDL_SetRenderDrawColor(r, 10, 0, 30, 200);
        SDL_RenderLine(r, cx - w, cy + y, cx + w, cy + y);
    }

    // Bras spiraux (Particules)
    int arms = 5;
    for (int arm = 0; arm < arms; arm++) {
        float arm_offset = (arm * 2.0f * 3.14159f) / arms;
        
        for (int i = 0; i < 150; i++) {
            float t = (float)i / 150.0f; // Progression le long du bras (0 à 1)
            float current_radius = t * base_radius;
            
            // Spirale logarithmique animée
            float angle = arm_offset + rotation * 3.0f + (t * 10.0f); 
            
            float px = cx + cos(angle) * current_radius;
            float py = cy + sin(angle) * current_radius;
            
            // Dégradé de couleur (Centre -> Extérieur)
            int red = (int)(t * 150);
            int green = (int)((1.0f - t) * 200);
            int blue = 255;
            int alpha = (int)((1.0f - t*0.2f) * 255);
            
            SDL_SetRenderDrawColor(r, red, green, blue, alpha);
            
            // Taille variable des particules
            float blob_size = 2.0f + t * 6.0f;
            SDL_FRect blob = {px - blob_size/2, py - blob_size/2, blob_size, blob_size};
            SDL_RenderFillRect(r, &blob);
        }
    }
    
    // Cœur lumineux central
    draw_glow(r, cx, cy, 30 * scale, 255, 255, 255, 255);

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

/**
 * @brief Calcule la largeur d'un texte rendu avec la police Pixel Art.
 * @param text La chaîne de caractères.
 * @param size Taille (échelle) des caractères.
 * @return La largeur en pixels.
 */
static float get_text_width(const char *text, float size) {
    float width = 0;
    if (!text) return 0;

    for(int i = 0; text[i]; i++) {
        char c = (char)toupper((unsigned char)text[i]);
        // Largeur variable selon le caractère (Police proportionnelle simplifiée)
        if (c >= 'A' && c <= 'Z') width += size * 6;      // Lettres
        else if (c >= '0' && c <= '9') width += size * 5; // Chiffres
        else width += size * 4;                           // Espace/Ponctuation
    }
    return width > 0 ? width - (size * 2) : 0; // Retire le dernier espacement
}



/**
 * @brief Rendu principal des cinématiques spatiales.
 * Gère l'affichage de toutes les scènes non-jouables (Intro, Victoire, Transitions).
 * Cette fonction orchestre le fond étoilé 3D (Starfield), les planètes, 
 * les effets spéciaux (Explosions, Warp) et les textes.
 *
 * @param r Le renderer SDL.
 * @param w Largeur de la fenêtre.
 * @param h Hauteur de la fenêtre.
 * @param cin Pointeur vers les données de la cinématique en cours.
 */
static void render_space_cinematic(SDL_Renderer *r, int w, int h, const SpaceCinematic *cin) {
    // Sécurité : pas de rendu si inactif
    if (!cin || !cin->active) return;
    
    // Initialisation paresseuse (Lazy init) des étoiles 3D
    if (!cinematic_stars_initialized) {
        init_cinematic_stars();
    }
    
    // Fond noir spatial
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    
    float cx = w / 2.0f;
    float cy = h / 2.0f;
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    
    // --- 1. Rendu du Champ d'Étoiles 3D (Starfield) ---
    for (int i = 0; i < CINEMATIC_STARS; i++) {

        // Mouvement des étoiles vers la caméra (Z diminue)
        // La vitesse dépend de l'effet "Warp" (accélération)
        cinematic_stars[i].vz = -cin->warp_effect * 5.0f; 
        cinematic_stars[i].z += cinematic_stars[i].vz;
        
        // Reset de l'étoile si elle passe derrière la caméra
        if (cinematic_stars[i].z < 1) {
            cinematic_stars[i].z = 1000;
            cinematic_stars[i].x = (rand() % 2000) - 1000;
            cinematic_stars[i].y = (rand() % 2000) - 1000;
        }
        
        // Projection Perspective (3D -> 2D)
        float k = 200.0f / cinematic_stars[i].z;
        float sx = cx + cinematic_stars[i].x * k * cin->camera_zoom;
        float sy = cy + cinematic_stars[i].y * k * cin->camera_zoom;
        
        // Taille apparente
        float size = cinematic_stars[i].size * k * cin->particle_density;

        if (size < 0.5f) size = 0.5f;
        if (size > 6.0f) size = 6.0f;
        
        // Luminosité (Fade in au loin)
        int brightness = (int)(cinematic_stars[i].brightness * k);
        if (brightness > 255) brightness = 255;
        
        // Si Warp actif, les étoiles virent au bleu/cyan
        int b_star = (cin->warp_effect > 0.5f) ? 255 : brightness;
        int g_star = (cin->warp_effect > 0.5f) ? 200 : brightness;
        
        SDL_SetRenderDrawColor(r, brightness, g_star, b_star, 255);
        SDL_FRect star = {sx - size/2, sy - size/2, size, size};
        SDL_RenderFillRect(r, &star);
        
        // Effet de trait (Motion Blur) en mode Warp
        if (cin->warp_effect > 0.5f) {
            SDL_SetRenderDrawColor(r, 100, 200, 255, 100);
            // Ligne partant de l'étoile vers l'extérieur
            SDL_RenderLine(r, sx, sy, sx + (sx-cx)*0.1f, sy + (sy-cy)*0.1f);
        }
    }
    
    // Position de l'objet central (Planète/Portail)
    float obj_x = cx + cin->planet_x;
    float obj_y = cy + cin->planet_y;
    
    // --- 2. Rendu Spécifique selon le Type de Scène ---
    switch (cin->type) {
    case CINEMATIC_OPENING:
            // Intro : Terre en bas + Invasion alien en spirale
            draw_earth(r, cx, cy + 50, 100 * cin->planet_scale, cin->planet_rotation);
            
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            
            for (int i = 0; i < 25; i++) {
                // Spirale d'invasion
                float angle = (i * 2.0f * 3.14159f) / 25.0f + cin->progress * 4.0f;
                float radius = 250.0f - (cin->progress * 200.0f);
                float ax = cx + cos(angle) * radius;
                float ay = 100 + sin(angle) * radius + (cin->progress * 400.0f);
                
                const uint8_t *alien_sprite;
                int r_col, g_col, b_col;
                
                int type = i % 3;
                
                // Variété d'aliens
                if (type == 0) {
                    alien_sprite = (const uint8_t*)SPRITE_ALIEN1_F1; 
                    r_col = 100; g_col = 255; b_col = 100;
                } else if (type == 1) {
                    alien_sprite = (const uint8_t*)SPRITE_ALIEN2_F1;
                    r_col = 100; g_col = 200; b_col = 255;
                } else {
                    alien_sprite = (const uint8_t*)SPRITE_ALIEN3_F1;
                    r_col = 255; g_col = 100; b_col = 200;
                }

                draw_sprite(r, ax - 16, ay - 12, 33, 24, alien_sprite, 8, 11, r_col, g_col, b_col);
                
                // Traînées des vaisseaux (Trails)
                if (cin->progress < 0.8f) {
                    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
                    SDL_SetRenderDrawColor(r, r_col, g_col, b_col, 100); 
                    SDL_RenderLine(r, ax, ay - 10, ax - (cos(angle)*20), ay - 40);
                    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
                }
            }
            break;
            
        case CINEMATIC_TO_MOON:
            // Transition vers la Lune
            draw_moon(r, obj_x, obj_y, 90 * cin->planet_scale, cin->planet_rotation);            
            break;
            
        case CINEMATIC_TO_ASTEROID:
            // Champ d'astéroïdes avec effet Warp
            draw_warp_effect(r, w, h, 0.3f);
            draw_asteroid_tunnel(r, cx, cy, (float)w, (float)h, cin->progress);
            
            // Alerte Rouge clignotante
            if ((int)(cin->progress * 50.0f) % 10 < 2) {
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(r, 255, 0, 0, 30);
                SDL_FRect alert_overlay = {0, 0, (float)w, (float)h};
                SDL_RenderFillRect(r, &alert_overlay);
                
                draw_simple_text(r, "ASTEROID FIELD DETECTED", cx - 200, h - 100, 3, 255, 50, 50);
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
            }
            break;
            
        case CINEMATIC_TO_PORTAL:
            // Portail dimensionnel et flotte alliée
            draw_dimensional_portal(r, cx, cy, cin->planet_scale, cin->camera_rotation * 0.02f);
            
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
            for (int i = 0; i < 10; i++) {
                // Petits vaisseaux entrant dans le portail
                float t = fmod(cin->progress * 2.0f + i * 0.1f, 1.0f);
                float px = cx - 300 + t * 600;
                float py = cy + sin(t * 3.14159f * 2) * 100;
                
                SDL_SetRenderDrawColor(r, 0, 255, 255, (int)(255 * (1.0f - t)));
                SDL_FRect ship = {px - 8, py - 5, 16, 10};
                SDL_RenderFillRect(r, &ship);
            }
            break;
            
        case CINEMATIC_TO_VOID:
            // Le Vide (Trou Noir)
            draw_warp_effect(r, w, h, cin->warp_effect);
            draw_black_hole(r, cx, cy, 1.0f + cin->planet_scale);
            break;
            
        case CINEMATIC_VICTORY:
            // Séquence complexe de fin
            float v_cx = w / 2.0f;
            float v_cy = h / 2.0f;

            // Phase 1 : Mort du Boss Final (0% - 30%)
            if (cin->progress < 0.3f) {
                // Tremblement violent
                float intensity = cin->progress * 3.3f; 
                float death_shake_x = (rand() % 20 - 10) * intensity;
                float death_shake_y = (rand() % 20 - 10) * intensity;
                
                float boss_scale = 1.0f + (cin->progress * 0.8f); 
                
                const uint8_t* dead_boss_sprite = (const uint8_t*)SPRITE_VOID; 
                int b_rows = 8;
                int b_cols = 11;
                
                float draw_w = 300.0f * boss_scale;
                float draw_h = 220.0f * boss_scale;
                float draw_x = v_cx - (draw_w/2) + death_shake_x;
                float draw_y = v_cy - (draw_h/2) + death_shake_y;

                // Effet de glitch RVB (Boss se sépare en canaux couleurs)
                draw_sprite(r, draw_x + 5, draw_y, draw_w, draw_h, dead_boss_sprite, b_rows, b_cols, 255, 0, 0);
                draw_sprite(r, draw_x - 5, draw_y, draw_w, draw_h, dead_boss_sprite, b_rows, b_cols, 0, 0, 255);
                
                // Flash blanc intermittent
                int flash = ((int)(cin->progress * 100) % 3 == 0) ? 255 : 50;
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
                draw_sprite(r, draw_x, draw_y, draw_w, draw_h, dead_boss_sprite, b_rows, b_cols, flash, flash, flash);
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);

                // Éclairs électriques
                if (cin->progress > 0.1f) {
                    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
                    SDL_SetRenderDrawColor(r, 100, 255, 255, 200); 
                    for(int k=0; k<3; k++) {
                        float p1x = draw_x + (rand() % (int)draw_w);
                        float p1y = draw_y + (rand() % (int)draw_h);
                        float p2x = p1x + (rand()%40 - 20);
                        float p2y = p1y + (rand()%40 - 20);
                        SDL_RenderLine(r, p1x, p1y, p2x, p2y);
                    }
                    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
                }
            }
            
            // Phase 2 : Écran Blanc (Flash d'explosion) (30% - 35%)
            else if (cin->progress < 0.35f) {
                SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
                SDL_RenderClear(r);
            }
            
            // Phase 3 : Onde de choc et débris (35% - 60%)
            else if (cin->progress < 0.6f) {
                float explosion_time = (cin->progress - 0.35f) * 4.0f; 
                
                // Onde de choc circulaire
                float wave_radius = explosion_time * w * 1.5f;
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
                
                for(int i=0; i<15; i++) {
                    int alpha = 255 - (int)(explosion_time * 255);
                    if(alpha < 0) alpha = 0;

                    SDL_SetRenderDrawColor(r, 150, 50, 255, alpha);
                    
                    float rad = wave_radius - i * 8.0f;
                    if (rad > 0) {
                        // Dessin du cercle par points
                        for (int a=0; a<40; a++) {
                            float ang = a * 6.28f / 40.0f;
                            SDL_FRect pt = {v_cx + cos(ang)*rad, v_cy + sin(ang)*rad, 6, 6};
                            SDL_RenderFillRect(r, &pt);
                        }
                    }
                }
                
                // Débris projetés vers l'extérieur
                int num_debris = 400;
                for(int i=0; i<num_debris; i++) {
                    float angle = i * 137.5f; 
                    float speed = 600.0f + (i % 50) * 20.0f;
                    float dist = explosion_time * speed;
                    
                    float dx = v_cx + cos(angle) * dist;
                    float dy = v_cy + sin(angle) * dist;
                    
                    float size = 8.0f * (1.0f - explosion_time);
                    if (size < 1.0f) size = 1.0f;
                    
                    // Couleurs variées pour les débris
                    int d_type = i % 3;
                    int dr=0, dg=0, db=0;
                    if(d_type==0) { dr=50; dg=0; db=100; } 
                    if(d_type==1) { dr=0; dg=0; db=0; }    
                    if(d_type==2) { dr=200; dg=0; db=50; } 
                    
                    SDL_SetRenderDrawColor(r, dr, dg, db, 255);
                    SDL_FRect debris = {dx, dy, size, size};
                    SDL_RenderFillRect(r, &debris);
                }
                SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
            }
            
            // Phase 4 : Retour sur Terre + Feux d'artifice (60% - 100%)
            else {
                // Fade in de la Terre
                float fade_in = (cin->progress - 0.6f) * 2.5f; 
                if (fade_in > 1.0f) fade_in = 1.0f;
                
                draw_earth(r, v_cx, v_cy + 100, 120, cin->planet_rotation);
                
                // Feux d'artifice procéduraux
                if (cin->progress > 0.65f) {
                    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
                    for (int i = 0; i < 20; i++) {
                        // Timing décalé pour chaque feu
                        float firework_time = fmod(cin->progress * 3.0f + i * 0.23f, 1.0f);
                        
                        if (firework_time < 0.5f) {
                            float fx = (w*0.2f) + (i % 5) * (w*0.15f);
                            float fy = (h*0.2f) + (i / 5) * (h*0.15f);
                            float explosion_radius = firework_time * 150.0f;
                            
                            // Couleurs tricolores (Bleu/Blanc/Rouge ou varié)
                            int r_c = (i%3==0)?255:50; 
                            int g_c = (i%3==1)?215:50; 
                            int b_c = (i%3==2)?255:255;
                            
                            for (int j = 0; j < 16; j++) {
                                float angle = (j * 6.28f) / 16.0f;
                                float px = fx + cos(angle) * explosion_radius;
                                float py = fy + sin(angle) * explosion_radius;
                                py += firework_time * 50.0f; // Gravité légère
                                
                                int alpha = 255 - (int)(firework_time * 510);
                                if (alpha < 0) alpha = 0;
                                
                                SDL_SetRenderDrawColor(r, r_c, g_c, b_c, alpha);
                                SDL_FRect part = {px, py, 3, 3};
                                SDL_RenderFillRect(r, &part);
                            }
                        }
                    }
                    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
                }
            }
            break;
            
        default: break;
    }
    
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    
    // --- 3. Affichage des Textes et Sous-titres ---
    if (cin->text_alpha > 0) {
        float max_width = w * 0.9f; 
        
        // --- Titre Principal ---
        const char* title_text = cin->title;
        float main_size = 5.0f; 
        
        // Ajustement dynamique de la taille si le texte est trop large
        float title_pixel_w = get_text_width(title_text, 1.0f);
        if (title_pixel_w * main_size > max_width) {
            main_size = max_width / title_pixel_w;
        }
        
        // --- Sous-titre ---
        const char* sub_text = cin->subtitle;
        float sub_size = 3.0f;
        float sub_pixel_w = get_text_width(sub_text, 1.0f);
        if (sub_pixel_w * sub_size > max_width) {
            sub_size = max_width / sub_pixel_w;
        }
        if (sub_size < 1.5f) sub_size = 1.5f; 

        // Positions Y
        float title_y = h * 0.15f;      
        float subtitle_y = h * 0.85f;

        // Textes spécifiques pour la séquence de victoire
        if (cin->type == CINEMATIC_VICTORY) {
            const char* msg;
            int r_c, g_c, b_c;

            if (cin->progress < 0.4f) {
                msg = "VAISSEAU MERE DETRUIT";
                r_c = 255; g_c = 100; b_c = 0;
            } else if (cin->progress < 0.7f) {
                msg = "LA FLOTTE ALIEN SE RETIRE";
                r_c = 255; g_c = 255; b_c = 0;
            } else {
                msg = "MISSION ACCOMPLIE";
                r_c = 0; g_c = 255; b_c = 0; // Vert
                
                const char* sub = "VOUS AVEZ SAUVE L HUMANITE";
                float final_sub_w = get_text_width(sub, sub_size);
                draw_simple_text(r, sub, (w - final_sub_w) / 2, subtitle_y, sub_size, 255, 255, 255);
            }
            
            float final_title_w = get_text_width(msg, main_size);
            draw_glowing_text(r, msg, (w - final_title_w) / 2, title_y, main_size, r_c, g_c, b_c);

        } else {
            // Textes standards (provenant de adventure.c)
            float final_title_w = get_text_width(title_text, main_size);
            draw_glowing_text(r, title_text, (w - final_title_w) / 2, title_y, main_size, 255, 255, 255);
            
            float final_sub_w = get_text_width(sub_text, sub_size);
            draw_simple_text(r, sub_text, (w - final_sub_w) / 2, subtitle_y, sub_size, 200, 200, 255);
            
            // Texte additionnel pour l'ouverture
            if (cin->type == CINEMATIC_OPENING && cin->progress > 0.5f) {
                const char* extra = "VOUS ETES LE DERNIER ESPOIR";
                float extra_w = get_text_width(extra, sub_size);
                draw_simple_text(r, extra, (w - extra_w) / 2, subtitle_y + (sub_size * 10), sub_size, 255, 100, 100);
            }
        }
    }
    
    // Affichage final de la frame
    SDL_RenderPresent(r);
}



/**
 * @brief Initialise le sous-système SDL, la fenêtre, le renderer et les périphériques.
 * Configure le mode de rendu et charge les ressources de base.
 * @param view Pointeur vers la structure View à initialiser.
 * @return true si l'initialisation a réussi, false sinon.
 */
static bool sdl_init(View *view) {

    SDLData *data = (SDLData *)view->data;
    
    // Sécurité : si l'allocation a échoué dans create_sdl_view
    if (!data) return false;

    // Initialisation de la SDL avec support vidéo et manettes
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "SDL_Init Error: %s\n", SDL_GetError());
        return false;
    }

    // Création de la fenêtre et du renderer
    if (!SDL_CreateWindowAndRenderer("Space Invaders Ultimate", SCREEN_WIDTH, SCREEN_HEIGHT, SDL_WINDOW_RESIZABLE, &data->window, &data->renderer)) {
        fprintf(stderr, "SDL Window Error: %s\n", SDL_GetError());
        SDL_Quit();       
        return false;
    }
    
    init_stars(data);

    // Configuration de la transparence (Alpha Blending)
    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
    
    // --- INITIALISATION VISUELLE ---
    
    // Initialisation des étoiles (Fond d'écran)
    // Si vous avez une fonction init_stars(data), gardez-la. Sinon, voici le code :
    for(int i=0; i<100; i++) { // Supposons 100 étoiles (MAX_VISUAL_STARS)
        // Note: Assurez-vous que la structure VisualStar est bien définie dans SDLData
        /* data->stars[i].x = rand() % SCREEN_WIDTH;
        data->stars[i].y = rand() % SCREEN_HEIGHT;
        data->stars[i].speed = 0.5f + ((float)rand() / RAND_MAX) * 2.0f;
        */
    }
    // Si vous avez la fonction helper, utilisez-la :
    // init_stars(data); 

    // Initialisation Audio
    audio_init(); 
    
    // Chargement des touches
    keybindings_load(&data->keybindings);
    
    // Initialisation des variables d'état de la vue
    data->gamepad1 = NULL;
    data->gamepad2 = NULL;
    data->menu_animation_time = SDL_GetTicks();
    data->menu_pulse = 0.0f;
    data->waiting_for_keybind = false;
    data->pending_scancode = 0;
    data->keybind_ready = false;
    
    // Note : Les particules et explosions sont déjà à 0 (active=false) grâce au calloc

    return true;
}


/**
 * @brief Dessine du texte simple à l'aide d'une police de caractères en matrice (Pixel Art).
 * * @param r Le renderer SDL.
 * @param text La chaîne de caractères à afficher.
 * @param x Position X de départ.
 * @param y Position Y de départ.
 * @param size Taille de mise à l'échelle des caractères.
 * @param red Composante rouge (0-255).
 * @param green Composante verte (0-255).
 * @param blue Composante bleue (0-255).
 */
static void draw_simple_text(SDL_Renderer *r, const char *text, float x, float y, float size, int red, int green, int blue) {
    SDL_SetRenderDrawColor(r, (Uint8)red, (Uint8)green, (Uint8)blue, 255);
    float cx = x;
    
    for(int i = 0; text[i]; i++) {
        char c = (char)toupper((unsigned char)text[i]);
        
        // Rendu des lettres (A-Z)
        if (c >= 'A' && c <= 'Z') {
            int idx = c - 'A';
            for(int row = 0; row < 5; row++) {
                for(int col = 0; col < 4; col++) {
                    if(FONT_LETTERS[idx][row][col]) {
                        SDL_FRect rect = {cx + (float)col * size, y + (float)row * size, size, size};
                        SDL_RenderFillRect(r, &rect);
                    }
                }
            }
            cx += size * 6; // Espacement horizontal
        }
        // Rendu des chiffres (0-9)
        else if (c >= '0' && c <= '9') {
            int idx = c - '0';
            for(int row = 0; row < 5; row++) {
                for(int col = 0; col < 3; col++) {
                    if(FONT_NUMBERS[idx][row][col]) {
                        SDL_FRect rect = {cx + (float)col * size, y + (float)row * size, size, size};
                        SDL_RenderFillRect(r, &rect);
                    }
                }
            }
            cx += size * 5;
        }
        // Rendu des espaces
        else if (c == ' ') {
            cx += size * 4;
        }
    }
}

/**
 * @brief Dessine du texte avec un effet de lueur (glow).
 * Note : Actuellement un wrapper pour draw_simple_text.
 * * @param r Le renderer SDL.
 * @param text La chaîne de caractères.
 * @param x Position X.
 * @param y Position Y.
 * @param size Taille.
 * @param red Rouge.
 * @param green Vert.
 * @param blue Bleu.
 */
static void draw_glowing_text(SDL_Renderer *r, const char *text, float x, float y, float size, int red, int green, int blue) {
    // Possibilité d'ajouter des passes de rendu supplémentaires ici pour le bloom
    draw_simple_text(r, text, x, y, size, red, green, blue);
}

/**
 * @brief Affiche l'écran de configuration des touches (Keybindings).
 * Gère l'affichage visuel de la liste des contrôles et le retour visuel lors de l'attente d'une touche.
 * * @param r Le renderer SDL.
 * @param w Largeur actuelle de la zone de rendu.
 * @param h Hauteur actuelle de la zone de rendu.
 * @param model Pointeur vers le modèle (pour l'état de sélection).
 * @param kb Pointeur vers les assignations de touches actuelles.
 */
static void render_keybindings_menu(SDL_Renderer *r, int w, int h, const GameModel *model, const KeyBindings *kb) {
    SDL_SetRenderDrawColor(r, 10, 5, 30, 255);
    SDL_RenderClear(r);
    
    // Calcul dynamique des tailles de texte en fonction de la résolution
    float title_size = w / 110.0f;
    if (title_size < 4.0f) title_size = 4.0f;
    if (title_size > 6.0f) title_size = 6.0f;
    
    float section_size = w / 180.0f;
    if (section_size < 3.0f) section_size = 3.0f;
    if (section_size > 4.0f) section_size = 4.0f;
    
    float opt_size = w / 220.0f;
    if (opt_size < 2.5f) opt_size = 2.5f;
    if (opt_size > 3.5f) opt_size = 3.5f;
    
    // Affichage du titre principal
    const char* title = "CONFIGURE CONTROLS";
    float title_w = get_text_width(title, title_size);
    draw_simple_text(r, title, (w - title_w)/2, h * 0.06f, title_size, 0, 255, 255);
    
    // Affichage des instructions contextuelles
    float instr_y = h * 0.13f;
    if (model->waiting_for_key) {
        const char* press = "PRESS A KEY";
        float press_w = get_text_width(press, section_size);
        draw_simple_text(r, press, (w - press_w)/2, instr_y, section_size, 255, 255, 0);
        
        const char* cancel = "R TO CANCEL";
        float cancel_w = get_text_width(cancel, opt_size);
        draw_simple_text(r, cancel, (w - cancel_w)/2, instr_y + (section_size * 7), 
                        opt_size, 150, 150, 150);
    } else {
        const char* select = "SELECT AND PRESS SPACE";
        float select_w = get_text_width(select, opt_size);
        draw_simple_text(r, select, (w - select_w)/2, instr_y, opt_size, 150, 150, 150);
    }
    
    // Paramètres de mise en page pour la liste des touches
    float content_start = h * 0.22f;
    float content_end = h * 0.88f;  
    float available_height = content_end - content_start;
    float line_h = available_height / 19.0f;
    
    if (line_h < opt_size * 6.5f) line_h = opt_size * 6.5f;
    
    float label_x = w * 0.20f;
    float action_x = w * 0.35f;
    float key_x = w * 0.60f;
    float y = content_start;
    
    // --- SECTION JOUEUR 1 ---
    const char* p1_label = "PLAYER 1";
    float p1_w = get_text_width(p1_label, section_size);
    draw_simple_text(r, p1_label, (w - p1_w)/2, y, section_size, 0, 255, 0);
    y += line_h * 1.3f;
    
    const char *p1_labels[] = {"LEFT", "RIGHT", "UP", "DOWN", "SHOOT"};
    SDL_Scancode p1_keys[] = {kb->p1_left, kb->p1_right, kb->p1_up, kb->p1_down, kb->p1_shoot};
    
    for (int i = 0; i < 5; i++) {
        int idx = KB_P1_LEFT + i;
        int color = (model->keybind_selection == idx) ? 255 : 150;
        
        // Surlignage de l'option sélectionnée
        if (model->keybind_selection == idx && !model->waiting_for_key) {
            SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
            SDL_FRect highlight = {label_x - 10, y - 3, w * 0.6f, line_h + 3};
            SDL_RenderFillRect(r, &highlight);
        }
        
        draw_simple_text(r, p1_labels[i], action_x, y, opt_size, color, color, color);
        const char *key_name = keybindings_scancode_to_string(p1_keys[i]);
        draw_simple_text(r, key_name, key_x, y, opt_size, 0, 255, 255);
        y += line_h;
    }
    
    y += line_h * 0.4f;
    
    // --- SECTION JOUEUR 2 ---
    const char* p2_label = "PLAYER 2";
    float p2_w = get_text_width(p2_label, section_size);
    draw_simple_text(r, p2_label, (w - p2_w)/2, y, section_size, 255, 50, 50);
    y += line_h * 1.3f;
    
    const char *p2_labels[] = {"LEFT", "RIGHT", "UP", "DOWN", "SHOOT"};
    SDL_Scancode p2_keys[] = {kb->p2_left, kb->p2_right, kb->p2_up, kb->p2_down, kb->p2_shoot};
    
    for (int i = 0; i < 5; i++) {
        int idx = KB_P2_LEFT + i;
        int color = (model->keybind_selection == idx) ? 255 : 150;
        
        if (model->keybind_selection == idx && !model->waiting_for_key) {
            SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
            SDL_FRect highlight = {label_x - 10, y - 3, w * 0.6f, line_h + 3};
            SDL_RenderFillRect(r, &highlight);
        }
        
        draw_simple_text(r, p2_labels[i], action_x, y, opt_size, color, color, color);
        const char *key_name = keybindings_scancode_to_string(p2_keys[i]);
        draw_simple_text(r, key_name, key_x, y, opt_size, 255, 100, 100);
        y += line_h;
    }
    
    y += line_h * 0.4f;
    
    // --- SECTION SYSTEME ---
    const char* sys_label = "SYSTEM (READ ONLY)";
    float sys_w = get_text_width(sys_label, section_size);
    draw_simple_text(r, sys_label, (w - sys_w)/2, y, section_size, 150, 150, 150);
    y += line_h * 1.3f;
    
    const char *sys_labels[] = {"PAUSE", "RESTART", "QUIT"};
    SDL_Scancode sys_keys[] = {kb->pause, kb->restart, kb->quit};
    
    for (int i = 0; i < 3; i++) {
        draw_simple_text(r, sys_labels[i], action_x, y, opt_size, 100, 100, 100);
        const char *key_name = keybindings_scancode_to_string(sys_keys[i]);
        draw_simple_text(r, key_name, key_x, y, opt_size, 100, 100, 100);
        y += line_h;
    }
    
    // --- PIED DE PAGE (BOUTON RETOUR) ---
    float back_y = h * 0.90f;
    int back_color = (model->keybind_selection == KB_BACK) ? 255 : 150;
    
    if (model->keybind_selection == KB_BACK && !model->waiting_for_key) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.25f, back_y - 5, w * 0.5f, section_size * 7};
        SDL_RenderFillRect(r, &highlight);
    }
    
    const char* back = "BACK TO MENU";
    float back_w = get_text_width(back, section_size);
    draw_simple_text(r, back, (w - back_w)/2, back_y, section_size, back_color, back_color, back_color);
    
    SDL_RenderPresent(r);
}

/**
 * @brief Affiche le menu principal avec des effets de pulsation et des dégradés.
 * * @param r Le renderer SDL.
 * @param w Largeur de la fenêtre.
 * @param h Hauteur de la fenêtre.
 * @param selection Index de l'option actuellement sélectionnée.
 * @param data Pointeur vers les données SDL (pour les effets d'animation).
 */
static void render_menu(SDL_Renderer *r, int w, int h, int selection, SDLData *data) {
    // Arrière-plan en dégradé vertical
    draw_gradient_rect(r, (SDL_FRect){0, 0, (float)w, (float)h}, 5, 5, 25, 15, 5, 45, true);
    
    // Calcul de l'effet de pulsation pour la sélection
    data->menu_pulse = sin(SDL_GetTicks() * 0.003f) * 0.3f + 0.7f;
    
    float title_y = h * 0.15f;      
    float menu_start_y = h * 0.35f; 
    float footer_y = h * 0.90f;     
    
    float main_size = w / 120.0f; 
    if (main_size < 4.0f) main_size = 4.0f; 
    
    float opt_size = w / 180.0f;
    if (opt_size < 3.0f) opt_size = 3.0f;   
    
    // Titre animé
    const char* title = "SPACE INVADERS";
    float title_w = get_text_width(title, main_size);
    draw_glowing_text(r, title, (w - title_w)/2, title_y, main_size, 0, 255, 255);
    
    const char* sub = "ULTIMATE EDITION";
    float sub_size = main_size * 0.4f;
    float sub_w = get_text_width(sub, sub_size);
    draw_simple_text(r, sub, (w - sub_w)/2, title_y + (main_size * 8), sub_size, 150, 150, 255);
    
    const char *options[] = {
        "ADVENTURE MODE", 
        "ARCADE MODE", 
        "HIGH SCORES", 
        "CONTROLS",
        "VOLUME",        
        "SHIP SKINS", 
        "QUIT"
    };
    int num_options = 7; 

    float available_height = footer_y - menu_start_y;
    float line_height = available_height / (num_options + 1);
    if (line_height > 80.0f) line_height = 80.0f; 
    
    // Rendu des options du menu
    for(int i = 0; i < num_options; i++) {
        float option_y = menu_start_y + (i * line_height);
        float txt_w = get_text_width(options[i], opt_size);
        float txt_x = (w - txt_w) / 2;
        int color = 100;
        
        if (i == selection) {
            color = (int)(255 * data->menu_pulse);
            
            // Dessin du rectangle de sélection lumineux
            float padding_x = 40.0f; 
            float padding_y = 10.0f; 
            SDL_FRect select_rect = {
                txt_x - padding_x, 
                option_y - padding_y, 
                txt_w + (padding_x * 2), 
                (opt_size * 5) + (padding_y * 2) 
            };
            
            draw_gradient_rect(r, select_rect, 30, 10, 60, 50, 20, 80, false);
            draw_border_glow(r, select_rect, 0, 255, 255);
        }
        
        // Couleur dorée spécifique pour le mode aventure sélectionné
        int r_col = color, g_col = color, b_col = color;
        if (i == 0 && i == selection) { r_col = 255; g_col = 215; b_col = 0; }
        
        draw_simple_text(r, options[i], txt_x, option_y, opt_size, r_col, g_col, b_col);
    }

    // Footer avec instructions
    float instr_size = opt_size * 0.6f; 
    const char* instr1 = "USE ARROWS TO NAVIGATE";
    const char* instr2 = "PRESS SPACE OR ENTER TO SELECT";
    
    float i1_w = get_text_width(instr1, instr_size);
    float i2_w = get_text_width(instr2, instr_size);
    
    draw_simple_text(r, instr1, (w - i1_w)/2, footer_y, instr_size, 100, 100, 150);
    draw_simple_text(r, instr2, (w - i2_w)/2, footer_y + (instr_size * 7), instr_size, 100, 100, 150);
    
    SDL_RenderPresent(r);
}


/**
 * @brief Rendu du menu de sélection du mode de jeu (1J/2J et 1D/2D).
 * * @param r Le renderer SDL utilisé pour dessiner.
 * @param w Largeur de la fenêtre de rendu.
 * @param h Hauteur de la fenêtre de rendu.
 * @param selection Index de l'élément actuellement sélectionné dans le menu.
 */
static void render_mode_select(SDL_Renderer *r, int w, int h, int selection) {
    SDL_SetRenderDrawColor(r, 10, 5, 30, 255);
    SDL_RenderClear(r);
    
    float title_size = w / 100.0f;
    if (title_size < 4.0f) title_size = 4.0f;
    if (title_size > 8.0f) title_size = 8.0f;
    
    float opt_size = w / 160.0f;
    if (opt_size < 3.0f) opt_size = 3.0f;
    if (opt_size > 5.0f) opt_size = 5.0f;
    
    float sub_size = w / 200.0f;
    if (sub_size < 2.5f) sub_size = 2.5f;
    if (sub_size > 4.0f) sub_size = 4.0f;
    
    const char* title = "SELECT MODE";
    float title_w = get_text_width(title, title_size);
    draw_simple_text(r, title, (w - title_w)/2, h * 0.12f, title_size, 0, 255, 255);
    
    float content_start_y = h * 0.25f;
    float line_height = h * 0.08f;
    float section_spacing = h * 0.05f;
    
    float y = content_start_y;
    const char* p1_label = "1 PLAYER";
    float p1_w = get_text_width(p1_label, opt_size);
    draw_simple_text(r, p1_label, (w - p1_w)/2, y, opt_size, 0, 255, 0);
    y += line_height;
    
    if (selection == 0) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.15f, y - 5, w * 0.7f, line_height - 10};
        SDL_RenderFillRect(r, &highlight);
    }
    int color1 = (selection == 0) ? 255 : 100;
    const char* opt1 = "1D HORIZONTAL";
    float opt1_w = get_text_width(opt1, sub_size);
    draw_simple_text(r, opt1, (w - opt1_w)/2, y, sub_size, color1, color1, 0);
    y += line_height;
    
    if (selection == 1) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.15f, y - 5, w * 0.7f, line_height - 10};
        SDL_RenderFillRect(r, &highlight);
    }
    int color2 = (selection == 1) ? 255 : 100;
    const char* opt2 = "2D FREE MOVE";
    float opt2_w = get_text_width(opt2, sub_size);
    draw_simple_text(r, opt2, (w - opt2_w)/2, y, sub_size, 0, color2, color2);
    y += line_height + section_spacing;
    
    SDL_SetRenderDrawColor(r, 100, 100, 100, 255);
    SDL_FRect line1 = {w * 0.2f, y, w * 0.6f, 2};
    SDL_RenderFillRect(r, &line1);
    y += section_spacing;
    
    const char* p2_label = "2 PLAYERS";
    float p2_w = get_text_width(p2_label, opt_size);
    draw_simple_text(r, p2_label, (w - p2_w)/2, y, opt_size, 255, 50, 50);
    y += line_height;
    
    if (selection == 2) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.15f, y - 5, w * 0.7f, line_height - 10};
        SDL_RenderFillRect(r, &highlight);
    }
    int color3 = (selection == 2) ? 255 : 100;
    const char* opt3 = "1D HORIZONTAL";
    float opt3_w = get_text_width(opt3, sub_size);
    draw_simple_text(r, opt3, (w - opt3_w)/2, y, sub_size, color3, color3, 0);
    y += line_height;
    
    if (selection == 3) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.15f, y - 5, w * 0.7f, line_height - 10};
        SDL_RenderFillRect(r, &highlight);
    }
    int color4 = (selection == 3) ? 255 : 100;
    const char* opt4 = "2D FREE MOVE";
    float opt4_w = get_text_width(opt4, sub_size);
    draw_simple_text(r, opt4, (w - opt4_w)/2, y, sub_size, 0, color4, color4);
    
    float instr_size = w / 250.0f;
    if (instr_size < 2.0f) instr_size = 2.0f;
    if (instr_size > 3.0f) instr_size = 3.0f;
    
    const char* instr1 = "ARROWS TO SELECT  SPACE TO CONFIRM";
    const char* instr2 = "R TO GO BACK";
    float i1_w = get_text_width(instr1, instr_size);
    float i2_w = get_text_width(instr2, instr_size);
    
    draw_simple_text(r, instr1, (w - i1_w)/2, h * 0.90f, instr_size, 150, 150, 150);
    draw_simple_text(r, instr2, (w - i2_w)/2, h * 0.95f, instr_size, 150, 150, 150);
    
    SDL_RenderPresent(r);
}

/**
 * @brief Rendu du menu Aventure (Continuer ou Nouvelle Partie).
 * * @param r Le renderer SDL.
 * @param w Largeur de la fenêtre.
 * @param h Hauteur de la fenêtre.
 * @param selection Index de sélection (0: Continue, 1: New Game, 2: Back).
 * @param progress Pointeur vers la structure contenant la progression actuelle chargée.
 */
static void render_adventure_select(SDL_Renderer *r, int w, int h, int selection, 
                                    const AdventureProgress *progress) {
    SDL_SetRenderDrawColor(r, 10, 5, 30, 255);
    SDL_RenderClear(r);
    
    float title_size = w / 100.0f;
    if (title_size < 5.0f) title_size = 5.0f;
    if (title_size > 8.0f) title_size = 8.0f;
    
    float opt_size = w / 130.0f;
    if (opt_size < 4.0f) opt_size = 4.0f;
    if (opt_size > 6.0f) opt_size = 6.0f;
    
    float desc_size = w / 220.0f;
    if (desc_size < 2.5f) desc_size = 2.5f;
    if (desc_size > 3.5f) desc_size = 3.5f;
    
    const char* title = "ADVENTURE MODE";
    float title_w = get_text_width(title, title_size);
    draw_glowing_text(r, title, (w - title_w)/2, h * 0.10f, title_size, 255, 215, 0);
    
    float y_start = h * 0.25f;
    float option_height = h * 0.18f;
    
    float y = y_start;
    int color1 = (selection == 0) ? 255 : 100;
    if (selection == 0) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.15f, y - 10, w * 0.7f, option_height - 20};
        SDL_RenderFillRect(r, &highlight);
    }
    
    const char* cont = "CONTINUE";
    float cont_w = get_text_width(cont, opt_size);
    draw_simple_text(r, cont, (w - cont_w)/2, y, opt_size, 0, color1, 0);
    
    char stat_text[64];
    sprintf(stat_text, "LEVEL %d/15   SCORE %d", 
            progress->current_level, progress->total_score);
    float stat_w = get_text_width(stat_text, desc_size);
    draw_simple_text(r, stat_text, (w - stat_w)/2, y + (opt_size * 8), 
                    desc_size, color1/2, color1/2, 0);
    
    y += option_height;
    int color2 = (selection == 1) ? 255 : 100;
    if (selection == 1) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.15f, y - 10, w * 0.7f, option_height - 20};
        SDL_RenderFillRect(r, &highlight);
    }
    
    const char* newadv = "NEW ADVENTURE";
    float newadv_w = get_text_width(newadv, opt_size);
    draw_simple_text(r, newadv, (w - newadv_w)/2, y, opt_size, color2, 0, 0);
    
    const char* start = "START FROM LEVEL 1";
    float start_w = get_text_width(start, desc_size);
    draw_simple_text(r, start, (w - start_w)/2, y + (opt_size * 8), 
                    desc_size, color2/2, 0, 0);
    
    y += option_height;
    int color3 = (selection == 2) ? 255 : 100;
    if (selection == 2) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.25f, y - 10, w * 0.5f, option_height * 0.6f};
        SDL_RenderFillRect(r, &highlight);
    }
    
    const char* back = "BACK TO MENU";
    float back_w = get_text_width(back, opt_size * 0.8f);
    draw_simple_text(r, back, (w - back_w)/2, y, opt_size * 0.8f, 
                    color3, color3, color3);
    
    float instr_size = w / 250.0f;
    if (instr_size < 2.0f) instr_size = 2.0f;
    const char* instr = "ARROWS TO SELECT  SPACE TO CONFIRM";
    float instr_w = get_text_width(instr, instr_size);
    draw_simple_text(r, instr, (w - instr_w)/2, h * 0.92f, instr_size, 150, 150, 150);
    
    SDL_RenderPresent(r);
}


/**
 * @brief Rendu du tableau des meilleurs scores (Hall of Fame).
 * * @param r Le renderer SDL.
 * @param w Largeur de la fenêtre.
 * @param h Hauteur de la fenêtre.
 */
static void render_high_scores(SDL_Renderer *r, int w, int h) {
    SDL_SetRenderDrawColor(r, 5, 5, 20, 255);
    SDL_RenderClear(r);

    float title_y = h * 0.10f;
    float start_y = h * 0.25f;
    float footer_y = h * 0.90f;
    
    float main_size = w / 150.0f; if(main_size<3) main_size=3;
    float row_size = w / 200.0f;  if(row_size<2) row_size=2;

    const char* title = "HALL OF FAME";
    draw_simple_text(r, title, (w - get_text_width(title, main_size))/2, title_y, main_size, 255, 215, 0);

    int scores[10];
    model_get_top_scores(scores);
    
    float line_h = (footer_y - start_y) / 11.0f; 
    if (line_h > 50) line_h = 50;

    for (int i = 0; i < 10; i++) {
        float y = start_y + (i * line_h);
        
        int r_c, g_c, b_c;
        if(i == 0)      { r_c=255; g_c=215; b_c=0; }   
        else if(i == 1) { r_c=192; g_c=192; b_c=192; } 
        else if(i == 2) { r_c=205; g_c=127; b_c=50; }  
        else            { r_c=150; g_c=150; b_c=150; }
        
        char rank[8]; sprintf(rank, "%d.", i+1);
        char score[32]; 
        if (scores[i] > 0) sprintf(score, "%d", scores[i]); 
        else strcpy(score, "----");
        
        float rank_w = get_text_width(rank, row_size);
        float center_axis = w / 2.0f;
        float gap = 30.0f; 
        
        draw_simple_text(r, rank, center_axis - gap - rank_w, y, row_size, r_c, g_c, b_c);
        draw_simple_text(r, score, center_axis + gap, y, row_size, r_c, g_c, b_c);
    }
    
    const char* foot = "PRESS SPACE TO RETURN";
    float foot_size = row_size * 0.8f;
    draw_simple_text(r, foot, (w - get_text_width(foot, foot_size))/2, footer_y, foot_size, 100, 100, 100);
    
    SDL_RenderPresent(r);
}

/**
 * @brief Rendu du menu de sélection de la difficulté.
 * * @param r Le renderer SDL.
 * @param w Largeur de la fenêtre.
 * @param h Hauteur de la fenêtre.
 * @param selection Index de la difficulté sélectionnée (0: Easy, 1: Normal, 2: Hard).
 */
static void render_difficulty_select(SDL_Renderer *r, int w, int h, int selection) {
    SDL_SetRenderDrawColor(r, 10, 5, 30, 255);
    SDL_RenderClear(r);
    
    float title_size = w / 100.0f;
    if (title_size < 4.0f) title_size = 4.0f;
    if (title_size > 8.0f) title_size = 8.0f;
    
    float opt_size = w / 140.0f;
    if (opt_size < 3.5f) opt_size = 3.5f;
    if (opt_size > 6.0f) opt_size = 6.0f;
    
    float desc_size = w / 220.0f;
    if (desc_size < 2.5f) desc_size = 2.5f;
    if (desc_size > 3.5f) desc_size = 3.5f;
    
    const char* title = "SELECT DIFFICULTY";
    float title_w = get_text_width(title, title_size);
    draw_simple_text(r, title, (w - title_w)/2, h * 0.10f, title_size, 255, 100, 0);
    
    float content_height = h * 0.65f; 
    float section_height = content_height / 3.0f;
    float start_y = h * 0.22f;
    
    const char* diff_names[] = {"EASY", "NORMAL", "HARD"};
    const char* desc_line1[] = {
        "More lives and powerups",
        "Balanced challenge",
        "Intense challenge"
    };
    const char* desc_line2[] = {
        "Fewer enemies slower speed",
        "Classic space invaders",
        "More enemies better aim"
    };
    const char* desc_line3[] = {
        "5 LIVES  50 PER POWERUP DROP",
        "4 LIVES  30 PER POWERUP DROP",
        "3 LIVES  20 PER POWERUP DROP"
    };
    
    int title_colors[][3] = {
        {0, 255, 0},   
        {255, 255, 0}, 
        {255, 0, 0}    
    };
    
    for (int i = 0; i < 3; i++) {
        float y = start_y + (i * section_height);
        
        if (selection == i) {
            SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
            SDL_FRect highlight = {w * 0.1f, y - 10, w * 0.8f, section_height - 20};
            SDL_RenderFillRect(r, &highlight);
        }
        
        int dim = (selection == i) ? 255 : 100;
        
        float name_w = get_text_width(diff_names[i], opt_size);
        draw_simple_text(r, diff_names[i], (w - name_w)/2, y, opt_size, 
                        title_colors[i][0] * dim / 255, 
                        title_colors[i][1] * dim / 255, 
                        title_colors[i][2] * dim / 255);
        
        float desc_y = y + (opt_size * 7);
        float line_spacing = desc_size * 6;
        
        float d1_w = get_text_width(desc_line1[i], desc_size);
        draw_simple_text(r, desc_line1[i], (w - d1_w)/2, desc_y, desc_size, 
                        dim/2, dim/2, dim/2);
        
        float d2_w = get_text_width(desc_line2[i], desc_size);
        draw_simple_text(r, desc_line2[i], (w - d2_w)/2, desc_y + line_spacing, desc_size, 
                        dim/2, dim/2, dim/2);
        
        float d3_w = get_text_width(desc_line3[i], desc_size);
        int stat_color = (selection == i) ? 255 : 100;
        draw_simple_text(r, desc_line3[i], (w - d3_w)/2, desc_y + line_spacing * 2, desc_size, 
                        title_colors[i][0] * stat_color / 255 / 3,
                        title_colors[i][1] * stat_color / 255 / 2,
                        0);
    }
    
    float instr_size = w / 250.0f;
    if (instr_size < 2.0f) instr_size = 2.0f;
    if (instr_size > 3.0f) instr_size = 3.0f;
    
    const char* i1 = "USE ARROWS TO SELECT";
    const char* i2 = "R TO GO BACK";
    float i1_w = get_text_width(i1, instr_size);
    float i2_w = get_text_width(i2, instr_size);
    
    draw_simple_text(r, i1, (w - i1_w)/2, h * 0.92f, instr_size, 150, 150, 150);
    draw_simple_text(r, i2, (w - i2_w)/2, h * 0.96f, instr_size, 150, 150, 150);
    
    SDL_RenderPresent(r);
}

/**
 * @brief Rendu du menu de sélection de l'apparence du vaisseau (Skins).
 * * @param r Le renderer SDL.
 * @param w Largeur de la fenêtre.
 * @param h Hauteur de la fenêtre.
 * @param selection Index de l'élément survolé.
 * @param current_skin Type de skin actuellement équipé.
 */
static void render_skin_select(SDL_Renderer *r, int w, int h, int selection, PlayerSkin current_skin) {
    SDL_SetRenderDrawColor(r, 10, 5, 30, 255);
    SDL_RenderClear(r);
    
    float title_size = w / 100.0f;
    if (title_size < 4.0f) title_size = 4.0f;
    if (title_size > 8.0f) title_size = 8.0f;
    
    float opt_size = w / 160.0f;
    if (opt_size < 3.0f) opt_size = 3.0f;
    if (opt_size > 5.0f) opt_size = 5.0f;
    
    float desc_size = w / 220.0f;
    if (desc_size < 2.5f) desc_size = 2.5f;
    if (desc_size > 3.5f) desc_size = 3.5f;
    
    const char* title = "SELECT YOUR SHIP";
    float title_w = get_text_width(title, title_size);
    draw_simple_text(r, title, (w - title_w)/2, h * 0.08f, title_size, 0, 255, 255);
    
    const char *skin_names[] = {"CLASSIC", "HEAVY", "STEALTH", "ALIEN"};
    const char *skin_desc[] = {
        "The original fighter",
        "Armored and powerful",
        "Fast and agile",
        "Organic technology"
    };
    const uint8_t *skin_sprites[] = {
        (const uint8_t*)SPRITE_PLAYER,
        (const uint8_t*)SPRITE_PLAYER_HEAVY,
        (const uint8_t*)SPRITE_PLAYER_STEALTH,
        (const uint8_t*)SPRITE_PLAYER_ALIEN
    };
    
    float content_start = h * 0.20f;
    float item_height = (h * 0.65f) / (SKIN_COUNT + 1);
    
    for (int i = 0; i < SKIN_COUNT; i++) {
        float y = content_start + (i * item_height);
        int color = (selection == i) ? 255 : 100;
        
        if (selection == i) {
            SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
            SDL_FRect highlight = {w * 0.1f, y - 5, w * 0.8f, item_height - 10};
            SDL_RenderFillRect(r, &highlight);
        }
        
        float text_x = w * 0.15f;
        
        if ((int)current_skin == i) {
            const char* equipped = "EQUIPPED";
            draw_simple_text(r, equipped, text_x, y + 5, desc_size * 0.8f, 0, 255, 0);
        }
        
        draw_simple_text(r, skin_names[i], text_x, y + (desc_size * 8), opt_size, 
                        color, color, color);
        
        draw_simple_text(r, skin_desc[i], text_x, y + (desc_size * 8) + (opt_size * 7), 
                        desc_size, color/2, color/2, color/2);
        
        float sprite_size = item_height * 0.6f;
        float sprite_x = w * 0.75f;
        draw_sprite(r, sprite_x, y + (item_height - sprite_size)/2, 
                   sprite_size, sprite_size, skin_sprites[i], 8, 11, 0, 255, 0);
    }
    
    float back_y = content_start + (SKIN_COUNT * item_height);
    int back_color = (selection == SKIN_COUNT) ? 255 : 100;
    
    if (selection == SKIN_COUNT) {
        SDL_SetRenderDrawColor(r, 50, 50, 100, 100);
        SDL_FRect highlight = {w * 0.3f, back_y - 5, w * 0.4f, item_height - 10};
        SDL_RenderFillRect(r, &highlight);
    }
    
    const char* back = "BACK TO MENU";
    float back_w = get_text_width(back, opt_size);
    draw_simple_text(r, back, (w - back_w)/2, back_y + 10, opt_size, 
                    back_color, back_color, back_color);
    
    float instr_size = w / 250.0f;
    if (instr_size < 2.0f) instr_size = 2.0f;
    const char* instr = "ARROWS TO SELECT  SPACE TO CONFIRM";
    float instr_w = get_text_width(instr, instr_size);
    draw_simple_text(r, instr, (w - instr_w)/2, h * 0.94f, instr_size, 150, 150, 150);
    
    SDL_RenderPresent(r);
}

/**
 * @brief Effectue le rendu du menu de configuration du volume sonore.
 * * Cette fonction efface l'écran, calcule les dimensions dynamiques du texte en fonction
 * de la résolution, dessine une barre de progression interactive représentant le volume 
 * et affiche les instructions de navigation.
 * * @param r      Pointeur vers le renderer SDL utilisé pour le dessin.
 * @param w      Largeur actuelle de la fenêtre de rendu (pixels).
 * @param h      Hauteur actuelle de la fenêtre de rendu (pixels).
 * @param volume Valeur flottante du volume comprise entre 0.0f et 1.0f.
 */
static void render_volume_menu(SDL_Renderer *r, int w, int h, float volume) {
    SDL_SetRenderDrawColor(r, 10, 5, 30, 255);
    SDL_RenderClear(r);
    
    float title_size = w / 100.0f;
    if (title_size < 4.0f) title_size = 4.0f;
    if (title_size > 8.0f) title_size = 8.0f;
    
    float text_size = w / 150.0f;
    if (text_size < 3.0f) text_size = 3.0f;
    if (text_size > 5.0f) text_size = 5.0f;
    
    const char* title = "VOLUME SETTINGS";
    float title_w = get_text_width(title, title_size);
    draw_simple_text(r, title, (w - title_w)/2, h * 0.12f, title_size, 0, 255, 255);
    
    char vol_text[32];
    sprintf(vol_text, "VOLUME: %d%%", (int)(volume * 100));
    float vol_w = get_text_width(vol_text, text_size * 1.2f);
    draw_simple_text(r, vol_text, (w - vol_w)/2, h * 0.30f, text_size * 1.2f, 255, 255, 255);
    
    float bar_y = h * 0.45f;
    float bar_w = 400.0f;
    float bar_h = 30.0f;
    float bar_x = (w - bar_w) / 2;
    
    SDL_SetRenderDrawColor(r, 50, 50, 50, 255);
    SDL_FRect bar_bg = {bar_x, bar_y, bar_w, bar_h};
    SDL_RenderFillRect(r, &bar_bg);
    
    SDL_SetRenderDrawColor(r, 0, 255, 100, 255);
    SDL_FRect bar_fill = {bar_x, bar_y, bar_w * volume, bar_h};
    SDL_RenderFillRect(r, &bar_fill);
    
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    SDL_RenderRect(r, &bar_bg);
    
    float instr_y = h * 0.65f;
    float instr_size = w / 200.0f;
    if (instr_size < 2.5f) instr_size = 2.5f;
    
    const char* i1 = "LEFT/RIGHT ARROWS TO ADJUST";
    const char* i2 = "SPACE TO TEST SOUND";
    const char* i3 = "R TO RETURN";
    
    float i1_w = get_text_width(i1, instr_size);
    float i2_w = get_text_width(i2, instr_size);
    float i3_w = get_text_width(i3, instr_size);
    
    draw_simple_text(r, i1, (w - i1_w)/2, instr_y, instr_size, 200, 200, 200);
    draw_simple_text(r, i2, (w - i2_w)/2, instr_y + (instr_size * 7), instr_size, 200, 200, 200);
    draw_simple_text(r, i3, (w - i3_w)/2, instr_y + (instr_size * 14), instr_size, 150, 150, 150);
    
    SDL_RenderPresent(r);
}

/**
 * @brief Dessine des astéroïdes décoratifs en mouvement dans l'arrière-plan.
 * * Cette fonction simule un champ d'astéroïdes avec un défilement continu (scrolling)
 * et une animation de rotation (changement de frame) basée sur le temps écoulé.
 * * @param r Pointeur vers le renderer SDL.
 * @param w Largeur de la fenêtre (pour le bouclage du mouvement).
 * @param h Hauteur de la fenêtre (pour le bouclage du mouvement).
 */
static void draw_background_asteroids(SDL_Renderer *r, int w, int h) {
    uint64_t time = SDL_GetTicks();
    
    for (int i = 0; i < 6; i++) {
        float speed = 0.5f + (i % 3) * 0.2f;
        float scale = 4.0f + (i % 2) * 2.0f;
        
        float start_x = (i * 300) % w;
        float start_y = (i * 200) % h;
        
        float x = fmod(start_x + (time * 0.05f * speed), w + 200) - 100;
        float y = fmod(start_y + (time * 0.02f * speed), h + 200) - 100;
        
        int frame = (time / (500 + i * 100)) % 2;
        
        const uint8_t *sprite = (frame == 0) ? (const uint8_t*)SPRITE_ROCKS : (const uint8_t*)SPRITE_ROCKS_F2;
        
        draw_sprite(r, x, y, 11 * scale, 8 * scale, sprite, 8, 11, 60, 50, 40);
    }
}

//Audio

/**
 * @brief Analyse les événements du modèle pour déclencher les effets sonores.
 * @param model Pointeur vers le GameModel
 */
static void process_audio_events(const GameModel *model) {
    // Détection des flags d'événements et lecture des sons correspondants
    if (model_has_event_menu_move(model)) audio_play_sound(SOUND_MENU_MOVE);
    if (model_has_event_menu_select(model)) audio_play_sound(SOUND_MENU_SELECT);
    if (model_has_event_alien_move(model)) audio_play_sound(SOUND_ALIEN_MOVE);
    if (model_has_event_shoot_player(model)) audio_play_sound(SOUND_SHOOT_PLAYER);
    if (model_has_event_shoot_alien(model)) audio_play_sound(SOUND_SHOOT_ALIEN);
    if (model_has_event_shoot_boss(model)) audio_play_sound(SOUND_SHOOT_BOSS);
    if (model_has_event_alien_dead(model)) audio_play_sound(SOUND_ALIEN_DEAD);
    if (model_has_event_player_dead(model)) audio_play_sound(SOUND_PLAYER_DEAD);
    if (model_has_event_pickup_life(model)) audio_play_sound(SOUND_PICKUP_LIFE);
    if (model_has_event_game_over(model)) audio_play_sound(SOUND_GAME_OVER);
    if (model_has_event_pickup_nuke(model)) audio_play_sound(SOUND_NUKE_EXPLOSION);
    if (model_has_event_spawn_nuke(model)) audio_play_sound(SOUND_NUKE_SPAWN);
    if (model_has_event_pickup_shield(model)) audio_play_sound(SOUND_PICKUP_SHIELD);
    if (model_has_event_pickup_rapid(model)) audio_play_sound(SOUND_PICKUP_RAPID);
    if (model_has_event_pickup_multi(model)) audio_play_sound(SOUND_PICKUP_MULTI);
    if (model_has_event_pickup_repair(model)) audio_play_sound(SOUND_PICKUP_REPAIR);
    if (model_has_event_pickup_speed(model)) audio_play_sound(SOUND_PICKUP_SPEED);
    if (model_has_event_boss_dead(model)) audio_play_sound(SOUND_BOSS_DEAD);
    
    // Logique spéciale pour le changement de niveau
    static int last_level_completed = 0;
    if (model_has_event_level_complete(model)) {
        int current_completed_level = model_get_level(model) - 1;
        if (current_completed_level > last_level_completed) {
            audio_play_sound(SOUND_LEVEL_COMPLETE);
            last_level_completed = current_completed_level;
        }
    }
}

/**
 * @brief Machine à états pour la musique d'ambiance.
 * @param model Pointeur vers le GameModel
 */
static void process_music_state(const GameModel *model) {
    SpaceCinematic check;
    // Priorité 1 : Cinématiques
    if (adventure_get_cinematic_data(&check)) {
        audio_play_music(MUSIC_CINEMATIC);
    }
    // Priorité 2 : Jeu classique
    else if (model->state == GAME_RUNNING) {
        audio_play_music(MUSIC_BACKGROUND);
    }
    // Priorité 3 : Combat de Boss
    else if (model->state == GAME_BOSS_FIGHT) {
        audio_play_music(MUSIC_BOSS);
    }
    // Priorité 4 : Menus
    else if (model->state == GAME_MENU) {
        audio_play_music(MUSIC_MENU);
    }
    // Sinon : Silence
    else {
        audio_play_music(MUSIC_NONE);
    }
}


/**
 * @brief Point d'entrée principal pour le rendu graphique via SDL.
 * * Cette fonction orchestre l'intégralité de l'affichage à chaque frame. Elle gère :
 * 1. Les états globaux (Cinématiques, Transitions de monde, Menus, Pause).
 * 2. Les effets d'environnement (Champ d'étoiles dynamique par monde, traînées de particules, explosions).
 * 3. Le rendu des entités de jeu (Joueurs avec skins et boucliers, Ennemis par thématique de monde, Boss avec effets de glitch).
 * 4. L'interface utilisateur (HUD, Barres de vie, Icônes de bonus actifs, Overlays de victoire/défaite).
 * 5. Les effets de caméra (Tremblement d'écran/Screen Shake).
 * * @param view  Pointeur vers la structure View contenant les données système SDL (renderer, window, structures visuelles).
 * @param model Pointeur vers le GameModel contenant l'état logique et les positions des entités à dessiner.
 */
static void sdl_render(View *view, const GameModel *model) {
    if (!view || !view->data) return;
    SDLData *data = (SDLData *)view->data;

    // --- SYNCHRONISATION AUDIO  ---
    // La vue "observe" le modèle et applique le volume au matériel
    float target_vol = model_get_volume(model);
    
    if (audio_get_volume() != target_vol) {
        audio_set_volume(target_vol);
    }
    // -------------------------------------------
    
    process_music_state(model);
    process_audio_events(model);

    update_visuals(data, model);



    data->waiting_for_keybind = model_is_waiting_for_key(model);

    int w, h;
    SDL_GetWindowSize(data->window, &w, &h);

    SpaceCinematic cinematic_data;
    if (adventure_get_cinematic_data(&cinematic_data)) {
        render_space_cinematic(data->renderer, w, h, &cinematic_data);
        return;
    }

    if (model_is_adventure_mode(model) && 
        model_get_adventure_transition_timer(model) > 0 &&
        !model_is_adventure_transitioning(model)) {
        
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
        
        float fade_progress = 1.0f - ((float)model_get_adventure_transition_timer(model) / 60.0f);
        int alpha = (int)(fade_progress * 255.0f);
        if (alpha > 255) alpha = 255;
        
        SDL_SetRenderDrawColor(data->renderer, 0, 0, 0, alpha);
        SDL_FRect fade_rect = {0, 0, (float)w, (float)h};
        SDL_RenderFillRect(data->renderer, &fade_rect);
        
        SDL_RenderPresent(data->renderer);
        return;
    }


    if (model->state == GAME_ADVENTURE_SELECT) {

        AdventureProgress progress;
        model_get_adventure_progress(model, &progress);
        
        render_adventure_select(data->renderer, w, h, model->menu_selection, &progress);
        return;
    }


    if (model->state == GAME_HIGH_SCORES) { 
        render_high_scores(data->renderer, w, h); 
        return; 
    }

    if (model->state == GAME_DIFFICULTY_SELECT) { 
        render_difficulty_select(data->renderer, w, h, model->menu_selection); 
        return; 
    }

    if (model->state == GAME_MODE_SELECT) { 
        render_mode_select(data->renderer, w, h, model->menu_selection); 
        return; 
    }

    if (model->state == GAME_SKIN_SELECT) {
        render_skin_select(data->renderer, w, h, model->skin_selection, model->player.skin);
        return;
    }

    if (model->state == GAME_KEYBINDINGS) { 
        render_keybindings_menu(data->renderer, w, h, model, &data->keybindings); 
        return; 
    }

    if (model->state == GAME_MENU) {
        render_menu(data->renderer, w, h, model->menu_selection, data);
        return;
    }

    if (model->state == GAME_VOLUME_SETTINGS) {
        render_volume_menu(data->renderer, w, h, audio_get_volume());
        return;
    }

    if (model->adventure->enabled && 
        model->adventure->level_transition_timer > 0 && 
        !adventure_is_transitioning(model)) {
        render_adventure_progress(data->renderer, w, h, model);
        return;
    }


    float sx = (float)w / (float)GAME_WIDTH;
    float sy = ((float)h - 80.0f) / (float)GAME_HEIGHT;
    float offset_y_base = 40.0f;
    
    float shake_x = 0, shake_y = 0;
    if (data->shake_timer > 0) {
        shake_x = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * data->shake_intensity * sx;
        shake_y = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * data->shake_intensity * sy;
    }
    float offset_y = offset_y_base + shake_y;

    int bg_r = 5, bg_g = 5, bg_b = 10;
    if (model->adventure->enabled) {
        int world = model_get_adventure_current_world(model);
        adventure_get_world_colors(world, &bg_r, &bg_g, &bg_b);    
    }
    SDL_SetRenderDrawColor(data->renderer, bg_r, bg_g, bg_b, 255);
    SDL_RenderClear(data->renderer);

    if (model_is_adventure_mode(model) && 
        model_get_adventure_current_world(model) == 2) { 
        draw_background_asteroids(data->renderer, w, h);
    }

    for(int i=0; i<NUM_STARS; i++) {
        float speed = data->stars[i].speed;
        data->stars[i].y += speed;
        
        int size = data->stars[i].size;
        int sr=255, sg=255, sb=255;

    if (model_is_adventure_mode(model)) {
            int world = model_get_adventure_current_world(model);
            switch (world) {
                case WORLD_EARTH: 

                break;
                case WORLD_MOON: 
                    data->stars[i].speed *= 0.1f; 
                    sr = 200; sg = 200; sb = 200;
                    break;
                case WORLD_ASTEROID: 
                    speed *= 3.0f;
                    data->stars[i].y += speed;
                    sr = 150; sg = 100; sb = 50;
                    if (i % 10 == 0) size = 4; 
                    break;
                case WORLD_PORTAL: 
                    speed *= 5.0f;
                    data->stars[i].y += speed;
                    sr = 50; sg = 0; sb = 255; 
                    if (i % 2 == 0) { sr = 0; sg = 255; sb = 255; } 
                    break;
                case WORLD_VOID: 
                    data->stars[i].y -= speed * 0.5f;
                    data->stars[i].x += (rand()%3 - 1);
                    sr = 200; sg = 0; sb = 0;
                    break;
                default: break;
            }
        }

        if(data->stars[i].y > (float)h) {
            data->stars[i].y = 0;
            data->stars[i].x = (float)(rand() % w);
        }
        
        data->stars[i].twinkle += 0.05f;
        int brightness = data->stars[i].brightness + (int)(sin(data->stars[i].twinkle) * 30);
        if (brightness > 255) brightness = 255;
        if (brightness < 50) brightness = 50;
        
        SDL_SetRenderDrawColor(data->renderer, sr, sg, sb, brightness);
                
        if (model->adventure->enabled && model->adventure->current_world == WORLD_PORTAL) {
            SDL_FRect star = {data->stars[i].x, data->stars[i].y, 2, 15}; 
            SDL_RenderFillRect(data->renderer, &star);
        } else {
            SDL_FRect star = {data->stars[i].x + shake_x, data->stars[i].y + shake_y, (float)size, (float)size};
            SDL_RenderFillRect(data->renderer, &star);
        }
    }



    update_trails(data);
    render_trails(data->renderer, data);

    if (data->mushroom_timer > 0) {
        float base_size = 16.0f; 
        float main_scale = data->mushroom_scale;
        float centerX = (float)w / 2.0f + shake_x; 
        float bottomY = (float)h - offset_y_base + shake_y + (base_size * main_scale * 0.2f);
        int alpha_base = (data->mushroom_timer * 255) / 100;
        if (alpha_base > 200) alpha_base = 200;

        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
        for (int layer = 0; layer < 3; layer++) {
            float layer_scale;
            int r, g, b, a;
            float turbulence = ((float)rand()/RAND_MAX * 0.1f);
            
            if (layer == 0) {
                layer_scale = main_scale * (1.2f + turbulence);
                r = 80; g = 80; b = 80; a = alpha_base / 2;
            }
            else if (layer == 1) {
                layer_scale = main_scale * (1.0f - turbulence*0.5f);
                r = 255; g = 100; b = 0; a = alpha_base / 1.5;
            }
            else {
                layer_scale = main_scale * (0.7f - turbulence);
                r = 255; g = 255; b = 150; a = alpha_base;
            }

            float scaled_w = base_size * layer_scale * sx;
            float scaled_h = base_size * layer_scale * sy;
            float draw_x = centerX - (scaled_w / 2.0f);
            float draw_y = bottomY - scaled_h;
            
            SDL_SetRenderDrawColor(data->renderer, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
            float pw = scaled_w / 16.0f;
            float ph = scaled_h / 16.0f;
            
            for(int row=0; row<16; row++) {
                for(int col=0; col<16; col++) {
                    if(SPRITE_MUSHROOM_CLOUD[row][col]) {
                        SDL_FRect rect = {draw_x + (float)col * pw, draw_y + (float)row * ph, pw + 0.6f, ph + 0.6f};
                        SDL_RenderFillRect(data->renderer, &rect);
                    }
                }
            }
        }
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
    }

    if(model->player.lives > 0) {
        float player_x = model->player.pos.x * sx + shake_x;
        float player_y = model->player.pos.y * sy + offset_y;
        
        if(model->player.has_shield) {
 
            
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(data->renderer, 0, 100, 255, 100);
            SDL_FRect s_rect = {player_x - 5, player_y - 5, 3.0f * sx + 10, 2.0f * sy + 10};
            SDL_RenderFillRect(data->renderer, &s_rect);
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
        }
        
        const uint8_t *player_sprite;
        switch(model->player.skin) {
            case SKIN_HEAVY:
                player_sprite = (const uint8_t*)SPRITE_PLAYER_HEAVY;
                break;
            case SKIN_STEALTH:
                player_sprite = (const uint8_t*)SPRITE_PLAYER_STEALTH;
                break;
            case SKIN_ALIEN:
                player_sprite = (const uint8_t*)SPRITE_PLAYER_ALIEN;
                break;
            default:
                player_sprite = (const uint8_t*)SPRITE_PLAYER;
                break;
        }
        
        draw_sprite(data->renderer, player_x, player_y, 3.0f * sx, 2.0f * sy, 
                   player_sprite, 8, 11, 0, 255, 0);
    }

    if(model->num_players >= 2 && model->player2.lives > 0) {
        float player2_x = model->player2.pos.x * sx + shake_x;
        float player2_y = model->player2.pos.y * sy + offset_y;
        
        if(model->player2.has_shield) {

            
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(data->renderer, 0, 100, 255, 100);
            SDL_FRect s_rect = {player2_x - 5, player2_y - 5, 3.0f * sx + 10, 2.0f * sy + 10};
            SDL_RenderFillRect(data->renderer, &s_rect);
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
        }
        
        const uint8_t *player2_sprite;
        switch(model->player2.skin) {
            case SKIN_HEAVY:
                player2_sprite = (const uint8_t*)SPRITE_PLAYER_HEAVY;
                break;
            case SKIN_STEALTH:
                player2_sprite = (const uint8_t*)SPRITE_PLAYER_STEALTH;
                break;
            case SKIN_ALIEN:
                player2_sprite = (const uint8_t*)SPRITE_PLAYER_ALIEN;
                break;
            default:
                player2_sprite = (const uint8_t*)SPRITE_PLAYER;
                break;
        }
        
        draw_sprite(data->renderer, player2_x, player2_y, 3.0f * sx, 2.0f * sy, 
                   player2_sprite, 8, 11, 255, 0, 0);
    }
    
    for (int r = 0; r < ENEMY_ROWS; r++) {
        for (int c = 0; c < ENEMY_COLS; c++) {
            if (model->enemies[r][c].alive) {
                const Enemy *en = &model->enemies[r][c];
                const uint8_t *sprite = NULL;
                int r_c = 255, g_c = 255, b_c = 255;

                if (model->adventure->enabled) {
                    switch (model->adventure->current_world) {
                        case WORLD_EARTH:

                            if (en->type == ENEMY_TYPE_1) { 
                                sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_ALIEN3_F1 : (const uint8_t*)SPRITE_ALIEN3_F2;
                                r_c=255; g_c=50; b_c=50;
                            }
                            else if (en->type == ENEMY_TYPE_2) { 
                                sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_ALIEN2_F1 : (const uint8_t*)SPRITE_ALIEN2_F2;
                                r_c=50; g_c=255; b_c=50;
                            }
                            else { 
                                sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_ALIEN1_F1 : (const uint8_t*)SPRITE_ALIEN1_F2;
                                r_c=200; g_c=100; b_c=255;
                            }
                            break;
                        
                        case WORLD_MOON: 
                            
                            sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_LUNAR : (const uint8_t*)SPRITE_LUNAR_F2;
                            
                            r_c = 255; g_c = 50; b_c = 200; 
                            
                            if (r % 2 == 0) { r_c = 200; g_c = 0; b_c = 255; }
                            break;
                        
                        case WORLD_PORTAL:
                            
                            sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_TECH : (const uint8_t*)SPRITE_TECH_F2;
                            r_c = 0; g_c = 255; b_c = 255;
                            break;
                        
                        case WORLD_ASTEROID:
                            
                            sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_ROCK : (const uint8_t*)SPRITE_ROCK_F2;
                            r_c = 200; g_c = 100; b_c = 50;
                            if (r == 0) { r_c = 255; g_c = 150; b_c = 0; }
                            break;
                        
                        
                        case WORLD_VOID:
                            
                            sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_VOID : (const uint8_t*)SPRITE_VOID_F2;
                            int pulse = abs((int)(SDL_GetTicks() % 510) - 255);
                            r_c = pulse; g_c = pulse; b_c = pulse; 
                            break;
                    }
                } else {
                    
                    if (en->type == ENEMY_TYPE_1) { 
                        sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_ALIEN3_F1 : (const uint8_t*)SPRITE_ALIEN3_F2;
                        r_c=255; g_c=50; b_c=50; 
                    }
                    else if (en->type == ENEMY_TYPE_2) { 
                        sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_ALIEN2_F1 : (const uint8_t*)SPRITE_ALIEN2_F2;
                        r_c=50; g_c=255; b_c=50; 
                    }
                    else { 
                        sprite = (en->animation_frame == 0) ? (const uint8_t*)SPRITE_ALIEN1_F1 : (const uint8_t*)SPRITE_ALIEN1_F2;
                        r_c=200; g_c=100; b_c=255; 
                    }
                }

                draw_sprite(data->renderer, 
                    en->pos.x * sx + shake_x, 
                    en->pos.y * sy + offset_y, 
                    2.0f * sx, 2.0f * sy,  
                    sprite, 8, 11, r_c, g_c, b_c);
            }
        }
    }

    if(model->boss.alive && model->boss.active) {
        float boss_x = model->boss.pos.x * sx + shake_x;
        float boss_y = model->boss.pos.y * sy + offset_y;
        
        const uint8_t *boss_sprite = (const uint8_t*)SPRITE_BOSS;
        int rows = 12, cols = 16;
        int br = 200, bg = 0, bb = 50;
        bool use_glitch_effect = false;

        if (model->adventure->enabled) {
            float pulse = sin(SDL_GetTicks() * 0.005f) * 20.0f;
            
            switch (model->adventure->boss.type) {
                case BOSS_COMMANDER: 
                    
                    boss_sprite = (const uint8_t*)SPRITE_ALIEN1_F1;
                    rows = 8; cols = 11;
                    br = 255; bg = 20; bb = 20;
                    break;

                case BOSS_EXTRACTOR:
                    boss_sprite = (const uint8_t*)SPRITE_LUNAR;
                    rows = 8; cols = 11;
                    br = 255; bg = 0; bb = 255; 
                    break;

                case BOSS_DESTROYER: 
                                        
                    boss_sprite = (const uint8_t*)SPRITE_ROCK; 
                    rows = 8; cols = 11;
                    br = 180; bg = 100; bb = 50; 
                    break;

                case BOSS_GUARDIAN: 

                    boss_sprite = (const uint8_t*)SPRITE_TECH;
                    rows = 8; cols = 11;
                    br = 0; bg = 255; bb = 255 + (int)pulse;
                    break;

                case BOSS_EMPEROR: 

                    boss_sprite = (const uint8_t*)SPRITE_VOID;
                    rows = 8; cols = 11;
                    br = 150 + (int)pulse; bg = 0; bb = 50;
                    use_glitch_effect = true;
                    break;
            }
        }

        if (use_glitch_effect) {

            float glitch_off = (rand() % 5) - 2.0f;
            
            draw_sprite(data->renderer, boss_x + glitch_off, boss_y, BOSS_WIDTH * sx, BOSS_HEIGHT * sy, 
                       boss_sprite, rows, cols, 255, 0, 0);
            
            draw_sprite(data->renderer, boss_x - glitch_off, boss_y, BOSS_WIDTH * sx, BOSS_HEIGHT * sy, 
                       boss_sprite, rows, cols, 0, 0, 255);
            
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_ADD);
            draw_sprite(data->renderer, boss_x, boss_y, BOSS_WIDTH * sx, BOSS_HEIGHT * sy, 
                       boss_sprite, rows, cols, 100, 100, 100);
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
            
        } else {

            
            draw_sprite(data->renderer, boss_x, boss_y, BOSS_WIDTH * sx, BOSS_HEIGHT * sy, 
                       boss_sprite, rows, cols, br, bg, bb);
        }

        if (model->adventure->enabled && model->adventure->boss.shield_active) {
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
            int alpha = 100 + (int)(sin(SDL_GetTicks() * 0.01f) * 50);
            SDL_SetRenderDrawColor(data->renderer, 0, 150, 255, (Uint8)alpha);
            
            SDL_FRect shield_rect = {
                (model->boss.pos.x - 2.0f) * sx + shake_x, 
                (model->boss.pos.y - 2.0f) * sy + offset_y, 
                (BOSS_WIDTH + 4.0f) * sx, 
                (BOSS_HEIGHT + 4.0f) * sy
            };
            SDL_RenderFillRect(data->renderer, &shield_rect);
            
            SDL_SetRenderDrawColor(data->renderer, 200, 255, 255, 255);
            SDL_RenderRect(data->renderer, &shield_rect);
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
        }

        if (model->adventure->enabled && (model->adventure->boss.abilities & BOSS_ABILITY_SUMMON)) {
            for(int i=0; i<10; i++) {
                if (model->adventure->boss.minion_alive[i]) {
                    float mx = model->adventure->boss.minion_positions[i].x;
                    float my = model->adventure->boss.minion_positions[i].y;
                    
                    if (mx >= 0 && mx < GAME_WIDTH && my >= 0 && my < GAME_HEIGHT) {

                        draw_sprite(data->renderer, 
                            mx * sx + shake_x, my * sy + offset_y, 
                            2.0f * sx, 2.0f * sy,
                            boss_sprite, rows, cols, 255, 255, 255);
                    }
                }
            }
        }
        
        float bar_w = 400.0f, bar_h = 10.0f;
        
        float max_hp = (float)model->boss.max_health; 
        
        if (max_hp <= 0) max_hp = 1.0f; 

        float hp_p = (float)model->boss.health / max_hp;
        if (hp_p > 1.0f) hp_p = 1.0f; 
        
        SDL_SetRenderDrawColor(data->renderer, 50, 50, 50, 255);
        SDL_FRect bar_bg = {(float)w/2.0f - bar_w/2.0f + shake_x, offset_y + 10.0f, bar_w, bar_h};
        SDL_RenderFillRect(data->renderer, &bar_bg);
        
        if (hp_p > 0) { 

            int hp_r = (int)(255 * (1.0f - hp_p));
            int hp_g = (int)(255 * hp_p);
            SDL_SetRenderDrawColor(data->renderer, hp_r, hp_g, 0, 255); 
            SDL_FRect bar_fg = {(float)w/2.0f - bar_w/2.0f + shake_x, offset_y + 10.0f, bar_w * hp_p, bar_h}; 
            SDL_RenderFillRect(data->renderer, &bar_fg); 
        }
    }


    for(int i=0; i<MAX_POWERUPS; i++) {
    if(model->powerups[i].active) {
        const uint8_t *icon;
        int r_p, g_p, b_p;
        
        switch(model->powerups[i].type) {
            case POWERUP_LIFE: icon = (const uint8_t*)ICON_LIFE; r_p=255; g_p=50; b_p=150; break;
            case POWERUP_REPAIR: icon = (const uint8_t*)ICON_REPAIR; r_p=0; g_p=255; b_p=100; break;
            case POWERUP_NUKE: icon = (const uint8_t*)ICON_NUKE; r_p=255; g_p=0; b_p=0; break;
            case POWERUP_SHIELD: icon = (const uint8_t*)ICON_SHIELD; r_p=0; g_p=200; b_p=255; break;
            case POWERUP_MULTI_SHOT: icon = (const uint8_t*)ICON_MULTI; r_p=255; g_p=165; b_p=0; break;
            case POWERUP_SPEED: icon = (const uint8_t*)ICON_SPEED; r_p=255; g_p=255; b_p=0; break;
            default: icon = (const uint8_t*)ICON_RAPID; r_p=0; g_p=255; b_p=255; break;
        }
        
        float pow_x = model->powerups[i].pos.x * sx + shake_x;
        float pow_y = model->powerups[i].pos.y * sy + offset_y;
        
        SDL_SetRenderDrawColor(data->renderer, 0, 0, 0, 255);
        SDL_FRect p_bg = {pow_x, pow_y, 2.0f*sx, 2.0f*sy};
        SDL_RenderFillRect(data->renderer, &p_bg);
        
        draw_sprite(data->renderer, pow_x, pow_y, 2.0f * sx, 2.0f * sy, 
                   icon, 8, 8, r_p, g_p, b_p);
    }
    }
    

    for(int i=0; i<MAX_PROJECTILES; i++) {
        if(model->projectiles[i].active) {
            float proj_x = model->projectiles[i].pos.x * sx + shake_x;
            float proj_y = model->projectiles[i].pos.y * sy + offset_y;
            
            if(model->projectiles[i].from_player) {
                SDL_SetRenderDrawColor(data->renderer, 0, 255, 255, 255);
            } else {
                SDL_SetRenderDrawColor(data->renderer, 255, 0, 0, 255);
            }
            
            float p_w = 3.0f; 
            float p_h = 8.0f;


            SDL_FRect p_rect = {proj_x - (p_w / 2.0f), proj_y, p_w, p_h};
            SDL_RenderFillRect(data->renderer, &p_rect);
        }
    }

    
    // --- 1. DESSIN DES EXPLOSIONS (NOUVEAU) ---
    for(int i=0; i<MAX_VISUAL_EXPLOSIONS; i++) {
        if(data->explosions[i].active) {
            // Exemple de rendu procédural simple (carré qui grandit et disparait)
            float size = (data->explosions[i].frame * 3.0f + 10) * data->explosions[i].intensity * sx;
            int alpha = 255 - (data->explosions[i].frame * 15);
            if (alpha < 0) alpha = 0;
            
            // Couleur basée sur l'intensité (Rouge pour fort, Orange/Jaune pour faible)
            int r = 255, g = 150, b = 50;
            if (data->explosions[i].intensity >= 3) { g = 50; b = 50; } // Rouge boss
            else if (data->explosions[i].intensity == 1) { r=200; g=200; b=200; } // Gris minion

            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(data->renderer, r, g, b, (Uint8)alpha);
            
            SDL_FRect r_rect = { 
                (data->explosions[i].x * sx) - size/2 + shake_x,
                (data->explosions[i].y * sy) - size/2 + shake_y,
                size, size 
            };
            SDL_RenderFillRect(data->renderer, &r_rect);
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
        }
    }

    // --- 2. DESSIN DES PARTICULES (CORRIGÉ) ---
    // On utilise MAX_VISUAL_PARTICLES et data->particles
    for(int i=0; i<MAX_VISUAL_PARTICLES; i++) {
        if(data->particles[i].active) {
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_ADD);
            SDL_SetRenderDrawColor(data->renderer, 
                                  data->particles[i].r, 
                                  data->particles[i].g, 
                                  data->particles[i].b, 
                                  (Uint8)(data->particles[i].life * 255));
            
            // Position mise à jour par update_visuals
            float part_x = data->particles[i].x * sx + shake_x;
            float part_y = data->particles[i].y * sy + offset_y;
            
            SDL_FRect part_rect = {part_x - 0.3f * sx, part_y - 0.3f * sy, 
                                  0.6f * sx, 0.6f * sy};
            SDL_RenderFillRect(data->renderer, &part_rect);
            
            SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
        }
    }
    

    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_ADD);
    
    uint64_t now = SDL_GetTicks(); 
    
    for (int s = 0; s < NUM_SHIELDS; s++) {
        float stx = model->shields[s].pos.x * sx + shake_x;
        float sty = model->shields[s].pos.y * sy + offset_y;
        
        for (int y = 0; y < SHIELD_HEIGHT; y++) {
            for (int x = 0; x < SHIELD_WIDTH; x++) {
                int health = model->shields[s].health[y][x];
                
                if (health > 0) {

                    int r = 0;
                    int g = 220;
                    int b = 255;
                    
                    float wave = sinf((x + y) * 0.3f - now * 0.005f); 
                    float shimmer = 0.7f + (wave * 0.3f); 
                    
                    int alpha = (int)(200 * shimmer);
                    
                    SDL_SetRenderDrawColor(data->renderer, r, g, b, alpha);
                    
                    SDL_FRect shield_r = {
                        stx + (float)x * sx, 
                        sty + (float)y * sy, 
                        sx - 0.2f, 
                        sy - 0.2f
                    };
                    SDL_RenderFillRect(data->renderer, &shield_r);
                    

                    if (sx > 3.0f) {
                        SDL_SetRenderDrawColor(data->renderer, 255, 255, 255, 150);
                        SDL_FRect core = {
                            shield_r.x + shield_r.w * 0.3f,
                            shield_r.y + shield_r.h * 0.3f,
                            shield_r.w * 0.4f,
                            shield_r.h * 0.4f
                        };
                        SDL_RenderFillRect(data->renderer, &core);
                    }
                }
            }
        }
    }
    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);

    if (data->flash_timer > 0) {
        int alpha = (data->flash_timer * 255) / 45;
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(data->renderer, 255, 255, 255, (Uint8)alpha);
        SDL_FRect flash_r = {0, 0, (float)w, (float)h};
        SDL_RenderFillRect(data->renderer, &flash_r);
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
    }

    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
    
    SDL_SetRenderDrawColor(data->renderer, 5, 15, 30, 230); 
    SDL_FRect hud_bg = {0 + shake_x, 0 + shake_y, (float)w, 45};
    SDL_RenderFillRect(data->renderer, &hud_bg);
    
    SDL_SetRenderDrawColor(data->renderer, 0, 200, 255, 200); 
    SDL_FRect hud_line = {0 + shake_x, 44 + shake_y, (float)w, 1};
    SDL_RenderFillRect(data->renderer, &hud_line);
    
    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);

    float hud_y = 12.0f + shake_y;
    float text_size = 3.0f;
    float margin_x = 20.0f + shake_x;

    char score_str[32];
    sprintf(score_str, "SCORE: %05d", model->score);

    draw_simple_text(data->renderer, score_str, margin_x, hud_y, text_size, 255, 215, 0);


    char center_str[64];
    int c_r = 255, c_g = 255, c_b = 255;

    if (model->adventure->enabled) {
        const AdventureLevel* cfg = &model->adventure->current_level_config;
        int world_idx = (cfg->level_number - 1) / 3 + 1;
        int sub_level = (cfg->level_number - 1) % 3 + 1;
        const char* w_name = adventure_get_world_name(cfg->world);
        
        int wr, wg, wb;
        adventure_get_world_colors(cfg->world, &wr, &wg, &wb);
        
        if (cfg->is_boss_level) {
            sprintf(center_str, "%s %d-%d [BOSS]", w_name, world_idx, sub_level);
            c_r = 255; c_g = 80; c_b = 80; 
        } else {
            sprintf(center_str, "%s %d-%d", w_name, world_idx, sub_level);

            c_r = (wr < 100) ? wr + 100 : wr;
            c_g = (wg < 100) ? wg + 100 : wg;
            c_b = (wb < 100) ? wb + 100 : wb;
        }
    } else {
        sprintf(center_str, "LEVEL %02d", model->level);
        c_r = 100; c_g = 220; c_b = 255;
    }

    float center_w = get_text_width(center_str, text_size);

    draw_simple_text(data->renderer, center_str, (w - center_w) / 2 + shake_x, hud_y, text_size, c_r, c_g, c_b);



    float right_edge = w - margin_x;

    if (model->num_players >= 2) {

        
        int p2_r = 50, p2_g = 255, p2_b = 50;
        if (model->player2.lives == 2) { p2_r = 255; p2_g = 165; p2_b = 0; } 
        else if (model->player2.lives <= 1) { p2_r = 255; p2_g = 50; p2_b = 50; } 

        char p2_lbl[] = "P2"; 
        char p2_val[16]; sprintf(p2_val, "%d", model->player2.lives);

        float p2_lbl_w = get_text_width(p2_lbl, text_size);
        float p2_val_w = get_text_width(p2_val, text_size);
        
        float p2_total_w = p2_lbl_w + 15.0f + p2_val_w; 
        float p2_start_x = right_edge - p2_total_w;

        draw_simple_text(data->renderer, p2_lbl, p2_start_x, hud_y, text_size, 255, 50, 80);
        
        draw_simple_text(data->renderer, p2_val, p2_start_x + p2_lbl_w + 15.0f, hud_y, text_size, p2_r, p2_g, p2_b);



        int p1_r = 50, p1_g = 255, p1_b = 50;
        if (model->player.lives == 2) { p1_r = 255; p1_g = 165; p1_b = 0; }
        else if (model->player.lives <= 1) { p1_r = 255; p1_g = 50; p1_b = 50; }

        char p1_lbl[] = "P1";
        char p1_val[16]; sprintf(p1_val, "%d", model->player.lives);

        float p1_lbl_w = get_text_width(p1_lbl, text_size);
        float p1_val_w = get_text_width(p1_val, text_size);
        

        float p1_total_w = p1_lbl_w + 15.0f + p1_val_w;
        float p1_start_x = p2_start_x - 50.0f - p1_total_w;


        draw_simple_text(data->renderer, p1_lbl, p1_start_x, hud_y, text_size, 0, 255, 255);
        

        draw_simple_text(data->renderer, p1_val, p1_start_x + p1_lbl_w + 15.0f, hud_y, text_size, p1_r, p1_g, p1_b);

    } else {

        char lives_lbl[] = "LIVES";
        char lives_val[16]; sprintf(lives_val, "%d", model->player.lives);
        
        float l_lbl_w = get_text_width(lives_lbl, text_size);
        float l_val_w = get_text_width(lives_val, text_size);
        
        float total_w = l_lbl_w + 15.0f + l_val_w;
        float start_x = right_edge - total_w;
        
        int v_r = 50, v_g = 255, v_b = 50;
        if (model->player.lives == 2) { v_r=255; v_g=165; v_b=0; }
        else if (model->player.lives <= 1) { v_r=255; v_g=50; v_b=50; }

        draw_simple_text(data->renderer, lives_lbl, start_x, hud_y, text_size, 200, 200, 200);
        draw_simple_text(data->renderer, lives_val, start_x + l_lbl_w + 15.0f, hud_y, text_size, v_r, v_g, v_b);
    }


    
    float icon_size = 30.0f;
    float start_y = (float)h - icon_size - 10.0f; 
    float spacing = 10.0f;
    float current_x = 20.0f;

    if (model->player.has_rapid_fire || model->player.has_shield || 
        model->player.has_multi_shot || model->player.has_speed_boost) {
        
        const char *label = (model->num_players >= 2) ? "P1 ACTIVE" : "ACTIVE";
        draw_glowing_text(data->renderer, label, current_x + shake_x, start_y + 5 + shake_y, 
                         2, 0, 255, 0); 
        current_x += (model->num_players >= 2) ? 140.0f : 100.0f;
    }
    
    if (model->player.has_rapid_fire) {
        draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                   icon_size, icon_size, (const uint8_t*)ICON_RAPID, 8, 8, 0, 255, 255);
        SDL_SetRenderDrawColor(data->renderer, 0, 255, 255, 255);
        SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
        SDL_RenderFillRect(data->renderer, &bar);
        current_x += icon_size + spacing;
    }
    
    if (model->player.has_shield) {
        draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                   icon_size, icon_size, (const uint8_t*)ICON_SHIELD, 8, 8, 0, 255, 255);
        SDL_SetRenderDrawColor(data->renderer, 0, 255, 0, 255);
        SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
        SDL_RenderFillRect(data->renderer, &bar);
        current_x += icon_size + spacing;
    }
    
    if (model->player.has_multi_shot) {
        draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                   icon_size, icon_size, (const uint8_t*)ICON_MULTI, 8, 8, 255, 165, 0);
        SDL_SetRenderDrawColor(data->renderer, 255, 165, 0, 255);
        SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
        SDL_RenderFillRect(data->renderer, &bar);
        current_x += icon_size + spacing;
    }
    
    if (model->player.has_speed_boost) {
        draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                   icon_size, icon_size, (const uint8_t*)ICON_SPEED, 8, 8, 255, 255, 0);
        SDL_SetRenderDrawColor(data->renderer, 255, 255, 0, 255);
        SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
        SDL_RenderFillRect(data->renderer, &bar);
        current_x += icon_size + spacing;
    }

    if (model->num_players >= 2) {
        float margin_p1_p2 = 60.0f;
        if (current_x > 20.0f) {

            SDL_SetRenderDrawColor(data->renderer, 80, 80, 80, 255);
            SDL_FRect sep = {current_x + (margin_p1_p2 / 2) + shake_x, start_y + shake_y, 
                            2, icon_size};
            SDL_RenderFillRect(data->renderer, &sep);
        }
        current_x += margin_p1_p2;

        if (model->player2.has_rapid_fire || model->player2.has_shield || 
            model->player2.has_multi_shot || model->player2.has_speed_boost) {
            draw_glowing_text(data->renderer, "P2 ACTIVE", current_x + shake_x, 
                            start_y + 5 + shake_y, 2, 255, 50, 50);
            current_x += 140.0f; 
        }
        
        if (model->player2.has_rapid_fire) {
            draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                       icon_size, icon_size, (const uint8_t*)ICON_RAPID, 8, 8, 0, 255, 255);
            SDL_SetRenderDrawColor(data->renderer, 0, 255, 255, 255);
            SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
            SDL_RenderFillRect(data->renderer, &bar);
            current_x += icon_size + spacing;
        }
        
        if (model->player2.has_shield) {
            draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                       icon_size, icon_size, (const uint8_t*)ICON_SHIELD, 8, 8, 0, 255, 255);
            SDL_SetRenderDrawColor(data->renderer, 0, 255, 0, 255);
            SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
            SDL_RenderFillRect(data->renderer, &bar);
            current_x += icon_size + spacing;
        }
        
        if (model->player2.has_multi_shot) {
            draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                       icon_size, icon_size, (const uint8_t*)ICON_MULTI, 8, 8, 255, 165, 0);
            SDL_SetRenderDrawColor(data->renderer, 255, 165, 0, 255);
            SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
            SDL_RenderFillRect(data->renderer, &bar);
            current_x += icon_size + spacing;
        }
        
        if (model->player2.has_speed_boost) {
            draw_sprite(data->renderer, current_x + shake_x, start_y + shake_y, 
                       icon_size, icon_size, (const uint8_t*)ICON_SPEED, 8, 8, 255, 255, 0);
            SDL_SetRenderDrawColor(data->renderer, 255, 255, 0, 255);
            SDL_FRect bar = {current_x + shake_x, start_y + icon_size + 2 + shake_y, icon_size, 3};
            SDL_RenderFillRect(data->renderer, &bar);
            current_x += icon_size + spacing;
        }
    }


    if (model->adventure->enabled && adventure_is_transitioning(model)) {
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
        
        int tr, tg, tb;
        adventure_get_world_colors(model->adventure->transition.to_world, &tr, &tg, &tb);
        float progress = model->adventure->transition.progress;
        
        SDL_SetRenderDrawColor(data->renderer, 0, 0, 0, (Uint8)(progress * 255));
        SDL_FRect full = {0, 0, (float)w, (float)h};
        SDL_RenderFillRect(data->renderer, &full);
        
        if (progress > 0.3f) {
            const char* world_name = adventure_get_world_name(model->adventure->transition.to_world);
            draw_glowing_text(data->renderer, "ENTERING", 
                            (float)w/2 - 120, (float)h/2 - 50, 4, 255, 255, 255);
            draw_glowing_text(data->renderer, world_name, 
                            (float)w/2 - 200, (float)h/2 + 10, 5, tr + 100, tg + 100, tb + 100);
        }
        
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
    }

    if (model->state == GAME_VICTORY) {
    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(data->renderer, 0, 0, 0, 200);
    SDL_FRect overlay = {0, 0, (float)w, (float)h};
    SDL_RenderFillRect(data->renderer, &overlay);
    SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
    
    if (model->adventure->enabled) {
        
        draw_glow(data->renderer, (float)w/2, (float)h/2 - 100, 300, 0, 255, 0, 200);
        draw_glowing_text(data->renderer, "MISSION ACCOMPLIE", 
                         (float)w/2 - 280 + shake_x, (float)h/2 - 120 + shake_y, 
                         8, 0, 255, 0);
        
        draw_simple_text(data->renderer, "LA FLOTTE ALIEN A ETE REPOUSSEE", 
                        (float)w/2 - 300 + shake_x, (float)h/2 - 20 + shake_y, 
                        4, 200, 255, 200);
        
        draw_simple_text(data->renderer, "LA TERRE EST EN SECURITE", 
                        (float)w/2 - 240 + shake_x, (float)h/2 + 30 + shake_y, 
                        4, 255, 255, 0);
        
        draw_simple_text(data->renderer, "VOUS AVEZ SAUVE L HUMANITE", 
                        (float)w/2 - 270 + shake_x, (float)h/2 + 80 + shake_y, 
                        5, 255, 215, 0);
        
        char stats[128];
        sprintf(stats, "SCORE FINAL   %d", model->score);
        draw_simple_text(data->renderer, stats, 
                        (float)w/2 - 180 + shake_x, (float)h/2 + 150 + shake_y, 
                        3, 255, 255, 255);
        
        sprintf(stats, "NIVEAUX COMPLETES   15  15");
        draw_simple_text(data->renderer, stats, 
                        (float)w/2 - 220 + shake_x, (float)h/2 + 190 + shake_y, 
                        3, 150, 255, 150);
        
    } else {

        draw_glow(data->renderer, (float)w/2, (float)h/2 - 20, 200, 0, 255, 0, 150);
        draw_glowing_text(data->renderer, "VICTORY", 
                         (float)w/2 - 150 + shake_x, (float)h/2 - 50 + shake_y, 
                         8, 0, 255, 0);
    }
    
    draw_simple_text(data->renderer, "PRESS R TO RESTART", 
                    (float)w/2 - 200 + shake_x, (float)h - 100 + shake_y, 
                    4, 255, 255, 255);
    }

    else if (model->state == GAME_OVER || model->state == GAME_VICTORY) {
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(data->renderer, 0, 0, 0, 200); 
        SDL_FRect ov_r = {0, 0, (float)w, (float)h}; 
        SDL_RenderFillRect(data->renderer, &ov_r);
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
        
        const char *msg = (model->state == GAME_VICTORY) ? "VICTORY" : "GAME OVER";
        int c_r = (model->state == GAME_VICTORY) ? 0 : 255;
        int c_g = (model->state == GAME_VICTORY) ? 255 : 0;
        
        draw_glow(data->renderer, (float)w/2, (float)h/2 - 20, 200, c_r, c_g, 0, 150);
        draw_glowing_text(data->renderer, msg, 
                         (float)w/2 - 150 + shake_x, (float)h/2 - 50 + shake_y, 
                         8, c_r, c_g, 0);
        
        draw_simple_text(data->renderer, "PRESS R TO RESTART", 
                        (float)w/2 - 200 + shake_x, (float)h/2 + 50 + shake_y, 
                        4, 255, 255, 255);
    } 


    else if (model->state == GAME_PAUSED) {
        

        int th_r = 255;
        int th_g = 160;
        int th_b = 0;
        
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(data->renderer, 5, 10, 20, 200);
        SDL_FRect p_ov = {0, 0, (float)w, (float)h};
        SDL_RenderFillRect(data->renderer, &p_ov);
        
        float title_size = 7.0f;
        float info_size = 3.0f;
        float opt_size = 4.0f;
        
        const char* title_txt = "SYSTEM PAUSED";
        float title_w = get_text_width(title_txt, title_size);
        
        char score_txt[64];
        sprintf(score_txt, "CURRENT SCORE: %d", model->score);
        float score_w = get_text_width(score_txt, info_size);
        
        char level_txt[64]; 
        
        if (model->adventure->enabled) {

            sprintf(level_txt, "LEVEL: %d-%d", 
                    (model->adventure->current_level_config.level_number-1)/3 + 1,
                    (model->adventure->current_level_config.level_number-1)%3 + 1);
        } else {

            sprintf(level_txt, "LEVEL: %d", model->level);
        }
        
        float level_w = get_text_width(level_txt, info_size);
        
        float content_max_w = title_w;
        if (score_w > content_max_w) content_max_w = score_w;
        if (level_w > content_max_w) content_max_w = level_w;
        float option_line_w = 400.0f;
        if (option_line_w > content_max_w) content_max_w = option_line_w;
        
        float padding_x = 60.0f;
        float padding_y = 40.0f;
        float box_w = content_max_w + (padding_x * 2);
        

        float h_title = 5 * title_size;
        float h_info = (5 * info_size) * 2 + 10; 
        float h_opts = (5 * opt_size + 20) * 3;
        
        float box_h = padding_y + h_title + 30 + h_info + 40 + h_opts + padding_y;
        
        float box_x = (float)w/2 - box_w/2;
        float box_y = (float)h/2 - box_h/2;
        SDL_FRect pause_box = {box_x, box_y, box_w, box_h};
        
        draw_gradient_rect(data->renderer, pause_box, 
                          th_r/10, th_g/10, th_b/10,  
                          th_r/5, th_g/5, th_b/5,     
                          true);
        
        float pulse = (sin(SDL_GetTicks() * 0.005f) + 1.0f) * 0.5f;
        int glow_alpha = 100 + (int)(pulse * 155);
        
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_ADD);
        SDL_SetRenderDrawColor(data->renderer, th_r, th_g, th_b, glow_alpha);
        SDL_RenderRect(data->renderer, &pause_box);

        SDL_FRect border2 = {box_x-1, box_y-1, box_w+2, box_h+2};
        SDL_RenderRect(data->renderer, &border2);
        
        SDL_SetRenderDrawColor(data->renderer, th_r, th_g, th_b, 20);
        for(float ly = box_y; ly < box_y + box_h; ly += 4.0f) {
            SDL_FRect scanline = {box_x, ly, box_w, 1};
            SDL_RenderFillRect(data->renderer, &scanline);
        }
        SDL_SetRenderDrawBlendMode(data->renderer, SDL_BLENDMODE_NONE);
        
        float current_y = box_y + padding_y;
        
        draw_glow(data->renderer, (float)w/2, current_y + h_title/2, title_w/1.5f, th_r, th_g, th_b, 100);
        draw_glowing_text(data->renderer, title_txt, (float)w/2 - title_w/2, current_y, title_size, th_r, th_g, th_b);
        current_y += h_title + 30;
        
        draw_simple_text(data->renderer, score_txt, (float)w/2 - score_w/2, current_y, info_size, 200, 200, 200);
        current_y += (5 * info_size) + 10;
        draw_simple_text(data->renderer, level_txt, (float)w/2 - level_w/2, current_y, info_size, 200, 200, 200);
        current_y += (5 * info_size) + 40;
        
    float icon_sz = 20.0f;
    float opt_x_start = box_x + padding_x + 20;
    
    draw_sprite(data->renderer, opt_x_start, current_y, icon_sz, icon_sz, (const uint8_t*)ICON_LIFE, 8, 8, 0, 255, 0);
    draw_simple_text(data->renderer, "RESUME", opt_x_start + 40, current_y, opt_size, 255, 255, 255);
    draw_simple_text(data->renderer, "[ P ]", box_x + box_w - padding_x - 60, current_y, opt_size, 0, 255, 0);
    current_y += (5 * opt_size) + 20;
    
    char vol_opt[32];
    sprintf(vol_opt, "VOLUME  %d%%", (int)(audio_get_volume() * 100));
    draw_sprite(data->renderer, opt_x_start, current_y, icon_sz, icon_sz, (const uint8_t*)ICON_SHIELD, 8, 8, 100, 200, 255);
    draw_simple_text(data->renderer, vol_opt, opt_x_start + 40, current_y, opt_size, 200, 200, 200);
    draw_simple_text(data->renderer, "[</> ]", box_x + box_w - padding_x - 100, current_y, opt_size, 100, 200, 255);
    current_y += (5 * opt_size) + 20;
    
    draw_sprite(data->renderer, opt_x_start, current_y, icon_sz, icon_sz, (const uint8_t*)ICON_REPAIR, 8, 8, 255, 200, 0);
    draw_simple_text(data->renderer, "RESTART", opt_x_start + 40, current_y, opt_size, 200, 200, 200);
    draw_simple_text(data->renderer, "[ R ]", box_x + box_w - padding_x - 60, current_y, opt_size, 255, 200, 0);
    current_y += (5 * opt_size) + 20;
    
    draw_sprite(data->renderer, opt_x_start, current_y, icon_sz, icon_sz, (const uint8_t*)ICON_NUKE, 8, 8, 255, 50, 50);
    draw_simple_text(data->renderer, "ABORT", opt_x_start + 40, current_y, opt_size, 200, 100, 100);
    draw_simple_text(data->renderer, "[ ESC ]", box_x + box_w - padding_x - 100, current_y, opt_size, 255, 50, 50);
    }

    SDL_RenderPresent(data->renderer);
}


/**
 * @brief Récupère la touche (scancode) en attente lors d'une configuration de commandes.
 * * Cette fonction est utilisée par le contrôleur pour vérifier si une touche a été capturée
 * pendant que le modèle est en état d'attente de rebind. Elle réinitialise les drapeaux internes
 * après la lecture.
 * * @param view Pointeur vers la structure View contenant les données SDL.
 * @return int Le scancode de la touche capturée, ou 0 si aucune touche n'est prête.
 */
static int sdl_get_pending_key(View *view) {
    if (!view || !view->data) return 0;
    SDLData *data = (SDLData *)view->data;
    
    int key = data->pending_scancode;
    data->pending_scancode = 0;  
    data->keybind_ready = false;
    
    return key;
}

/**
 * @brief Applique et sauvegarde une nouvelle assignation de touche.
 * * Met à jour la configuration des touches pour un joueur spécifique ou une action système
 * dans la structure de données SDL, puis persiste le changement dans le fichier de configuration.
 * * @param view Pointeur vers la structure View.
 * @param binding_index Index de l'action à lier (ex: KB_P1_LEFT).
 * @param key_value Valeur de la touche (scancode SDL casté en int).
 */
static void sdl_set_keybinding(View *view, int binding_index, int key_value) {
    if (!view || !view->data) return;
    SDLData *data = (SDLData *)view->data;
    
    switch (binding_index) {
        case KB_P1_LEFT:   data->keybindings.p1_left = (SDL_Scancode)key_value; break;
        case KB_P1_RIGHT:  data->keybindings.p1_right = (SDL_Scancode)key_value; break;
        case KB_P1_UP:     data->keybindings.p1_up = (SDL_Scancode)key_value; break;
        case KB_P1_DOWN:   data->keybindings.p1_down = (SDL_Scancode)key_value; break;
        case KB_P1_SHOOT:  data->keybindings.p1_shoot = (SDL_Scancode)key_value; break;
        
        case KB_P2_LEFT:   data->keybindings.p2_left = (SDL_Scancode)key_value; break;
        case KB_P2_RIGHT:  data->keybindings.p2_right = (SDL_Scancode)key_value; break;
        case KB_P2_UP:     data->keybindings.p2_up = (SDL_Scancode)key_value; break;
        case KB_P2_DOWN:   data->keybindings.p2_down = (SDL_Scancode)key_value; break;
        case KB_P2_SHOOT:  data->keybindings.p2_shoot = (SDL_Scancode)key_value; break;
        
        default: break;
    }
    
    keybindings_save(&data->keybindings);
}



/**
 * @brief Gère la capture des entrées (clavier et manettes) et les traduit en commandes de jeu.
 * Gère le hotplug des manettes et les zones mortes des joysticks.
 * @param view Pointeur vers la structure View.
 * @return Command La commande abstraite.
 */
static Command sdl_get_input(View *view) {
    if (!view || !view->data) return CMD_NONE;
    SDLData *data = (SDLData *)view->data;
    
    static int phase = 0;
    
    SDL_Event e;
    const bool *state = SDL_GetKeyboardState(NULL);
    const int16_t DEADZONE = 8000;
    
    bool gp1_a = false, gp1_start = false, gp1_back = false;
    bool gp1_left = false, gp1_right = false, gp1_up = false, gp1_down = false;
    int16_t gp1_axis_x = 0, gp1_axis_y = 0;

    if (data->gamepad1 && SDL_GamepadConnected(data->gamepad1)) {
        gp1_a = SDL_GetGamepadButton(data->gamepad1, SDL_GAMEPAD_BUTTON_SOUTH);
        gp1_back = SDL_GetGamepadButton(data->gamepad1, SDL_GAMEPAD_BUTTON_BACK);
        gp1_left = SDL_GetGamepadButton(data->gamepad1, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
        gp1_right = SDL_GetGamepadButton(data->gamepad1, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
        gp1_up = SDL_GetGamepadButton(data->gamepad1, SDL_GAMEPAD_BUTTON_DPAD_UP);
        gp1_down = SDL_GetGamepadButton(data->gamepad1, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
        gp1_axis_x = SDL_GetGamepadAxis(data->gamepad1, SDL_GAMEPAD_AXIS_LEFTX);
        gp1_axis_y = SDL_GetGamepadAxis(data->gamepad1, SDL_GAMEPAD_AXIS_LEFTY);
    }

    bool gp2_a = false;
    bool gp2_left = false, gp2_right = false, gp2_up = false, gp2_down = false;
    int16_t gp2_axis_x = 0, gp2_axis_y = 0;

    if (data->gamepad2 && SDL_GamepadConnected(data->gamepad2)) {
        gp2_a = SDL_GetGamepadButton(data->gamepad2, SDL_GAMEPAD_BUTTON_SOUTH);
        gp2_left = SDL_GetGamepadButton(data->gamepad2, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
        gp2_right = SDL_GetGamepadButton(data->gamepad2, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
        gp2_up = SDL_GetGamepadButton(data->gamepad2, SDL_GAMEPAD_BUTTON_DPAD_UP);
        gp2_down = SDL_GetGamepadButton(data->gamepad2, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
        gp2_axis_x = SDL_GetGamepadAxis(data->gamepad2, SDL_GAMEPAD_AXIS_LEFTX);
        gp2_axis_y = SDL_GetGamepadAxis(data->gamepad2, SDL_GAMEPAD_AXIS_LEFTY);
    }

    if (phase == 0) {
        if (gp1_start) return CMD_PAUSE;
        if (gp1_back) return CMD_QUIT;

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) return CMD_QUIT;
            
            if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
                SDL_JoystickID new_joy_id = e.gdevice.which;

                // Vérification anti-doublon : Si J1 est déjà connecté avec cet ID, on ignore
                bool is_p1 = (data->gamepad1 && SDL_GetGamepadID(data->gamepad1) == new_joy_id);
                
                if (is_p1) {
                    // Déjà assigné, rien à faire
                } 
                else if (!data->gamepad1) {
                    data->gamepad1 = SDL_OpenGamepad(new_joy_id);
                    printf("Manette J1 connectée (Hotplug)\n");
                } 
                else if (!data->gamepad2) {
                    data->gamepad2 = SDL_OpenGamepad(new_joy_id);
                    printf("Manette J2 connectée (Hotplug)\n");
                }
            }
            
            if (e.type == SDL_EVENT_KEY_DOWN) {

                if (data->waiting_for_keybind) {

                    data->pending_scancode = e.key.scancode;
                    data->keybind_ready = true;

                    phase = 0;
                    return CMD_KEYBIND_INPUT_SDL;
                }
                
                switch (e.key.key) {
                    case SDLK_P: return CMD_PAUSE;
                    case SDLK_R: return CMD_RESTART;
                    case SDLK_ESCAPE: return CMD_QUIT;
                    case SDLK_RETURN: return CMD_MENU_SELECT;
                }
            }
        }
        phase = 1;
    }

    if (phase == 1) {
        phase = 2;
        if (state[data->keybindings.p1_left] || gp1_left || gp1_axis_x < -DEADZONE) return CMD_MOVE_LEFT;
        if (state[data->keybindings.p1_right] || gp1_right || gp1_axis_x > DEADZONE) return CMD_MOVE_RIGHT;
        if (state[data->keybindings.p1_up] || gp1_up || gp1_axis_y < -DEADZONE) return CMD_MOVE_UP;
        if (state[data->keybindings.p1_down] || gp1_down || gp1_axis_y > DEADZONE) return CMD_MOVE_DOWN;
    }

    if (phase == 2) {
        phase = 3;
        if (state[data->keybindings.p1_shoot] || gp1_a) return CMD_SHOOT;
    }   

    if (phase == 3) {
        phase = 4;
        if (state[data->keybindings.p2_left] || gp2_left || gp2_axis_x < -DEADZONE) return CMD_P2_MOVE_LEFT;
        if (state[data->keybindings.p2_right] || gp2_right || gp2_axis_x > DEADZONE) return CMD_P2_MOVE_RIGHT;
        if (state[data->keybindings.p2_up] || gp2_up || gp2_axis_y < -DEADZONE) return CMD_P2_MOVE_UP;
        if (state[data->keybindings.p2_down] || gp2_down || gp2_axis_y > DEADZONE) return CMD_P2_MOVE_DOWN;
    }

    if (phase == 4) {
        phase = 5;
        if (state[data->keybindings.p2_shoot] || gp2_a) return CMD_P2_SHOOT;
    }

    if (phase == 5) {
        phase = 6; 
        if (state[data->keybindings.pause]) return CMD_PAUSE;
        if (state[data->keybindings.restart]) return CMD_RESTART;
        if (state[data->keybindings.quit]) return CMD_QUIT;
    }

    if (phase == 6) {
        phase = 0;
        return CMD_NONE;
    }

    phase = 0;
    return CMD_NONE;
}

/**
 * @brief Effectue le rendu de l'écran de progression du mode Aventure.
 * * Cette fonction affiche les statistiques détaillées du joueur (niveau actuel, score total, 
 * boss vaincus) ainsi que l'état de complétion des différents mondes thématiques.
 * * @param r      Pointeur vers le renderer SDL utilisé pour le dessin.
 * @param w      Largeur actuelle de la fenêtre de rendu (pixels).
 * @param h      Hauteur actuelle de la fenêtre de rendu (pixels).
 * @param model  Pointeur vers le modèle de jeu contenant les données de progression aventure.
 */
static void render_adventure_progress(SDL_Renderer *r, int w, int h, const GameModel *model) {
    SDL_SetRenderDrawColor(r, 10, 5, 30, 255);
    SDL_RenderClear(r);
    
    draw_simple_text(r, "ADVENTURE MODE", (float)w/2 - 280, 50, 8, 255, 215, 0);
    
    const AdventureProgress *prog = &model->adventure->progress;
    
    float y = 150;
    draw_simple_text(r, "PROGRESS", 100, y, 5, 200, 200, 200);
    y += 60;
    
    char stat_buffer[64];
    
    sprintf(stat_buffer, "CURRENT LEVEL  %d  15", prog->current_level);
    draw_simple_text(r, stat_buffer, 120, y, 3, 150, 150, 255);
    y += 40;
    
    sprintf(stat_buffer, "HIGHEST REACHED  %d", prog->highest_level_reached);
    draw_simple_text(r, stat_buffer, 120, y, 3, 150, 255, 150);
    y += 40;
    
    sprintf(stat_buffer, "TOTAL SCORE  %d", prog->total_score);
    draw_simple_text(r, stat_buffer, 120, y, 3, 255, 255, 0);
    y += 40;
    
    sprintf(stat_buffer, "BOSSES DEFEATED  %d  5", prog->total_bosses_defeated);
    draw_simple_text(r, stat_buffer, 120, y, 3, 255, 50, 50);
    y += 60;
    
    draw_simple_text(r, "WORLDS", 100, y, 5, 200, 200, 200);
    y += 60;
    
    const char *world_names[] = {"SPACE", "LUNAR", "ASTEROID", "GALAXY", "VOID"};
    int world_colors[][3] = {
        {100, 100, 255},
        {200, 100, 200},
        {200, 150, 100},
        {100, 200, 255},
        {150, 150, 150}
    };
    
    for (int w_idx = 0; w_idx < 5; w_idx++) {
        int world_start = w_idx * 3 + 1;
        int world_end = world_start + 2;
        
        bool unlocked = prog->highest_level_reached >= world_start;
        bool completed = prog->highest_level_reached > world_end;
        
        int r_col = unlocked ? world_colors[w_idx][0] : 50;
        int g_col = unlocked ? world_colors[w_idx][1] : 50;
        int b_col = unlocked ? world_colors[w_idx][2] : 50;
        
        char prefix = ' ';
        if (completed) prefix = 'V'; 
        else if (unlocked) prefix = '>';
        
        char world_line[64];
        sprintf(world_line, "%c WORLD %d  %s", prefix, w_idx + 1, world_names[w_idx]);
        
        draw_simple_text(r, world_line, 120, y, 3, r_col, g_col, b_col);
        y += 35;
    }
    
    draw_simple_text(r, "PRESS SPACE TO START", (float)w/2 - 250, (float)h - 100, 4, 0, 255, 0);
    draw_simple_text(r, "R TO GO BACK", (float)w/2 - 150, (float)h - 60, 3, 150, 150, 150);
    
    SDL_RenderPresent(r);
}


/**
 * @brief Nettoie et libère toutes les ressources allouées par le sous-système SDL.
 * * Cette fonction ferme le système audio, les manettes de jeu, détruit le renderer, 
 * la fenêtre et quitte proprement la SDL.
 * * @param view Pointeur vers la structure View dont les données SDL doivent être libérées.
 */
static void sdl_cleanup(View *view) {
    if (!view || !view->data) return;
    SDLData *data = (SDLData *)view->data;
    

    audio_cleanup();
    
    if (data->gamepad1) {
        SDL_CloseGamepad(data->gamepad1);
        data->gamepad1 = NULL;
    }
    
    if (data->gamepad2) {
        SDL_CloseGamepad(data->gamepad2);
        data->gamepad2 = NULL;
    }
    
    if (data->renderer) {
        SDL_DestroyRenderer(data->renderer);
        data->renderer = NULL;
    }
    
    if (data->window) {
        SDL_DestroyWindow(data->window);
        data->window = NULL;
    }
    
    SDL_Quit();
    
    free(data);
    view->data = NULL;
}

/**
 * @brief Détruit l'objet View et appelle sa fonction de nettoyage interne.
 * * @param view Pointeur vers l'objet View à détruire.
 */
void destroy_sdl_view(View *view) {
    if (view) {

        if (view->cleanup) {
            view->cleanup(view);
        }

        free(view);
    }
}

/**
 * @brief Crée et initialise une nouvelle instance de la vue SDL.
 * * Alloue la structure View et lie les pointeurs de fonctions vers les 
 * implémentations spécifiques à SDL (init, render, input, etc.).
 * * @return View* Pointeur vers la nouvelle instance View, ou NULL en cas d'échec d'allocation.
 */
View* create_sdl_view(void) {
    View *view = malloc(sizeof(View));
    if (!view) return NULL;
    
    view->init = sdl_init;
    view->render = sdl_render;
    view->get_input = sdl_get_input;
    view->cleanup = sdl_cleanup;
    
    view->get_pending_key = sdl_get_pending_key;
    view->set_keybinding = sdl_set_keybinding;
    
    view->data = calloc(1, sizeof(SDLData));
    
    if (!view->data) {
        free(view);
        return NULL;
    }
    
    return view;
}