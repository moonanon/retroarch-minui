/* What the buttons and the pointer do, where that differs from RetroArch's own handling. */

/* Limits how fast tabs go by while left or right is held. */
static enum menu_action minui_action_tab(minui_handle_t *minui, enum menu_action action)
{
   retro_time_t now = menu_driver_get_current_time();
   bool is_right    = (action == MENU_ACTION_RIGHT);

   if (     menu_state_get_ptr()->scroll.acceleration > 0
         && now - minui->last_tab_switch < MINUI_TAB_REPEAT_DELAY)
      return MENU_ACTION_NOOP;
   minui->last_tab_switch = now;

#ifdef HAVE_AUDIOMIXER
   if (     config_get_ptr()->bools.menu_navigation_wraparound_enable
         || (is_right ? minui->tab + 1 < minui_tab_total(minui) : minui->tab > 0))
      audio_driver_mixer_play_scroll_sound(is_right);
#else
   (void)is_right;
#endif
   return action;
}

static size_t minui_random_playlist(size_t selected, size_t size)
{
   size_t i;
   size_t others = 0;
   size_t pick;
   file_list_t *list = MENU_LIST_GET_SELECTION(menu_state_get_ptr()->entries.list, 0);

   for (i = 0; i < size; i++)
      if (i != selected && list->list[i].type == FILE_TYPE_PLAYLIST_COLLECTION)
         others++;
   if (others == 0)
      return selected;

   pick = random_range(0, (unsigned)(others - 1));
   for (i = 0; i < size; i++)
      if (     i != selected
            && list->list[i].type == FILE_TYPE_PLAYLIST_COLLECTION
            && pick-- == 0)
         return i;
   return selected;
}

/* Picks a random game or playlist, as XMB does. */
static enum menu_action minui_action_scan(minui_handle_t *minui)
{
   struct menu_state *menu_st = menu_state_get_ptr();
   size_t old                 = menu_st->selection_ptr;

   if (minui->is_playlist_tab)
      menu_st->selection_ptr = minui_random_playlist(old,
            MENU_LIST_GET_SELECTION(menu_st->entries.list, 0)->size);
   else if (minui->is_playlist || minui->is_explore_list)
      menu_st->selection_ptr = menu_playlist_random_selection(old,
            minui->is_explore_list);
   else
      return MENU_ACTION_SCAN;

#ifdef HAVE_AUDIOMIXER
   if (menu_st->selection_ptr != old)
      audio_driver_mixer_play_scroll_sound(true);
#endif
   return MENU_ACTION_NOOP;
}

/* Back at the top level goes to the first tab, and there to its first row. */
static enum menu_action minui_action_cancel(minui_handle_t *minui)
{
   struct menu_state *menu_st = menu_state_get_ptr();

   if (menu_entries_search_get_terms() || minui_stack_depth() != 1)
      return MENU_ACTION_CANCEL;

   if (minui->tab == 0)
      menu_st->selection_ptr = 0;
   else if (config_get_ptr()->bools.input_menu_allow_tabs_back)
   {
      minui_tab_select(minui, 0);
      menu_driver_deferred_push_content_list(
            MENU_LIST_GET_SELECTION(menu_st->entries.list, 0));
   }
   return MENU_ACTION_NOOP;
}

static int minui_entry_action(void *userdata, menu_entry_t *entry,
      size_t i, enum menu_action action)
{
   minui_handle_t *minui = (minui_handle_t*)userdata;

   switch (action)
   {
      case MENU_ACTION_LEFT:
      case MENU_ACTION_RIGHT:
         if (minui->depth == 1)
            action = minui_action_tab(minui, action);
         break;
      case MENU_ACTION_SCAN:
         action = minui_action_scan(minui);
         break;
      case MENU_ACTION_CANCEL:
         action = minui_action_cancel(minui);
         break;
      default:
         break;
   }
   return generic_menu_entry_action(userdata, entry, i, action);
}

/* Tells RetroArch which entry the pointer is on. */
static void minui_pointer_update(minui_handle_t *minui)
{
   menu_input_get_pointer_state(&minui->pointer);
   if (minui->pointer.type != MENU_POINTER_DISABLED)
   {
      int entry = minui_list_entry_at(minui, minui->pointer.y);
      if (entry >= 0)
         menu_state_get_ptr()->input_state.ptr = (unsigned)entry;
   }
}

static int minui_pointer_up(void *userdata, unsigned x, unsigned y, unsigned ptr,
      enum menu_input_pointer_gesture gesture, menu_file_list_cbs_t *cbs,
      menu_entry_t *entry, unsigned action)
{
   minui_handle_t *minui      = (minui_handle_t*)userdata;
   struct menu_state *menu_st = menu_state_get_ptr();
   size_t selected            = menu_st->selection_ptr;
   size_t page, last;
   int target;

   if (!minui)
      return -1;

   page   = minui->layout.rows - 1;
   last   = MENU_LIST_GET_SELECTION(menu_st->entries.list, 0)->size;
   last   = last ? last - 1 : 0;
   target = minui_list_entry_at(minui, (int)y);

   switch (gesture)
   {
      case MENU_INPUT_GESTURE_TAP:
      case MENU_INPUT_GESTURE_SHORT_PRESS:
         if ((int)y < minui->layout.list_y)
            return minui_entry_action(minui, entry, selected, MENU_ACTION_CANCEL);
         if (target == (int)selected)
            return minui_entry_action(minui, entry, selected, MENU_ACTION_SELECT);
         if (target >= 0)
            menu_st->selection_ptr = (size_t)target;
         break;
      case MENU_INPUT_GESTURE_LONG_PRESS:
         /* Back to the default value */
         if (target == (int)selected)
            return minui_entry_action(minui, entry, selected, MENU_ACTION_START);
         break;
      /* The list follows the finger, so the selection goes the other way. */
      case MENU_INPUT_GESTURE_SWIPE_LEFT:
         return minui_entry_action(minui, entry, selected,
               (minui->depth == 1) ? MENU_ACTION_RIGHT : MENU_ACTION_LEFT);
      case MENU_INPUT_GESTURE_SWIPE_RIGHT:
         return minui_entry_action(minui, entry, selected,
               (minui->depth == 1) ? MENU_ACTION_LEFT : MENU_ACTION_RIGHT);
      case MENU_INPUT_GESTURE_SWIPE_UP:
         menu_st->selection_ptr = (last - selected > page) ? selected + page : last;
         break;
      case MENU_INPUT_GESTURE_SWIPE_DOWN:
         menu_st->selection_ptr = (selected > page) ? selected - page : 0;
         break;
      default:
         break;
   }
   return 0;
}
