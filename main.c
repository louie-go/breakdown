/************************
 *     HEADER FILES     *
 ************************/
#include <errno.h>
#include <inttypes.h>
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

#define TEXTURE_WIDTH  64
#define TEXTURE_HEIGHT 256

#define SCENE_WIDTH  11
#define SCENE_HEIGHT 8

// NOTE: scales wall height relative to wall_width
// in this case, wall height is 4x wall width
#define WALL_HEIGHT_SCALE 4.0f

#define MOVEMENT_SPEED    6.0f
#define ROTATION_SPEED    4.0f
#define MAX_PITCH         0.6f
#define FOV               90.0f
#define MAX_RAY_DISTANCE  8.0f
#define FOG_STRENGTH      0.35f
#define WALL_FOG_STRENGTH 0.305f
#define FOG_COLOR         0x000000
#define VIGNETTE_STRENGTH 0.35f
#define VIGNETTE_COLOR    0x000000
#define DITHER_STRENGTH   0.0095f

/************************
 *        COLOR         *
 ************************/
typedef uint32_t color_t;
static inline color_t new_color(uint8_t red, uint8_t green, uint8_t blue) {
  return red | green<<8 | blue<<16;
}

static inline uint8_t color_red(color_t color) {
  return color & 0xFF;
}

static inline uint8_t color_green(color_t color) {
  return color>>8 & 0xFF;
}

static inline uint8_t color_blue(color_t color) {
  return color >> 16;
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
 *       TEXTURES       *
 ************************/
static color_t TEXTURE[TEXTURE_HEIGHT][TEXTURE_WIDTH];

// NOTE: assumes row-major output
void read_ppm(const char *path, color_t *output) {
  FILE *file = fopen(path, "rb");
  if (file == NULL) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
      "read_ppm: %s\n", strerror(errno));
    return;
  }

  char magic[2];
  uint16_t width, height, max;

  if (fscanf(file, "%2s %" SCNu16 " %" SCNu16 " %" SCNu16 " ",
    magic, &width, &height, &max) != 4) {
    fclose(file);
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
      "read_ppm: %s\n", strerror(errno));
    return;
  }

  if (magic[0] != 'P' || magic[1] != '6'
    || max != 255) {
    fclose(file);
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
      "read_ppm: invalid file format (only supported format is 8-bit ppm-p6)\n");
    return;
  }

  for (uint32_t idx = 0; idx < width*height; idx++)
    if (fread(output+idx, 1, 3, file) != 3) {
      SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
        "read_ppm: incomplete pixel data\n");
      fclose(file);
      return;
    }

  fclose(file);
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
 *   BAYER DITHERING    *
 ************************/
static const uint8_t bayer_matrix[16][16] = {
  {  0,128, 32,160,  8,136, 40,168,  2,130, 34,162, 10,138, 42,170},
  {192, 64,224, 96,200, 72,232,104,194, 66,226, 98,202, 74,234,106},
  { 48,176, 16,144, 56,184, 24,152, 50,178, 18,146, 58,186, 26,154},
  {240,112,208, 80,248,120,216, 88,242,114,210, 82,250,122,218, 90},
  { 12,140, 44,172,  4,132, 36,164, 14,142, 46,174,  6,134, 38,166},
  {204, 76,236,108,196, 68,228,100,206, 78,238,110,198, 70,230,102},
  { 60,188, 28,156, 52,180, 20,148, 62,190, 30,158, 54,182, 22,150},
  {252,124,220, 92,244,116,212, 84,254,126,222, 94,246,118,214, 86},
  {  3,131, 35,163, 11,139, 43,171,  1,129, 33,161,  9,137, 41,169},
  {195, 67,227, 99,203, 75,235,107,193, 65,225, 97,201, 73,233,105},
  { 51,179, 19,147, 59,187, 27,155, 49,177, 17,145, 57,185, 25,153},
  {243,115,211, 83,251,123,219, 91,241,113,209, 81,249,121,217, 89},
  { 15,143, 47,175,  7,135, 39,167, 13,141, 45,173,  5,133, 37,165},
  {207, 79,239,111,199, 71,231,103,205, 77,237,109,197, 69,229,101},
  { 63,191, 31,159, 55,183, 23,151, 61,189, 29,157, 53,181, 21,149},
  {255,127,223, 95,247,119,215, 87,253,125,221, 93,245,117,213, 85},
};

