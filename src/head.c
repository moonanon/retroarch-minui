/*  RetroArch - A frontend for libretro.
 *  Copyright (C) 2011-2017 - Daniel De Matteis
 *  Copyright (C) 2014-2017 - Jean-André Santoni
 *  Copyright (C) 2016-2019 - Brad Parker
 *  Copyright (C) 2018 - Alfredo Monclús
 *  Copyright (C) 2026 - moonanon
 *
 *  The minui menu driver, based on RetroArch's XMB driver (menu/drivers/xmb.c).
 *
 *  RetroArch is free software: you can redistribute it and/or modify it under the terms
 *  of the GNU General Public License as published by the Free Software Found-
 *  ation, either version 3 of the License, or (at your option) any later version.
 *
 *  RetroArch is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 *  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 *  PURPOSE.  See the GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License along with RetroArch.
 *  If not, see <http://www.gnu.org/licenses/>.
 */

#include <math.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <compat/strl.h>
#include <encodings/utf.h>
#include <file/file_path.h>
#include <formats/image.h>
#include <lists/file_list.h>
#include <retro_math.h>
#include <string/stdstring.h>

#ifdef HAVE_CONFIG_H
#include "../../config.h"
#endif

#include "../menu_driver.h"
#include "../menu_entries.h"

#include "../../configuration.h"
#include "../../file_path_special.h"
#include "../../gfx/font_driver.h"
#include "../../gfx/gfx_animation.h"
#include "../../gfx/gfx_display.h"
#include "../../gfx/video_driver.h"
#include "../../input/input_driver.h"
#include "../../msg_hash.h"

#ifdef HAVE_AUDIOMIXER
#include "../../audio/audio_driver.h"
#endif
