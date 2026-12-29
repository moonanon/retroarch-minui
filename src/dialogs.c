/* What takes the place of the list: messages and the on-screen keyboard. */

#define MINUI_MESSAGE_LINES 24

typedef struct
{
   const char *text;
   size_t len;
} minui_line_t;

/* Called by RetroArch before every render while there is a message. */
static void minui_message_set(void *data, const char *message)
{
   minui_handle_t *minui = (minui_handle_t*)data;

   if (!minui || string_is_empty(message))
      return;
   if (!string_is_equal(minui->message, message))
      strlcpy(minui->message, message, sizeof(minui->message));
   minui->message_is_current = true;
}

static void minui_message_update(minui_handle_t *minui)
{
   if (!minui->message_is_current)
      minui->message[0] = '\0';
   minui->message_is_current = false;
}

/* Splits a text into lines: at spaces, or anywhere in a script without them. Returns how many
 * there are, which can be more than there is room for in lines. */
static unsigned minui_text_wrap(font_data_t *font, const char *str,
      int max_width, minui_line_t *lines, unsigned max_lines)
{
   unsigned count   = 0;
   unsigned used    = 0; /* without empty lines at the end */
   const char *next = str;

   while (*next)
   {
      const char *start = next;
      const char *pos   = next;
      const char *gap   = NULL; /* the last place to split at */
      const char *end;
      int width         = 0;

      while (*pos && *pos != '\n')
      {
         const char *after = pos;
         uint32_t c        = utf8_walk(&after);

         if (pos > start && (c == ' ' || c >= 0x2E80))
            gap = pos;
         width += font_driver_get_message_width(font, pos, 1, 1.0f);
         if (width > max_width && pos > start)
            break;
         pos = after;
      }

      if (!*pos || *pos == '\n')
      {
         end  = pos;
         next = *pos ? pos + 1 : pos;
      }
      else
      {
         end  = gap ? gap : pos;
         next = end;
         while (*next == ' ')
            next++;
      }

      while (end > start && end[-1] == ' ')
         end--;
      if (count < max_lines)
      {
         lines[count].text = start;
         lines[count].len  = (size_t)(end - start);
      }
      count++;
      if (end > start)
         used = count;
   }
   return used;
}

/* In the largest size that it fits in. */
static void minui_message_draw(minui_handle_t *minui, minui_canvas_t *canvas)
{
   static const struct
   {
      enum minui_text_size size;
      float line_height;
   } sizes[] = {
      { MINUI_TEXT_ROW,         35.0f },
      { MINUI_TEXT_VALUE,       27.0f },
      { MINUI_TEXT_DESCRIPTION, 22.0f }
   };
   minui_line_t lines[MINUI_MESSAGE_LINES];
   char message[MENU_LABEL_MAX_LENGTH];
   unsigned i, max_lines;
   unsigned count               = 0;
   size_t size                  = 0;
   const minui_layout_t *layout = &minui->layout;
   int top                      = layout->list_y + layout->button_gap;
   int max_height               = layout->hints_y - layout->button_gap - top;
   int padding                  = layout->message_padding;
   int margin                   = layout->message_margin;
   int line_height, height, y;
   font_data_t *font;

   strlcpy(message, minui->message, sizeof(message));

   for (;;)
   {
      int width;
      if (!(font = minui_text_font(minui, sizes[size].size, message, &width)))
         return;
      line_height = minui_px(minui, sizes[size].line_height);
      if (line_height < 1)
         line_height = 1;
      max_lines   = (max_height > 2 * padding)
            ? (unsigned)((max_height - 2 * padding) / line_height) : 1;
      if (max_lines > ARRAY_SIZE(lines))
         max_lines = ARRAY_SIZE(lines);
      count       = minui_text_wrap(font, message,
            (int)canvas->width - 2 * (margin + layout->title_padding),
            lines, max_lines);
      if (count <= max_lines || size + 1 == ARRAY_SIZE(sizes))
         break;
      size++;
      padding = layout->row_padding;
      margin  = layout->margin;
   }
   if (count > max_lines)
      count = max_lines;
   if (count == 0)
      return;

   height = (int)count * line_height + 2 * padding;
   y      = layout->message_y;
   if (y + height > top + max_height)
      y = top + (max_height - height) / 2;

   minui_panel_draw(minui, canvas, margin, y,
         (int)canvas->width - 2 * margin, height, minui->theme.panel);

   for (i = 0; i < count; i++)
   {
      char line[MENU_LABEL_MAX_LENGTH];
      int width;

      if (lines[i].len == 0)
         continue;
      strlcpy(line, lines[i].text, lines[i].len + 1);
      width = font_driver_get_message_width(font, line, lines[i].len, 1.0f);
      minui_text_draw(canvas, font, line, width,
            ((int)canvas->width - width) / 2,
            y + padding + (int)i * line_height + line_height / 2,
            width, minui->theme.text, false);
   }
}

