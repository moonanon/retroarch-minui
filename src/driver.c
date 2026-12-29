/* The driver's life cycle and the table RetroArch calls it through. */

/* RetroArch's smooth ticker is made for a fixed size, so its speed is scaled with the screen. */
static void minui_ticker_scale(float *increment, unsigned width, unsigned height)
{
   menu_handle_t *menu   = menu_state_get_ptr()->driver_data;
   minui_handle_t *minui = menu ? (minui_handle_t*)menu->userdata : NULL;
   if (minui)
      *increment *= minui->scale;
}

/* Works the colours out again if a setting has changed, or for the first time. */
static void minui_theme_update(minui_handle_t *minui, bool force)
{
   settings_t *settings = config_get_ptr();
   unsigned background  = settings->uints.menu_minui_background;
   unsigned accent      = settings->uints.menu_minui_accent;

   if (!force && background == minui->background && accent == minui->accent)
      return;
   minui->background = background;
   minui->accent     = accent;
   minui_theme_resolve(&minui->theme, background, accent);
}

static void *minui_init(void **userdata, bool video_is_threaded)
{
   unsigned width, height;
   settings_t *settings  = config_get_ptr();
   gfx_display_t *p_disp = disp_get_ptr();
   minui_handle_t *minui = NULL;
   menu_handle_t *menu   = (menu_handle_t*)calloc(1, sizeof(*menu));

   if (!menu)
      return NULL;

   if (!(minui = (minui_handle_t*)calloc(1, sizeof(*minui))))
   {
      free(menu);
      return NULL;
   }

   *userdata = minui;

   video_driver_get_size(&width, &height);
   minui_layout(minui, width, height, settings->floats.menu_scale_factor);
   minui_theme_update(minui, true);
   minui->depth       = 1;
   minui->list_is_new = true;

   menu_state_get_ptr()->flags &= ~MENU_ST_FLAG_PREVENT_POPULATE;

   p_disp->framebuf_width  = width;
   p_disp->framebuf_height = height;

   gfx_display_init_white_texture();

   minui_tabs_refresh(minui);
   minui_playlists_init(minui);

   anim_get_ptr()->updatetime_cb = minui_ticker_scale;

   return menu;
}

/* RetroArch frees the handle itself. */
static void minui_free(void *data)
{
   minui_handle_t *minui = (minui_handle_t*)data;
   if (minui)
      minui_playlists_free(minui);
   gfx_display_deinit_white_texture();
}

static void minui_context_load(minui_handle_t *minui, bool is_threaded)
{
   minui->loaded_scale = minui->scale;
   minui_fonts_load(minui, is_threaded);
   minui_shapes_load(minui);
}

static void minui_context_reset(void *data, bool is_threaded)
{
   minui_handle_t *minui = (minui_handle_t*)data;

   if (minui)
   {
      unsigned width, height;
      video_driver_get_size(&width, &height);
      minui_layout(minui, width, height,
            config_get_ptr()->floats.menu_scale_factor);

      gfx_display_deinit_white_texture();
      gfx_display_init_white_texture();
      minui_context_load(minui, is_threaded);
   }

   video_driver_monitor_reset();
}

static void minui_context_destroy(void *data)
{
   minui_handle_t *minui = (minui_handle_t*)data;

   if (minui)
   {
      minui_fonts_free(minui);
      minui_shapes_free(minui);
   }
   gfx_display_deinit_white_texture();
}

static bool minui_menu_init_list(void *data)
{
   menu_displaylist_info_t info;
   bool ok                    = false;
   settings_t *settings       = config_get_ptr();
   menu_list_t *menu_list     = menu_state_get_ptr()->entries.list;

   menu_displaylist_info_init(&info);

   info.label        = strdup(msg_hash_to_str(MENU_ENUM_LABEL_MAIN_MENU));
   info.exts         = strldup("lpl", sizeof("lpl"));
   info.type_default = FILE_TYPE_PLAIN;
   info.enum_idx     = MENU_ENUM_LABEL_MAIN_MENU;

   menu_entries_append(MENU_LIST_GET(menu_list, 0), info.path, info.label,
         MENU_ENUM_LABEL_MAIN_MENU, info.type, info.flags, 0, NULL);

   info.list         = MENU_LIST_GET_SELECTION(menu_list, 0);

   if (menu_displaylist_ctl(DISPLAYLIST_MAIN_MENU, &info, settings))
   {
      info.flags    |= MD_FLAG_NEED_PUSH;
      ok             = menu_displaylist_process(&info);
   }

   menu_displaylist_info_free(&info);
   return ok;
}

