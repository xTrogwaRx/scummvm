/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#include "common/scummsys.h"

#include "common/config-manager.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/path.h"

#include "orlando/resource.h"
#include "orlando/pak_archive.h"
#include "orlando/font.h"
#include "orlando/orlando.h"

namespace Orlando {

ResourceManager::ResourceManager(OrlandoEngine *vm) : _vm(vm), _globalPak(nullptr), _resourcePak(nullptr), _font(nullptr) {
}

ResourceManager::~ResourceManager() {
	delete _font;
	delete _resourcePak;
	delete _globalPak;
}

bool ResourceManager::loadCommonResources() {
	// If this is a game folder, there should be a GLOBAL.PAK in the root
	// If this is an install disc, the GLOBAL.PAK should be inside a DATA.PAK
	if (Common::File::exists(Common::Path("global.pak"))) {
		_globalPak = loadPakArchive("global.pak");
	} else {
		_globalPak = loadPakArchive(loadPakFile("data.pak", "global.pak"));
	}

	if (_globalPak == nullptr)
		return false;
	if (!(_resourcePak = loadPakArchive("resource.pak")))
		return false;

	if (_vm->isVersionRU()) {
		_font = loadRussianFont();
		if (_font == nullptr)
			warning("ResourceManager: Failed to load the embedded Russian font, falling back to JACK.FNT");
	} else if (_vm->isVersionDC()) {
		_font = loadEnglishFont();
		if (_font == nullptr)
			warning("ResourceManager: Failed to load the embedded English font, falling back to JACK.FNT");
	}

	if (_font == nullptr) {
		if (Common::File *file = loadResourceFile("jack.fnt")) {
			_font = new Font(file);
		} else {
			return false;
		}
	}

	return true;
}

namespace {

bool isValidFontData(const byte *data, uint32 size) {
	if (size < 256 * 4)
		return false;
	for (uint i = 0; i < 256; i++) {
		const uint16 offset = data[i * 4] | (data[i * 4 + 1] << 8);
		const uint32 width = data[i * 4 + 2];
		const uint32 height = data[i * 4 + 3];
		if (offset > size || width * height > size - offset)
			return false;
	}
	return true;
}

} // End of anonymous namespace

Graphics::Font *ResourceManager::loadRussianFont() const {
	// The Russian localisation does not use the ASCII/CE font from
	// RESOURCE.PAK. Its keyboard-layout/Cyrillic font is embedded in the
	// game executable at virtual address 0x50CF68 (file offset 0x10CF68).
	// Some releases (e.g. the Akella build) ship a small JackOrlando.exe
	// launcher alongside the actual game executable named Jack.exe, which
	// contains the same embedded font.
	static const uint32 kFontOffset = 0x10CF68;
	static const uint32 kFontSize = 0x9280; // 37504 bytes
	static const char *const kExeNames[] = { "JackOrlando.exe", "Jack.exe" };

	Common::FSNode gameDir(Common::Path(ConfMan.get("path")));
	for (uint i = 0; i < ARRAYSIZE(kExeNames); i++) {
		Common::FSNode exeNode = gameDir.getChild(kExeNames[i]);
		if (!exeNode.exists())
			continue;

		Common::File exe;
		if (!exe.open(exeNode)) {
			warning("ResourceManager: Could not open %s for the Russian font", exeNode.getPath().toString().c_str());
			continue;
		}

		if (exe.size() < kFontOffset + kFontSize) {
			debug("ResourceManager: %s is too small for the embedded Russian font", exeNode.getPath().toString().c_str());
			continue;
		}

		byte *fontData = (byte *)malloc(kFontSize);
		if (fontData == nullptr)
			return nullptr;

		exe.seek(kFontOffset);
		if (exe.read(fontData, kFontSize) != kFontSize) {
			free(fontData);
			continue;
		}

		if (!isValidFontData(fontData, kFontSize)) {
			free(fontData);
			continue;
		}

		return new Font(new Common::MemoryReadStream(fontData, kFontSize, DisposeAfterUse::YES));
	}

	warning("ResourceManager: Could not find the embedded Russian font in JackOrlando.exe or Jack.exe");
	return nullptr;
}

Graphics::Font *ResourceManager::loadEnglishFont() const {
	// English Director's Cut executable: the first embedded font table
	// (DAT_0050df68, 19px height) starts at file offset 0x10DF68. The second
	// table (DAT_005178a0, 12px height) starts at 0x1178a0.
	static const uint32 kFontOffset = 0x10DF68;
	static const uint32 kFontSize = 0x1178A0 - 0x10DF68;

	Common::FSNode gameDir(Common::Path(ConfMan.get("path")));
	Common::FSNode exeNode = gameDir.getChild("JackOrlando.exe");
	if (!exeNode.exists())
		return nullptr;

	Common::File exe;
	if (!exe.open(exeNode)) {
		warning("ResourceManager: Could not open %s for the embedded English font", exeNode.getPath().toString().c_str());
		return nullptr;
	}

	if (exe.size() < kFontOffset + kFontSize) {
		warning("ResourceManager: %s is too small for the embedded English font", exeNode.getPath().toString().c_str());
		return nullptr;
	}

	byte *fontData = (byte *)malloc(kFontSize);
	if (fontData == nullptr)
		return nullptr;

	exe.seek(kFontOffset);
	if (exe.read(fontData, kFontSize) != kFontSize) {
		free(fontData);
		return nullptr;
	}

	if (!isValidFontData(fontData, kFontSize)) {
		warning("ResourceManager: Invalid embedded English font data in %s", exeNode.getPath().toString().c_str());
		free(fontData);
		return nullptr;
	}

	return new Font(new Common::MemoryReadStream(fontData, kFontSize, DisposeAfterUse::YES));
}

Common::Archive *ResourceManager::loadPakArchive(const Common::String &filename) const {
	Common::File *file = new Common::File();
	if (!file->open(Common::Path(filename))) {
		warning("ResourceManager: Failed to open PAK file: %s", filename.c_str());
		delete file;
		return nullptr;
	}

	return loadPakArchive(file);
}

Common::Archive *ResourceManager::loadPakArchive(Common::File *file) const {
	Common::Archive *archive = new PakArchive(file);
	// Empty PAKs shouldn't exist, assume an error occurred
	Common::ArchiveMemberList list;
	if (archive->listMembers(list) == 0) {
		warning("ResourceManager: Invalid PAK file: %s", file->getName());
		delete archive;
		return nullptr;
	}
	return archive;
}

Common::File *ResourceManager::loadPakFile(Common::Archive &archive, const Common::String &filename, bool optional) const {
	Common::File *file = new Common::File();
	if (!file->open(Common::Path(filename), archive)) {
		if (!optional)
			warning("ResourceManager: File not found in PAK: %s", filename.c_str());
		delete file;
		return nullptr;
	}

	return file;
}

Common::File *ResourceManager::loadPakFile(const Common::String &pakName, const Common::String &fileName, bool optional) const {
	Common::Archive *archive = loadPakArchive(pakName);
	if (archive == nullptr) {
		return nullptr;
	}
	Common::File *file = loadPakFile(*archive, fileName, optional);
	return file;
}

Common::File *ResourceManager::loadRawFile(const Common::String &filename) const {
	Common::File *file = new Common::File();
	if (!file->open(Common::Path(filename))) {
		warning("ResourceManager: Failed to open file: %s", filename.c_str());
		delete file;
		return nullptr;
	}

	return file;
}

Common::File *ResourceManager::loadGlobalFile(const Common::String &filename, bool optional) const {
	return loadPakFile(*_globalPak, filename, optional);
}

Common::File *ResourceManager::loadResourceFile(const Common::String &filename, bool optional) const {
	return loadPakFile(*_resourcePak, filename, optional);
}

} // End of namespace Orlando
