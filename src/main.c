#define SOKOL_IMPL
#include "sokol/sokol_app.h"
#include "sokol/sokol_gfx.h"
#include "sokol/sokol_glue.h"
#include "sokol/sokol_letterbox.h"
#include "sokol/sokol_log.h"

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240

static struct {
  sg_bindings bindings;
  sg_pipeline pipeline;
  float       aspect_ratio;
} state;

void init_cb(void) {
  sg_setup(&(sg_desc){
    .environment = sglue_environment(),
    .logger.func = slog_func,
  });

  state.aspect_ratio = (float)SCREEN_WIDTH/SCREEN_HEIGHT;
}

void frame_cb(void) {
  slbx_viewport viewport = slbx_letterbox(sapp_width(), sapp_height(),
    &(slbx_letterbox_desc){ .anchor = SLBX_ANCHOR_CENTER, .content_aspect_ratio = state.aspect_ratio });

  sg_begin_pass(&(sg_pass){
    .swapchain = sglue_swapchain(),
    .action = {
      .colors[0] = {
        .load_action = SG_LOADACTION_CLEAR,
        .clear_value = {0.0f, 0.0f, 0.0f, 1.0f},
      },
    },
  });

  double delta_time = sapp_frame_duration();

  char title[128];
  snprintf(title, sizeof(title), "Breakdown %.3fms", 1000.0f*delta_time);
  sapp_set_window_title(title);

  sg_apply_viewport(viewport.x, viewport.y, viewport.width, viewport.height, true);
  // rendering.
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
    .logger.func = slog_func,
    .init_cb     = init_cb,
    .frame_cb    = frame_cb,
    .cleanup_cb  = cleanup_cb,
    .event_cb    = event_cb,
  };
}
