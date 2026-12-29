/* Fonts, measuring, cutting short and scrolling. */

/* The same letters twice: only FreeType can read the original, and it spaces the converted one a little wider. */
#ifdef HAVE_FREETYPE
#define MINUI_FONT       "BPreplayBold.otf"
#else
#define MINUI_FONT       "BPreplayBold.ttf"
#endif
#define MINUI_EXTRA_FONT "extra.ttf"

/* The characters BPreplay Bold has, as printed by: fc-query --format='%{charset}' BPreplayBold.otf
 * RetroArch draws a box for a character that a font lacks, and does not say so. */
static const uint16_t minui_font_ranges[][2] = {
   {0x0020, 0x007E}, {0x00A0, 0x00AE}, {0x00B0, 0x00B8}, {0x00BA, 0x00BB},
   {0x00BD, 0x00BD}, {0x00BF, 0x00CF}, {0x00D1, 0x00D6}, {0x00D8, 0x00DC},
   {0x00DF, 0x00EF}, {0x00F1, 0x00F6}, {0x00F8, 0x00FC}, {0x00FF, 0x00FF},
   {0x0102, 0x0103}, {0x0131, 0x0131}, {0x0152, 0x0153}, {0x0178, 0x0178},
   {0x0192, 0x0192}, {0x0218, 0x021B}, {0x02C6, 0x02C6}, {0x02D8, 0x02D8},
   {0x02DA, 0x02DA}, {0x02DC, 0x02DC}, {0x0326, 0x0326}, {0x037E, 0x037E},
   {0x0384, 0x038A}, {0x038C, 0x038C}, {0x038E, 0x03A1}, {0x03A3, 0x03CE},
   {0x0410, 0x042A}, {0x042C, 0x042C}, {0x042E, 0x044A}, {0x044C, 0x044C},
   {0x044E, 0x044F}, {0x2013, 0x2014}, {0x2018, 0x201A}, {0x201C, 0x201E},
   {0x2020, 0x2022}, {0x2026, 0x2026}, {0x2030, 0x2030}, {0x2039, 0x203A},
   {0x20AC, 0x20AC}, {0x2122, 0x2122}, {0x2126, 0x2126}, {0x2206, 0x2206},
   {0x222B, 0x222B}, {0x2248, 0x2248}, {0x2260, 0x2260}
};

static bool minui_font_has(uint32_t c)
{
   size_t low  = 0;
   size_t high = ARRAY_SIZE(minui_font_ranges);

   if (c < 0x20)
      return true;

   while (low < high)
   {
      size_t mid = (low + high) / 2;
      if (c < minui_font_ranges[mid][0])
         high = mid;
      else if (c > minui_font_ranges[mid][1])
         low  = mid + 1;
      else
         return true;
   }
   return false;
}

static bool minui_font_can_write(const char *str)
{
   while (*str)
      if (!minui_font_has(utf8_walk(&str)))
         return false;
   return true;
}

/* False for the languages whose menu texts often have a character that BPreplay lacks. */
static bool minui_font_suits_language(unsigned language)
{
   switch (language)
   {
      case RETRO_LANGUAGE_ARABIC:
      case RETRO_LANGUAGE_BELARUSIAN:
      case RETRO_LANGUAGE_CHINESE_SIMPLIFIED:
      case RETRO_LANGUAGE_CHINESE_TRADITIONAL:
      case RETRO_LANGUAGE_CZECH:
      case RETRO_LANGUAGE_ESPERANTO:
      case RETRO_LANGUAGE_HEBREW:
      case RETRO_LANGUAGE_HUNGARIAN:
      case RETRO_LANGUAGE_JAPANESE:
      case RETRO_LANGUAGE_KOREAN:
      case RETRO_LANGUAGE_PERSIAN:
      case RETRO_LANGUAGE_POLISH:
      case RETRO_LANGUAGE_RUSSIAN:
      case RETRO_LANGUAGE_SLOVAK:
      case RETRO_LANGUAGE_TURKISH:
      case RETRO_LANGUAGE_UKRAINIAN:
      case RETRO_LANGUAGE_VIETNAMESE:
         return false;
      default:
         break;
   }
   return true;
}

