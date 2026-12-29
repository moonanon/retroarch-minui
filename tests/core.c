/* A libretro core for tests/live.py: a plain green picture, with or without a game. Its one option makes it darker. */
#include <stdio.h>
#include <string.h>
#include "libretro.h"

#define W 320
#define H 240

static uint16_t picture[W * H];
static retro_video_refresh_t video;
static retro_input_poll_t poll_input;
static retro_environment_t environment;

void retro_set_environment(retro_environment_t env)
{
	static const struct retro_variable options[] = { { "green_shade", "Shade; bright|dark" }, { NULL, NULL } };
	bool yes = true;
	environment = env;
	env(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes);
	env(RETRO_ENVIRONMENT_SET_VARIABLES, (void *)options);
}
void retro_set_video_refresh(retro_video_refresh_t cb) { video = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { (void)cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_input = cb; }
void retro_set_input_state(retro_input_state_t cb) { (void)cb; }

static void paint(void)
{
	struct retro_variable shade = { "green_shade", NULL };
	bool dark = environment(RETRO_ENVIRONMENT_GET_VARIABLE, &shade) && shade.value && !strcmp(shade.value, "dark");
	for (int i = 0; i < W * H; i++)
		picture[i] = dark ? 0x01E0 : 0x03E0; /* 0RGB1555 */
}
void retro_init(void) { paint(); }
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
void retro_get_system_info(struct retro_system_info *info)
{
	memset(info, 0, sizeof(*info));
	info->library_name = "Green";
	info->library_version = "1";
	info->valid_extensions = "green";
	info->need_fullpath = true;
}
void retro_get_system_av_info(struct retro_system_av_info *info)
{
	memset(info, 0, sizeof(*info));
	info->geometry.base_width = info->geometry.max_width = W;
	info->geometry.base_height = info->geometry.max_height = H;
	info->timing.fps = 60;
	info->timing.sample_rate = 48000;
}
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
void retro_reset(void) {}
void retro_run(void)
{
	bool changed = false;
	poll_input();
	if (environment(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &changed) && changed)
		paint();
	video(picture, W, H, W * sizeof(picture[0]));
}
size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *data, size_t size) { (void)data; (void)size; return false; }
bool retro_unserialize(const void *data, size_t size) { (void)data; (void)size; return false; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned i, bool on, const char *code) { (void)i; (void)on; (void)code; }
bool retro_load_game(const struct retro_game_info *game) { (void)game; paint(); fputs("green: on\n", stderr); return true; }
bool retro_load_game_special(unsigned t, const struct retro_game_info *g, size_t n) { (void)t; (void)g; (void)n; return false; }
void retro_unload_game(void) { fputs("green: off\n", stderr); }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
void *retro_get_memory_data(unsigned id) { (void)id; return NULL; }
size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }
