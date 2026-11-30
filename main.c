/************************
 *     HEADER FILES     *
 ************************/
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <SDL3/SDL.h>

/************************
 *COMPILE-TIME CONSTANTS*
 ************************/
#define PI 3.14159265358979323846f

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240

#define SCENE_WIDTH  11
#define SCENE_HEIGHT 8

// NOTE: scales wall height relative to wall_width
// in this case, wall height is 4x wall width
#define WALL_HEIGHT_SCALE 4.0f

#define MOVEMENT_SPEED    6.0f
#define ROTATION_SPEED    4.0f
#define MAX_PITCH         0.6f
#define FOV               90.0f
#define MAX_RAY_DISTANCE  7.8f
#define FOG_STRENGTH      0.25f
#define FOG_COLOR         0x000000
#define VIGNETTE_STRENGTH 0.35f
#define VIGNETTE_COLOR    0x000000
#define DITHER_STRENGTH   0.012f

/************************
 *        COLOR         *
 ************************/
typedef uint32_t color_t;
static inline color_t new_color(uint8_t red, uint8_t green, uint8_t blue) {
  return red<<16 | green<<8 | blue;
}

static inline uint8_t color_red(color_t color) {
  return color >> 16;
}

static inline uint8_t color_green(color_t color) {
  return color>>8 & 0xFF;
}

static inline uint8_t color_blue(color_t color) {
  return color & 0xFF;
}

static inline color_t lerp_color(color_t color, color_t target, float intensity) {
  uint8_t red   = color_red(color),
          green = color_green(color),
          blue  = color_blue(color);

  return new_color(
    red   + intensity*(color_red(target)  -red),
    green + intensity*(color_green(target)-green),
    blue  + intensity*(color_blue(target) -blue));
}

/************************
 *       VECTORS        *
 ************************/
typedef struct {
  float x, y;
} fvec2_t;

typedef struct {
  int8_t x, y;
} ivec2_t;

typedef struct {
  uint16_t x, y;
} uvec2_t;

/************************
 * CELL DEF. AND SCENES *
 ************************/
typedef uint8_t cell_t;
enum {
  CELL_FULL,
  CELL_EMPTY,
};

static const cell_t scene[SCENE_HEIGHT][SCENE_WIDTH] = {
  {CELL_FULL, CELL_FULL ,CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL},
  {CELL_FULL, CELL_FULL, CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_FULL},
  {CELL_FULL, CELL_FULL, CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_FULL},
  {CELL_FULL, CELL_FULL, CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_FULL},
  {CELL_FULL, CELL_FULL, CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_FULL},
  {CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_FULL},
  {CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_EMPTY,CELL_FULL},
  {CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL},
};

/************************
 *  PLAYER DEFINITION   *
 ************************/
struct {
  fvec2_t position;
  uvec2_t cell;
  float yaw, pitch;
} player = {
  .position = {0.5, 5.5},
  .cell = {0, 5},
  .yaw = 0, .pitch = 0,
};

/************************
 *  RUNTIME CONSTANTS   *
 ************************/
static float CAMERA_PLANE_LENGTH,
      SCREEN_STEP, SCREEN_POSITION,
      FOCAL_LENGTH;

void setup_constants(void) {
  CAMERA_PLANE_LENGTH = tanf(0.5f*FOV * PI/180.0f);
  SCREEN_STEP = 2.0f / SCREEN_WIDTH;
  SCREEN_POSITION = -1.0f + 0.5f*SCREEN_STEP;
  FOCAL_LENGTH = 0.5f*SCREEN_WIDTH / CAMERA_PLANE_LENGTH;
}

/************************
 *   BAYER DITHERING    *
 ************************/
static const uint8_t bayer_matrix[8][8] = {
  { 0,32, 8,40, 2,34,10,42},
  {48,16,56,24,50,18,58,26},
  {12,44, 4,36,14,46, 6,38},
  {60,28,52,20,62,30,54,22},
  { 3,35,11,43, 1,33, 9,41},
  {51,19,59,27,49,17,57,25},
  {15,47, 7,39,13,45, 5,37},
  {63,31,55,23,61,29,53,21}
};

static inline float bayer_dither(uint16_t x, uint16_t y) {
  return (bayer_matrix[y&7][x&7]+0.5f)/64.0f - 0.5f;
}

/************************
 *      RENDERING       *
 ************************/
typedef uint8_t face_t;
enum {
  FACE_NORTH,
  FACE_SOUTH,
  FACE_EAST,
  FACE_WEST,
};

