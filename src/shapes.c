/* Rectangles, pills, panels, arrows, dots and the battery. The round and slanted ones are white textures, coloured when drawn. */

static bool minui_rounded_covers(float x, float y,
      float left, float top, float right, float bottom, float radius)
{
   float dx = 0.0f;
   float dy = 0.0f;

   if (x < left || x > right || y < top || y > bottom)
      return false;
   if (x < left + radius)
      dx = left + radius - x;
   else if (x > right - radius)
      dx = x - (right - radius);
   if (y < top + radius)
      dy = top + radius - y;
   else if (y > bottom - radius)
      dy = y - (bottom - radius);
   return dx * dx + dy * dy <= radius * radius;
}

/* The outline, with the pole at the left. The level is drawn into it. */
static bool minui_battery_covers(float x, float y)
{
   x *= MINUI_BATTERY_WIDTH;
   y *= MINUI_BATTERY_HEIGHT;
   if (x < 2.0f)
      return y >= 6.0f && y <= 14.0f;
   return   minui_rounded_covers(x, y, 2.0f, 0.0f, 34.0f, 20.0f, 3.0f)
        && !minui_rounded_covers(x, y, 4.0f, 2.0f, 32.0f, 18.0f, 1.0f);
}

/* Two triangles, each the other turned by half. */
static bool minui_bolt_covers(float x, float y)
{
   if (y > 0.5f)
   {
      x = 1.0f - x;
      y = 1.0f - y;
   }
   /* From the tip at 0.65, 0 to the left end at 0.05, 0.58 and the middle. */
   return x >= 0.65f - 0.6f * y / 0.58f && x <= 0.65f - 0.15f * y / 0.5f;
}

static bool minui_shape_covers(enum minui_shape shape, float x, float y)
{
   /* x and y go from 0 to 1. */
   float from_middle = (y > 0.5f) ? y - 0.5f : 0.5f - y;

   switch (shape)
   {
      case MINUI_SHAPE_ARROW_LEFT:
         return from_middle * 2.0f <= x;
      case MINUI_SHAPE_ARROW_RIGHT:
         return from_middle * 2.0f <= 1.0f - x;
      case MINUI_SHAPE_BATTERY:
         return minui_battery_covers(x, y);
      case MINUI_SHAPE_BOLT:
         return minui_bolt_covers(x, y);
      default:
         break;
   }
   return (x - 0.5f) * (x - 0.5f) + from_middle * from_middle <= 0.25f;
}

static void minui_shape_load(uintptr_t *texture,
      enum minui_shape shape, int width, int height)
{
   int x, y, i;
   struct texture_image image;
   const int steps = 8; /* samples across a pixel, for smooth edges */
   uint32_t *pixels;

   if (     width < 1 || height < 1
         || !(pixels = (uint32_t*)malloc(width * height * sizeof(*pixels))))
      return;

   for (y = 0; y < height; y++)
   {
      for (x = 0; x < width; x++)
      {
         int covered = 0;
         for (i = 0; i < steps * steps; i++)
            covered += minui_shape_covers(shape,
                  (x + (i % steps + 0.5f) / steps) / width,
                  (y + (i / steps + 0.5f) / steps) / height) ? 1 : 0;
         pixels[y * width + x] = ((uint32_t)(covered * 255 / (steps * steps)) << 24)
               | 0xFFFFFF;
      }
   }

   memset(&image, 0, sizeof(image));
   image.pixels = pixels;
   image.width  = (unsigned)width;
   image.height = (unsigned)height;
   video_driver_texture_load(&image, TEXTURE_FILTER_LINEAR, texture);
   free(pixels);
}

static void minui_shapes_free(minui_handle_t *minui)
{
   int i;
   for (i = 0; i < MINUI_SHAPE_LAST; i++)
   {
      if (minui->shapes[i])
         video_driver_texture_unload(&minui->shapes[i]);
      minui->shapes[i] = 0;
   }
}

