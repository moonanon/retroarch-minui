/* The bottom of the screen: what the buttons do here. */

typedef struct
{
   const char *button;
   enum msg_hash_enums word;
} minui_hint_t;

/* Capitals, or the word as it is if it has a letter whose capital is not known here. */
static void minui_word_capitals(char *s, size_t len, const char *word)
{
   size_t i;

   strlcpy(s, word, len);
   /* The capital of a Turkish i has a dot. */
   if (*msg_hash_get_uint(MSG_HASH_USER_LANGUAGE) == RETRO_LANGUAGE_TURKISH)
      return;

   for (i = 0; s[i]; i++)
   {
      uint8_t c    = (uint8_t)s[i];
      uint8_t next = (uint8_t)s[i + 1];

      if (c < 0x80)
      {
         if (c >= 'a' && c <= 'z')
            s[i] -= 'a' - 'A';
         continue;
      }
      /* Latin-1 and Cyrillic, both of two bytes */
      if (c == 0xC3 && next >= 0xA0 && next <= 0xBE && next != 0xB7)
         s[i + 1] = (char)(next - 0x20);
      else if (c == 0xD0 && next >= 0xB0 && next <= 0xBF)
         s[i + 1] = (char)(next - 0x20);
      else if (c == 0xD1 && next >= 0x80 && next <= 0x9F)
      {
         s[i]     = (char)0xD0;
         s[i + 1] = (char)((next < 0x90) ? next + 0x20 : next - 0x10);
      }
      else if (!(   (c == 0xC3 && next >= 0x80 && next <= 0x9E)
                 || (c == 0xD0 && next >= 0x80 && next <= 0xAF)))
      {
         strlcpy(s, word, len);
         return;
      }
      i++;
   }
}

/* A pill with some hints in it, at the left or the right of the screen. Returns how wide it is. */
static int minui_hints_group_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      const minui_hint_t *hints, size_t count, bool at_right, int max_width)
{
   size_t i;
   char words[2][NAME_MAX_LENGTH];
   font_data_t *word_fonts[2];
   font_data_t *button_fonts[2];
   int word_widths[2], word_maxima[2], button_widths[2], button_sizes[2];
   const minui_theme_t *theme   = &minui->theme;
   const minui_layout_t *layout = &minui->layout;
   int middle                   = layout->hints_y + layout->title_height / 2;
   int width                    = layout->button_padding;
   int x;

   if (count == 0 || count > ARRAY_SIZE(words))
      return 0;

   for (i = 0; i < count; i++)
   {
      /* A single letter is on a round button, a word on a long one. */
      bool is_long = hints[i].button[1] != '\0';

      minui_word_capitals(words[i], sizeof(words[i]), msg_hash_to_str(hints[i].word));
      word_fonts[i]   = minui_text_font(minui, MINUI_TEXT_ROW, words[i], &word_widths[i]);
      button_fonts[i] = minui_text_font(minui,
            is_long ? MINUI_TEXT_VALUE : MINUI_TEXT_ROW,
            hints[i].button, &button_widths[i]);
      button_sizes[i] = layout->button;
      if (is_long && button_widths[i] + 2 * layout->button_gap > layout->button)
         button_sizes[i] = button_widths[i] + 2 * layout->button_gap;
      width          += button_sizes[i] + layout->button_gap + layout->hint_gap;
   }
   for (i = 0; i < count; i++)
   {
      word_maxima[i] = (max_width - width) / (int)(count - i);
      if (word_maxima[i] > word_widths[i])
         word_maxima[i] = word_widths[i];
      if (word_maxima[i] < 0)
         word_maxima[i] = 0;
      width += word_maxima[i];
   }

   x = at_right ? (int)canvas->width - layout->margin - width : layout->margin;
   minui_pill_draw(minui, canvas, MINUI_SHAPE_TITLE_END,
         x, layout->hints_y, width, layout->title_height, theme->panel);

   x += layout->button_padding;
   for (i = 0; i < count; i++)
   {
      minui_pill_draw(minui, canvas, MINUI_SHAPE_ROW_END,
            x, middle - layout->button / 2, button_sizes[i], layout->button,
            theme->text);
      minui_text_draw(canvas, button_fonts[i], hints[i].button, button_widths[i],
            x + (button_sizes[i] - button_widths[i]) / 2, middle,
            button_widths[i], theme->button_text, false);
      x += button_sizes[i] + layout->button_gap;
      minui_text_draw(canvas, word_fonts[i], words[i], word_widths[i],
            x, middle, word_maxima[i], theme->text, false);
      x += word_maxima[i] + layout->hint_gap;
   }
   return width;
}

/* Whether the back button does more than going to the first row. */
static bool minui_can_go_back(const minui_handle_t *minui)
{
   if (minui_stack_depth() != 1 || menu_entries_search_get_terms())
      return true;
   return minui->tab != 0 && config_get_ptr()->bools.input_menu_allow_tabs_back;
}

static void minui_hints_draw(minui_handle_t *minui, minui_canvas_t *canvas)
{
   minui_hint_t hints[2];
   size_t count               = 0;
   bool swapped               = config_get_ptr()->bools.input_menu_swap_ok_cancel_buttons;
   const char *ok             = swapped ? "B" : "A";
   const char *back           = swapped ? "A" : "B";
   int max_width              = (int)canvas->width - 2 * minui->layout.margin;
   struct menu_state *menu_st = menu_state_get_ptr();
   menu_list_t *menu_list     = menu_st->entries.list;

   if (menu_input_dialog_get_display_kb())
   {
      static const minui_hint_t done[] = {
         { "START", MENU_ENUM_LABEL_VALUE_BASIC_MENU_CONTROLS_CONFIRM }
      };
      /* With nothing left to delete, the button closes the keyboard. */
      hints[0].button = back;
      hints[0].word   = string_is_empty(menu_input_dialog_get_buffer())
            ? MENU_ENUM_LABEL_VALUE_BASIC_MENU_CONTROLS_BACK
            : MENU_ENUM_LABEL_VALUE_QT_DELETE;
      hints[1].button = ok;
      hints[1].word   = MENU_ENUM_LABEL_VALUE_BASIC_MENU_CONTROLS_OK;
      max_width      -= minui_hints_group_draw(minui, canvas, hints, 2, true, max_width);
      minui_hints_group_draw(minui, canvas, done, 1, false,
            max_width - minui->layout.button_gap);
      return;
   }

   /* Every button is an answer. */
   if (menu_st->flags & MENU_ST_FLAG_IS_BINDING)
      return;

   if (minui->message[0] || minui_can_go_back(minui))
   {
      hints[count].button = back;
      hints[count++].word = MENU_ENUM_LABEL_VALUE_BASIC_MENU_CONTROLS_BACK;
   }
   if (     !minui->message[0]
         && menu_list && MENU_LIST_GET_SELECTION(menu_list, 0)->size > 0)
   {
      hints[count].button = ok;
      hints[count++].word = MENU_ENUM_LABEL_VALUE_BASIC_MENU_CONTROLS_OK;
   }
   minui_hints_group_draw(minui, canvas, hints, count, true, max_width);
}
