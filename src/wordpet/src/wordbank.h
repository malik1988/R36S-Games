#ifndef R36S_WORDPET_WORDBANK_H
#define R36S_WORDPET_WORDBANK_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#define WORDBANK_MAX_ENTRIES 512
#define WORDBANK_GLYPH_PIXELS (32 * 32)

struct BankGlyph {
    unsigned codepoint;
    const unsigned char *pixels;
};

struct WordBank {
    struct Entry {
        std::string word;
        std::string meaning;
        const unsigned char *audio;
        int audioSize;
    };

    std::vector<unsigned char> bytes;
    std::string name;
    std::vector<Entry> entries;
    std::vector<BankGlyph> glyphs;
};

bool wordbankLoad(const std::filesystem::path &path, WordBank &bank);
std::vector<std::filesystem::path> wordbankList(const std::filesystem::path &directory);
const std::string &wordbankName(const WordBank &bank);
int wordbankEntryCount(const WordBank &bank);
const std::string &wordbankWord(const WordBank &bank, int index);
const std::string &wordbankMeaning(const WordBank &bank, int index);
const unsigned char *wordbankFindGlyph(const WordBank &bank, unsigned codepoint);
int wordbankAudioCount(const WordBank &bank);
bool wordbankHasAudio(const WordBank &bank, int index);
const unsigned char *wordbankAudio(const WordBank &bank, int index, int *size);

#endif
