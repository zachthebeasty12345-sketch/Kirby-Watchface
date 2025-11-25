#include <pebble.h>

// ============================================================================
// CONSTANTS & CONFIGURATION
// ============================================================================

// Animation timing constants (milliseconds)
#define ANIM_ANTICIPATION_DURATION 1000
#define ANIM_INHALE_FRAME_DURATION 500
#define ANIM_INHALE_TOTAL_DURATION 1500
#define ANIM_SUCTION_DURATION 1000
#define ANIM_SWALLOW_DURATION 300
#define ANIM_EXHALE_DURATION 700
#define ANIM_SETTLE_DURATION 500
#define ANIM_TOTAL_DURATION 5000

// Position constants (Kirby on LEFT, Time on RIGHT)
#define KIRBY_X 10
#define KIRBY_Y 20
#define KIRBY_WIDTH 40
#define KIRBY_HEIGHT 40
#define KIRBY_MOUTH_X 50  // Right edge of Kirby (facing right)
#define KIRBY_MOUTH_Y 40

#define TIME_HOURS_X 85
#define TIME_HOURS_Y 25
#define TIME_MINS_X 85
#define TIME_MINS_Y 53
#define TIME_WIDTH 55
#define TIME_HEIGHT 32

#define DATE_BOX_Y 130
#define DATE_BOX_HEIGHT 35
#define DATE_BOX_MARGIN 7

// ============================================================================
// TYPE DEFINITIONS
// ============================================================================

typedef enum {
  ANIM_STATE_IDLE,
  ANIM_STATE_ANTICIPATION,
  ANIM_STATE_INHALE_1,
  ANIM_STATE_INHALE_2,
  ANIM_STATE_INHALE_3,
  ANIM_STATE_SUCTION,
  ANIM_STATE_SWALLOW,
  ANIM_STATE_EXHALE,
  ANIM_STATE_SETTLE
} AnimationState;

// ============================================================================
// GLOBAL VARIABLES
// ============================================================================

// Window and layers
static Window *s_main_window;
static Layer *s_canvas_layer;
static TextLayer *s_time_hour_layer;
static TextLayer *s_time_minute_layer;
static TextLayer *s_date_layer;
static TextLayer *s_steps_layer;
static BitmapLayer *s_kirby_layer;
static Layer *s_date_box_layer;

// Kirby sprites
static GBitmap *s_kirby_idle;
static GBitmap *s_kirby_inhale1;
static GBitmap *s_kirby_inhale2;
static GBitmap *s_kirby_inhale3;
static GBitmap *s_kirby_bulge;
static GBitmap *s_kirby_exhale;

// Animation state
static AnimationState s_anim_state = ANIM_STATE_IDLE;
static AppTimer *s_animation_timer = NULL;
static PropertyAnimation *s_digit_animation = NULL;

// Time buffers
static char s_hour_buffer[3];
static char s_minute_buffer[3];
static char s_date_buffer[16];
static char s_steps_buffer[32];

// Animation tracking
static bool s_animating_hour = false;
static bool s_animating_minute = false;
static char s_old_hour[3];
static char s_old_minute[3];

// ============================================================================
// SPRITE MANAGEMENT
// ============================================================================

static void load_sprites(void) {
  s_kirby_idle = gbitmap_create_with_resource(RESOURCE_ID_KIRBY_IDLE);
  s_kirby_inhale1 = gbitmap_create_with_resource(RESOURCE_ID_KIRBY_INHALE1);
  s_kirby_inhale2 = gbitmap_create_with_resource(RESOURCE_ID_KIRBY_INHALE2);
  s_kirby_inhale3 = gbitmap_create_with_resource(RESOURCE_ID_KIRBY_INHALE3);
  s_kirby_bulge = gbitmap_create_with_resource(RESOURCE_ID_KIRBY_BULGE);
  s_kirby_exhale = gbitmap_create_with_resource(RESOURCE_ID_KIRBY_EXHALE);
}

static void unload_sprites(void) {
  gbitmap_destroy(s_kirby_idle);
  gbitmap_destroy(s_kirby_inhale1);
  gbitmap_destroy(s_kirby_inhale2);
  gbitmap_destroy(s_kirby_inhale3);
  gbitmap_destroy(s_kirby_bulge);
  gbitmap_destroy(s_kirby_exhale);
}

static void set_kirby_sprite(GBitmap *sprite) {
  bitmap_layer_set_bitmap(s_kirby_layer, sprite);
  layer_mark_dirty(bitmap_layer_get_layer(s_kirby_layer));
}

// ============================================================================
// HEALTH SERVICE (STEP COUNTER)
// ============================================================================

