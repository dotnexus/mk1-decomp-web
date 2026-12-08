#include "mk1_rom.h"

#include "miniz.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>

namespace fs = std::filesystem;

namespace mk1 {

namespace {

enum class ChipId {
	MainUj12Rev5,
	MainUg12Rev5,
	MainUj12Rev4,
	MainUg12Rev4,
	SoundU3,
	OkiU12,
	OkiU13,
	GfxUg14,
	GfxUj14,
	GfxUg19,
	GfxUj19,
	GfxUg16,
	GfxUj16,
	GfxUg20,
	GfxUj20,
	GfxUg17,
	GfxUj17,
	GfxUg22,
	GfxUj22,
};

struct ChipSpec {
	ChipId id;
	const char *label;
	uint32_t crc32;
	size_t expected_size;
};

constexpr ChipSpec kKnownChips[] = {
	{ChipId::MainUj12Rev5, "uj12 (rev 5.0)", 0xf4990bf2u, 0x80000},
	{ChipId::MainUg12Rev5, "ug12 (rev 5.0)", 0xb06aeac1u, 0x80000},
	{ChipId::MainUj12Rev4, "uj12 (rev 4.0)", 0xa1b6635au, 0x80000},
	{ChipId::MainUg12Rev4, "ug12 (rev 4.0)", 0xaa94f7eau, 0x80000},
	{ChipId::SoundU3,      "mks-u3",         0xc615844cu, 0x40000},
	{ChipId::OkiU12,       "mks-u12",        0x258bd7f9u, 0x40000},
	{ChipId::OkiU13,       "mks-u13",        0x7b7ec3b6u, 0x40000},
	{ChipId::GfxUg14,      "ug14",           0x9e00834eu, 0x80000},
	{ChipId::GfxUj14,      "uj14",           0xf4b0aaa7u, 0x80000},
	{ChipId::GfxUg19,      "ug19",           0x2d8c7ba1u, 0x80000},
	{ChipId::GfxUj19,      "uj19",           0x33b9b7a4u, 0x80000},
	{ChipId::GfxUg16,      "ug16",           0x52c9d1e5u, 0x80000},
	{ChipId::GfxUj16,      "uj16",           0xc94c58cfu, 0x80000},
	{ChipId::GfxUg20,      "ug20",           0x2f7e55d3u, 0x80000},
	{ChipId::GfxUj20,      "uj20",           0xeae96df0u, 0x80000},
	{ChipId::GfxUg17,      "ug17",           0xe34fe253u, 0x80000},
	{ChipId::GfxUj17,      "uj17",           0xa56e12f5u, 0x80000},
	{ChipId::GfxUg22,      "ug22",           0xb537bb4eu, 0x80000},
	{ChipId::GfxUj22,      "uj22",           0x5e12523bu, 0x80000},
};

struct GfxPlacement {
	ChipId id;
	size_t base_offset;
	size_t lane;
};

constexpr GfxPlacement kGfxPlacements[] = {
	{ChipId::GfxUg14, 0x000000, 0},
	{ChipId::GfxUj14, 0x000000, 1},
	{ChipId::GfxUg19, 0x000000, 2},
	{ChipId::GfxUj19, 0x000000, 3},
	{ChipId::GfxUg16, 0x200000, 0},
	{ChipId::GfxUj16, 0x200000, 1},
	{ChipId::GfxUg20, 0x200000, 2},
	{ChipId::GfxUj20, 0x200000, 3},
	{ChipId::GfxUg17, 0x400000, 0},
	{ChipId::GfxUj17, 0x400000, 1},
	{ChipId::GfxUg22, 0x400000, 2},
	{ChipId::GfxUj22, 0x400000, 3},
};

struct ZipReaderGuard {
	mz_zip_archive archive{};
	bool open = false;