static inline float bayer_dither(uint16_t x, uint16_t y) {
  return (bayer_matrix[y&15][x&15]+0.5f)/256.0f - 0.5f;
}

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

  const char *base_path = SDL_GetBasePath();
  if (base_path == NULL) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
      "SDL_GetBasePath: %s\n", SDL_GetError());
    return;
  }

  char textures_path[256];
  SDL_snprintf(textures_path, sizeof(textures_path),
    "%s/textures.ppm", base_path);
  read_ppm(textures_path, (color_t *)TEXTURE);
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

    float ray_length = hypotf(ray_direction.x, ray_direction.y);

    struct wall_t {
      fvec2_t hit;
      float   distance, euclidean_distance;
      face_t  face;
      bool    valid;
    } wall;

    while (true) {
      if (side_distance.x < side_distance.y) {
        cell.x += cell_step.x;
        float euclidean_distance = ray_length * side_distance.x;
        if (cell.x >= SCENE_WIDTH || cell.y >= SCENE_HEIGHT
          || euclidean_distance > MAX_RAY_DISTANCE) { wall.valid = false; break; }
        if (scene[cell.y][cell.x] != CELL_EMPTY) { wall = (struct wall_t){
          .hit = (fvec2_t){
            position.x + side_distance.x*ray_direction.x,
            position.y + side_distance.x*ray_direction.y},
          .distance = side_distance.x,
          .euclidean_distance = euclidean_distance,
          .face = ray_direction.x > 0 ?
            FACE_EAST : FACE_WEST,
          .valid = true}; break; }
        side_distance.x += delta_distance.x;
      } else {
        cell.y += cell_step.y;
        float euclidean_distance = ray_length * side_distance.y;
        if (cell.x >= SCENE_WIDTH || cell.y >= SCENE_HEIGHT
          || euclidean_distance > MAX_RAY_DISTANCE) { wall.valid = false; break; }
        if (scene[cell.y][cell.x] != CELL_EMPTY) { wall = (struct wall_t){
          .hit = (fvec2_t){
            position.x + side_distance.y*ray_direction.x,
            position.y + side_distance.y*ray_direction.y},
          .distance = side_distance.y,
          .euclidean_distance = euclidean_distance,
          .face = ray_direction.y > 0 ?
            FACE_SOUTH : FACE_NORTH,
          .valid = true}; break; }
        side_distance.y += delta_distance.y;
      }
    }

    float horizon = 0.5*SCREEN_HEIGHT
      + FOCAL_LENGTH*tanf(player.pitch);

    color_t *row = pixels + x;
    if (wall.valid) {
      float wall_height = 0.5*SCREEN_WIDTH / wall.distance * WALL_HEIGHT_SCALE;
      float half_height = 0.5*wall_height;

      uint16_t wall_start = ceilf(fminf(
         SCREEN_HEIGHT, fmaxf(0, horizon-half_height - 0.5f)));
      uint16_t wall_end = ceilf(fminf(
        SCREEN_HEIGHT, fmaxf(0, horizon+half_height - 0.5f)));

      for (uint16_t y = 0; y < wall_start; y++, row += stride) {
        float vertical_distance = horizon - (y+0.5f);
        if (vertical_distance <= 0.0f) continue;

        float row_distance =
          WALL_HEIGHT_SCALE*0.25f*SCREEN_WIDTH / vertical_distance;
        fvec2_t world = {
          position.x + row_distance*ray_direction.x,
          position.y + row_distance*ray_direction.y};

        fvec2_t ceiling_texture = (fvec2_t){
          world.x - floorf(world.x),
          world.y - floorf(world.y)};

        float distance = row_distance
          * hypotf(ray_direction.x, ray_direction.y);
        if (distance > MAX_RAY_DISTANCE) { *row = FOG_COLOR; continue; }

        float fog = expf(-powf(FOG_STRENGTH*distance, 2.0f));

        float dx = (x - 0.5f*SCREEN_WIDTH)  / SCREEN_HEIGHT;
        float dy = (y - 0.5f*SCREEN_HEIGHT) / SCREEN_HEIGHT;
        float vignette = expf(-VIGNETTE_STRENGTH*sqrtf(dx*dx + dy*dy));

        float dither = bayer_dither(x, y);
        float fog_dithered = fminf(1.0f, fmaxf(0.0f,
          fog + DITHER_STRENGTH*dither));
        float vignette_dithered = fminf(1.0f, fmaxf(0.0f,
          vignette + DITHER_STRENGTH*dither));

        // uvec2_t ceiling_cell = {(uint16_t)floorf(world.x), (uint16_t)floorf(world.y)};
        *row = lerp_color(FOG_COLOR,
          TEXTURE
            [(uint16_t)fminf(TEXTURE_HEIGHT-1, fmaxf(0.0f, TEXTURE_HEIGHT*ceiling_texture.y))]
            [(uint16_t)fminf(TEXTURE_WIDTH-1, fmaxf(0.0f, TEXTURE_WIDTH*ceiling_texture.x))],
          fog_dithered);
        *row = lerp_color(VIGNETTE_COLOR, *row, vignette_dithered);
      }

      fvec2_t wall_texture;
      if (wall.face == FACE_EAST || wall.face == FACE_WEST)
        wall_texture.x = wall.hit.y - floorf(wall.hit.y);
      else
        wall_texture.x = wall.hit.x - floorf(wall.hit.x);
      if (wall.face == FACE_WEST || wall.face == FACE_SOUTH)
        wall_texture.x = 1.0f - wall_texture.x;

      for (uint16_t y = wall_start; y < wall_end; y++, row += stride) {
        float dz = (horizon - (y+0.5f))
          * wall.distance
          / (0.5f*SCREEN_WIDTH);
        float distance = sqrtf(
          wall.euclidean_distance*wall.euclidean_distance
          + dz*dz);
        float fog = expf(-powf(WALL_FOG_STRENGTH*distance, 2.0));

        float dx = (x - 0.5f*SCREEN_WIDTH)  / SCREEN_HEIGHT;
        float dy = (y - 0.5f*SCREEN_HEIGHT) / SCREEN_HEIGHT;
        float vignette = expf(-VIGNETTE_STRENGTH*sqrtf(dx*dx + dy*dy));

        float dither = bayer_dither(x, y);
        float fog_dithered = fminf(1.0f, fmaxf(0.0f,
          fog + DITHER_STRENGTH*dither));
        float vignette_dithered = fminf(1.0f, fmaxf(0.0f,
          vignette + DITHER_STRENGTH*dither));

        wall_texture.y = (y+0.5f-(horizon-half_height)) / wall_height;
        *row = lerp_color(FOG_COLOR,
          TEXTURE
            [(uint16_t)fminf(TEXTURE_HEIGHT-1, fmaxf(0, TEXTURE_HEIGHT*wall_texture.y))]
            [(uint16_t)fminf(TEXTURE_WIDTH-1, fmaxf(0.0f, (TEXTURE_WIDTH*wall_texture.x)))], fog_dithered);
        *row = lerp_color(VIGNETTE_COLOR, *row, vignette_dithered);
      }

      for (uint16_t y = wall_end; y < SCREEN_HEIGHT; y++, row += stride) {
        float vertical_distance = (y+0.5f) - horizon;
        if (vertical_distance <= 0.0f) continue;

        float row_distance =
          WALL_HEIGHT_SCALE*0.25f*SCREEN_WIDTH / vertical_distance;
        fvec2_t world = {
          position.x + row_distance*ray_direction.x,
          position.y + row_distance*ray_direction.y};

        fvec2_t floor_texture = (fvec2_t){
          world.x - floorf(world.x),
          world.y - floorf(world.y)};

        float distance = row_distance
          * hypotf(ray_direction.x, ray_direction.y);
        if (distance > MAX_RAY_DISTANCE) { *row = FOG_COLOR; continue; }

        float fog = expf(-powf(FOG_STRENGTH*distance, 2.0f));

        float dx = (x - 0.5f*SCREEN_WIDTH)  / SCREEN_HEIGHT;
        float dy = (y - 0.5f*SCREEN_HEIGHT) / SCREEN_HEIGHT;
        float vignette = expf(-VIGNETTE_STRENGTH*sqrtf(dx*dx + dy*dy));

        float dither = bayer_dither(x, y);
        float fog_dithered = fminf(1.0f, fmaxf(0.0f,
          fog + DITHER_STRENGTH*dither));
        float vignette_dithered = fminf(1.0f, fmaxf(0.0f,
          vignette + DITHER_STRENGTH*dither));

        // uvec2_t floor_cell = {(uint16_t)floorf(world.x), (uint16_t)floorf(world.y)};
        *row = lerp_color(FOG_COLOR,
          TEXTURE
            [(uint16_t)fminf(TEXTURE_HEIGHT-1, fmaxf(0.0f, TEXTURE_HEIGHT*floor_texture.y))]
            [(uint16_t)fminf(TEXTURE_WIDTH-1, fmaxf(0.0f, TEXTURE_WIDTH*floor_texture.x))],
          fog_dithered);
        *row = lerp_color(VIGNETTE_COLOR, *row, vignette_dithered);
      }
    } else {
      uint16_t screen_center = (uint16_t)fminf(SCREEN_HEIGHT,
        fmaxf(0.0f, ceilf(horizon - 0.5f)));

      for (uint16_t y = 0; y < screen_center; y++, row += stride) {
        float vertical_distance = horizon - (y+0.5f);
        if (vertical_distance <= 0.0f) continue;

        float row_distance =
          WALL_HEIGHT_SCALE*0.25f*SCREEN_WIDTH / vertical_distance;
        fvec2_t world = {
          position.x + row_distance*ray_direction.x,
          position.y + row_distance*ray_direction.y};

        fvec2_t ceiling_texture = (fvec2_t){
          world.x - floorf(world.x),
          world.y - floorf(world.y)};

        float distance = row_distance
          * hypotf(ray_direction.x, ray_direction.y);
        if (distance > MAX_RAY_DISTANCE) { *row = FOG_COLOR; continue; }

        float fog = expf(-powf(FOG_STRENGTH*distance, 2.0f));

        float dx = (x - 0.5f*SCREEN_WIDTH)  / SCREEN_HEIGHT;
        float dy = (y - 0.5f*SCREEN_HEIGHT) / SCREEN_HEIGHT;
        float vignette = expf(-VIGNETTE_STRENGTH*sqrtf(dx*dx + dy*dy));

        float dither = bayer_dither(x, y);
        float fog_dithered = fminf(1.0f, fmaxf(0.0f,
          fog + DITHER_STRENGTH*dither));
        float vignette_dithered = fminf(1.0f, fmaxf(0.0f,
          vignette + DITHER_STRENGTH*dither));

        // uvec2_t ceiling_cell = {(uint16_t)floorf(world.x), (uint16_t)floorf(world.y)};
        *row = lerp_color(FOG_COLOR,
          TEXTURE
            [(uint16_t)fminf(TEXTURE_HEIGHT-1, fmaxf(0.0f, TEXTURE_HEIGHT*ceiling_texture.y))]
            [(uint16_t)fminf(TEXTURE_WIDTH-1, fmaxf(0.0f, TEXTURE_WIDTH*ceiling_texture.x))],
          fog_dithered);
        *row = lerp_color(VIGNETTE_COLOR, *row, vignette_dithered);
      }

      for (uint16_t y = screen_center; y < SCREEN_HEIGHT; y++, row += stride) {
        float vertical_distance = (y+0.5f) - horizon;
        if (vertical_distance <= 0.0f) continue;

        float row_distance =
          WALL_HEIGHT_SCALE*0.25f*SCREEN_WIDTH / vertical_distance;
        fvec2_t world = {
          position.x + row_distance*ray_direction.x,
          position.y + row_distance*ray_direction.y};

        fvec2_t floor_texture = (fvec2_t){
          world.x - floorf(world.x),
          world.y - floorf(world.y)};

        float distance = row_distance
          * hypotf(ray_direction.x, ray_direction.y);
        if (distance > MAX_RAY_DISTANCE) { *row = FOG_COLOR; continue; }

        float fog = expf(-powf(FOG_STRENGTH*distance, 2.0f));

        float dx = (x - 0.5f*SCREEN_WIDTH)  / SCREEN_HEIGHT;
        float dy = (y - 0.5f*SCREEN_HEIGHT) / SCREEN_HEIGHT;
        float vignette = expf(-VIGNETTE_STRENGTH*sqrtf(dx*dx + dy*dy));

        float dither = bayer_dither(x, y);
        float fog_dithered = fminf(1.0f, fmaxf(0.0f,
          fog + DITHER_STRENGTH*dither));
        float vignette_dithered = fminf(1.0f, fmaxf(0.0f,
          vignette + DITHER_STRENGTH*dither));

        // uvec2_t floor_cell = {(uint16_t)floorf(world.x), (uint16_t)floorf(world.y)};
        *row = lerp_color(FOG_COLOR,
          TEXTURE
            [(uint16_t)fminf(TEXTURE_HEIGHT-1, fmaxf(0.0f, TEXTURE_HEIGHT*floor_texture.y))]
            [(uint16_t)fminf(TEXTURE_WIDTH-1, fmaxf(0.0f, TEXTURE_WIDTH*floor_texture.x))],
          fog_dithered);
        *row = lerp_color(VIGNETTE_COLOR, *row, vignette_dithered);
      }
    }

    ray_direction.x += ray_direction_step.x;
    ray_direction.y += ray_direction_step.y;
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
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
      "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }

  SDL_Window *window = SDL_CreateWindow("Breakdown",
    SCREEN_WIDTH, SCREEN_HEIGHT, SDL_WINDOW_RESIZABLE);
  if (!window) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
      "SDL_CreateWindow: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }

  SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
  if (!renderer) {
    SDL_LogError(SDL_LOG_CATEGORY_RENDER,
      "SDL_CreateRenderer: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  if (!SDL_SetRenderLogicalPresentation(renderer,
    SCREEN_WIDTH, SCREEN_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
    SDL_LogError(SDL_LOG_CATEGORY_RENDER,
      "SDL_SetRenderLogicalPresentation: %s\n", SDL_GetError());
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  SDL_Texture *texture = SDL_CreateTexture(renderer,
    SDL_PIXELFORMAT_RGBX32, SDL_TEXTUREACCESS_STREAMING,
    SCREEN_WIDTH, SCREEN_HEIGHT);
  if (!texture) {
    SDL_LogError(SDL_LOG_CATEGORY_RENDER,
      "SDL_CreateTexture: %s\n", SDL_GetError());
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
      SDL_LogError(SDL_LOG_CATEGORY_RENDER,
        "SDL_LockTexture: %s\n", SDL_GetError());
      previous_time = SDL_GetPerformanceCounter();
      continue;
    }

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