static void update_step_count(void) {
  HealthMetric metric = HealthMetricStepCount;
  time_t start = time_start_of_today();
  time_t end = time(NULL);

  HealthServiceAccessibilityMask mask =
    health_service_metric_accessible(metric, start, end);

  if(mask & HealthServiceAccessibilityMaskAvailable) {
    int steps = (int)health_service_sum_today(metric);

    // Format with commas for readability
    if (steps >= 10000) {
      snprintf(s_steps_buffer, sizeof(s_steps_buffer), "STEPS: %d,%03d",
               steps / 1000, steps % 1000);
    } else if (steps >= 1000) {
      snprintf(s_steps_buffer, sizeof(s_steps_buffer), "STEPS: %d,%03d",
               steps / 1000, steps % 1000);
    } else {
      snprintf(s_steps_buffer, sizeof(s_steps_buffer), "STEPS: %d", steps);
    }

    text_layer_set_text(s_steps_layer, s_steps_buffer);
  } else {
    text_layer_set_text(s_steps_layer, "STEPS: --");
  }
}

static void health_handler(HealthEventType event, void *context) {
  if (event == HealthEventSignificantUpdate ||
      event == HealthEventMovementUpdate) {
    update_step_count();
  }
}

// ============================================================================
// DATE BOX DRAWING
// ============================================================================

static void date_box_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // Draw white fill
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Draw black border (2px thick)
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_rect(ctx, bounds);
}

// ============================================================================
// ANIMATION STATE MACHINE
// ============================================================================

static void animation_timer_callback(void *context);

static void schedule_next_state(AnimationState next_state, uint32_t delay_ms) {
  s_anim_state = next_state;
  s_animation_timer = app_timer_register(delay_ms, animation_timer_callback, NULL);
}

static void complete_animation(void) {
  s_anim_state = ANIM_STATE_IDLE;
  s_animating_hour = false;
  s_animating_minute = false;

  // Ensure Kirby is in idle state
  set_kirby_sprite(s_kirby_idle);

  // Make sure time layers are visible and at correct position
  layer_set_hidden(text_layer_get_layer(s_time_hour_layer), false);
  layer_set_hidden(text_layer_get_layer(s_time_minute_layer), false);

  // Reset positions
  layer_set_frame(text_layer_get_layer(s_time_hour_layer),
                  GRect(TIME_HOURS_X, TIME_HOURS_Y, TIME_WIDTH, TIME_HEIGHT));
  layer_set_frame(text_layer_get_layer(s_time_minute_layer),
                  GRect(TIME_MINS_X, TIME_MINS_Y, TIME_WIDTH, TIME_HEIGHT));
}

static void start_suction_animation(void) {
  // Animate the changing digit(s) toward Kirby's mouth
  TextLayer *target_layer = s_animating_minute ? s_time_minute_layer : s_time_hour_layer;

  GRect from_frame = layer_get_frame(text_layer_get_layer(target_layer));
  GRect to_frame = GRect(KIRBY_MOUTH_X - 10, KIRBY_MOUTH_Y - 10, 20, 20);

  if (s_digit_animation) {
    property_animation_destroy(s_digit_animation);
  }

  s_digit_animation = property_animation_create_layer_frame(
    text_layer_get_layer(target_layer),
    &from_frame,
    &to_frame
  );

  animation_set_duration((Animation*)s_digit_animation, ANIM_SUCTION_DURATION);
  animation_set_curve((Animation*)s_digit_animation, AnimationCurveEaseIn);
  animation_schedule((Animation*)s_digit_animation);
}

static void start_exhale_animation(void) {
  // Animate the new digit from Kirby's mouth to final position
  TextLayer *target_layer = s_animating_minute ? s_time_minute_layer : s_time_hour_layer;
  int target_y = s_animating_minute ? TIME_MINS_Y : TIME_HOURS_Y;

  GRect from_frame = GRect(KIRBY_MOUTH_X, KIRBY_MOUTH_Y - 10, TIME_WIDTH, TIME_HEIGHT);
  GRect to_frame = GRect(TIME_HOURS_X, target_y, TIME_WIDTH, TIME_HEIGHT);

  if (s_digit_animation) {
    property_animation_destroy(s_digit_animation);
  }

  s_digit_animation = property_animation_create_layer_frame(
    text_layer_get_layer(target_layer),
    &from_frame,
    &to_frame
  );

  animation_set_duration((Animation*)s_digit_animation, ANIM_EXHALE_DURATION);
  animation_set_curve((Animation*)s_digit_animation, AnimationCurveEaseOut);
  animation_schedule((Animation*)s_digit_animation);

  // Update the text to the new value during exhale
  if (s_animating_minute) {
    text_layer_set_text(s_time_minute_layer, s_minute_buffer);
  } else {
    text_layer_set_text(s_time_hour_layer, s_hour_buffer);
  }

  // Make sure the layer is visible
  layer_set_hidden(text_layer_get_layer(target_layer), false);
}

