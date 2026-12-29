/* What the driver keeps between frames. */

/* Tabs, before the playlists. */
enum
{
   MINUI_TAB_MAIN = 0,
   MINUI_TAB_SETTINGS,
   MINUI_TAB_HISTORY,
   MINUI_TAB_FAVORITES,
   MINUI_TAB_MUSIC,
   MINUI_TAB_VIDEO,
   MINUI_TAB_IMAGES,
   MINUI_TAB_ADD,
   MINUI_TAB_CONTENTLESS_CORES,
   MINUI_TAB_EXPLORE,
   MINUI_TAB_LAST,
   MINUI_TAB_PLAYLIST
};

/* How many tabs, playlists included, the selected row is remembered for. */
#define MINUI_REMEMBERED_TABS 255

enum minui_text_size
{
   MINUI_TEXT_TITLE = 0,
   MINUI_TEXT_ROW,
   MINUI_TEXT_VALUE,
   MINUI_TEXT_DESCRIPTION,
   MINUI_TEXT_LAST
};

enum minui_shape
{
   MINUI_SHAPE_TITLE_END = 0, /* circles, as high as the pill they end */
   MINUI_SHAPE_ROW_END,
   MINUI_SHAPE_FIELD_END,
   MINUI_SHAPE_KEY_END,
   MINUI_SHAPE_DOT,
   MINUI_SHAPE_ARROW_LEFT,
   MINUI_SHAPE_ARROW_RIGHT,
   MINUI_SHAPE_BATTERY,
   MINUI_SHAPE_BOLT,
   MINUI_SHAPE_LAST
};

/* BPreplay, and the font for texts it cannot write. */
typedef struct
{
   font_data_t *main;
   font_data_t *extra;
   bool extra_wanted; /* set while drawing, met by the next render */
} minui_font_t;

/* In pixels. */
typedef struct
{
   int margin;
   int title_y;
   int title_height;
   int title_padding;
   int arrow_width;
   int arrow_height;
   int arrow_gap;
   int list_y;
   int row_height;
   int row_padding;
   int value_gap;
   int dot;
   int status_padding;
   int status_gap; /* between the clock and the battery, and between the pill and the title */
   int battery_width;
   int battery_height;
   int hints_y;    /* as high as the title */
   int button;     /* the round part of a hint */
   int button_padding;
   int button_gap; /* between a button and its word */
   int hint_gap;
   int message_y;
   int message_margin;
   int message_padding;
   int field_y;
   int field_height;
   int field_padding;
   int cursor_width;
   int cursor_height;
   int keys_x;
   int keys_y;
   int key_width;  /* from one key to the next */
   int key_height;
   int key;        /* the circle on the selected one */
   int font_size[MINUI_TEXT_LAST];
   unsigned rows;
} minui_layout_t;

typedef struct
{
   /* The screen the layout was worked out for. */
   unsigned width;
   unsigned height;
   /* 1.0 at 640x480. */
   float scale;
   minui_layout_t layout;

   minui_theme_t theme;
   unsigned background;      /* the settings the theme was worked out for */
   unsigned accent;

   minui_font_t fonts[MINUI_TEXT_LAST];
   uintptr_t shapes[MINUI_SHAPE_LAST];
   float loaded_scale;       /* what the fonts and shapes were made for */
   unsigned loaded_language;
   bool main_font_suits_language;
   bool extra_font_missing;

   file_list_t playlists;
   uint8_t tabs[MINUI_TAB_LAST];
   size_t tab_count;         /* without the playlists */
   size_t tab;               /* an index into tabs and then playlists */
   size_t shown_tab;         /* the one the current list belongs to */
   size_t remembered_rows[MINUI_REMEMBERED_TABS];
   retro_time_t last_tab_switch;

   /* The list on screen. */
   size_t first;
   size_t depth;
   bool list_is_new;
   bool has_description;
   bool is_playlist;
   bool is_playlist_tab;
   bool is_explore_list;

   menu_input_pointer_t pointer;
   char title[NAME_MAX_LENGTH];
   char message[MENU_LABEL_MAX_LENGTH];
   bool message_is_current; /* RetroArch hands it over again before every render */
   bool show_screensaver;
} minui_handle_t;

/* Where to draw. */
typedef struct
{
   gfx_display_t *disp;
   void *userdata;
   unsigned width;
   unsigned height;
} minui_canvas_t;