/* The font for what BPreplay cannot write: our own if there is one, otherwise the one XMB uses for the language. */
static bool minui_extra_font_path(char *s, size_t len)
{
   char dir[DIR_MAX_LENGTH];
   const char *assets = config_get_ptr()->paths.directory_assets;

   fill_pathname_join_special(dir, assets, "minui", sizeof(dir));
   fill_pathname_join_special(s, dir, MINUI_EXTRA_FONT, len);
   if (path_is_valid(s))
      return true;

   fill_pathname_join_special(dir, assets, "pkg", sizeof(dir));
   switch (*msg_hash_get_uint(MSG_HASH_USER_LANGUAGE))
   {
      case RETRO_LANGUAGE_ARABIC:
      case RETRO_LANGUAGE_PERSIAN:
         fill_pathname_join_special(s, dir, "fallback-font.ttf", len);
         break;
      case RETRO_LANGUAGE_CHINESE_SIMPLIFIED:
      case RETRO_LANGUAGE_CHINESE_TRADITIONAL:
         fill_pathname_join_special(s, dir, "chinese-fallback-font.ttf", len);
         break;
      case RETRO_LANGUAGE_KOREAN:
         fill_pathname_join_special(s, dir, "korean-fallback-font.ttf", len);
         break;
      default:
         fill_pathname_join_special(dir, assets, "xmb/monochrome", sizeof(dir));
         fill_pathname_join_special(s, dir, FILE_PATH_TTF_FONT, len);
         return path_is_valid(s);
   }
#ifdef HAVE_FONTCONFIG
   /* A system font is used in place of these three, so the file is not needed. */
   return true;
#else
   return path_is_valid(s);
#endif
}

static void minui_fonts_free(minui_handle_t *minui)
{
   int i;
   for (i = 0; i < MINUI_TEXT_LAST; i++)
   {
      minui_font_t *font = &minui->fonts[i];
      if (font->main)
         font_driver_free(font->main);
      if (font->extra)
         font_driver_free(font->extra);
      memset(font, 0, sizeof(*font));
   }
}

static void minui_fonts_load(minui_handle_t *minui, bool is_threaded)
{
   int i;
   char dir[DIR_MAX_LENGTH];
   char path[PATH_MAX_LENGTH];

   minui_fonts_free(minui);

   minui->loaded_language          = *msg_hash_get_uint(MSG_HASH_USER_LANGUAGE);
   minui->main_font_suits_language = minui_font_suits_language(minui->loaded_language);
   minui->extra_font_missing       = !minui_extra_font_path(path, sizeof(path));

   fill_pathname_join_special(dir,
         config_get_ptr()->paths.directory_assets, "minui", sizeof(dir));
   fill_pathname_join_special(path, dir, MINUI_FONT, sizeof(path));

   for (i = 0; i < MINUI_TEXT_LAST; i++)
   {
      minui->fonts[i].main         = gfx_display_font_file(disp_get_ptr(),
            path, minui->layout.font_size[i], is_threaded);
      minui->fonts[i].extra_wanted = !minui->main_font_suits_language;
   }
}

/* Loads the second font in the sizes that turned out to be needed. */
static void minui_fonts_load_wanted(minui_handle_t *minui, bool is_threaded)
{
   int i;
   char path[PATH_MAX_LENGTH];

   for (i = 0; i < MINUI_TEXT_LAST; i++)
   {
      minui_font_t *font = &minui->fonts[i];

      if (!font->extra_wanted || font->extra || minui->extra_font_missing)
         continue;
      if (     !minui_extra_font_path(path, sizeof(path))
            || !(font->extra = gfx_display_font_file(disp_get_ptr(),
                  path, minui->layout.font_size[i], is_threaded)))
         minui->extra_font_missing = true;
   }
}

