#include <livearea_search/pinyin.h>

#include <cstddef>
#include <cstdint>

#include "pinyin_table.h"

namespace livearea_search {
namespace {

bool IsLowerAlnum(char character) {
    return (character >= 'a' && character <= 'z') ||
           (character >= '0' && character <= '9');
}

// 单调推进的码点查找器：标题内汉字码点总体递增，
// 因此游标只前进、不回退，避免每字都从表头扫描。
class SyllableScanner {
public:
    SyllableScanner()
        : index_(0), codepoint_(pinyin_data::kFirstCodepoint) {}

    const char* Lookup(std::uint32_t codepoint) {
        if (codepoint < codepoint_) {
            index_ = 0;
            codepoint_ = pinyin_data::kFirstCodepoint;
        }
        if (codepoint < codepoint_) {
            return NULL;
        }
        while (index_ < pinyin_data::kEntryCount) {
            const std::uint32_t next = codepoint_ + pinyin_data::kDeltas[index_];
            if (next == codepoint) {
                const unsigned int matched = index_;
                codepoint_ = next;
                ++index_;
                return pinyin_data::kSyllables[pinyin_data::kSyllableIndex[matched]];
            }
            if (next > codepoint) {
                return NULL;
            }
            codepoint_ = next;
            ++index_;
        }
        return NULL;
    }

private:
    unsigned int index_;
    std::uint32_t codepoint_;
};

} // namespace

bool IsAsciiAlnum(const String& text) {
    if (text.empty()) {
        return false;
    }
    const char* raw = text.c_str();
    const std::size_t size = text.size();
    for (std::size_t index = 0; index < size; ++index) {
        if (!IsLowerAlnum(raw[index])) {
            return false;
        }
    }
    return true;
}

void BuildPinyinKeys(const String& utf8_text, String& full, String& initials) {
    full.clear();
    initials.clear();

    SyllableScanner scanner;
    const char* raw = utf8_text.c_str();
    const std::size_t size = utf8_text.size();
    std::size_t offset = 0;
    while (offset < size) {
        const unsigned char first = static_cast<unsigned char>(raw[offset]);
        std::uint32_t codepoint = 0;
        std::size_t length = 1;
        if (first < 0x80U) {
            codepoint = first;
            length = 1;
        } else if ((first & 0xE0U) == 0xC0U) {
            codepoint = static_cast<std::uint32_t>(first & 0x1FU);
            length = 2;
        } else if ((first & 0xF0U) == 0xE0U) {
            codepoint = static_cast<std::uint32_t>(first & 0x0FU);
            length = 3;
        } else if ((first & 0xF8U) == 0xF0U) {
            codepoint = static_cast<std::uint32_t>(first & 0x07U);
            length = 4;
        } else {
            ++offset;
            continue;
        }

        if (offset + length > size) {
            break;
        }

        bool valid = true;
        for (std::size_t index = 1; index < length; ++index) {
            const unsigned char next =
                static_cast<unsigned char>(raw[offset + index]);
            if ((next & 0xC0U) != 0x80U) {
                valid = false;
                break;
            }
            codepoint = (codepoint << 6U) | static_cast<std::uint32_t>(next & 0x3FU);
        }
        offset += length;
        if (!valid) {
            continue;
        }

        if (codepoint < 0x80U) {
            char character = static_cast<char>(codepoint);
            if (character >= 'A' && character <= 'Z') {
                character = static_cast<char>(character - 'A' + 'a');
            }
            if (IsLowerAlnum(character)) {
                full.push_back(character);
                initials.push_back(character);
            }
            continue;
        }

        const char* syllable = scanner.Lookup(codepoint);
        if (syllable == NULL || syllable[0] == '\0') {
            continue;
        }
        for (const char* pointer = syllable; *pointer != '\0'; ++pointer) {
            full.push_back(*pointer);
        }
        initials.push_back(syllable[0]);
    }
}

} // namespace livearea_search
