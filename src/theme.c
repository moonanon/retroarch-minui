/* Colours by what they are for, as 0xRRGGBB, and the schemes they come from.
 * The values, and the rule for accents, are from PaperPlane's menu (paperplane-menu-minui, src/features/theme.c). */

typedef struct
{
   uint32_t background;
   uint32_t panel;         /* the title, the status, hints, messages and a selected row with a value */
   uint32_t text;          /* also the buttons in the hints, the battery and the dot on a ticked choice */
   uint32_t text_dim;      /* descriptions and arrows */
   uint32_t accent;        /* the pill */
   uint32_t selected_text; /* on the pill */
   uint32_t button_text;   /* the letter on a button */
} minui_theme_t;

/* The settings are saved as an index into these, so new ones go at the end. */

static const struct
{
   const char *name;
   uint32_t background;
   uint32_t panel;
   uint32_t text;
   uint32_t text_dim;
} minui_backgrounds[] = {
   { "MinUI Black",       0x000000, 0x1C1C1C, 0xFFFFFF, 0xB0B0B0 },
   { "Catppuccin Mocha",  0x1E1E2E, 0x313244, 0xCDD6F4, 0xA6ADC8 },
   { "Catppuccin Latte",  0xEFF1F5, 0xE6E9EF, 0x4C4F69, 0x5C5F77 },
   { "Dracula",           0x282A36, 0x343746, 0xF8F8F2, 0x96A1BF },
   { "Nord",              0x2E3440, 0x3B4252, 0xECEFF4, 0xD8DEE9 },
   { "Gruvbox Dark",      0x282828, 0x3C3836, 0xEBDBB2, 0xBDAE93 },
   { "Gruvbox Light",     0xFBF1C7, 0xEBDBB2, 0x3C3836, 0x665C54 },
   { "Solarized Dark",    0x002B36, 0x073642, 0xEEE8D5, 0x93A1A1 },
   { "Solarized Light",   0xFDF6E3, 0xEEE8D5, 0x073642, 0x546B72 },
   { "Tokyo Night",       0x1A1B26, 0x24283B, 0xC0CAF5, 0x9AA5CE },
   { "Rosé Pine",         0x191724, 0x26233A, 0xE0DEF4, 0x908CAA },
   { "One Dark",          0x282C34, 0x31353F, 0xD7DAE0, 0xABB2BF },
   { "Ayu Dark",          0x0B0E14, 0x131721, 0xBFBDB6, 0x8A8986 },
   { "Ayu Mirage",        0x1F2430, 0x282E3B, 0xCCCAC2, 0x9B9D9F },
   { "Ayu Light",         0xF8F9FA, 0xEBEEF0, 0x5C6166, 0x5C6166 },
   { "Synthwave '84",     0x262335, 0x34294F, 0xFFFFFF, 0xB6B1B1 },
};

static const struct
{
   const char *name;
   uint32_t color;
} minui_accents[] = {
   { "Text Color",        0 }, /* the text's, whatever the background */
   { "Catppuccin Mauve",  0xCBA6F7 },
   { "Catppuccin Peach",  0xFAB387 },
   { "Dracula Purple",    0xBD93F9 },
   { "Dracula Pink",      0xFF79C6 },
   { "Nord Frost",        0x88C0D0 },
   { "Gruvbox Orange",    0xFE8019 },
   { "Gruvbox Yellow",    0xFABD2F },
   { "Solarized Blue",    0x268BD2 },
   { "Solarized Cyan",    0x2AA198 },
   { "Tokyo Night Blue",  0x7AA2F7 },
   { "Rosé Pine Rose",    0xEBBCBA },
   { "One Dark Green",    0x98C379 },
   { "Ayu Gold",          0xE6B450 },
   { "Ayu Orange",        0xFF8F40 },
   { "Synthwave Pink",    0xFF7EDB },
   { "Synthwave Cyan",    0x36F9F6 },
};

/* The names, for the settings: NULL after the last one. */

const char *minui_background_name(unsigned i)
{
   return (i < ARRAY_SIZE(minui_backgrounds)) ? minui_backgrounds[i].name : NULL;
}

const char *minui_accent_name(unsigned i)
{
   return (i < ARRAY_SIZE(minui_accents)) ? minui_accents[i].name : NULL;
}

/* WCAG 2 relative luminance, 0 to 1. */
static double minui_luminance(uint32_t color)
{
   int i;
   double sum                    = 0.0;
   static const double weights[] = { 0.0722, 0.7152, 0.2126 }; /* blue first */

   for (i = 0; i < 3; i++)
   {
      double c = ((color >> (8 * i)) & 0xFF) / 255.0;
      sum     += weights[i] * ((c <= 0.03928) ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4));
   }
   return sum;
}

/* WCAG 2 contrast, 1 to 21. */
static double minui_contrast(uint32_t a, uint32_t b)
{
   double la = minui_luminance(a);
   double lb = minui_luminance(b);
   return (la > lb) ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

static uint32_t minui_color_mix(uint32_t from, uint32_t to, int percent)
{
   int shift;
   uint32_t mixed = 0;
   for (shift = 0; shift < 24; shift += 8)
   {
      int a  = (from >> shift) & 0xFF;
      int b  = (to   >> shift) & 0xFF;
      mixed |= (uint32_t)((a * (100 - percent) + b * percent + 50) / 100) << shift;
   }
   return mixed;
}

/* Works out every colour from the two settings. One that is not in the tables counts as the default. */
static void minui_theme_resolve(minui_theme_t *theme, unsigned background, unsigned accent)
{
   if (background >= ARRAY_SIZE(minui_backgrounds))
      background = 0;
   if (accent >= ARRAY_SIZE(minui_accents))
      accent = 0;

   theme->background  = minui_backgrounds[background].background;
   theme->panel       = minui_backgrounds[background].panel;
   theme->text        = minui_backgrounds[background].text;
   theme->text_dim    = minui_backgrounds[background].text_dim;
   /* MinUI's own is grey, here as light as reads on white. */
   theme->button_text = (background == 0) ? 0x949494 : theme->background;
   theme->accent      = theme->text;

   if (accent != 0)
   {
      int percent;
      /* Towards the text until the pill stands out. */
      for (percent = 0; percent <= 100; percent += 5)
      {
         theme->accent = minui_color_mix(minui_accents[accent].color, theme->text, percent);
         if (     minui_contrast(theme->accent, theme->background) >= 1.8
               && minui_contrast(theme->accent, theme->panel) >= 1.8)
            break;
      }
   }

   theme->selected_text = theme->background;
   if (minui_contrast(theme->selected_text, theme->accent) < 4.5)
      theme->selected_text = (minui_contrast(0xFFFFFF, theme->accent)
            > minui_contrast(0x000000, theme->accent)) ? 0xFFFFFF : 0x000000;
}
