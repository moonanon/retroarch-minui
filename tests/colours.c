/* COL-3 and COL-4: the driver's colours against PaperPlane's, and the contrast of every text on what is behind it.
 * Run by scripts/check.sh. With -DPAPERPLANE it is linked with src/features/theme.c of paperplane-menu-minui. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
const char *minui_background_name(unsigned i);
const char *minui_accent_name(unsigned i);
#include "../src/theme.c"
#ifdef PAPERPLANE
#include "theme.h"
#endif

static int bad;
static double lowest_text = 21, lowest_button = 21, lowest_pill = 21;

/* Worked out apart from the driver, so that a mistake there shows. */
static double light(uint32_t c)
{
   double rgb[3];
   int i;
   for (i = 0; i < 3; i++)
   {
      double x = ((c >> (16 - 8 * i)) & 0xFF) / 255.0;
      rgb[i]   = x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
   }
   return 0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2] + 0.05;
}

static void reads(unsigned b, unsigned a, const char *what, uint32_t on, uint32_t behind, double least, double *lowest)
{
   double x = light(on) / light(behind);
   if (x < 1)
      x = 1 / x;
   if (x < *lowest)
      *lowest = x;
   if (x < least)
   {
      printf("COL-4 %s with %s: %s is %06X on %06X, %.2f:1 and not %.1f:1\n",
            minui_background_name(b), minui_accent_name(a), what, (unsigned)on, (unsigned)behind, x, least);
      bad = 1;
   }
}

int main(void)
{
   unsigned a, b, moved = 0;

   for (b = 0; minui_background_name(b); b++)
      for (a = 0; minui_accent_name(a); a++)
      {
         minui_theme_t t;
         minui_theme_resolve(&t, b, a);
         reads(b, a, "text on the background", t.text, t.background, 4.5, &lowest_text);
         reads(b, a, "text on a panel", t.text, t.panel, 4.5, &lowest_text);
         reads(b, a, "a description", t.text_dim, t.background, 4.5, &lowest_text);
         reads(b, a, "an arrow", t.text_dim, t.panel, 4.5, &lowest_text);
         reads(b, a, "the selected name", t.selected_text, t.accent, 4.5, &lowest_text);
         reads(b, a, "the letter on a button", t.button_text, t.text, 3, &lowest_button);
         reads(b, a, "the pill on the background", t.accent, t.background, 1.8, &lowest_pill);
         reads(b, a, "the pill on a panel", t.accent, t.panel, 1.8, &lowest_pill);
         moved += a && t.accent != minui_accents[a].color;
      }
   if (b != 16 || a != 17)
   {
      printf("COL-3 there are %u backgrounds and %u accents, not 16 and 17\n", b, a);
      bad = 1;
   }

#ifdef PAPERPLANE
   {
      for (b = 1; minui_background_name(b); b++)
      {
         const struct pp_palette *p = &pp_palettes[PP_BG_OWN + b - 1];
         if (     strcmp(p->name, minui_backgrounds[b].name)
               || p->r.background != minui_backgrounds[b].background || p->r.panel != minui_backgrounds[b].panel
               || p->r.text != minui_backgrounds[b].text || p->r.text_dim != minui_backgrounds[b].text_dim)
         {
            printf("COL-3 background %s is not PaperPlane's %s\n", minui_backgrounds[b].name, p->name);
            bad = 1;
         }
      }
      for (a = 1; minui_accent_name(a); a++)
         if (     strcmp(pp_accents[PP_ACCENT_OWN + a - 1].name, minui_accents[a].name)
               || pp_accents[PP_ACCENT_OWN + a - 1].colour != minui_accents[a].color)
         {
            printf("COL-3 accent %s is not PaperPlane's %s\n", minui_accents[a].name, pp_accents[PP_ACCENT_OWN + a - 1].name);
            bad = 1;
         }
   }
#endif

   if (!bad)
      printf("%u pairs, lowest contrast: text %.2f, button letters %.2f, pill %.2f; %u accents moved\n",
            b * a, lowest_text, lowest_button, lowest_pill, moved);
   return bad;
}
