// SPDX-FileCopyrightText:  2026 The DOSBox Staging Team
// SPDX-License-Identifier: GPL-2.0-or-later

#include "gui/floppy_chooser.h"

#include <array>
#include <string>

#include <SDL.h>
#include <tinyfiledialogs.h>

// DOSBox's generated configuration header defines these feature-test
// macros too. SDL has already consumed its own configuration above.
#undef HAVE_MPROTECT
#undef HAVE_PTHREAD_SETNAME_NP
#undef HAVE_STDLIB_H
#undef HAVE_STRINGS_H
#undef HAVE_SYS_TYPES_H

#include "audio/mixer.h"
#include "config/setup.h"
#include "dos/drives.h"
#include "gui/common.h"
#include "gui/mapper.h"
#include "hardware/input/mouse.h"
#include "misc/messages.h"
#include "misc/notifications.h"
#include "utils/fs_utils.h"
#include "utils/string_utils.h"

namespace {

// The folder each drive's dialog last picked an image from, so a
// multi-disk installation keeps opening in the right place. Empty
// until the first successful choice of the session.
std::array<std::string, 2> last_image_dir = {};

// The dialog is modal and blocks this thread, so a second hotkey
// press (or key repeat) must not open another one on top of it.
bool dialog_is_open = false;

std::string start_directory(const int drive)
{
	if (!last_image_dir[drive].empty()) {
		return last_image_dir[drive];
	}
	const auto section = get_section("dosbox");
	if (section) {
		if (const auto dir = section->GetPath("floppy_image_dir")) {
			return dir->realpath.string();
		}
	}
	return {};
}

bool images_are_readonly()
{
	const auto section = get_section("dosbox");
	return section && section->GetBool("floppy_image_readonly");
}

void choose_and_insert(const int drive)
{
	if (dialog_is_open) {
		return;
	}
	dialog_is_open = true;

	// Prepare the host desktop for a modal dialog: give the mouse
	// back to the user, leave fullscreen (the dialog would hide
	// behind it) and silence the mixer, because emulation is about
	// to block in the dialog while the mixer thread keeps running.
	const bool was_fullscreen = GFX_IsFullscreen();
	MOUSE_NotifyTakeOver(true);
	if (was_fullscreen) {
		GFX_SetFullscreen(false);
	}
	MIXER_LockMixerThread();

	// A trailing slash tells tinyfiledialogs "start in this folder"
	// instead of "preselect this file".
	std::string default_path = start_directory(drive);
	if (!default_path.empty() && default_path.back() != '/' &&
	    default_path.back() != '\\') {
		default_path += '/';
	}

	const std::string title = format_str(MSG_Get("FLOPPY_CHOOSE_TITLE"),
	                                     static_cast<char>('A' + drive));
	const std::string filter_description = MSG_Get("FLOPPY_IMAGE_FILES");
	const char* filter_patterns[] = {"*.img", "*.ima", "*.dsk", "*.vfd"};

	const char* chosen = tinyfd_openFileDialog(
	        title.c_str(),
	        default_path.empty() ? nullptr : default_path.c_str(),
	        4,
	        filter_patterns,
	        filter_description.c_str(),
	        0); // single selection only

	// Restore the exact state we found, whatever the user did.
	MIXER_UnlockMixerThread();
	if (was_fullscreen) {
		GFX_SetFullscreen(true);
	}
	MOUSE_NotifyTakeOver(false);
	dialog_is_open = false;

	if (!chosen) {
		// Cancelled (or no dialog tool available on this host):
		// the inserted disk simply stays where it is.
		LOG_MSG("Drive %c: floppy image selection cancelled",
		        'A' + drive);
		return;
	}

	const std::string path(chosen);
	last_image_dir[drive] = std_fs::path(path).parent_path().string();

	std::string error;
	if (DriveManager::InsertFloppyImage(drive, path, images_are_readonly(), error)) {
		// The notification text is printf-formatted, so the file
		// name has to go in as a plain C string.
		const std::string filename = std_fs::path(path).filename().string();
		NOTIFY_DisplayInfoMessage(Notification::Source::Hotkey,
		                          "FLOPPY",
		                          "FLOPPY_INSERTED",
		                          static_cast<char>('A' + drive),
		                          filename.c_str());
	} else {
		NOTIFY_DisplayWarning(Notification::Source::Hotkey,
		                      "FLOPPY",
		                      "FLOPPY_INSERT_FAILED",
		                      static_cast<char>('A' + drive),
		                      error.c_str());
	}
}

void choose_floppy_a(const bool pressed)
{
	if (pressed) {
		choose_and_insert(0);
	}
}

void choose_floppy_b(const bool pressed)
{
	if (pressed) {
		choose_and_insert(1);
	}
}

} // namespace

void FLOPPY_AddMapperHandlers()
{
	// The mapper event names must stay short: it prefixes them
	// with "hand_" into a 17-byte buffer, so longer names would
	// be truncated and collide with each other.
	// Ctrl+F4 already cycles to the next disk of a mounted set, so
	// choosing a disk from the host gets the neighbouring
	// Ctrl+Alt+F4 (Cmd+Opt+F4 on macOS). Drive B: stays unbound by
	// default and can be given a key in the mapper.
	MAPPER_AddHandler(choose_floppy_a,
	                  SDL_SCANCODE_F4,
	                  PRIMARY_MOD | MMOD2,
	                  "chooseflpa",
	                  "Choose Floppy A");
	MAPPER_AddHandler(choose_floppy_b,
	                  SDL_SCANCODE_UNKNOWN,
	                  PRIMARY_MOD | MMOD2,
	                  "chooseflpb",
	                  "Choose Floppy B");
}

void FLOPPY_AddMessages()
{
	MSG_Add("FLOPPY_CHOOSE_TITLE",
	        "Insert floppy image into drive %c:");
	MSG_Add("FLOPPY_IMAGE_FILES", "Floppy disk images");
	MSG_Add("FLOPPY_INSERTED",
	        "Drive %c: floppy image '%s' inserted");
	MSG_Add("FLOPPY_INSERT_FAILED",
	        "Drive %c: could not insert floppy image: %s");
}
