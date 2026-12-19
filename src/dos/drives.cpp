// SPDX-FileCopyrightText:  2021-2026 The DOSBox Staging Team
// SPDX-FileCopyrightText:  2002-2021 The DOSBox Team
// SPDX-License-Identifier: GPL-2.0-or-later

#include "dos/drives.h"

#include <string_view>

#include "ints/bios_disk.h"
#include "hardware/ide.h"
#include "hardware/memory.h"
#include "utils/string_utils.h"

extern char sfn[DOS_NAMELENGTH_ASCII];

// TODO Right now label formatting seems to be a bit of mess, with various
// places in code setting/expecting different format, so simple GetLabel() on
// a drive object might not yield an expected result. Not sure how to sort it
// out, but it will require some attention to detail.
// Also: this function is too strict - it removes all punctuation when *some*
// punctuation is acceptable in drive labels (e.g. '_' or '-').
//
std::string To_Label(const char* name) {
	// Reformat the name per the DOS label specification:
	// - Upper-case, up to 11 ASCII characters
	// - Internal spaces allowed but no: tabs ? / \ | . , ; : + = [ ] < > " '
	std::string label(name);
	trim(label); // strip front-and-back white-space
	strip_punctuation(label); // strip all punctuation
	label.resize(11); // collapse remainder to (at-most) 11 chars
	upcase(label);
	return label;
}

void Set_Label(const char* const input, char* const output, bool cdrom)
{
	Bitu togo     = 8;
	Bitu vnamePos = 0;
	Bitu labelPos = 0;
	bool point    = false;

	//spacepadding the filenamepart to include spaces after the terminating zero is more closely to the specs. (not doing this now)
	// HELLO\0' '' '

	while (togo > 0) {
		if (input[vnamePos]==0) break;
		if (!point && (input[vnamePos]=='.')) {	togo=4; point=true; }

		//another mscdex quirk. Label is not always uppercase. (Daggerfall)
		output[labelPos] = (cdrom?input[vnamePos]:toupper(input[vnamePos]));

		labelPos++; vnamePos++;
		togo--;
		if ((togo==0) && !point) {
			if (input[vnamePos]=='.') vnamePos++;
			output[labelPos]='.'; labelPos++; point=true; togo=3;
		}
	};
	output[labelPos]=0;

	//Remove trailing dot. except when on cdrom and filename is exactly 8 (9 including the dot) letters. MSCDEX feature/bug (fifa96 cdrom detection)
	if((labelPos > 0) && (output[labelPos-1] == '.') && !(cdrom && labelPos ==9))
		output[labelPos-1] = 0;
}

constexpr bool is_special_character(const char c)
{
    constexpr auto special_characters = std::string_view("\"+=,;:<>[]|?*");
    return special_characters.find(c) != std::string_view::npos;
}

/* Generate 8.3 names from LFNs, with tilde usage (from ~1 to ~9999). */
std::string generate_8x3(const char *lfn, const unsigned int num, const bool start)
{
	unsigned int tilde_limit = 1000000;
	if (num >= tilde_limit)
		return "";
	static std::string result = "";
	std::string input = lfn;
	while (input.size() && (input[0] == '.' || input[0] == ' '))
		input.erase(input.begin());
	while (input.size() && (input.back() == '.' || input.back() == ' '))
		input.pop_back();
	size_t len = 0;
	auto found = input.rfind('.');
	unsigned int tilde_pos = 6 - (unsigned int)floor(log10(num));
	if (num == 1 || start) {
		result.clear();
		len = found != std::string::npos ? found : input.size();
		for (size_t i = 0; i < len; i++) {
			if (input[i] != ' ') {
				result += is_special_character(input[i])
				                  ? "_"
				                  : std::string(1, toupper(input[i]));
				if (result.size() >= tilde_pos)
					break;
			}
		}
	}
	result.erase(tilde_pos);
	result += '~' + std::to_string(num);
	if (found != std::string::npos) {
		input.erase(0, found + 1);
		size_t len_ext = 0;
		len = input.size();
		for (size_t i = 0; i < len; i++) {
			if (input[i] != ' ') {
				if (!len_ext)
					result += ".";
				result += is_special_character(input[i])
				                  ? "_"
				                  : std::string(1, toupper(input[i]));
				if (++len_ext >= 3)
					break;
			}
		}
	}
	return result;
}