/* RetroArch's names and signs for the keys that are not characters, which BPreplay lacks.
 * An empty label is the arrow that deletes. */
static const char *minui_key_label(const char *key)
{
   size_t i;
   static const char * const labels[][2] = {
      { "Bksp",  "" },          { "\xE2\x87\xA6", "" },
      { "Enter", "OK" },        { "\xE2\x8F\x8E", "OK" },
      { "Upper", "Aa" },        { "\xE2\x87\xA7", "Aa" },
      { "Lower", "Aa" },        { "\xE2\x87\xA9", "Aa" },
      { "Next",  "\xE2\x80\xA6" }, { "\xE2\x8A\x95", "\xE2\x80\xA6" },
      { " ",     "Spc" }
   };

   for (i = 0; i < ARRAY_SIZE(labels); i++)
      if (string_is_equal(key, labels[i][0]))
         return labels[i][1];
   return key;
}

static void minui_key_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      const char *key, int x, int y, bool selected)
{
   int width                    = 0;
   const char *label            = minui_key_label(key);
   const minui_layout_t *layout = &minui->layout;
   uint32_t color               = selected ? minui->theme.selected_text : minui->theme.text;
   font_data_t *font            = NULL;

   if (*label)
      font = minui_text_font(minui, MINUI_TEXT_ROW, label, &width);

   if (selected)
      minui_pill_draw(minui, canvas, MINUI_SHAPE_KEY_END,
            x - layout->key / 2, y - layout->key / 2,
            layout->key, layout->key, minui->theme.accent);
   if (*label)
      minui_text_draw(canvas, font, label, width, x - width / 2, y, width, color, false);
   else
      minui_shape_draw(minui, canvas, MINUI_SHAPE_ARROW_LEFT,
            x - layout->arrow_width / 2, y - layout->arrow_height / 2,
            layout->arrow_width, layout->arrow_height, color);
}

static void minui_field_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      const char *text)
{
   int width                    = 0;
   const minui_layout_t *layout = &minui->layout;
   int left                     = layout->margin + layout->field_padding;
   int max_width                = (int)canvas->width - 2 * left - 2 * layout->cursor_width;
   int middle                   = layout->field_y + layout->field_height / 2;

   minui_pill_draw(minui, canvas, MINUI_SHAPE_FIELD_END,
         layout->margin, layout->field_y,
         (int)canvas->width - 2 * layout->margin, layout->field_height,
         minui->theme.panel);

   if (*text)
   {
      font_data_t *font = minui_text_font(minui, MINUI_TEXT_ROW, text, &width);

      /* The end is what is being typed. */
      while (font && *text && width > max_width)
      {
         text  = utf8skip(text, 1);
         width = font_driver_get_message_width(font, text, strlen(text), 1.0f);
      }
      if (font)
         minui_text_draw(canvas, font, text, width,
               left, middle, width, minui->theme.text, false);
   }
   minui_quad_draw(canvas, left + width + layout->cursor_width,
         middle - layout->cursor_height / 2,
         layout->cursor_width, layout->cursor_height, minui->theme.text, NULL);
}

static void minui_keyboard_draw(minui_handle_t *minui, minui_canvas_t *canvas)
{
   int i;
   const minui_layout_t *layout   = &minui->layout;
   input_driver_state_t *input_st = input_state_get_ptr();

   minui_field_draw(minui, canvas, menu_input_dialog_get_buffer());

   for (i = 0; i < MINUI_KEY_COLUMNS * MINUI_KEY_ROWS; i++)
   {
      const char *key = input_st->osk_grid[i];
      if (key) /* RetroArch fills them in after the keyboard has opened */
         minui_key_draw(minui, canvas, key,
               layout->keys_x + (i % MINUI_KEY_COLUMNS) * layout->key_width
                     + layout->key_width / 2,
               layout->keys_y + (i / MINUI_KEY_COLUMNS) * layout->key_height
                     + layout->key_height / 2,
               i == input_st->osk_ptr);
   }
}

/* The key under the pointer, or -1. */
static int minui_key_at(void *data, int x, int y, unsigned width, unsigned height)
{
   minui_handle_t *minui = (minui_handle_t*)data;
   int column, row;

   if (!minui || x < minui->layout.keys_x || y < minui->layout.keys_y)
      return -1;
   column = (x - minui->layout.keys_x) / minui->layout.key_width;
   row    = (y - minui->layout.keys_y) / minui->layout.key_height;
   if (column >= MINUI_KEY_COLUMNS || row >= MINUI_KEY_ROWS)
      return -1;
   return row * MINUI_KEY_COLUMNS + column;
}
