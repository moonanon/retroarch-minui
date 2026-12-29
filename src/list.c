/* The rows of the open list: which are visible, where they are and how they look. */

/* One line at most fits, and descriptions can have several. */
static void minui_description_one_line(char *s)
{
   for (; *s; s++)
      if (*s == '\n' || *s == '\r')
         *s = ' ';
}

/* Works out what is visible. The list only scrolls when the selected row, or its description, would be off the screen. */
static void minui_list_scroll(minui_handle_t *minui,
      size_t size, size_t selected, bool has_description)
{
   size_t rows  = minui->layout.rows - (has_description ? 1 : 0);
   size_t first = minui->first;

   if (minui->list_is_new)
      first = (selected > rows / 2) ? selected - rows / 2 : 0;
   if (first + rows > size)
      first = (size > rows) ? size - rows : 0;
   if (selected < first)
      first = selected;
   else if (selected >= first + rows)
      first = selected - rows + 1;

   minui->first           = first;
   minui->has_description = has_description;
   minui->list_is_new     = false;
}

/* The entry at this height, or -1. The description counts as part of its entry. */
static int minui_list_entry_at(const minui_handle_t *minui, int y)
{
   const minui_layout_t *layout = &minui->layout;
   struct menu_state *menu_st   = menu_state_get_ptr();
   menu_list_t *menu_list       = menu_st->entries.list;
   size_t selected              = menu_st->selection_ptr;
   size_t size                  = menu_list
         ? MENU_LIST_GET_SELECTION(menu_list, 0)->size : 0;
   size_t entry;

   if (y < layout->list_y)
      return -1;
   entry = (size_t)((y - layout->list_y) / layout->row_height);
   if (entry >= layout->rows)
      return -1;
   entry += minui->first;
   if (minui->has_description && entry > selected)
      entry--;
   return (entry < size) ? (int)entry : -1;
}

/* What XMB shows as an icon is not a value: "(DIR)", "..." and so on. */
static bool minui_value_is_shown(const char *value)
{
   size_t i;
   static const char * const hidden[] = {
      "...", "(PRESET)", "(SHADER)", "(COMP)", "(CORE)", "(MOVIE)", "(MUSIC)",
      "(DIR)", "(RDB)", "(CURSOR)", "(CFILE)", "(FILE)", "(IMAGE)"
   };

   if (string_is_empty(value))
      return false;
   for (i = 0; i < ARRAY_SIZE(hidden); i++)
      if (string_is_equal(value, hidden[i]))
         return false;
   return true;
}

static void minui_entry_get(menu_entry_t *entry, size_t i,
      file_list_t *list, bool selected)
{
   MENU_ENTRY_INITIALIZE((*entry));
   entry->flags |= MENU_ENTRY_FLAG_PATH_ENABLED
                 | MENU_ENTRY_FLAG_RICH_LABEL_ENABLED
                 | MENU_ENTRY_FLAG_VALUE_ENABLED;
   if (selected && config_get_ptr()->bools.menu_show_sublabels)
      entry->flags |= MENU_ENTRY_FLAG_SUBLABEL_ENABLED;
   menu_entry_get(entry, 0, i, list, true);

   /* Files in a playlist collection come with their folder and extension. */
   if (entry->type == FILE_TYPE_CONTENTLIST_ENTRY)
   {
      char name[PATH_MAX_LENGTH];
      fill_pathname(name, path_basename(entry->path), "", sizeof(name));
      if (!string_is_empty(name))
         strlcpy(entry->path, name, sizeof(entry->path));
   }
}

static void minui_row_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      const menu_entry_t *entry, int y, bool selected)
{
   int name_width, name_max;
   int value_width              = 0;
   const minui_theme_t *theme   = &minui->theme;
   const minui_layout_t *layout = &minui->layout;
   const char *name             = string_is_empty(entry->rich_label)
         ? entry->path : entry->rich_label;
   const char *value            = string_is_empty(entry->password_value)
         ? entry->value : entry->password_value;
   bool has_value               = minui_value_is_shown(value);
   bool has_dot                 = (entry->flags & MENU_ENTRY_FLAG_CHECKED) ? true : false;
   int middle                   = y + layout->row_height / 2;
   int left                     = layout->margin + layout->row_padding;
   int right                    = (int)canvas->width - left;
   font_data_t *name_font       = minui_text_font(minui,
         MINUI_TEXT_ROW, name, &name_width);

   if (selected && (has_value || has_dot))
      minui_pill_draw(minui, canvas, MINUI_SHAPE_ROW_END,
            layout->margin, y, (int)canvas->width - 2 * layout->margin,
            layout->row_height, theme->panel);

   if (has_dot)
   {
      right -= layout->dot;
      minui_shape_draw(minui, canvas, MINUI_SHAPE_DOT,
            right, middle - layout->dot / 2, layout->dot, layout->dot,
            theme->text);
      right -= layout->value_gap;
   }

   if (has_value)
   {
      font_data_t *value_font = minui_text_font(minui,
            MINUI_TEXT_VALUE, value, &value_width);
      /* What the name leaves, but at least half. */
      int value_max           = right - left - layout->value_gap - name_width;
      int value_least         = (right - left - layout->value_gap) / 2;

      if (value_max < value_least)
         value_max = value_least;
      if (value_max > value_width)
         value_max = value_width;

      right -= value_max;
      minui_text_draw(canvas, value_font, value, value_width,
            right, middle, value_max, theme->text, selected);
      right -= layout->value_gap;
   }

   name_max = right - left;
   if (name_max > name_width)
      name_max = name_width;

   if (selected)
      minui_pill_draw(minui, canvas, MINUI_SHAPE_ROW_END,
            layout->margin, y, name_max + 2 * layout->row_padding,
            layout->row_height, theme->accent);
   minui_text_draw(canvas, name_font, name, name_width,
         left, middle, name_max,
         selected ? theme->selected_text : theme->text, selected);
}

static void minui_list_draw(minui_handle_t *minui, minui_canvas_t *canvas)
{
   size_t i;
   menu_entry_t entry;
   char description[MENU_LABEL_MAX_LENGTH];
   unsigned row                 = 0;
   const minui_layout_t *layout = &minui->layout;
   struct menu_state *menu_st   = menu_state_get_ptr();
   menu_list_t *menu_list       = menu_st->entries.list;
   file_list_t *list            = menu_list ? MENU_LIST_GET_SELECTION(menu_list, 0) : NULL;
   size_t size                  = list ? list->size : 0;
   size_t selected              = menu_st->selection_ptr;

   if (size == 0)
      return;
   if (selected >= size)
      selected = size - 1;

   minui_entry_get(&entry, selected, list, true);
   strlcpy(description, entry.sublabel, sizeof(description));
   minui_description_one_line(description);
   minui_list_scroll(minui, size, selected, !string_is_empty(description));

   for (i = minui->first; i < size && row < layout->rows; i++, row++)
   {
      int y = layout->list_y + (int)row * layout->row_height;

      minui_entry_get(&entry, i, list, false);
      minui_row_draw(minui, canvas, &entry, y, i == selected);

      if (i == selected && minui->has_description)
      {
         int width;
         int left          = layout->margin + layout->row_padding;
         font_data_t *font = minui_text_font(minui,
               MINUI_TEXT_DESCRIPTION, description, &width);

         row++;
         minui_text_draw(canvas, font, description, width,
               left, y + layout->row_height + layout->row_height / 2,
               (int)canvas->width - 2 * left, minui->theme.text_dim, true);
      }
   }
}