bool filename_not_8x3(const char *n)
{
	unsigned int i;

	i = 0;
	while (*n != 0) {
		if (*n == '.')
			break;
		if ((*n & 0xFF) <= 32 || *n == 127 || is_special_character(*n))
			return true;
		i++;
		n++;
	}
	if (i > 8)
		return true;
	if (*n == 0)
		return false; /* made it past 8 or less normal chars and end of
		                 string: normal */

	/* skip dot */
	assert(*n == '.');
	n++;

	i = 0;
	while (*n != 0) {
		if (*n == '.')
			return true; /* another '.' means LFN */
		if ((*n & 0xFF) <= 32 || *n == 127 || is_special_character(*n))
			return true;
		i++;
		n++;
	}
	if (i > 3)
		return true;

	return false; /* it is 8.3 case */
}

/* Assuming an LFN call, if the name is not strict 8.3 uppercase, return true.
 * If the name is strict 8.3 uppercase like "FILENAME.TXT" there is no point
 * making an LFN because it is a waste of space */
bool filename_not_strict_8x3(const char *n)
{
	if (filename_not_8x3(n))
		return true;
	const auto len = strlen(n);
	for (unsigned int i = 0; i < len; i++)
		if (n[i] >= 'a' && n[i] <= 'z')
			return true;
	return false; /* it is strict 8.3 upper case */
}

DOS_Drive::DOS_Drive()
	: dirCache()
{
	curdir[0] = '\0';
	info[0] = '\0';
}

void DOS_Drive::SetDir(const char *path)
{
	safe_strcpy(curdir, path);
}

// static members variables
DriveManager::drive_infos_t DriveManager::drive_infos = {};

void DriveManager::RegisterFilesystemImage(const int drive,
                                           std::shared_ptr<DOS_Drive> image)
{
	auto& disks = drive_infos.at(drive).disks;
	disks.clear();
	disks.push_back(image);
}

void DriveManager::AppendFilesystemImages(const int drive,
                                          const filesystem_images_t& images)
{
	auto& disks = drive_infos.at(drive).disks;
	disks.insert(std::end(disks), std::begin(images), std::end(images));
}

const DriveManager::filesystem_images_t& DriveManager::GetFilesystemImages(int drive)
{
	return drive_infos.at(drive).disks;
}

void DriveManager::InitializeDrive(int drive)
{
	auto& drive_info = drive_infos.at(drive);
	if (!drive_info.disks.empty()) {
		drive_info.current_disk = 0;
		const auto disk_pointer = drive_info.disks[drive_info.current_disk];
		Drives.at(drive) = disk_pointer;
		if (disk_pointer && drive_info.disks.size() > 1) {
			disk_pointer->Activate();
		}
	}
}

std::shared_ptr<fatDrive> CreateFatImage(const std::string& path,
                                         uint32_t bytes_per_sector,
                                         uint32_t sectors_per_cylinder,
                                         uint32_t heads,
                                         uint32_t cylinders,
                                         uint8_t media_id,
                                         bool readonly)
{
	auto image = std::make_shared<fatDrive>(path.c_str(),
	                                        bytes_per_sector,
	                                        sectors_per_cylinder,
	                                        heads,
	                                        cylinders,
	                                        media_id,
	                                        readonly);
	if (!image->created_successfully) {
		return nullptr;
	}
	return image;
}

void DriveManager::ActivateDisk(int drive, int index, bool notify)
{
	auto& drive_info = drive_infos.at(drive);
	const auto num_disks = check_cast<int>(drive_info.disks.size());
	if (index < 0 || index >= num_disks) {
		return;
	}

	// Detach the CD-ROM from the controller, if attached; it is
	// re-attached to the new disk below.
	const auto is_cdrom = Drives.at(drive) &&
	                      (Drives.at(drive)->GetType() == DosDriveType::Iso);
	int8_t ide_index = -1;
	bool ide_slave   = false;
	if (is_cdrom) {
		IDE_CDROM_Detach_Ret(ide_index, ide_slave, drive);
	}

	const auto old_disk = (drive_info.current_disk < drive_info.disks.size())
	                            ? drive_info.disks[drive_info.current_disk]
	                            : nullptr;
	const auto new_disk = drive_info.disks[index];
	drive_info.current_disk = check_cast<uint16_t>(index);

	// Keep the BIOS (INT 13h) view of the drive in step with the DOS
	// view. For the floppy drives this also creates the BIOS entry
	// when the first disk is inserted into an empty drive; for hard
	// disks we only follow a change MOUNT already set up.
	if (drive < MAX_DISK_IMAGES && new_disk &&
	    new_disk->GetType() == DosDriveType::Fat &&
	    (drive < 2 || imageDiskList.at(drive))) {
		const auto fat_drive = std::dynamic_pointer_cast<fatDrive>(new_disk);
		imageDiskList[drive] = fat_drive->loadedDisk;
		if ((drive == 2 || drive == 3) && imageDiskList[drive] &&
		    imageDiskList[drive]->hardDrive) {
			updateDPT();
		}
	}

	// Copy the working directory, acquire system resources and
	// finally switch to the new disk.
	if (new_disk && old_disk && new_disk != old_disk) {
		strcpy(new_disk->curdir, old_disk->curdir);
	}
	if (new_disk) {
		new_disk->Activate();
	}
	Drives.at(drive) = new_disk;

	// Re-attach the new drive to the controller
	if (is_cdrom && ide_index > -1) {
		IDE_CDROM_Attach(ide_index, ide_slave, drive);
	}

	if (notify) {
		LOG_MSG("Drive %c: disk %d of %d now active",
		        'A' + drive,
		        index + 1,
		        num_disks);
	}
}

