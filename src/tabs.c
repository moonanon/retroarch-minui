/* The categories: tabs first, then one for each playlist. */

/* Shortest time between two tabs while left or right is held, in microseconds. */
#define MINUI_TAB_REPEAT_DELAY 99000

static size_t minui_stack_depth(void)
{
   menu_list_t *menu_list = menu_state_get_ptr()->entries.list;
   return menu_list ? MENU_LIST_GET_STACK_SIZE(menu_list, 0) : 0;
}

static size_t minui_playlist_count(const minui_handle_t *minui)
{
   return config_get_ptr()->bools.menu_content_show_playlist_tabs
         ? minui->playlists.size : 0;
}

static size_t minui_tab_total(const minui_handle_t *minui)
{
   return minui->tab_count + minui_playlist_count(minui);
}

/* The selected tab, MINUI_TAB_PLAYLIST if it is a playlist. */
static unsigned minui_tab_type(const minui_handle_t *minui)
{
   return (minui->tab < minui->tab_count)
         ? minui->tabs[minui->tab] : MINUI_TAB_PLAYLIST;
}

/* The selected playlist, NULL if the tab is not one. */
static struct item_file *minui_tab_playlist(const minui_handle_t *minui)
{
   if (     minui->tab < minui->tab_count
         || minui->tab - minui->tab_count >= minui->playlists.size)
      return NULL;
   return &minui->playlists.list[minui->tab - minui->tab_count];
}

static void minui_tabs_refresh(minui_handle_t *minui)
{
   settings_t *settings = config_get_ptr();
   bool kiosk           = settings->bools.kiosk_mode_enable;
   bool favorites       = settings->bools.menu_content_show_favorites;
   bool favorites_first = settings->bools.menu_content_show_favorites_first;
   size_t count         = 0;

   minui->tabs[count++] = MINUI_TAB_MAIN;
   if (settings->bools.menu_content_show_settings && !kiosk)
      minui->tabs[count++] = MINUI_TAB_SETTINGS;
   if (favorites && favorites_first)
      minui->tabs[count++] = MINUI_TAB_FAVORITES;
   if (settings->bools.menu_content_show_history)
      minui->tabs[count++] = MINUI_TAB_HISTORY;
   if (favorites && !favorites_first)
      minui->tabs[count++] = MINUI_TAB_FAVORITES;
#ifdef HAVE_IMAGEVIEWER
   if (settings->bools.menu_content_show_images)
      minui->tabs[count++] = MINUI_TAB_IMAGES;
#endif
   if (settings->bools.menu_content_show_music)
      minui->tabs[count++] = MINUI_TAB_MUSIC;
#if defined(HAVE_FFMPEG) || defined(HAVE_MPV)
   if (settings->bools.menu_content_show_video)
      minui->tabs[count++] = MINUI_TAB_VIDEO;
#endif
   if (     settings->uints.menu_content_show_add_entry
            == MENU_ADD_CONTENT_ENTRY_DISPLAY_PLAYLISTS_TAB
         && !kiosk)
      minui->tabs[count++] = MINUI_TAB_ADD;
#if defined(HAVE_DYNAMIC)
   if (     settings->uints.menu_content_show_contentless_cores
         != MENU_CONTENTLESS_CORES_DISPLAY_NONE)
      minui->tabs[count++] = MINUI_TAB_CONTENTLESS_CORES;
#endif
#if defined(HAVE_LIBRETRODB)
   if (settings->bools.menu_content_show_explore)
      minui->tabs[count++] = MINUI_TAB_EXPLORE;
#endif
   minui->tab_count = count;
}

/* "Nintendo - Game Boy" becomes "Game Boy". */
static const char *minui_playlist_short_name(const char *name)
{
   const char *dash = strstr(name, "- ");
   return dash ? dash + 2 : name;
}