static void animation_timer_callback(void *context) {
  switch (s_anim_state) {
    case ANIM_STATE_ANTICIPATION:
      // Kirby waits (already in idle state)
      set_kirby_sprite(s_kirby_idle);
      schedule_next_state(ANIM_STATE_INHALE_1, ANIM_ANTICIPATION_DURATION);
      break;

    case ANIM_STATE_INHALE_1:
      set_kirby_sprite(s_kirby_inhale1);
      schedule_next_state(ANIM_STATE_INHALE_2, ANIM_INHALE_FRAME_DURATION);
      break;

    case ANIM_STATE_INHALE_2:
      set_kirby_sprite(s_kirby_inhale2);
      schedule_next_state(ANIM_STATE_INHALE_3, ANIM_INHALE_FRAME_DURATION);
      break;

    case ANIM_STATE_INHALE_3:
      set_kirby_sprite(s_kirby_inhale3);
      schedule_next_state(ANIM_STATE_SUCTION, ANIM_INHALE_FRAME_DURATION);
      break;

    case ANIM_STATE_SUCTION:
      // Start digit suction animation
      set_kirby_sprite(s_kirby_inhale3); // Hold inhale pose
      start_suction_animation();
      schedule_next_state(ANIM_STATE_SWALLOW, ANIM_SUCTION_DURATION);
      break;

    case ANIM_STATE_SWALLOW:
      // Digit disappears, Kirby's cheeks bulge
      set_kirby_sprite(s_kirby_bulge);

      // Hide the old digit
      if (s_animating_minute) {
        layer_set_hidden(text_layer_get_layer(s_time_minute_layer), true);
      } else {
        layer_set_hidden(text_layer_get_layer(s_time_hour_layer), true);
      }

      schedule_next_state(ANIM_STATE_EXHALE, ANIM_SWALLOW_DURATION);
      break;

    case ANIM_STATE_EXHALE:
      // Shoot out new digit
      set_kirby_sprite(s_kirby_exhale);
      start_exhale_animation();
      schedule_next_state(ANIM_STATE_SETTLE, ANIM_EXHALE_DURATION);
      break;

    case ANIM_STATE_SETTLE:
      // Return to idle, animation complete
      complete_animation();
      break;

    default:
      complete_animation();
      break;
  }
}

static void trigger_animation(void) {
  // Don't start a new animation if one is already running
  if (s_anim_state != ANIM_STATE_IDLE) {
    return;
  }

  // Start the animation sequence
  s_anim_state = ANIM_STATE_ANTICIPATION;
  s_animation_timer = app_timer_register(1, animation_timer_callback, NULL);
}

// ============================================================================
// TIME UPDATE HANDLER
// ============================================================================

static void update_time(void) {
  // Get current time
  time_t temp = time(NULL);
  struct tm *tick_time = localtime(&temp);

  // Store old values
  strncpy(s_old_hour, s_hour_buffer, sizeof(s_old_hour));
  strncpy(s_old_minute, s_minute_buffer, sizeof(s_old_minute));

  // Format new time
  strftime(s_hour_buffer, sizeof(s_hour_buffer),
           clock_is_24h_style() ? "%H" : "%I", tick_time);
  strftime(s_minute_buffer, sizeof(s_minute_buffer), "%M", tick_time);

  // Check what changed
  s_animating_hour = (strcmp(s_old_hour, s_hour_buffer) != 0);
  s_animating_minute = (strcmp(s_old_minute, s_minute_buffer) != 0);

  // If this is the first update, just set the time without animation
  if (s_old_hour[0] == '\0') {
    text_layer_set_text(s_time_hour_layer, s_hour_buffer);
    text_layer_set_text(s_time_minute_layer, s_minute_buffer);
    s_animating_hour = false;
    s_animating_minute = false;
  } else if (s_animating_minute || s_animating_hour) {
    // Trigger animation for the change
    // Prioritize minute changes (most common)
    if (s_animating_minute) {
      s_animating_hour = false; // Animate minute only for simplicity
    }
    trigger_animation();
  }

  // Update date
  strftime(s_date_buffer, sizeof(s_date_buffer), "%a %m/%d", tick_time);
  text_layer_set_text(s_date_layer, s_date_buffer);
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time();

  // Update step count every 5 minutes
  if (tick_time->tm_min % 5 == 0) {
    update_step_count();
  }
}

// ============================================================================
// WINDOW MANAGEMENT
// ============================================================================