void draw_frame(const fvec2_t camera_direction, color_t *pixels, int pitch) {
  const int stride = pitch / sizeof(color_t);

  const fvec2_t position = player.position;
  const fvec2_t camera_plane = {
    -camera_direction.y * CAMERA_PLANE_LENGTH,
    camera_direction.x * CAMERA_PLANE_LENGTH};
  const fvec2_t ray_direction_step = {
    camera_plane.x * SCREEN_STEP,
    camera_plane.y * SCREEN_STEP};
  fvec2_t ray_direction = {
    camera_direction.x + SCREEN_POSITION*camera_plane.x,
    camera_direction.y + SCREEN_POSITION*camera_plane.y};

  for (uint16_t x = 0; x < SCREEN_WIDTH; x++) {
    uvec2_t cell = player.cell;
    fvec2_t delta_distance = {
      fabsf(1 / ray_direction.x),
      fabsf(1 / ray_direction.y)
    };
    fvec2_t side_distance = {
      (ray_direction.x > 0 ? cell.x-position.x+1 : position.x-cell.x) * delta_distance.x,
      (ray_direction.y > 0 ? cell.y-position.y+1 : position.y-cell.y) * delta_distance.y};
    ivec2_t cell_step = {
      ray_direction.x > 0 ? 1 : -1,
      ray_direction.y > 0 ? 1 : -1};

    struct wall_t {
      fvec2_t hit;
      float   distance, euclidean_distance;
      face_t  face;
      bool    valid;
    } wall;

    while (true) {
      if (side_distance.x < side_distance.y) {
        cell.x += cell_step.x;
        if (cell.x >= SCENE_WIDTH || cell.y >= SCENE_HEIGHT
          || side_distance.x > MAX_RAY_DISTANCE) { wall.valid = false; break; }
        if (scene[cell.y][cell.x] != CELL_EMPTY) { wall = (struct wall_t){
          .hit = (fvec2_t){
            position.x + side_distance.x*ray_direction.x,
            position.y + side_distance.y*ray_direction.x},
          .distance = side_distance.x,
          .face = ray_direction.x > 0 ?
            FACE_WEST : FACE_EAST,
          .valid = true}; break; }
        side_distance.x += delta_distance.x;
      } else {
        cell.y += cell_step.y;
        if (cell.x >= SCENE_WIDTH || cell.y >= SCENE_HEIGHT
          || side_distance.y > MAX_RAY_DISTANCE) { wall.valid = false; break; }
        if (scene[cell.y][cell.x] != CELL_EMPTY) { wall = (struct wall_t){
          .hit = (fvec2_t){
            position.x + side_distance.x*ray_direction.y,
            position.y + side_distance.y*ray_direction.y},
          .distance = side_distance.y,
          .face = ray_direction.y > 0 ?
            FACE_NORTH : FACE_SOUTH,
          .valid = true}; break; }
        side_distance.y += delta_distance.y;
      }
    }

    wall.euclidean_distance = wall.distance
      * hypotf(ray_direction.x, ray_direction.y);

    ray_direction.x += ray_direction_step.x;
    ray_direction.y += ray_direction_step.y;

    if (!wall.valid) continue;

    float wall_height = 0.5*SCREEN_WIDTH / wall.distance * WALL_HEIGHT_SCALE;
    float half_height = 0.5*wall_height;
    float horizon = 0.5*SCREEN_HEIGHT
      + FOCAL_LENGTH*tanf(player.pitch);

    uint16_t wall_start = ceilf(fminf(
      SCREEN_HEIGHT, fmaxf(0, horizon-half_height - 0.5f)));
    uint16_t wall_end = ceilf(fminf(
      SCREEN_HEIGHT, fmaxf(0, horizon+half_height - 0.5f)));

    color_t *row = pixels + stride*wall_start + x;
    for (uint16_t y = wall_start; y < wall_end; y++, row += stride) {
      float dz = (horizon - (y+0.5f))
        * wall.distance
        / (0.5f*SCREEN_WIDTH);
      float distance = sqrtf(
        wall.euclidean_distance*wall.euclidean_distance
        + dz*dz);
      float fog = expf(-powf(FOG_STRENGTH * distance, 2.0f)); // more aggressive

      float dx = (x - 0.5f*SCREEN_WIDTH)  / SCREEN_HEIGHT;
      float dy = (y - 0.5f*SCREEN_HEIGHT) / SCREEN_HEIGHT;
      float vignette = expf(-VIGNETTE_STRENGTH*sqrtf(dx*dx + dy*dy));

      float dither = bayer_dither(x, y);
      float fog_dithered = fminf(1.0f, fmaxf(0.0f,
        fog + DITHER_STRENGTH*dither));
      float vignette_dithered = fminf(1.0f, fmaxf(0.0f,
        vignette + DITHER_STRENGTH*dither));

      *row = lerp_color(FOG_COLOR,
        0x777777, fog_dithered);
      *row = lerp_color(VIGNETTE_COLOR, *row, vignette_dithered);
    }
  }
}

/************************
 *    INPUT HANDLING    *
 ************************/