/* The font to write a text in, and how wide that makes it. NULL while the font still has to be loaded. */
static font_data_t *minui_text_font(minui_handle_t *minui,
      enum minui_text_size size, const char *str, int *width)
{
   minui_font_t *font = &minui->fonts[size];
   font_data_t *data  = font->main;

   if (     !minui->extra_font_missing
         && (!minui->main_font_suits_language || !minui_font_can_write(str)))
   {
      data = font->extra;
      if (!data)
         font->extra_wanted = true;
   }

   *width = data ? font_driver_get_message_width(data, str, strlen(str), 1.0f) : 0;
   if (*width < 0)
      *width = 0;
   return data;
}

/* The most characters that fit, wherever in the text they start. */
static size_t minui_text_window(font_data_t *font, const char *str, int max_width)
{
   const char *first = str;
   const char *last  = str;
   size_t count      = 0;
   size_t least      = utf8len(str);
   int width         = 0;

   while (*last)
   {
      width += font_driver_get_message_width(font, last, 1, 1.0f);
      last   = utf8skip(last, 1);
      count++;
      while (width > max_width && count > 0)
      {
         if (count - 1 < least)
            least = count - 1;
         width -= font_driver_get_message_width(font, first, 1, 1.0f);
         first  = utf8skip(first, 1);
         count--;
      }
   }
   return least;
}

/* Draws one line, centred on y. One that is wider than max_width scrolls if it is selected and is cut short if not. */
static void minui_text_draw(minui_canvas_t *canvas, font_data_t *font,
      const char *str, int width, int x, int y, int max_width,
      uint32_t color, bool selected)
{
   char part[PATH_MAX_LENGTH]; /* gfx_animation_ticker() takes this size for granted */
   unsigned x_offset       = 0;
   settings_t *settings    = config_get_ptr();
   gfx_animation_t *p_anim = anim_get_ptr();

   if (!font || max_width < 1)
      return;

   if (width > max_width)
   {
      enum gfx_animation_ticker_type type =
            (enum gfx_animation_ticker_type)settings->uints.menu_ticker_type;

      part[0] = '\0';

      /* The smooth ticker is also the one that cuts short by width. */
      if (settings->bools.menu_ticker_smooth || !selected)
      {
         gfx_animation_ctx_ticker_smooth_t ticker;
         ticker.idx           = p_anim->ticker_pixel_idx;
         ticker.src_str       = str;
         ticker.spacer        = NULL;
         ticker.dst_str       = part;
         ticker.dst_str_width = NULL;
         ticker.x_offset      = &x_offset;
         ticker.font          = font;
         ticker.dst_str_len   = sizeof(part);
         ticker.glyph_width   = 0;
         ticker.field_width   = (unsigned)max_width;
         ticker.font_scale    = 1.0f;
         ticker.type_enum     = type;
         ticker.selected      = selected;
         gfx_animation_ticker_smooth(&ticker);
      }
      else
      {
         gfx_animation_ctx_ticker_t ticker;
         ticker.idx       = p_anim->ticker_idx;
         ticker.s         = part;
         ticker.str       = str;
         ticker.spacer    = NULL;
         ticker.len       = minui_text_window(font, str, max_width);
         ticker.type_enum = type;
         ticker.selected  = true;
         if (ticker.len > 0)
            gfx_animation_ticker(&ticker);
      }
      str = part;
   }

   if (*str)
      gfx_display_draw_text(font, str,
            (float)(x + (int)x_offset),
            (float)(y + font_driver_get_line_centre_offset(font, 1.0f)),
            (int)canvas->width, (int)canvas->height,
            (color << 8) | 0xFF, TEXT_ALIGN_LEFT, 1.0f, false, 0.0f, false);
}
