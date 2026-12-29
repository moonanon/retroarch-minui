/* Sizes and positions, worked out from the screen. The design is drawn for 640x480. */

#define MINUI_BASE_WIDTH  640.0f
#define MINUI_BASE_HEIGHT 480.0f
#define MINUI_MIN_SCALE   0.1f

#define MINUI_MARGIN      20.0f
#define MINUI_BAR_HEIGHT  60.0f /* the title at the top and the hints at the bottom */
#define MINUI_ROW_HEIGHT  40.0f

#define MINUI_BATTERY_WIDTH  34.0f
#define MINUI_BATTERY_HEIGHT 20.0f

/* RetroArch's on-screen keyboard. */
#define MINUI_KEY_COLUMNS 11
#define MINUI_KEY_ROWS    4

static int minui_px(const minui_handle_t *minui, float size)
{
   return (int)(size * minui->scale + 0.5f);
}

static void minui_layout(minui_handle_t *minui,
      unsigned width, unsigned height, float menu_scale_factor)
{
   minui_layout_t *layout = &minui->layout;
   float scale_x          = (float)width  / MINUI_BASE_WIDTH;
   float scale_y          = (float)height / MINUI_BASE_HEIGHT;
   float scale            = (scale_x < scale_y ? scale_x : scale_y) * menu_scale_factor;
   int list_height, keys_top;

   minui->width  = width;
   minui->height = height;
   minui->scale  = (scale < MINUI_MIN_SCALE) ? MINUI_MIN_SCALE : scale;

   layout->margin          = minui_px(minui, MINUI_MARGIN);
   layout->title_y         = layout->margin;
   layout->title_height    = minui_px(minui, MINUI_BAR_HEIGHT);
   layout->title_padding   = minui_px(minui, 24.0f);
   layout->arrow_width     = minui_px(minui, 12.0f);
   layout->arrow_height    = minui_px(minui, 20.0f);
   layout->arrow_gap       = minui_px(minui, 14.0f);
   layout->list_y          = layout->title_y + layout->title_height;
   layout->row_height      = minui_px(minui, MINUI_ROW_HEIGHT);
   layout->row_padding     = minui_px(minui, 12.0f);
   layout->value_gap       = minui_px(minui, 20.0f);
   layout->dot             = minui_px(minui, 12.0f);

   layout->status_padding  = minui_px(minui, 18.0f);
   layout->status_gap      = minui_px(minui, 12.0f);
   layout->battery_width   = minui_px(minui, MINUI_BATTERY_WIDTH);
   layout->battery_height  = minui_px(minui, MINUI_BATTERY_HEIGHT);

   layout->hints_y         = (int)height - layout->margin - layout->title_height;
   layout->button          = layout->row_height;
   layout->button_padding  = (layout->title_height - layout->button) / 2;
   layout->button_gap      = minui_px(minui, 10.0f);
   layout->hint_gap        = minui_px(minui, 20.0f);

   layout->message_y       = layout->list_y + minui_px(minui, 50.0f);
   layout->message_margin  = minui_px(minui, 60.0f);
   layout->message_padding = minui_px(minui, 35.0f);

   layout->field_y         = layout->list_y + minui_px(minui, 16.0f);
   layout->field_height    = minui_px(minui, 50.0f);
   layout->field_padding   = minui_px(minui, 20.0f);
   layout->cursor_width    = minui_px(minui, 2.0f);
   layout->cursor_height   = minui_px(minui, 28.0f);
   if (layout->cursor_width < 1)
      layout->cursor_width = 1;

   /* The keys are in the middle of what the field and the hints leave, closer together if they have to be. */
   keys_top                = layout->field_y + layout->field_height;
   layout->key_width       = minui_px(minui, 55.0f);
   layout->key_height      = minui_px(minui, 56.0f);
   if (layout->key_width > (int)width / MINUI_KEY_COLUMNS)
      layout->key_width    = (int)width / MINUI_KEY_COLUMNS;
   if (layout->key_height > (layout->hints_y - keys_top) / MINUI_KEY_ROWS)
      layout->key_height   = (layout->hints_y - keys_top) / MINUI_KEY_ROWS;
   if (layout->key_height < 1)
      layout->key_height   = 1;
   if (layout->key_width < 1)
      layout->key_width    = 1;
   layout->key             = minui_px(minui, 52.0f);
   if (layout->key > layout->key_height)
      layout->key          = layout->key_height;
   layout->keys_x          = ((int)width - MINUI_KEY_COLUMNS * layout->key_width) / 2;
   layout->keys_y          = (keys_top + layout->hints_y - MINUI_KEY_ROWS * layout->key_height) / 2;

   layout->font_size[MINUI_TEXT_TITLE]       = minui_px(minui, 32.0f);
   layout->font_size[MINUI_TEXT_ROW]         = minui_px(minui, 25.0f);
   layout->font_size[MINUI_TEXT_VALUE]       = minui_px(minui, 21.0f);
   layout->font_size[MINUI_TEXT_DESCRIPTION] = minui_px(minui, 18.0f);

   /* Rounding must not cost a row, so a few pixels too many are allowed. */
   list_height  = layout->hints_y - layout->list_y;
   list_height += layout->row_height / 8;
   layout->rows = (list_height > 2 * layout->row_height)
         ? (unsigned)(list_height / layout->row_height) : 2;
}
