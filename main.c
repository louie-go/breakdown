#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <SDL3/SDL.h>

#define PI 3.14159265358979323846f

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240

#define SCENE_WIDTH  8
#define SCENE_HEIGHT 11

#define WALL_HEIGHT_SCALE 4.0f

#define MOVEMENT_SPEED    6.0f
#define ROTATION_SPEED    4.0f
#define MAX_PITCH         0.6f
#define FOV               90.0f
#define MAX_RAY_DISTANCE  8.0f
#define FOG_STRENGTH      0.235f
#define FOG_COLOR         0x000000
#define VIGNETTE_STRENGTH 1.2f
#define VIGNETTE_COLOR    0x000000

/************************
 *        COLOR         *
 ************************/
typedef uint32_t color_t;

static inline color_t new_color(uint8_t r, uint8_t g, uint8_t b) {
    return ((color_t)r << 16) | ((color_t)g << 8) | b;
}

static inline uint8_t color_red(color_t c) {
    return (c >> 16) & 0xFF;
}

static inline uint8_t color_green(color_t c) {
    return (c >> 8) & 0xFF;
}

static inline uint8_t color_blue(color_t c) {
    return c & 0xFF;
}

static inline color_t lerp_color(color_t a, color_t b, float t) {
    return new_color(
        (uint8_t)(color_red(a) + t * ((int)color_red(b) - color_red(a))),
        (uint8_t)(color_green(a) + t * ((int)color_green(b) - color_green(a))),
        (uint8_t)(color_blue(a) + t * ((int)color_blue(b) - color_blue(a)))
    );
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
 *        SCENE         *
 ************************/
typedef uint8_t cell_t;

enum {
    CELL_FULL,
    CELL_EMPTY
};

cell_t scene[SCENE_WIDTH][SCENE_HEIGHT] = {
    {CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL},
    {CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
    {CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
    {CELL_FULL, CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
    {CELL_FULL, CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
    {CELL_FULL, CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
    {CELL_FULL, CELL_FULL, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_EMPTY, CELL_FULL},
    {CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL, CELL_FULL}
};

/************************
 *        PLAYER        *
 ************************/
struct {
    fvec2_t position;
    uvec2_t cell;
    float yaw;
    float pitch;
} player = {
    .position = {1.5f, 1.5f},
    .cell = {1, 1},
    .yaw = 0.0f,
    .pitch = 0.0f
};

/************************
 *   RUNTIME CONSTANTS  *
 ************************/
static float CAMERA_PLANE_LENGTH;
static float SCREEN_STEP;
static float SCREEN_POSITION;
static float FOCAL_LENGTH;

static void setup_constants(void) {
    CAMERA_PLANE_LENGTH = tanf(0.5f * FOV * PI / 180.0f);
    SCREEN_STEP = 2.0f / SCREEN_WIDTH;
    SCREEN_POSITION = -1.0f + 0.5f * SCREEN_STEP;
    FOCAL_LENGTH = 0.5f * SCREEN_WIDTH / CAMERA_PLANE_LENGTH;
}

/************************
 *       RENDERING      *
 ************************/
typedef uint8_t face_t;

enum {
    FACE_NORTH,
    FACE_SOUTH,
    FACE_EAST,
    FACE_WEST
};

/*
 * True vertical camera rotation.
 *
 * The camera is represented by a 3D forward vector and a 3D
 * camera-up vector. Each screen row generates a 3D ray.
 *
 * Vertical rotation therefore changes ray directions rather
 * than shifting projected wall endpoints. This avoids the
 * vertical shearing caused by simply offsetting the horizon.
 */
static void draw_frame(color_t *pixels, int pitch) {
    const int stride = pitch / sizeof(color_t);

    const float cy = cosf(player.yaw);
    const float sy = sinf(player.yaw);

    const float cp = cosf(player.pitch);
    const float sp = sinf(player.pitch);

    /* Camera basis in world coordinates. */
    const float forward_x = cy * cp;
    const float forward_y = sy * cp;
    const float forward_z = sp;

    const float right_x = -sy;
    const float right_y = cy;

    const float up_x = -cy * sp;
    const float up_y = -sy * sp;
    const float up_z = cp;

    const float aspect = (float)SCREEN_WIDTH / SCREEN_HEIGHT;
    const float half_fov = CAMERA_PLANE_LENGTH;

    for (int x = 0; x < SCREEN_WIDTH; x++) {
        const float camera_x =
            2.0f * ((x + 0.5f) / SCREEN_WIDTH) - 1.0f;

        for (int y = 0; y < SCREEN_HEIGHT; y++) {
            const float camera_y =
                1.0f - 2.0f * ((y + 0.5f) / SCREEN_HEIGHT);

            /*
             * Construct an independent 3D ray for each pixel.
             * Horizontal and vertical camera coordinates are
             * projected through the same perspective focal length.
             */
            const float ray_x =
                forward_x +
                right_x * camera_x * half_fov * aspect +
                up_x * camera_y * half_fov;

            const float ray_y =
                forward_y +
                right_y * camera_x * half_fov * aspect +
                up_y * camera_y * half_fov;

            const float ray_z =
                forward_z +
                up_z * camera_y * half_fov;

            /*
             * Intersect the ray with the vertical wall planes.
             * Walls occupy the vertical interval [-1, 1].
             */
            const float inv_x = 1.0f / ray_x;
            const float inv_y = 1.0f / ray_y;

            const int cell_x = (int)player.position.x;
            const int cell_y = (int)player.position.y;

            const int step_x = ray_x > 0.0f ? 1 : -1;
            const int step_y = ray_y > 0.0f ? 1 : -1;

            float delta_x = fabsf(inv_x);
            float delta_y = fabsf(inv_y);

            float side_x = (ray_x > 0.0f
                ? cell_x + 1.0f - player.position.x
                : player.position.x - cell_x) * delta_x;

            float side_y = (ray_y > 0.0f
                ? cell_y + 1.0f - player.position.y
                : player.position.y - cell_y) * delta_y;

            int map_x = cell_x;
            int map_y = cell_y;

            float distance = 0.0f;
            bool hit = false;

            while (true) {
                if (side_x < side_y) {
                    distance = side_x;
                    side_x += delta_x;
                    map_x += step_x;
                } else {
                    distance = side_y;
                    side_y += delta_y;
                    map_y += step_y;
                }

                if (distance > MAX_RAY_DISTANCE ||
                    map_x < 0 || map_x >= SCENE_WIDTH ||
                    map_y < 0 || map_y >= SCENE_HEIGHT) {
                    break;
                }

                if (scene[map_x][map_y] != CELL_EMPTY) {
                    hit = true;
                    break;
                }
            }

            if (!hit)
                continue;

            /*
             * The ray parameter is not the perpendicular depth.
             * Use camera-space forward distance for perspective.
             */
            const float forward_distance =
                distance *
                (ray_x * forward_x +
                 ray_y * forward_y +
                 ray_z * forward_z);

            if (forward_distance <= 0.0001f)
                continue;

            /*
             * Transform the intersection into camera space.
             * The wall's vertical coordinate is evaluated using
             * the actual 3D ray direction.
             */
            const float wall_world_z = 0.0f;

            const float camera_vertical =
                (wall_world_z - 0.0f) * up_z;

            (void)camera_vertical;

            /*
             * Wall projection is computed per pixel using the
             * ray's vertical slope. This makes vertical camera
             * rotation a genuine change in viewing direction.
             */
            const float vertical_slope = ray_z /
                (ray_x * forward_x +
                 ray_y * forward_y);

            const float projected_z =
                vertical_slope * forward_distance;

            const float wall_half_height =
                WALL_HEIGHT_SCALE * 0.5f;

            if (fabsf(projected_z) > wall_half_height)
                continue;

            const float fog = expf(
                -powf(FOG_STRENGTH * forward_distance, 2.0f)
            );

            color_t color = lerp_color(
                FOG_COLOR,
                0x777777,
                fog
            );

            const float dx =
                (x - 0.5f * SCREEN_WIDTH) / SCREEN_HEIGHT;

            const float dy =
                (y - 0.5f * SCREEN_HEIGHT) / SCREEN_HEIGHT;

            const float vignette = expf(
                -powf(
                    VIGNETTE_STRENGTH * (dx * dx + dy * dy),
                    2.0f
                )
            );

            pixels[y * stride + x] = lerp_color(
                VIGNETTE_COLOR,
                color,
                vignette
            );
        }
    }
}

/************************
 *    INPUT HANDLING    *
 ************************/
static void handle_input(const float delta_time) {
    const bool *keys = SDL_GetKeyboardState(NULL);

    const fvec2_t direction = {
        cosf(player.yaw),
        sinf(player.yaw)
    };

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

    const float movement_length = sqrtf(
        movement.x * movement.x +
        movement.y * movement.y
    );

    if (movement_length > 0.0f) {
        movement.x /= movement_length;
        movement.y /= movement_length;
    }

    const fvec2_t new_position = {
        player.position.x + MOVEMENT_SPEED * movement.x * delta_time,
        player.position.y + MOVEMENT_SPEED * movement.y * delta_time
    };

    if (new_position.x >= 0.0f && new_position.x < SCENE_WIDTH) {
        const uint16_t new_cell_x = (uint16_t)new_position.x;

        if (scene[new_cell_x][player.cell.y] == CELL_EMPTY) {
            player.position.x = new_position.x;
            player.cell.x = new_cell_x;
        }
    }

    if (new_position.y >= 0.0f && new_position.y < SCENE_HEIGHT) {
        const uint16_t new_cell_y = (uint16_t)new_position.y;

        if (scene[player.cell.x][new_cell_y] == CELL_EMPTY) {
            player.position.y = new_position.y;
            player.cell.y = new_cell_y;
        }
    }

    float yaw_input = 0.0f;
    float pitch_input = 0.0f;

    if (keys[SDL_SCANCODE_LEFT])
        yaw_input -= 1.0f;

    if (keys[SDL_SCANCODE_RIGHT])
        yaw_input += 1.0f;

    if (keys[SDL_SCANCODE_UP])
        pitch_input += 1.0f;

    if (keys[SDL_SCANCODE_DOWN])
        pitch_input -= 1.0f;

    player.yaw = fmodf(
        player.yaw + ROTATION_SPEED * yaw_input * delta_time,
        2.0f * PI
    );

    if (player.yaw < 0.0f)
        player.yaw += 2.0f * PI;

    player.pitch = fminf(
        MAX_PITCH,
        fmaxf(
            -MAX_PITCH,
            player.pitch + ROTATION_SPEED * pitch_input * delta_time
        )
    );
}

/************************
 *       ENTRYPOINT     *
 ************************/
int main(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow(
        "Breakdown",
        SCREEN_WIDTH,
        SCREEN_HEIGHT,
        SDL_WINDOW_RESIZABLE
    );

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

    if (!SDL_SetRenderLogicalPresentation(
        renderer,
        SCREEN_WIDTH,
        SCREEN_HEIGHT,
        SDL_LOGICAL_PRESENTATION_LETTERBOX
    )) {
        SDL_Log("SDL_SetRenderLogicalPresentation: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_Texture *texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_BGRX32,
        SDL_TEXTUREACCESS_STREAMING,
        SCREEN_WIDTH,
        SCREEN_HEIGHT
    );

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

    const double frequency = SDL_GetPerformanceFrequency();
    Uint64 previous_time = SDL_GetPerformanceCounter();

    while (true) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                SDL_DestroyTexture(texture);
                SDL_DestroyRenderer(renderer);
                SDL_DestroyWindow(window);
                SDL_Quit();
                return 0;
            }
        }

        if (!SDL_LockTexture(texture, NULL, &pixels, &pitch)) {
            SDL_Log("SDL_LockTexture: %s\n", SDL_GetError());
            previous_time = SDL_GetPerformanceCounter();
            continue;
        }

        memset(pixels, 0, (size_t)pitch * SCREEN_HEIGHT);

        draw_frame((color_t *)pixels, pitch);

        SDL_UnlockTexture(texture);

        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);

        const Uint64 current_time = SDL_GetPerformanceCounter();

        const double delta_time = fmin(
            0.05,
            (double)(current_time - previous_time) / frequency
        );

        previous_time = current_time;

#ifndef DNDEBUG
        const double fps = 1.0 / delta_time;

        char title[128];

        SDL_snprintf(
            title,
            sizeof(title),
            "Breakdown | FPS %.02f | %.03fms",
            fps,
            delta_time * 1000.0
        );

        SDL_SetWindowTitle(window, title);
#endif

        handle_input((float)delta_time);
    }

    return 0;
}