	ZipReaderGuard() = default;
	~ZipReaderGuard() {
		if (open) mz_zip_reader_end(&archive);
	}
	ZipReaderGuard(const ZipReaderGuard &) = delete;
	ZipReaderGuard &operator=(const ZipReaderGuard &) = delete;
};

std::string to_lower_ascii(std::string s) {
	for (char &ch : s) {
		ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
	}
	return s;
}

const ChipSpec *match_chip_by_crc(uint32_t crc, size_t size) {
	for (const auto &spec : kKnownChips) {
		if (spec.crc32 == crc && spec.expected_size == size) {
			return &spec;
		}
	}
	return nullptr;
}

bool read_file_bytes(const fs::path &path, std::vector<uint8_t> &out) {
	std::FILE *f = std::fopen(path.string().c_str(), "rb");
	if (!f) return false;
	std::fseek(f, 0, SEEK_END);
	const long sz = std::ftell(f);
	if (sz <= 0) {
		std::fclose(f);
		return false;
	}
	std::fseek(f, 0, SEEK_SET);
	out.resize(static_cast<size_t>(sz));
	const size_t read_bytes = std::fread(out.data(), 1, out.size(), f);
	std::fclose(f);
	return read_bytes == out.size();
}

void collect_rom_candidates(const std::string &roms_dir,
                            std::vector<fs::path> &zip_files,
                            std::vector<fs::path> &loose_files) {
	std::error_code ec;
	const fs::path dir(roms_dir);
	if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return;

	for (const auto &entry : fs::directory_iterator(dir, ec)) {
		if (!entry.is_regular_file(ec)) continue;
		const fs::path p = entry.path();
		const std::string ext = to_lower_ascii(p.extension().string());
		if (ext == ".zip") {
			zip_files.push_back(p);
		} else {
			loose_files.push_back(p);
		}
	}

	std::sort(zip_files.begin(), zip_files.end(), [](const fs::path &a, const fs::path &b) {
		const bool a_mk = to_lower_ascii(a.filename().string()) == "mk.zip";
		const bool b_mk = to_lower_ascii(b.filename().string()) == "mk.zip";
		if (a_mk != b_mk) return a_mk;
		return a.filename().string() < b.filename().string();
	});
}

void load_interleaved_16le(const std::vector<uint8_t> &even_rom,
                           const std::vector<uint8_t> &odd_rom,
                           std::vector<uint8_t> &dst) {
	const size_t count = std::min(even_rom.size(), odd_rom.size());
	for (size_t i = 0; i < count; ++i) {
		dst[i * 2]     = even_rom[i];
		dst[i * 2 + 1] = odd_rom[i];
	}
}

void load_interleaved_32le(const std::vector<uint8_t> &chip,
                           size_t base_offset,
                           size_t lane,
                           std::vector<uint8_t> &dst) {
	for (size_t i = 0; i < chip.size(); ++i) {
		dst[base_offset + i * 4 + lane] = chip[i];
	}
}

bool set_has_required_chips(const std::map<ChipId, bool> &present, bool &use_rev5) {
	const bool has_r5 = present.count(ChipId::MainUj12Rev5) && present.count(ChipId::MainUg12Rev5);
	const bool has_r4 = present.count(ChipId::MainUj12Rev4) && present.count(ChipId::MainUg12Rev4);
	if (!has_r5 && !has_r4) return false;
	use_rev5 = has_r5;

	if (!present.count(ChipId::SoundU3) || !present.count(ChipId::OkiU12) || !present.count(ChipId::OkiU13)) {
		return false;
	}
	for (const auto &gp : kGfxPlacements) {
		if (!present.count(gp.id)) return false;
	}
	return true;
}

} // namespace

bool has_mk1_roms(const std::string &roms_dir) {
	std::vector<fs::path> zip_files;
	std::vector<fs::path> loose_files;
	collect_rom_candidates(roms_dir, zip_files, loose_files);

	std::map<ChipId, bool> present;

	for (const auto &zp : zip_files) {
		ZipReaderGuard guard;
		if (!mz_zip_reader_init_file(&guard.archive, zp.string().c_str(), 0)) continue;
		guard.open = true;

		const mz_uint num_files = mz_zip_reader_get_num_files(&guard.archive);
		for (mz_uint i = 0; i < num_files; ++i) {
			mz_zip_archive_file_stat st{};
			if (!mz_zip_reader_file_stat(&guard.archive, i, &st)) continue;
			if (st.m_is_directory) continue;
			if (const ChipSpec *spec = match_chip_by_crc(st.m_crc32, static_cast<size_t>(st.m_uncomp_size))) {
				present[spec->id] = true;
			}
		}
	}

	for (const auto &lp : loose_files) {
		std::vector<uint8_t> buf;
		if (!read_file_bytes(lp, buf)) continue;
		const uint32_t crc = static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, buf.data(), buf.size()));
		if (const ChipSpec *spec = match_chip_by_crc(crc, buf.size())) {
			present[spec->id] = true;
		}
	}

	bool use_rev5 = false;
	return set_has_required_chips(present, use_rev5);
}