void handle_input(const fvec2_t direction, const float delta_time) {
  const bool *keys = SDL_GetKeyboardState(NULL);

  fvec2_t movement = {0};
  if (keys[SDL_SCANCODE_W]) {
    movement.x += direction.x;
    movement.y += direction.y;
  }
  if (keys[SDL_SCANCODE_S]) {
    movement.x -= direction.x;
    movement.y -= direction.y;
  }
  if (keys[SDL_SCANCODE_A]) {
    movement.x += direction.y;
    movement.y -= direction.x;
  }
  if (keys[SDL_SCANCODE_D]) {
    movement.x -= direction.y;
    movement.y += direction.x;
  }

  float movement_length = sqrtf(
    movement.x*movement.x
    + movement.y*movement.y);
  if (movement_length > 0)
    movement = (fvec2_t){
      movement.x/movement_length, movement.y/movement_length};

  fvec2_t new_position = {
    player.position.x + MOVEMENT_SPEED*movement.x * delta_time,
    player.position.y + MOVEMENT_SPEED*movement.y * delta_time};
  uvec2_t new_cell = {new_position.x, new_position.y};
  if (new_position.x >= 0 && new_position.x < SCENE_WIDTH
    && scene[player.cell.y][new_cell.x] == CELL_EMPTY) {
    player.position.x = new_position.x; player.cell.x = new_cell.x;
  }
  if (new_position.y >= 0 && new_position.y < SCENE_HEIGHT
    && scene[new_cell.y][player.cell.x] == CELL_EMPTY) {
    player.position.y = new_position.y; player.cell.y = new_cell.y;
  }

  fvec2_t rotation = {0};
  if (keys[SDL_SCANCODE_UP])
    rotation.y += 1.0f;
  if (keys[SDL_SCANCODE_DOWN])
    rotation.y -= 1.0f;
  if (keys[SDL_SCANCODE_LEFT])
    rotation.x -= 1.0f;
  if (keys[SDL_SCANCODE_RIGHT])
    rotation.x += 1.0f;

  float rotation_length = sqrtf(
    rotation.x*rotation.x
    + rotation.y*rotation.y);
  if (rotation_length > 0)
    rotation = (fvec2_t){
      rotation.x/rotation_length,
      rotation.y/rotation_length};

  player.yaw = fmodf(
    player.yaw + ROTATION_SPEED*rotation.x * delta_time, 2.0f*PI);
  if (player.yaw < 0)
    player.yaw = 2.0f*PI + player.yaw;
  player.pitch = fminf(
    MAX_PITCH, fmaxf(-MAX_PITCH,
    player.pitch + ROTATION_SPEED*rotation.y * delta_time));
}

/************************
 *      ENTRYPOINT      *
 ************************/
int main(void) {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    SDL_Log("SDL_Init: %s\n", SDL_GetError());
    return 1;
  }

  SDL_Window *window = SDL_CreateWindow("Breakdown",
    SCREEN_WIDTH, SCREEN_HEIGHT, SDL_WINDOW_RESIZABLE);
  if (!window) {
    SDL_Log("SDL_CreateWindow: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }

  SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
  if (!renderer) {
    SDL_Log("SDL_CreateRenderer: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  if (!SDL_SetRenderLogicalPresentation(renderer,
    SCREEN_WIDTH, SCREEN_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
    SDL_Log("SDL_SetRenderLogicalPresentation: %s\n", SDL_GetError());
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  SDL_Texture *texture = SDL_CreateTexture(renderer,
    SDL_PIXELFORMAT_BGRX32, SDL_TEXTUREACCESS_STREAMING,
    SCREEN_WIDTH, SCREEN_HEIGHT);
  if (!texture) {
    SDL_Log("SDL_CreateTexture: %s\n", SDL_GetError());
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

  setup_constants();

  SDL_Event event;
  void *pixels;
  int pitch;

  const double frequency =
    SDL_GetPerformanceFrequency();
  Uint64 previous_time = SDL_GetPerformanceCounter();

  while (true) {
    while (SDL_PollEvent(&event))
      if (event.type == SDL_EVENT_QUIT) {
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
      }

    if (!SDL_LockTexture(texture, NULL, &pixels, &pitch)) {
      SDL_Log("SDL_LockTexture: %s\n", SDL_GetError());
      previous_time = SDL_GetPerformanceCounter();
      continue;
    }

    memset(pixels, 0, pitch*SCREEN_HEIGHT);

    const fvec2_t direction = {cosf(player.yaw), sinf(player.yaw)};
    draw_frame(direction, pixels, pitch);

    SDL_UnlockTexture(texture);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);

    const Uint64 current_time = SDL_GetPerformanceCounter();
    const double delta_time = fmin(0.05, (current_time-previous_time)
      / frequency);
    previous_time = current_time;

#ifndef DNDEBUG
    const double fps = 1.0f / delta_time;

    char title[128];
    SDL_snprintf(title, sizeof(title),
      "Breakdown | FPS %.02f | %.03fms",
      fps, delta_time * 1000.0f);

    SDL_SetWindowTitle(window, title);
#endif

    handle_input(direction, delta_time);
  }

  return 0;
}
