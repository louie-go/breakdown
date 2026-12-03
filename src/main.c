#define  SOKOL_IMPL
#include "sokol/sokol_app.h"
#include "sokol/sokol_log.h"
#include "sokol/sokol_gfx.h"
#include "sokol/sokol_glue.h"
#include "sokol/sokol_letterbox.h"

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240

static float ASPECT_RATIO;

void init_cb(void) {
  sg_setup(&(sg_desc){
    .environment = sglue_environment(),
    .logger.func = slog_func,
  });

  ASPECT_RATIO = (float)SCREEN_WIDTH/SCREEN_HEIGHT;
}

void frame_cb(void) {
  slbx_viewport viewport = slbx_letterbox(sapp_width(), sapp_height(),
    &(slbx_letterbox_desc){ .content_aspect_ratio = ASPECT_RATIO, .anchor = SLBX_ANCHOR_CENTER });

  sg_pass pass = {
    .action = {
      .colors[0] = {
        .load_action = SG_LOADACTION_CLEAR,
        .clear_value = {0, 0, 0, 1},
      },
    },
    .swapchain = sglue_swapchain(),
  };

  sg_begin_pass(&pass);
  sg_apply_viewport(
    viewport.x, viewport.y, viewport.width, viewport.height, true);
  sg_end_pass();
  sg_commit();
}

void cleanup_cb(void) {
  sg_shutdown();
}

void event_cb(const sapp_event *) {
}

sapp_desc sokol_main(int, char **) {
  return (sapp_desc){
    .width       = SCREEN_WIDTH,
    .height      = SCREEN_HEIGHT,
    .fullscreen  = true,
    .logger.func = slog_func,
    .init_cb     = init_cb,
    .frame_cb    = frame_cb,
    .cleanup_cb  = cleanup_cb,
    .event_cb    = event_cb,
  };
}
