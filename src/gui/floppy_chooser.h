// SPDX-FileCopyrightText:  2026 The DOSBox Staging Team
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef DOSBOX_FLOPPY_CHOOSER_H
#define DOSBOX_FLOPPY_CHOOSER_H

// The floppy chooser lets the user pick a floppy disk image from the
// host filesystem while the emulator keeps running, and inserts it
// into drive A: or B: like a real disk. This is what multi-disk
// installations need when they ask for the next disk: Ctrl+F4 can
// only cycle through images that were mounted up front, while the
// chooser can reach the whole image collection on the host.

// Registers the 'choosefloppya' (Ctrl+Alt+F4 by default) and
// 'choosefloppyb' (unbound by default) mapper actions.
void FLOPPY_AddMapperHandlers();

// Registers the user-facing messages of the chooser.
void FLOPPY_AddMessages();

#endif // DOSBOX_FLOPPY_CHOOSER_H