static void minui_shapes_load(minui_handle_t *minui)
{
   const minui_layout_t *layout = &minui->layout;
   uintptr_t *shapes            = minui->shapes;

   minui_shapes_free(minui);
   minui_shape_load(&shapes[MINUI_SHAPE_TITLE_END], MINUI_SHAPE_TITLE_END,
         layout->title_height, layout->title_height);
   minui_shape_load(&shapes[MINUI_SHAPE_ROW_END], MINUI_SHAPE_ROW_END,
         layout->row_height, layout->row_height);
   minui_shape_load(&shapes[MINUI_SHAPE_FIELD_END], MINUI_SHAPE_FIELD_END,
         layout->field_height, layout->field_height);
   minui_shape_load(&shapes[MINUI_SHAPE_KEY_END], MINUI_SHAPE_KEY_END,
         layout->key, layout->key);
   minui_shape_load(&shapes[MINUI_SHAPE_DOT], MINUI_SHAPE_DOT,
         layout->dot, layout->dot);
   minui_shape_load(&shapes[MINUI_SHAPE_ARROW_LEFT], MINUI_SHAPE_ARROW_LEFT,
         layout->arrow_width, layout->arrow_height);
   minui_shape_load(&shapes[MINUI_SHAPE_ARROW_RIGHT], MINUI_SHAPE_ARROW_RIGHT,
         layout->arrow_width, layout->arrow_height);
   minui_shape_load(&shapes[MINUI_SHAPE_BATTERY], MINUI_SHAPE_BATTERY,
         layout->battery_width, layout->battery_height);
   minui_shape_load(&shapes[MINUI_SHAPE_BOLT], MINUI_SHAPE_BOLT,
         layout->battery_height, layout->battery_height);
}

/* A rectangle, or a texture if one is given. */
static void minui_quad_draw(minui_canvas_t *canvas,
      int x, int y, int width, int height, uint32_t color, uintptr_t *texture)
{
   int i;
   float corners[16]; /* RGBA for each corner */

   if (width < 1 || height < 1)
      return;

   for (i = 0; i < 16; i += 4)
   {
      corners[i]     = ((color >> 16) & 0xFF) / 255.0f;
      corners[i + 1] = ((color >>  8) & 0xFF) / 255.0f;
      corners[i + 2] = ( color        & 0xFF) / 255.0f;
      corners[i + 3] = 1.0f;
   }

   gfx_display_draw_quad(canvas->disp, canvas->userdata,
         canvas->width, canvas->height,
         x, y, (unsigned)width, (unsigned)height,
         canvas->width, canvas->height, corners, texture);
}

static void minui_shape_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      enum minui_shape shape, int x, int y, int width, int height, uint32_t color)
{
   if (minui->shapes[shape])
      minui_quad_draw(canvas, x, y, width, height, color, &minui->shapes[shape]);
}

/* The parts overlap, so a pill is always opaque. */
static void minui_pill_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      enum minui_shape end, int x, int y, int width, int height, uint32_t color)
{
   if (width < height)
      width = height;
   minui_shape_draw(minui, canvas, end, x, y, height, height, color);
   minui_shape_draw(minui, canvas, end, x + width - height, y, height, height, color);
   minui_quad_draw(canvas, x + height / 2, y,
         width - 2 * (height / 2), height, color, NULL);
}

/* A pill of more than one line: the corners are as round as the title's ends. */
static void minui_panel_draw(minui_handle_t *minui, minui_canvas_t *canvas,
      int x, int y, int width, int height, uint32_t color)
{
   int corner = minui->layout.title_height;
   int radius = corner / 2;

   if (height <= corner)
   {
      minui_pill_draw(minui, canvas, MINUI_SHAPE_TITLE_END, x, y, width, corner, color);
      return;
   }
   minui_pill_draw(minui, canvas, MINUI_SHAPE_TITLE_END, x, y, width, corner, color);
   minui_pill_draw(minui, canvas, MINUI_SHAPE_TITLE_END,
         x, y + height - corner, width, corner, color);
   minui_quad_draw(canvas, x, y + radius, width, height - 2 * radius, color, NULL);
}