/* What kind of list is open, for the actions that depend on it. */
static void minui_list_classify(minui_handle_t *minui, const char *label)
{
   size_t i;
   static const enum msg_hash_enums playlists[] = {
      MENU_ENUM_LABEL_LOAD_CONTENT_HISTORY,
      MENU_ENUM_LABEL_DEFERRED_PLAYLIST_LIST,
      MENU_ENUM_LABEL_DEFERRED_FAVORITES_LIST,
      MENU_ENUM_LABEL_DEFERRED_IMAGES_LIST,
      MENU_ENUM_LABEL_DEFERRED_MUSIC_LIST,
      MENU_ENUM_LABEL_DEFERRED_VIDEO_LIST
   };
   const struct item_file *playlist = minui_tab_playlist(minui);

   minui->is_playlist = false;
   if (minui->depth == 1)
   {
      switch (minui_tab_type(minui))
      {
         case MINUI_TAB_HISTORY:
         case MINUI_TAB_FAVORITES:
         case MINUI_TAB_IMAGES:
         case MINUI_TAB_MUSIC:
         case MINUI_TAB_VIDEO:
            minui->is_playlist = true;
            break;
         default:
            minui->is_playlist = playlist
                  && playlist->type == FILE_TYPE_PLAYLIST_COLLECTION;
            break;
      }
   }
   for (i = 0; i < ARRAY_SIZE(playlists); i++)
      if (string_is_equal(label, msg_hash_to_str(playlists[i])))
         minui->is_playlist = true;

   minui->is_playlist_tab = string_is_equal(label,
         msg_hash_to_str(MENU_ENUM_LABEL_PLAYLISTS_TAB));

   minui->is_explore_list = false;
#if defined(HAVE_LIBRETRODB)
   if (     string_is_equal(label,
               msg_hash_to_str(MENU_ENUM_LABEL_DEFERRED_EXPLORE_LIST))
         || string_is_equal(label,
               msg_hash_to_str(MENU_ENUM_LABEL_EXPLORE_TAB))
         || (playlist && playlist->type == MENU_EXPLORE_TAB))
   {
      /* A game's own menu has the same label as the list it was opened from. */
      menu_entry_t entry;
      MENU_ENTRY_INITIALIZE(entry);
      entry.flags           |= MENU_ENTRY_FLAG_LABEL_ENABLED;
      menu_entry_get(&entry, 0, 0, NULL, true);
      minui->is_explore_list =
               !string_is_equal(entry.label, msg_hash_to_str(MENU_ENUM_LABEL_RUN))
            && !string_is_equal(entry.label, msg_hash_to_str(MENU_ENUM_LABEL_RESUME_CONTENT))
            && !string_is_equal(entry.label, msg_hash_to_str(MENU_ENUM_LABEL_STATE_SLOT));
      if (minui->is_explore_list)
         minui->is_playlist  = false;
   }
#endif
}

/* Called when a list has been filled, also when it is the same one with other entries. */
static void minui_populate_entries(void *data,
      const char *path, const char *label, unsigned i)
{
   minui_handle_t *minui      = (minui_handle_t*)data;
   struct menu_state *menu_st = menu_state_get_ptr();
   size_t depth               = minui_stack_depth();

   if (!minui)
      return;

   if (menu_st->flags & MENU_ST_FLAG_PREVENT_POPULATE)
      menu_st->flags &= ~MENU_ST_FLAG_PREVENT_POPULATE;
   else if (depth != minui->depth || minui->tab != minui->shown_tab)
      minui->list_is_new = true;

   minui->depth = depth;
   minui_list_classify(minui, label);

   if (minui->tab != minui->shown_tab)
   {
      minui->shown_tab = minui->tab;
      minui_tab_restore_row(minui);
   }
   minui_title_update(minui);
}

static void minui_render(void *data,
      unsigned width, unsigned height, bool is_idle)
{
   minui_handle_t *minui   = (minui_handle_t*)data;
   gfx_display_t *p_disp   = disp_get_ptr();
   gfx_animation_t *p_anim = anim_get_ptr();
   bool is_threaded        = video_driver_is_threaded();

   if (!minui)
      return;

   minui_layout(minui, width, height,
         config_get_ptr()->floats.menu_scale_factor);

   minui_theme_update(minui, false);

   if (     minui->scale != minui->loaded_scale
         || minui->loaded_language != *msg_hash_get_uint(MSG_HASH_USER_LANGUAGE))
      minui_context_load(minui, is_threaded);
   minui_fonts_load_wanted(minui, is_threaded);

   p_disp->framebuf_width  = width;
   p_disp->framebuf_height = height;

   minui_message_update(minui);
   minui_pointer_update(minui);

   GFX_ANIMATION_CLEAR_ACTIVE(p_anim);
}