bool load_mk1_roms(const std::string &roms_dir, Mk1RomSet &out, std::string &err) {
	std::vector<fs::path> zip_files;
	std::vector<fs::path> loose_files;
	collect_rom_candidates(roms_dir, zip_files, loose_files);

	std::map<ChipId, std::vector<uint8_t>> chips;
	std::map<ChipId, bool> present;

	for (const auto &zp : zip_files) {
		ZipReaderGuard guard;
		if (!mz_zip_reader_init_file(&guard.archive, zp.string().c_str(), 0)) continue;
		guard.open = true;

		const mz_uint num_files = mz_zip_reader_get_num_files(&guard.archive);
		for (mz_uint i = 0; i < num_files; ++i) {
			mz_zip_archive_file_stat st{};
			if (!mz_zip_reader_file_stat(&guard.archive, i, &st) || st.m_is_directory) continue;
			const ChipSpec *spec = match_chip_by_crc(st.m_crc32, static_cast<size_t>(st.m_uncomp_size));
			if (!spec || chips.count(spec->id)) continue;

			size_t extracted_size = 0;
			void *heap_ptr = mz_zip_reader_extract_to_heap(&guard.archive, i, &extracted_size, 0);
			if (!heap_ptr) continue;

			std::vector<uint8_t> data(static_cast<const uint8_t *>(heap_ptr),
			                          static_cast<const uint8_t *>(heap_ptr) + extracted_size);
			mz_free(heap_ptr);

			const uint32_t actual_crc = static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, data.data(), data.size()));
			if (actual_crc == spec->crc32 && data.size() == spec->expected_size) {
				chips.emplace(spec->id, std::move(data));
				present[spec->id] = true;
			}
		}
	}

	for (const auto &lp : loose_files) {
		std::vector<uint8_t> buf;
		if (!read_file_bytes(lp, buf)) continue;
		const uint32_t crc = static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, buf.data(), buf.size()));
		const ChipSpec *spec = match_chip_by_crc(crc, buf.size());
		if (spec && !chips.count(spec->id)) {
			chips.emplace(spec->id, std::move(buf));
			present[spec->id] = true;
		}
	}

	bool use_rev5 = false;
	if (!set_has_required_chips(present, use_rev5)) {
		std::string missing;
		if (!present.count(ChipId::MainUj12Rev5) && !present.count(ChipId::MainUj12Rev4)) missing += " uj12";
		if (!present.count(ChipId::MainUg12Rev5) && !present.count(ChipId::MainUg12Rev4)) missing += " ug12";
		if (!present.count(ChipId::SoundU3)) missing += " mks-u3";
		if (!present.count(ChipId::OkiU12))  missing += " mks-u12";
		if (!present.count(ChipId::OkiU13))  missing += " mks-u13";
		for (const auto &gp : kGfxPlacements) {
			if (!present.count(gp.id)) {
				for (const auto &spec : kKnownChips) {
					if (spec.id == gp.id) {
						missing += ' ';
						missing += spec.label;
						break;
					}
				}
			}
		}
		err = "ROM set MK1 (rev 5.0 / 4.0) incompleto. Faltan chips:" + missing;
		return false;
	}

	out.main_cpu.assign(Mk1RomSet::kMainCpuSize, 0);
	out.sound_cpu.assign(Mk1RomSet::kSoundCpuSize, 0);
	out.oki_rom.assign(Mk1RomSet::kOkiRomSize, 0);
	out.video_gfx.assign(Mk1RomSet::kVideoGfxSize, 0);

	if (use_rev5) {
		load_interleaved_16le(chips[ChipId::MainUj12Rev5], chips[ChipId::MainUg12Rev5], out.main_cpu);
		out.revision = "rev 5.0";
	} else {
		load_interleaved_16le(chips[ChipId::MainUj12Rev4], chips[ChipId::MainUg12Rev4], out.main_cpu);
		out.revision = "rev 4.0";
	}

	const auto &u3 = chips[ChipId::SoundU3];
	std::memcpy(&out.sound_cpu[0x10000], u3.data(), u3.size());

	const auto &u12 = chips[ChipId::OkiU12];
	const auto &u13 = chips[ChipId::OkiU13];
	std::memcpy(&out.oki_rom[0x00000], u12.data(), u12.size());
	std::memcpy(&out.oki_rom[0x40000], u12.data(), u12.size());
	std::memcpy(&out.oki_rom[0x80000], u13.data(), u13.size());
	std::memcpy(&out.oki_rom[0xC0000], u13.data(), u13.size());

	for (const auto &gp : kGfxPlacements) {
		load_interleaved_32le(chips[gp.id], gp.base_offset, gp.lane, out.video_gfx);
	}

	err.clear();
	return true;
}

} // namespace mk1
