/* The top of the screen: the title, and the clock and battery. */

static void minui_title_update(minui_handle_t *minui)
{
   minui->title[0] = '\0';

   if (minui->depth == 1 && minui_tab_playlist(minui))
   {
      minui_tab_name(minui, minui->title, sizeof(minui->title));
      menu_entries_search_append_terms_string(
            minui->title, sizeof(minui->title));
   }
   else
      menu_entries_get_title(minui->title, sizeof(minui->title));
}

/* Arrows beside the title mean that left and right switch tabs. */
static bool minui_title_has_arrows(const minui_handle_t *minui)
{
   return minui->depth == 1 && minui_tab_total(minui) > 1;
}

static void minui_title_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      const char *title, bool has_arrows, int max_width)
{
   int width;
   const minui_theme_t *theme   = &minui->theme;
   const minui_layout_t *layout = &minui->layout;
   int side                     = layout->title_padding
         + (has_arrows ? layout->arrow_width + layout->arrow_gap : 0);
   int text_max                 = max_width - 2 * side;
   int middle                   = layout->title_y + layout->title_height / 2;
   int arrow_y                  = middle - layout->arrow_height / 2;
   font_data_t *font;

   if (string_is_empty(title) || text_max < 1)
      return;
   if (!(font = minui_text_font(minui, MINUI_TEXT_TITLE, title, &width)))
      return;
   if (text_max > width)
      text_max = width;

   minui_pill_draw(minui, canvas, MINUI_SHAPE_TITLE_END,
         layout->margin, layout->title_y, text_max + 2 * side,
         layout->title_height, theme->panel);
   if (has_arrows)
   {
      minui_shape_draw(minui, canvas, MINUI_SHAPE_ARROW_LEFT,
            layout->margin + layout->title_padding, arrow_y,
            layout->arrow_width, layout->arrow_height, theme->text_dim);
      minui_shape_draw(minui, canvas, MINUI_SHAPE_ARROW_RIGHT,
            layout->margin + side + text_max + layout->arrow_gap, arrow_y,
            layout->arrow_width, layout->arrow_height, theme->text_dim);
   }
   minui_text_draw(canvas, font, title, width,
         layout->margin + side, middle, text_max, theme->text, true);
}

static void minui_battery_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      const gfx_display_ctx_powerstate_t *power, int x, int y)
{
   const minui_theme_t *theme   = &minui->theme;
   const minui_layout_t *layout = &minui->layout;

   minui_shape_draw(minui, canvas, MINUI_SHAPE_BATTERY, x, y,
         layout->battery_width, layout->battery_height, theme->text);

   if (power->charging)
   {
      /* In the middle of the outline, which the pole is not part of. */
      int size = layout->battery_height;
      minui_shape_draw(minui, canvas, MINUI_SHAPE_BOLT,
            x + (layout->battery_width + minui_px(minui, 2.0f) - size) / 2, y,
            size, size, theme->text);
   }
   else
   {
      int inset   = minui_px(minui, 4.0f);
      int full    = layout->battery_width - minui_px(minui, 6.0f) - inset;
      int percent = (power->percent > 100) ? 100 : (int)power->percent;
      int level   = (full * percent + 50) / 100;

      if (level < 1 && percent > 0)
         level = 1;
      minui_quad_draw(canvas, x + layout->battery_width - inset - level, y + inset,
            level, layout->battery_height - 2 * inset, theme->text, NULL);
   }
}

/* Returns how much of the width is left for the title. */
static int minui_status_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      const video_frame_info_t *video_info)
{
   char clock[256];
   gfx_display_ctx_powerstate_t power;
   int clock_width              = 0;
   int width                    = 0;
   const minui_layout_t *layout = &minui->layout;
   int right                    = (int)canvas->width - layout->margin;
   int middle                   = layout->title_y + layout->title_height / 2;
   font_data_t *font            = NULL;

   memset(&power, 0, sizeof(power));
   clock[0] = '\0';

   if (video_info->battery_level_enable)
   {
      char percent[12];
      menu_display_powerstate(&power, percent, sizeof(percent));
      if (power.battery_enabled)
         width = layout->battery_width;
   }

   if (video_info->timedate_enable)
   {
      gfx_display_ctx_datetime_t datetime;
      settings_t *settings    = config_get_ptr();
      datetime.time_mode      = settings->uints.menu_timedate_style;
      datetime.date_separator = settings->uints.menu_timedate_date_separator;
      menu_display_timedate(&datetime, clock, sizeof(clock));
      if ((font = minui_text_font(minui, MINUI_TEXT_ROW, clock, &clock_width))
            && clock_width > 0)
         width += clock_width + (width ? layout->status_gap : 0);
   }

   if (width == 0)
      return right - layout->margin;

   width += 2 * layout->status_padding;
   minui_pill_draw(minui, canvas, MINUI_SHAPE_TITLE_END,
         right - width, layout->title_y, width, layout->title_height,
         minui->theme.panel);
   if (font && clock_width > 0)
      minui_text_draw(canvas, font, clock, clock_width,
            right - width + layout->status_padding, middle, clock_width,
            minui->theme.text, false);
   if (power.battery_enabled)
      minui_battery_draw(minui, canvas, &power,
            right - layout->status_padding - layout->battery_width,
            middle - layout->battery_height / 2);

   return right - layout->margin - width - layout->status_gap;
}