void DriveManager::CycleDisks(int requested_drive, bool notify)
{
	const auto drive     = check_cast<int8_t>(requested_drive);
	const auto num_disks = check_cast<int>(drive_infos.at(drive).disks.size());
	if (num_disks > 1) {
		const int next_disk = (drive_infos.at(drive).current_disk + 1) %
		                      num_disks;
		ActivateDisk(drive, next_disk, notify);
	}
}

namespace {

// Two host paths name the same file when the filesystem says so;
// fall back to a plain string comparison for paths that do not
// (or no longer) exist.
bool same_host_path(const std::string& a, const std::string& b)
{
	if (a == b) {
		return true;
	}
	std::error_code ec;
	return std_fs::equivalent(std_fs::path(a), std_fs::path(b), ec) && !ec;
}

// A floppy image is a raw sector dump whose size matches one of the
// known floppy geometries (360 KB to 2.88 MB). Anything else is not
// a disk we can insert, however the file is named.
bool has_floppy_image_size(const std::string& path)
{
	std::error_code ec;
	const auto size_bytes = std_fs::file_size(std_fs::path(path), ec);
	if (ec) {
		return false;
	}
	const auto size_kb = size_bytes / 1024;
	for (int i = 0; DiskGeometryList[i].ksize != 0; ++i) {
		// imageDisk also tolerates one extra kilobyte of trailing
		// data, so we accept the same sizes here.
		if (size_kb == DiskGeometryList[i].ksize ||
		    size_kb == DiskGeometryList[i].ksize + 1) {
			return true;
		}
	}
	return false;
}

bool is_floppy_disk(const std::shared_ptr<DOS_Drive>& disk)
{
	if (!disk || disk->GetType() != DosDriveType::Fat) {
		return false;
	}
	const auto fat_drive = std::dynamic_pointer_cast<fatDrive>(disk);
	return fat_drive && fat_drive->loadedDisk &&
	       !fat_drive->loadedDisk->hardDrive;
}

} // namespace

