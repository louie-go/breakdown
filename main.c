/************************
 *     HEADER FILES     *
 ************************/
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

/************************
 *COMPILE-TIME CONSTANTS*
 ************************/
#define PI 3.14159265358979323846f

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240

#define SCENE_WIDTH  10
#define SCENE_HEIGHT 10

#define MOVEMENT_SPEED 3.0f
#define ROTATION_SPEED 2.0f
#define MAX_PITCH      0.6f
#define FOV            90

/************************
 *        COLOR         *
 ************************/
typedef uint32_t color_t;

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

cell_t scene[SCENE_WIDTH][SCENE_HEIGHT] = {
  {CELL_EMPTY, CELL_FULL, CELL_EMPTY, CELL_FULL, CELL_EMPTY, CELL_FULL, CELL_EMPTY, CELL_FULL, CELL_EMPTY, CELL_FULL},
  {CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY},
  {CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
  {CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY},
  {CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
  {CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY},
  {CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
  {CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY},
  {CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
  {CELL_FULL, CELL_EMPTY, CELL_FULL, CELL_EMPTY, CELL_FULL, CELL_EMPTY, CELL_FULL, CELL_EMPTY, CELL_FULL, CELL_EMPTY},
};

/************************
 *  PLAYER DEFINITION   *
 ************************/
struct {
  fvec2_t position;
  uvec2_t cell;
  float yaw, pitch;
} player = {
  .position = {5.5, 5.5},
  .cell = {5, 5},
  .yaw = 0, .pitch = 0,
};

/************************
 *  RUNTIME CONSTANTS   *
 ************************/
float CAMERA_PLANE_LENGTH,
      SCREEN_STEP, SCREEN_POSITION,
      PROJECTION_SCALE;

void setup_constants(void) {
  CAMERA_PLANE_LENGTH = tanf(0.5f * FOV);
  SCREEN_STEP = 2.0f / SCREEN_WIDTH;
  SCREEN_POSITION = -1.0f + 0.5f*SCREEN_STEP;
  PROJECTION_SCALE = 0.5f * SCREEN_HEIGHT;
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
    camera_direction.x + camera_plane.x * SCREEN_POSITION,
    camera_direction.y + camera_plane.y * SCREEN_POSITION};

  for (int x = 0; x < SCREEN_WIDTH; x++) {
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
      float  distance;
      face_t face;
      bool   hit;
    } wall;

    while (true) {
      if (side_distance.x < side_distance.y) {
        cell.x += cell_step.x;
        if (cell.x >= SCENE_WIDTH || cell.y >= SCENE_HEIGHT) { wall.hit = false; break; }
        if (scene[cell.x][cell.y] != CELL_EMPTY) { wall = (struct wall_t){
          .distance = side_distance.x,
          .face = ray_direction.x > 0 ?
            FACE_WEST : FACE_EAST,
          .hit = true}; break; }
        side_distance.x += delta_distance.x;
      } else {
        cell.y += cell_step.y;
        if (cell.x >= SCENE_WIDTH || cell.y >= SCENE_HEIGHT) { wall.hit = false; break; }
        if (scene[cell.x][cell.y] != CELL_EMPTY) { wall = (struct wall_t){
          .distance = side_distance.y,
          .face = ray_direction.y > 0 ?
            FACE_NORTH : FACE_SOUTH,
          .hit = true}; break; }
        side_distance.y += delta_distance.y;
      }
    }

    ray_direction.x += ray_direction_step.x;
    ray_direction.y += ray_direction_step.y;

    if (!wall.hit) continue;

    int32_t wall_height = fminf(SCREEN_HEIGHT, PROJECTION_SCALE/wall.distance);
    int32_t horizon = SCREEN_HEIGHT/2 + PROJECTION_SCALE*tanf(player.pitch);
    int32_t wall_start = horizon - wall_height/2;
    int32_t wall_end = wall_start + wall_height;
 
    if (wall_start < 0) wall_start = 0;
    if (wall_end > SCREEN_HEIGHT) wall_end = SCREEN_HEIGHT;

    color_t *row = pixels + stride*wall_start + x;
    if (wall.face == FACE_NORTH || wall.face == FACE_SOUTH)
      for (int y = wall_start; y < wall_end; y++, row += stride)
        *row = 0x101010;
    else
      for (int y = wall_start; y < wall_end; y++, row += stride)
        *row = 0x121212;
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

  player.position = (fvec2_t){
    player.position.x + MOVEMENT_SPEED*movement.x * delta_time,
    player.position.y + MOVEMENT_SPEED*movement.y * delta_time};
  player.cell = (uvec2_t){player.position.x, player.position.y};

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
    player.yaw += 2.0f*PI + player.yaw;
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
  SDL_SetRenderLogicalPresentation(renderer,
    SCREEN_WIDTH, SCREEN_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

  SDL_Texture *texture = SDL_CreateTexture(renderer,
    SDL_PIXELFORMAT_RGBX32, SDL_TEXTUREACCESS_STREAMING,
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
    const double delta_time = (current_time-previous_time)
      / frequency;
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