static void minui_playlists_init(minui_handle_t *minui)
{
   size_t i;
   menu_displaylist_info_t info;
   settings_t *settings = config_get_ptr();
   bool shorten         = settings->bools.ozone_truncate_playlist_name;

   menu_displaylist_info_init(&info);

   info.list            = &minui->playlists;
   info.path            = strdup(settings->paths.directory_playlist);
   info.label           = strdup(msg_hash_to_str(MENU_ENUM_LABEL_PLAYLISTS_TAB));
   info.exts            = strldup("lpl", sizeof("lpl"));
   info.type_default    = FILE_TYPE_PLAIN;
   info.enum_idx        = MENU_ENUM_LABEL_PLAYLISTS_TAB;

   if (!string_is_empty(info.path))
   {
      if (menu_displaylist_ctl(DISPLAYLIST_DATABASE_PLAYLISTS_HORIZONTAL,
               &info, settings))
         menu_displaylist_process(&info);

      for (i = 0; i < minui->playlists.size; i++)
      {
         char name[NAME_MAX_LENGTH];
         const char *path = minui->playlists.list[i].path;

         if (!path)
            continue;
         fill_pathname(name, path_basename(path), "", sizeof(name));
         file_list_set_alt_at_offset(&minui->playlists, i,
               shorten ? minui_playlist_short_name(name) : name);
      }

      if (     shorten
            && settings->bools.ozone_sort_after_truncate_playlist_name
            && minui->playlists.size > 0)
         file_list_sort_on_alt(&minui->playlists);
   }

   menu_displaylist_info_free(&info);
}

static void minui_playlists_free(minui_handle_t *minui)
{
   file_list_deinitialize(&minui->playlists);
   minui->playlists.list     = NULL;
   minui->playlists.capacity = 0;
   minui->playlists.size     = 0;
}

static void minui_playlists_refresh(minui_handle_t *minui)
{
   minui_playlists_free(minui);
   menu_state_get_ptr()->flags |= MENU_ST_FLAG_PREVENT_POPULATE;
   minui_playlists_init(minui);
}

static void minui_tab_name(const minui_handle_t *minui, char *s, size_t len)
{
   const struct item_file *playlist = minui_tab_playlist(minui);

   if (!playlist || !playlist->path)
      return;

   /* A saved Explore view is called "<Explore label>: <name>". */
   if (     playlist->label
         && string_ends_with_size(playlist->label, ".lvw",
               strlen(playlist->label), STRLEN_CONST(".lvw")))
   {
      size_t skip = strlen(msg_hash_to_str(MENU_ENUM_LABEL_EXPLORE_VIEW)) + 2;
      strlcpy(s, (strlen(playlist->path) > skip)
            ? playlist->path + skip : playlist->path, len);
   }
   else
      strlcpy(s, playlist->alt ? playlist->alt : playlist->path, len);
}

/* Makes another tab the root of the menu. Its list still has to be pushed. */
static void minui_tab_select(minui_handle_t *minui, size_t tab)
{
   enum msg_hash_enums label  = MENU_ENUM_LABEL_HORIZONTAL_MENU;
   unsigned type              = MENU_SETTING_HORIZONTAL_MENU;
   struct menu_state *menu_st = menu_state_get_ptr();
   file_list_t *menu_stack    = MENU_LIST_GET(menu_st->entries.list, 0);
   struct item_file *top      = &menu_stack->list[menu_stack->size - 1];

   if (minui->tab < MINUI_REMEMBERED_TABS)
      minui->remembered_rows[minui->tab] = menu_st->selection_ptr;
   minui->tab = tab;

   switch (minui_tab_type(minui))
   {
      case MINUI_TAB_MAIN:
         label = MENU_ENUM_LABEL_MAIN_MENU;
         type  = MENU_SETTINGS;
         break;
      case MINUI_TAB_SETTINGS:
         label = MENU_ENUM_LABEL_SETTINGS_TAB;
         type  = MENU_SETTINGS_TAB;
         break;
      case MINUI_TAB_HISTORY:
         label = MENU_ENUM_LABEL_HISTORY_TAB;
         type  = MENU_HISTORY_TAB;
         break;
      case MINUI_TAB_FAVORITES:
         label = MENU_ENUM_LABEL_FAVORITES_TAB;
         type  = MENU_FAVORITES_TAB;
         break;
      case MINUI_TAB_MUSIC:
         label = MENU_ENUM_LABEL_MUSIC_TAB;
         type  = MENU_MUSIC_TAB;
         break;
#if defined(HAVE_FFMPEG) || defined(HAVE_MPV)
      case MINUI_TAB_VIDEO:
         label = MENU_ENUM_LABEL_VIDEO_TAB;
         type  = MENU_VIDEO_TAB;
         break;
#endif
#ifdef HAVE_IMAGEVIEWER
      case MINUI_TAB_IMAGES:
         label = MENU_ENUM_LABEL_IMAGES_TAB;
         type  = MENU_IMAGES_TAB;
         break;
#endif
      case MINUI_TAB_ADD:
         label = MENU_ENUM_LABEL_ADD_TAB;
         type  = MENU_ADD_TAB;
         break;
      case MINUI_TAB_CONTENTLESS_CORES:
         label = MENU_ENUM_LABEL_CONTENTLESS_CORES_TAB;
         type  = MENU_CONTENTLESS_CORES_TAB;
         break;
#if defined(HAVE_LIBRETRODB)
      case MINUI_TAB_EXPLORE:
         label = MENU_ENUM_LABEL_EXPLORE_TAB;
         type  = MENU_EXPLORE_TAB;
         break;
#endif
      default:
         break;
   }

   free(top->label);
   top->label = strdup(msg_hash_to_str(label));
   top->type  = type;
}