bool DriveManager::InsertFloppyImage(int drive,
                                     const std::string& path,
                                     bool readonly,
                                     std::string& error)
{
	error.clear();

	// Only the two floppy drives can take a disk this way.
	if (drive != 0 && drive != 1) {
		error = "only drives A: and B: can take a floppy image";
		return false;
	}

	auto& drive_info = drive_infos.at(drive);

	// Refuse to destroy whatever the drive currently is. An empty
	// drive or a set of floppy images is fine; a mounted folder, a
	// CD-ROM, a hard disk image or a booted raw disk is not ours to
	// replace silently.
	for (const auto& disk : drive_info.disks) {
		if (!is_floppy_disk(disk)) {
			error = "the drive does not hold floppy images";
			return false;
		}
	}
	const auto current = Drives.at(drive);
	if (current &&
	    (drive_info.disks.empty() ||
	     current != drive_info.disks[drive_info.current_disk])) {
		error = "the drive is already mounted as something else";
		return false;
	}
	if (!current && imageDiskList.at(drive)) {
		error = "the drive holds a booted disk image";
		return false;
	}

	// The same image file must not be open in both floppy drives at
	// once; two writers on one file would corrupt it.
	const int other_drive = 1 - drive;
	for (const auto& disk : drive_infos.at(other_drive).disks) {
		if (disk && same_host_path(disk->GetInfo(), path)) {
			error = "the image is already inserted in the other floppy drive";
			return false;
		}
	}

	// If the image is already part of this drive's set, simply put
	// that disk back in instead of opening the file a second time.
	int index = -1;
	for (int i = 0; i < check_cast<int>(drive_info.disks.size()); ++i) {
		if (same_host_path(drive_info.disks[i]->GetInfo(), path)) {
			index = i;
			break;
		}
	}

	if (index < 0) {
		// Check the new disk completely before touching the drive,
		// so a bad selection leaves the old disk inserted.
		if (!has_floppy_image_size(path)) {
			error = "not a floppy image (unknown size)";
			return false;
		}
		// Same geometry and media byte MOUNT uses for '-t floppy';
		// fatDrive derives the real geometry from the file size.
		auto image = CreateFatImage(path,
		                            512,  // bytes per sector
		                            1,    // sectors per cylinder
		                            2880, // heads (placeholder, see MOUNT)
		                            2880, // cylinders (placeholder)
		                            MediaId::Floppy1_44MB,
		                            readonly);
		if (!image || !is_floppy_disk(image)) {
			error = "cannot open the image as a FAT floppy disk";
			return false;
		}
		drive_info.disks.push_back(image);
		index = check_cast<int>(drive_info.disks.size()) - 1;
	}

	// Put the disk in. From here on DOS, the BIOS disk list and (via
	// the drive-change notification) FreeGEOS see the new disk.
	ActivateDisk(drive, index, false);

	// Set the media byte in the DOS drive table, like MOUNT does, in
	// case this drive had no disk before.
	constexpr auto DptEntrySize = 9;
	mem_writeb(RealToPhysical(dos.tables.mediaid) + drive * DptEntrySize,
	           MediaId::Floppy1_44MB);

	// Read the volume label into the drive cache right away, so the
	// next DIR or installer check sees the new disk's label. This
	// uses the DOS DTA, so save and restore the guest's one.
	if (dos.tables.tempdta) {
		const RealPt save_dta = dos.dta();
		dos.dta(dos.tables.tempdta);
		char root[7] = {static_cast<char>('A' + drive), ':', '\\', '*', '.', '*', 0};
		if (!DOS_FindFirst(root, FatAttributeFlags::Volume)) {
			LOG_WARNING("DRIVE: Unable to find %c drive's volume label",
			            'A' + drive);
		}
		dos.dta(save_dta);
	}

	// Forget cached directory listings everywhere, like Ctrl+F4
	// does, so no program keeps reading the previous disk's files.
	for (int i = 0; i < DOS_DRIVES; ++i) {
		if (Drives[i]) {
			Drives[i]->EmptyCache();
		}
	}

	LOG_MSG("Drive %c: floppy image \"%s\" inserted (disk %d of %d)",
	        'A' + drive,
	        path.c_str(),
	        index + 1,
	        check_cast<int>(drive_info.disks.size()));
	return true;
}

void DriveManager::CycleAllDisks(void) {
	for (int idrive=0; idrive<DOS_DRIVES; idrive++) CycleDisks(idrive, true);
}

int DriveManager::UnmountDrive(int drive) {
	int result = 0;

	// dettach CDROM from controller, if attached
	const auto is_cdrom = Drives.at(drive) &&
	                      (Drives[drive]->GetType() == DosDriveType::Iso);
	if (is_cdrom) {
		IDE_CDROM_Detach(drive);
	}

	// short-hand reference
	auto& drive_info = drive_infos.at(drive);

	// unmanaged drive
	if (drive_info.disks.size() == 0) {
		result = Drives.at(drive)->UnMount();
	} else {
		// managed drive
		int current_disk = drive_info.current_disk;
		result           = drive_info.disks[current_disk]->UnMount();
	}
	// only clear on success
	if (result == 0) {
		drive_infos.at(drive) = {};
		Drives.at(drive)      = nullptr;
		// The BIOS view of the drive goes away with it, so a later
		// floppy insertion does not mistake the stale entry for a
		// booted raw disk.
		if (drive < MAX_DISK_IMAGES) {
			imageDiskList.at(drive) = nullptr;
		}
	}
	return result;
}

char *DriveManager::GetDrivePosition(int drive)
{
	static char swap_position[10];
	const auto& drive_info = drive_infos.at(drive);
	safe_sprintf(swap_position,
	             "%d / %d",
	             drive_info.current_disk + 1,
	             (int)drive_info.disks.size());
	return swap_position;
}

void DriveManager::Init()
{
	// setup drive_infos structure
	for(int i = 0; i < DOS_DRIVES; i++) {
		drive_infos.at(i).current_disk = 0;
	}

	// MAPPER_AddHandler(&CycleDisk, SDL_SCANCODE_F3, MMOD1,
	//                   "cycledisk", "Cycle Disk");
	// MAPPER_AddHandler(&CycleDrive, SDL_SCANCODE_F3, MMOD2,
	//                   "cycledrive", "Cycle Drv");
}

void DRIVES_Init()
{
	DriveManager::Init();
}
