#define  SOKOL_IMPL
#include "sokol/sokol_app.h"
#include "sokol/sokol_log.h"
#include "sokol/sokol_gfx.h"
#include "sokol/sokol_glue.h"

#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240

void init_cb(void) {
  sg_setup(&(sg_desc){
    .environment = sglue_environment(),
    .logger.func = slog_func,
  });
}

void frame_cb(void) {
  sg_pass pass = {
    .swapchain = sglue_swapchain(),
  };

  sg_begin_pass(&pass);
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