static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Load sprites
  load_sprites();

  // Create Kirby sprite layer (LEFT side, facing RIGHT)
  s_kirby_layer = bitmap_layer_create(GRect(KIRBY_X, KIRBY_Y, KIRBY_WIDTH, KIRBY_HEIGHT));
  bitmap_layer_set_bitmap(s_kirby_layer, s_kirby_idle);
  bitmap_layer_set_compositing_mode(s_kirby_layer, GCompOpSet);
  layer_add_child(window_layer, bitmap_layer_get_layer(s_kirby_layer));

  // Create time hour layer (RIGHT side, upper)
  s_time_hour_layer = text_layer_create(GRect(TIME_HOURS_X, TIME_HOURS_Y, TIME_WIDTH, TIME_HEIGHT));
  text_layer_set_background_color(s_time_hour_layer, GColorWhite);
  text_layer_set_text_color(s_time_hour_layer, GColorBlack);
  text_layer_set_font(s_time_hour_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
  text_layer_set_text_alignment(s_time_hour_layer, GTextAlignmentRight);
  layer_add_child(window_layer, text_layer_get_layer(s_time_hour_layer));

  // Create time minute layer (RIGHT side, lower)
  s_time_minute_layer = text_layer_create(GRect(TIME_MINS_X, TIME_MINS_Y, TIME_WIDTH, TIME_HEIGHT));
  text_layer_set_background_color(s_time_minute_layer, GColorWhite);
  text_layer_set_text_color(s_time_minute_layer, GColorBlack);
  text_layer_set_font(s_time_minute_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
  text_layer_set_text_alignment(s_time_minute_layer, GTextAlignmentRight);
  layer_add_child(window_layer, text_layer_get_layer(s_time_minute_layer));

  // Create date box layer (bottom)
  s_date_box_layer = layer_create(GRect(DATE_BOX_MARGIN, DATE_BOX_Y,
                                        bounds.size.w - (DATE_BOX_MARGIN * 2),
                                        DATE_BOX_HEIGHT));
  layer_set_update_proc(s_date_box_layer, date_box_update_proc);
  layer_add_child(window_layer, s_date_box_layer);

  // Create date text layer
  s_date_layer = text_layer_create(GRect(DATE_BOX_MARGIN + 5, DATE_BOX_Y + 3, 70, 20));
  text_layer_set_background_color(s_date_layer, GColorClear);
  text_layer_set_text_color(s_date_layer, GColorBlack);
  text_layer_set_font(s_date_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_alignment(s_date_layer, GTextAlignmentLeft);
  layer_add_child(window_layer, text_layer_get_layer(s_date_layer));

  // Create step counter text layer
  s_steps_layer = text_layer_create(GRect(DATE_BOX_MARGIN + 5, DATE_BOX_Y + 17, 120, 20));
  text_layer_set_background_color(s_steps_layer, GColorClear);
  text_layer_set_text_color(s_steps_layer, GColorBlack);
  text_layer_set_font(s_steps_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
  text_layer_set_text_alignment(s_steps_layer, GTextAlignmentLeft);
  layer_add_child(window_layer, text_layer_get_layer(s_steps_layer));

  // Initialize time display
  s_old_hour[0] = '\0'; // Mark as uninitialized
  update_time();
  update_step_count();
}

static void main_window_unload(Window *window) {
  // Destroy layers
  text_layer_destroy(s_time_hour_layer);
  text_layer_destroy(s_time_minute_layer);
  text_layer_destroy(s_date_layer);
  text_layer_destroy(s_steps_layer);
  bitmap_layer_destroy(s_kirby_layer);
  layer_destroy(s_date_box_layer);

  // Cancel any pending timers
  if (s_animation_timer) {
    app_timer_cancel(s_animation_timer);
  }

  // Destroy any pending animations
  if (s_digit_animation) {
    property_animation_destroy(s_digit_animation);
  }

  // Unload sprites
  unload_sprites();
}

// ============================================================================
// INITIALIZATION & MAIN
// ============================================================================

static void init(void) {
  // Create main window
  s_main_window = window_create();
  window_set_background_color(s_main_window, GColorWhite);
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = main_window_load,
    .unload = main_window_unload,
  });
  window_stack_push(s_main_window, true);

  // Register with TickTimerService
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);

  // Subscribe to health service
  #if defined(PBL_HEALTH)
  health_service_events_subscribe(health_handler, NULL);
  #endif
}

static void deinit(void) {
  // Unsubscribe from services
  tick_timer_service_unsubscribe();
  #if defined(PBL_HEALTH)
  health_service_events_unsubscribe();
  #endif

  // Destroy window
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
