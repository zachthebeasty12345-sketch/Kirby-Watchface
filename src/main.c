#include <pebble.h>

// ============================================================================
// GLOBAL VARIABLES
// ============================================================================

// Window and layers
static Window *s_main_window;
static BitmapLayer *s_background_layer;
static TextLayer *s_time_layer;

// Background image
static GBitmap *s_background_image;

// Time buffer
static char s_time_buffer[8];

// ============================================================================
// TIME UPDATE HANDLER
// ============================================================================

static void update_time(void) {
  // Get current time
  time_t temp = time(NULL);
  struct tm *tick_time = localtime(&temp);

  // Format time as HH:MM (24-hour) or HH:MM (12-hour)
  if (clock_is_24h_style()) {
    strftime(s_time_buffer, sizeof(s_time_buffer), "%H:%M", tick_time);
  } else {
    strftime(s_time_buffer, sizeof(s_time_buffer), "%I:%M", tick_time);
  }

  // Update the text layer
  text_layer_set_text(s_time_layer, s_time_buffer);
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time();
}

// ============================================================================
// WINDOW MANAGEMENT
// ============================================================================

static void main_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Load background image
  s_background_image = gbitmap_create_with_resource(RESOURCE_ID_BACKGROUND);

  // Create background layer (full screen 144x168)
  s_background_layer = bitmap_layer_create(bounds);
  bitmap_layer_set_bitmap(s_background_layer, s_background_image);
  bitmap_layer_set_compositing_mode(s_background_layer, GCompOpSet);
  layer_add_child(window_layer, bitmap_layer_get_layer(s_background_layer));

  // Create time layer (bottom right corner, replacing lives counter)
  // Position: Bottom right area where "×06" appears in the original image
  // Approximate position: x: 100-140, y: 148-165
  s_time_layer = text_layer_create(GRect(95, 150, 45, 16));
  text_layer_set_background_color(s_time_layer, GColorClear);
  text_layer_set_text_color(s_time_layer, GColorBlack);

  // Use a Game Boy-style font (monospace, small)
  // GOTHIC_14 is close to Game Boy text size
  text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_time_layer, GTextAlignmentCenter);

  layer_add_child(window_layer, text_layer_get_layer(s_time_layer));

  // Initialize time display
  update_time();
}

static void main_window_unload(Window *window) {
  // Destroy layers
  text_layer_destroy(s_time_layer);
  bitmap_layer_destroy(s_background_layer);

  // Destroy background image
  gbitmap_destroy(s_background_image);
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

  // Register with TickTimerService for minute updates
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
}

static void deinit(void) {
  // Unsubscribe from services
  tick_timer_service_unsubscribe();

  // Destroy window
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