/* Called by RetroArch when left or right switches tabs. */
static void minui_list_cache(void *data, enum menu_list_type type, unsigned action)
{
   minui_handle_t *minui = (minui_handle_t*)data;
   size_t total;

   if (!minui || type != MENU_LIST_HORIZONTAL)
      return;

   total = minui_tab_total(minui);
   if (action == MENU_ACTION_LEFT)
      minui_tab_select(minui, (minui->tab == 0) ? total - 1 : minui->tab - 1);
   else
      minui_tab_select(minui, (minui->tab + 1 >= total) ? 0 : minui->tab + 1);
}

/* Once the new tab's list is there, selects the row it was left at, if RetroArch is set to remember it. */
static void minui_tab_restore_row(minui_handle_t *minui)
{
   unsigned type = minui_tab_type(minui);
   bool remember = false;

   switch (config_get_ptr()->uints.menu_remember_selection)
   {
      case MENU_REMEMBER_SELECTION_ALWAYS:
         remember = true;
         break;
      case MENU_REMEMBER_SELECTION_PLAYLISTS:
         remember = minui->is_playlist;
         break;
      case MENU_REMEMBER_SELECTION_MAIN:
         remember = (type == MINUI_TAB_MAIN || type == MINUI_TAB_SETTINGS);
         break;
      default:
         break;
   }

   if (     remember
         && minui->tab < MINUI_REMEMBERED_TABS
         && minui->remembered_rows[minui->tab])
      menu_state_get_ptr()->selection_ptr = minui->remembered_rows[minui->tab];
}

static size_t minui_list_get_selection(void *data)
{
   minui_handle_t *minui = (minui_handle_t*)data;
   return minui ? minui->tab : 0;
}

static size_t minui_list_get_size(void *data, enum menu_list_type type)
{
   minui_handle_t *minui = (minui_handle_t*)data;

   switch (type)
   {
      case MENU_LIST_PLAIN:
         return minui_stack_depth();
      case MENU_LIST_HORIZONTAL:
         return minui ? minui_playlist_count(minui) : 0;
      case MENU_LIST_TABS:
         /* RetroArch expects the index of the last one. */
         return minui ? minui->tab_count - 1 : 0;
      default:
         break;
   }
   return 0;
}

static void *minui_list_get_entry(void *data, enum menu_list_type type, unsigned i)
{
   minui_handle_t *minui = (minui_handle_t*)data;

   if (type == MENU_LIST_PLAIN)
   {
      menu_list_t *menu_list = menu_state_get_ptr()->entries.list;
      if (menu_list && i < MENU_LIST_GET_STACK_SIZE(menu_list, 0))
         return (void*)&MENU_LIST_GET_SELECTION(menu_list, 0)->list[i];
   }
   else if (type == MENU_LIST_HORIZONTAL && minui && i < minui->playlists.size)
      return (void*)&minui->playlists.list[i];
   return NULL;
}