static void minui_frame(void *data, video_frame_info_t *video_info)
{
   int title_max;
   minui_canvas_t canvas;
   minui_handle_t *minui          = (minui_handle_t*)data;
   video_driver_state_t *video_st = video_state_get_ptr();

   if (!minui)
      return;

   canvas.disp     = (gfx_display_t*)video_info->disp_userdata;
   canvas.userdata = video_info->userdata;
   canvas.width    = video_info->width;
   canvas.height   = video_info->height;

   if (video_st->current_video && video_st->current_video->set_viewport)
      video_st->current_video->set_viewport(
            video_st->data, canvas.width, canvas.height, true, false);

   /* The screensaver is a black screen, whatever the background is. */
   minui_quad_draw(&canvas, 0, 0, (int)canvas.width, (int)canvas.height,
         minui->show_screensaver ? 0x000000 : minui->theme.background, NULL);
   if (minui->show_screensaver)
      return;

   title_max = minui_status_draw(minui, &canvas, video_info);
   if (menu_input_dialog_get_display_kb())
   {
      minui_title_draw(minui, &canvas,
            menu_state_get_ptr()->input_dialog_kb_label, false, title_max);
      minui_keyboard_draw(minui, &canvas);
   }
   else
   {
      minui_title_draw(minui, &canvas, minui->title,
            !minui->message[0] && minui_title_has_arrows(minui), title_max);
      if (minui->message[0])
         minui_message_draw(minui, &canvas);
      else
         minui_list_draw(minui, &canvas);
   }
   minui_hints_draw(minui, &canvas);
}

static void minui_toggle(void *userdata, bool menu_on)
{
   struct menu_state *menu_st = menu_state_get_ptr();

   if (!userdata || !menu_on)
      return;

   if (MENU_ENTRIES_NEEDS_REFRESH(menu_st))
      menu_st->flags &= ~MENU_ST_FLAG_PREVENT_POPULATE;
   else
      menu_st->flags |=  MENU_ST_FLAG_PREVENT_POPULATE;
}

static int minui_environ(enum menu_environ_cb type, void *data, void *userdata)
{
   minui_handle_t *minui = (minui_handle_t*)userdata;

   if (!minui)
      return -1;

   switch (type)
   {
      case MENU_ENVIRON_RESET_HORIZONTAL_LIST:
         minui_tabs_refresh(minui);
         minui_playlists_refresh(minui);
         break;
      case MENU_ENVIRON_ENABLE_SCREENSAVER:
         minui->show_screensaver = true;
         break;
      case MENU_ENVIRON_DISABLE_SCREENSAVER:
         minui->show_screensaver = false;
         break;
      default:
         return -1;
   }

   return 0;
}

static int minui_push_content_actions(menu_displaylist_info_t *info)
{
   if (!menu_displaylist_ctl(DISPLAYLIST_HORIZONTAL_CONTENT_ACTIONS,
            info, config_get_ptr()))
      return -1;
   menu_displaylist_process(info);
   menu_displaylist_info_free(info);
   return 0;
}

static int minui_bind_init(menu_file_list_cbs_t *cbs,
      const char *path, const char *label, unsigned type, size_t idx)
{
   if (!cbs || cbs->enum_idx != MENU_ENUM_LABEL_CONTENT_ACTIONS)
      return -1;
   cbs->action_deferred_push = minui_push_content_actions;
   return 0;
}

menu_ctx_driver_t menu_ctx_minui = {
   NULL, /* set_texture */
   minui_message_set,
   minui_render,
   minui_frame,
   minui_init,
   minui_free,
   minui_context_reset,
   minui_context_destroy,
   minui_populate_entries,
   minui_toggle,
   NULL, /* navigation_clear: rows are placed from the selection each frame */
   NULL, /* navigation_decrement */
   NULL, /* navigation_increment */
   NULL, /* navigation_set */
   NULL, /* navigation_set_last */
   NULL, /* navigation_descend_alphabet */
   NULL, /* navigation_ascend_alphabet */
   minui_menu_init_list,
   NULL, /* list_insert */
   NULL, /* list_prepend */
   NULL, /* list_free */
   NULL, /* list_clear */
   minui_list_cache,
   NULL, /* list_push: the lists all drivers share */
   minui_list_get_selection,
   minui_list_get_size,
   minui_list_get_entry,
   NULL, /* list_set_selection */
   minui_bind_init,
   NULL, /* load_image */
   "minui",
   minui_environ,
   NULL, /* update_thumbnail_path */
   NULL, /* update_thumbnail_image */
   NULL, /* refresh_thumbnail_image */
   NULL, /* set_thumbnail_content */
   minui_key_at,
   NULL, /* update_savestate_thumbnail_path */
   NULL, /* update_savestate_thumbnail_image */
   NULL, /* pointer_down */
   minui_pointer_up,
   minui_entry_action
};
