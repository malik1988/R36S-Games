#include "wordbank.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace {

const unsigned char MAGIC[4] = {'W', 'B', 'P', '1'};
const uint32_t VERSION_V1 = 1;
const uint32_t VERSION_V2 = 2;
const size_t HEADER_SIZE_V1 = 44;
const size_t HEADER_SIZE_V2 = 48;
const size_t ENTRY_SIZE_V1 = 16;
const size_t ENTRY_SIZE_V2 = 24;
const size_t GLYPH_SIZE = 8;

bool inRange(size_t offset, size_t length, size_t size)
{
    return offset <= size && length <= size - offset;
}

uint32_t readU32(const unsigned char *data, size_t offset)
{
    return (uint32_t)data[offset] |
           ((uint32_t)data[offset + 1] << 8) |
           ((uint32_t)data[offset + 2] << 16) |
           ((uint32_t)data[offset + 3] << 24);
}

std::string readString(const unsigned char *data, size_t offset, size_t length, size_t size)
{
    if (!inRange(offset, length, size) || length == 0) return std::string();
    return std::string(reinterpret_cast<const char *>(data + offset), length);
}

} // namespace

bool wordbankLoad(const std::filesystem::path &path, WordBank &bank)
{
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        std::fprintf(stderr, "wordbank: cannot open %s\n", path.u8string().c_str());
        return false;
    }
    std::streamoff fileSize = input.tellg();
    if (fileSize < (std::streamoff)HEADER_SIZE_V1) return false;
    input.seekg(0, std::ios::beg);

    WordBank loaded;
    loaded.bytes.resize((size_t)fileSize);
    input.read(reinterpret_cast<char *>(loaded.bytes.data()), fileSize);
    if (!input) return false;

    const unsigned char *data = loaded.bytes.data();
    size_t size = loaded.bytes.size();
    if (std::memcmp(data, MAGIC, 4) != 0) return false;

    uint32_t version = readU32(data, 4);
    bool hasAudio = version >= VERSION_V2;
    if (version != VERSION_V1 && version != VERSION_V2) return false;
    size_t headerSize = hasAudio ? HEADER_SIZE_V2 : HEADER_SIZE_V1;
    size_t entrySize = hasAudio ? ENTRY_SIZE_V2 : ENTRY_SIZE_V1;
    if (size < headerSize) return false;

    uint32_t declaredSize = readU32(data, 40);
    if (declaredSize > size) return false;

    uint32_t entryCount = readU32(data, 8);
    uint32_t glyphCount = readU32(data, 12);
    if (entryCount < 4 || entryCount > WORDBANK_MAX_ENTRIES || glyphCount > 4096) return false;

    uint32_t nameOff = readU32(data, 16);
    uint32_t nameLen = readU32(data, 20);
    uint32_t entriesOff = readU32(data, 24);
    uint32_t glyphsOff = readU32(data, 28);
    uint32_t stringsOff = readU32(data, 32);
    uint32_t pixelsOff = readU32(data, 36);
    uint32_t audioBlobOff = hasAudio ? readU32(data, 44) : 0;
    if (!inRange(entriesOff, (size_t)entryCount * entrySize, size) ||
        !inRange(glyphsOff, (size_t)glyphCount * GLYPH_SIZE, size) ||
        !inRange(stringsOff, 0, size) ||
        !inRange(stringsOff + nameOff, nameLen, size) ||
        !inRange(pixelsOff, (size_t)glyphCount * WORDBANK_GLYPH_PIXELS, size) ||
        (hasAudio && !inRange(audioBlobOff, 0, size))) {
        return false;
    }

    loaded.name = readString(data, stringsOff + nameOff, nameLen, size);
    if (loaded.name.empty()) loaded.name = path.stem().u8string();

    for (uint32_t i = 0; i < entryCount; ++i) {
        size_t offset = entriesOff + (size_t)i * entrySize;
        uint32_t wordOff = readU32(data, offset);
        uint32_t wordLen = readU32(data, offset + 4);
        uint32_t meaningOff = readU32(data, offset + 8);
        uint32_t meaningLen = readU32(data, offset + 12);
        std::string word = readString(data, stringsOff + wordOff, wordLen, size);
        std::string meaning = readString(data, stringsOff + meaningOff, meaningLen, size);
        if (word.empty() || meaning.empty()) return false;

        const unsigned char *audio = nullptr;
        int audioSize = 0;
        if (hasAudio) {
            uint32_t audioOff = readU32(data, offset + 16);
            uint32_t audioLen = readU32(data, offset + 20);
            if (audioLen > 0) {
                if (!inRange(audioBlobOff + audioOff, audioLen, size)) return false;
                audio = data + audioBlobOff + audioOff;
                audioSize = (int)audioLen;
            }
        }
        loaded.entries.push_back({word, meaning, audio, audioSize});
    }

    for (uint32_t i = 0; i < glyphCount; ++i) {
        size_t offset = glyphsOff + (size_t)i * GLYPH_SIZE;
        uint32_t codepoint = readU32(data, offset);
        uint32_t pixelsOffset = readU32(data, offset + 4);
        if (!inRange(pixelsOff + pixelsOffset, WORDBANK_GLYPH_PIXELS, size)) return false;
        loaded.glyphs.push_back({codepoint, data + pixelsOff + pixelsOffset});
    }

    bank = std::move(loaded);
    return true;
}

std::vector<std::filesystem::path> wordbankList(const std::filesystem::path &directory)
{
    std::vector<std::filesystem::path> result;
    std::error_code ec;
    if (!std::filesystem::is_directory(directory, ec)) return result;
    for (const auto &entry : std::filesystem::directory_iterator(directory, ec)) {
        if (ec) break;
        if (entry.is_regular_file() && entry.path().extension() == ".wbp") {
            result.push_back(entry.path());
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

const std::string &wordbankName(const WordBank &bank)
{
    return bank.name;
}

int wordbankEntryCount(const WordBank &bank)
{
    return (int)bank.entries.size();
}

const std::string &wordbankWord(const WordBank &bank, int index)
{
    static const std::string empty;
    if (index < 0 || index >= (int)bank.entries.size()) return empty;
    return bank.entries[index].word;
}

const std::string &wordbankMeaning(const WordBank &bank, int index)
{
    static const std::string empty;
    if (index < 0 || index >= (int)bank.entries.size()) return empty;
    return bank.entries[index].meaning;
}

const unsigned char *wordbankFindGlyph(const WordBank &bank, unsigned codepoint)
{
    for (const BankGlyph &glyph : bank.glyphs) {
        if (glyph.codepoint == codepoint) return glyph.pixels;
    }
    return nullptr;
}

int wordbankAudioCount(const WordBank &bank)
{
    int count = 0;
    for (const auto &entry : bank.entries) {
        if (entry.audioSize > 0) ++count;
    }
    return count;
}

bool wordbankHasAudio(const WordBank &bank, int index)
{
    return index >= 0 && index < (int)bank.entries.size() &&
           bank.entries[index].audioSize > 0;
}

const unsigned char *wordbankAudio(const WordBank &bank, int index, int *size)
{
    if (size) *size = 0;
    if (index < 0 || index >= (int)bank.entries.size()) return nullptr;
    const auto &entry = bank.entries[index];
    if (size) *size = entry.audioSize;
    return entry.audio;
}
