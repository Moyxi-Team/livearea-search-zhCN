#include "app_db_names.h"

#include <cstdint>

#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/clib.h>

namespace livearea_search {

namespace {

// 直接按 SQLite 文件格式只读解析 ur0:shell/db/app.db，不依赖系统的 SceSqlite 模块。
// 原因：3.65 上 SceShell 进程里按 SDK 的库 NID 解析 SceSqlite 导出会失败
// （实测日志 appdb names: SceSqlite export resolve failed），导致气泡名一条都读不到。
// 这里只取 tbl_appinfo_icon 的 titleId 与 title 两列，全程只读，失败静默降级。

const char kStatusDirectory[] = "ur0:data/livearea_search";
const char kStatusPath[] = "ur0:data/livearea_search/appdb_names.log";

const std::uint32_t kPageBufferSize = 4096U;
const std::uint32_t kPayloadBufferSize = 8192U;
const std::uint32_t kMaxTreePages = 1024U;
const int kMaxColumns = 16;
const std::uint32_t kPage1HeaderSize = 100U;

bool ReadVarint(const std::uint8_t* buffer, std::uint32_t length, std::uint32_t& position,
                std::uint64_t& value) {
    value = 0;
    for (int index = 0; index < 9; ++index) {
        if (position >= length) {
            return false;
        }
        const std::uint8_t byte = buffer[position++];
        if (index == 8) {
            value = (value << 8) | byte;
            return true;
        }
        value = (value << 7) | (byte & 0x7FU);
        if ((byte & 0x80U) == 0U) {
            return true;
        }
    }
    return false;
}

std::uint32_t ReadBe16(const std::uint8_t* buffer) {
    return (static_cast<std::uint32_t>(buffer[0]) << 8) | buffer[1];
}

std::uint32_t ReadBe32(const std::uint8_t* buffer) {
    return (static_cast<std::uint32_t>(buffer[0]) << 24) |
           (static_cast<std::uint32_t>(buffer[1]) << 16) |
           (static_cast<std::uint32_t>(buffer[2]) << 8) |
           static_cast<std::uint32_t>(buffer[3]);
}

void WriteStatus(const char* message) {
    if (message == NULL) {
        return;
    }
    sceIoMkdir(kStatusDirectory, 0777);
    const SceUID fd = sceIoOpen(kStatusPath, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (fd < 0) {
        return;
    }
    sceIoWrite(fd, message, sceClibStrnlen(message, 200));
    sceIoWrite(fd, "\n", 1);
    sceIoClose(fd);
}

struct RecordValue {
    bool present;
    bool is_text;
    std::uint64_t integer;
    String text;

    RecordValue() : present(false), is_text(false), integer(0) {}
};

struct Record {
    RecordValue columns[kMaxColumns];
    int count;

    Record() : count(0) {}

    const String* Text(int index) const {
        if (index < 0 || index >= count) {
            return NULL;
        }
        if (!columns[index].present || !columns[index].is_text) {
            return NULL;
        }
        return &columns[index].text;
    }

    bool Integer(int index, std::uint64_t& out) const {
        if (index < 0 || index >= count) {
            return false;
        }
        if (!columns[index].present) {
            return false;
        }
        if (columns[index].is_text) {
            return false;
        }
        out = columns[index].integer;
        return true;
    }
};

class DbFileReader {
public:
    DbFileReader()
        : fd_(-1),
          page_size_(0),
          usable_size_(0),
          page_count_(0),
          cached_page_(0),
          encoding_(0) {}

    ~DbFileReader() {
        Close();
    }

    bool Open(const char* path) {
        fd_ = sceIoOpen(path, SCE_O_RDONLY, 0);
        if (fd_ < 0) {
            return false;
        }
        std::uint8_t header[kPage1HeaderSize];
        if (sceIoRead(fd_, header, sizeof(header)) != static_cast<int>(sizeof(header))) {
            return false;
        }
        static const char kMagic[] = "SQLite format 3";
        for (int index = 0; index < 15; ++index) {
            if (header[index] != static_cast<std::uint8_t>(kMagic[index])) {
                return false;
            }
        }
        bool is_ok = true;
        std::uint32_t page_size = ReadBe16(header + 16);
        if (page_size == 1U) {
            page_size = 65536U;
        }
        if (page_size != kPageBufferSize) {
            is_ok = false;
        }
        page_size_ = page_size;
        const std::uint32_t reserved = header[20];
        usable_size_ = page_size - reserved;
        encoding_ = ReadBe32(header + 56);
        const std::int64_t total_size = sceIoLseek(fd_, 0, SCE_SEEK_END);
        if (total_size <= 0 || page_size_ == 0) {
            is_ok = false;
        } else {
            page_count_ = static_cast<std::uint32_t>(total_size / page_size_);
        }
        if (encoding_ != 1U) {
            is_ok = false;
        }
        return is_ok;
    }

    void Close() {
        if (fd_ >= 0) {
            sceIoClose(fd_);
            fd_ = -1;
        }
        cached_page_ = 0;
    }

    std::uint32_t encoding() const {
        return encoding_;
    }

    const std::uint8_t* Page(std::uint32_t page_number) {
        if (page_number < 1U || page_number > page_count_) {
            return NULL;
        }
        if (cached_page_ == page_number) {
            return page_buffer_;
        }
        const std::int64_t offset =
            static_cast<std::int64_t>(page_number - 1U) * static_cast<std::int64_t>(page_size_);
        if (sceIoLseek(fd_, offset, SCE_SEEK_SET) != offset) {
            return NULL;
        }
        const int read_size = sceIoRead(fd_, page_buffer_, page_size_);
        if (read_size != static_cast<int>(page_size_)) {
            return NULL;
        }
        cached_page_ = page_number;
        return page_buffer_;
    }

    std::uint32_t page_size() const {
        return page_size_;
    }

    std::uint32_t usable_size() const {
        return usable_size_;
    }

    std::uint32_t max_local() const {
        return usable_size_ - 35U;
    }

    std::uint32_t min_local() const {
        return ((usable_size_ - 12U) * 32U / 255U) - 23U;
    }

    std::uint8_t* payload_buffer() {
        return payload_buffer_;
    }

    std::uint32_t payload_capacity() const {
        return kPayloadBufferSize;
    }

    // 取出一条记录的完整 payload（含有溢出页时拼接），写入 payload_buffer_。
    std::uint32_t ReadPayload(std::uint32_t page_number, std::uint32_t cell_offset,
                              std::uint32_t payload_length) {
        const std::uint8_t* page = Page(page_number);
        if (page == NULL) {
            return 0;
        }
        std::uint32_t position = cell_offset;
        std::uint64_t length_value = 0;
        if (!ReadVarint(page, page_size_, position, length_value)) {
            return 0;
        }
        if (length_value != payload_length) {
            return 0;
        }
        std::uint64_t rowid_value = 0;
        if (!ReadVarint(page, page_size_, position, rowid_value)) {
            return 0;
        }
        if (payload_length > kPayloadBufferSize) {
            return 0;
        }
        std::uint32_t local_length = payload_length;
        const std::uint32_t max_local_length = max_local();
        if (payload_length > max_local_length) {
            local_length = min_local() + (payload_length - min_local()) % (usable_size_ - 4U);
            if (local_length > max_local_length) {
                local_length = min_local();
            }
        }
        if (position + local_length > page_size_) {
            return 0;
        }
        for (std::uint32_t index = 0; index < local_length; ++index) {
            payload_buffer_[index] = page[position + index];
        }
        std::uint32_t filled = local_length;
        if (filled < payload_length) {
            if (position + local_length + 4U > page_size_) {
                return 0;
            }
            std::uint32_t next_page = ReadBe32(page + position + local_length);
            int guard = 0;
            while (filled < payload_length && next_page >= 1U && next_page <= page_count_ && guard < 4096) {
                ++guard;
                const std::uint8_t* overflow = Page(next_page);
                if (overflow == NULL) {
                    return 0;
                }
                std::uint32_t take = usable_size_ - 4U;
                if (take > payload_length - filled) {
                    take = payload_length - filled;
                }
                for (std::uint32_t index = 0; index < take; ++index) {
                    payload_buffer_[filled + index] = overflow[4U + index];
                }
                filled += take;
                next_page = ReadBe32(overflow);
            }
        }
        return filled == payload_length ? filled : 0;
    }

private:
    SceUID fd_;
    std::uint32_t page_size_;
    std::uint32_t usable_size_;
    std::uint32_t page_count_;
    std::uint32_t cached_page_;
    std::uint32_t encoding_;
    std::uint8_t page_buffer_[kPageBufferSize];
    std::uint8_t payload_buffer_[kPayloadBufferSize];
};

bool DecodeRecord(const std::uint8_t* payload, std::uint32_t length, Record& record) {
    record.count = 0;
    if (length == 0U) {
        return false;
    }
    std::uint32_t position = 0;
    std::uint64_t header_size = 0;
    if (!ReadVarint(payload, length, position, header_size)) {
        return false;
    }
    if (header_size > length) {
        return false;
    }
    std::uint64_t types[kMaxColumns];
    int type_count = 0;
    std::uint32_t type_position = position;
    while (type_position < header_size && type_count < kMaxColumns) {
        std::uint64_t type_value = 0;
        if (!ReadVarint(payload, length, type_position, type_value)) {
            return false;
        }
        types[type_count++] = type_value;
    }
    std::uint32_t body = static_cast<std::uint32_t>(header_size);
    for (int index = 0; index < type_count; ++index) {
        const std::uint64_t type = types[index];
        RecordValue& value = record.columns[index];
        value.present = false;
        value.is_text = false;
        value.integer = 0;
        value.text.clear();
        if (type == 0U) {
            continue;
        }
        if (type <= 6U) {
            std::uint32_t size = 0;
            switch (type) {
            case 1U: size = 1U; break;
            case 2U: size = 2U; break;
            case 3U: size = 3U; break;
            case 4U: size = 4U; break;
            case 5U: size = 6U; break;
            default: size = 8U; break;
            }
            if (body + size > length) {
                return false;
            }
            std::uint64_t value_bits = 0;
            for (std::uint32_t byte = 0; byte < size; ++byte) {
                value_bits = (value_bits << 8) | payload[body + byte];
            }
            // 符号扩展
            if (size < 8U) {
                const std::uint64_t sign_bit = static_cast<std::uint64_t>(1) << (size * 8U - 1U);
                if ((value_bits & sign_bit) != 0U) {
                    const std::uint64_t mask = ~((static_cast<std::uint64_t>(1) << (size * 8U)) - 1U);
                    value_bits |= mask;
                }
            }
            value.present = true;
            value.is_text = false;
            value.integer = value_bits;
            body += size;
            continue;
        }
        if (type == 7U) {
            body += 8U;
            continue;
        }
        if (type == 8U || type == 9U) {
            continue;
        }
        const std::uint32_t size =
            (type % 2U == 0U) ? static_cast<std::uint32_t>((type - 12U) / 2U)
                              : static_cast<std::uint32_t>((type - 13U) / 2U);
        if (body + size > length) {
            return false;
        }
        if (type % 2U == 1U) {
            value.present = true;
            value.is_text = true;
            value.text.assign(reinterpret_cast<const char*>(payload + body), size);
        }
        body += size;
    }
    record.count = type_count;
    return true;
}

struct TableWalkResult {
    bool found;
    std::uint64_t root_page;

    TableWalkResult() : found(false), root_page(0) {}
};

// 遍历 sqlite_master（根页 1），找 tbl_appinfo_icon 的根页号。
TableWalkResult FindTableRoot(DbFileReader& reader, const char* table_name) {
    TableWalkResult result;
    std::uint32_t stack[kMaxTreePages];
    int stack_size = 0;
    stack[stack_size++] = 1U;
    while (stack_size > 0) {
        const std::uint32_t page_number = stack[--stack_size];
        const std::uint8_t* page = reader.Page(page_number);
        if (page == NULL) {
            continue;
        }
        const std::uint32_t header_offset = page_number == 1U ? kPage1HeaderSize : 0U;
        if (header_offset + 12U > reader.page_size()) {
            continue;
        }
        const std::uint8_t page_type = page[header_offset];
        const std::uint32_t cell_count = ReadBe16(page + header_offset + 3U);
        if (page_type == 5U || page_type == 2U) {
            for (std::uint32_t index = 0; index < cell_count; ++index) {
                const std::uint32_t pointer_offset = header_offset + 12U + index * 2U;
                if (pointer_offset + 2U > reader.page_size()) {
                    break;
                }
                const std::uint32_t cell_offset = ReadBe16(page + pointer_offset);
                if (cell_offset + 4U > reader.page_size()) {
                    continue;
                }
                const std::uint32_t child = ReadBe32(page + cell_offset);
                if (stack_size < static_cast<int>(kMaxTreePages)) {
                    stack[stack_size++] = child;
                }
            }
            const std::uint32_t right_child = ReadBe32(page + header_offset + 8U);
            if (stack_size < static_cast<int>(kMaxTreePages)) {
                stack[stack_size++] = right_child;
            }
            continue;
        }
        if (page_type != 13U && page_type != 10U) {
            continue;
        }
        // 处理 cell 时可能触发溢出页读取，会覆盖内部页缓冲，这里先复制一份本页。
        std::uint8_t page_copy[kPageBufferSize];
        for (std::uint32_t byte = 0; byte < reader.page_size() && byte < kPageBufferSize; ++byte) {
            page_copy[byte] = page[byte];
        }
        page = page_copy;
        for (std::uint32_t index = 0; index < cell_count; ++index) {
            const std::uint32_t pointer_offset = header_offset + 8U + index * 2U;
            if (pointer_offset + 2U > reader.page_size()) {
                break;
            }
            const std::uint32_t cell_offset = ReadBe16(page + pointer_offset);
            std::uint32_t position = cell_offset;
            std::uint64_t payload_length = 0;
            if (!ReadVarint(page, reader.page_size(), position, payload_length)) {
                continue;
            }
            std::uint64_t rowid = 0;
            if (!ReadVarint(page, reader.page_size(), position, rowid)) {
                continue;
            }
            if (payload_length == 0U || payload_length > reader.payload_capacity()) {
                continue;
            }
            const std::uint32_t filled =
                reader.ReadPayload(page_number, cell_offset, static_cast<std::uint32_t>(payload_length));
            if (filled == 0U) {
                continue;
            }
            Record record;
            if (!DecodeRecord(reader.payload_buffer(), filled, record)) {
                continue;
            }
            const String* type_text = record.Text(0);
            const String* name_text = record.Text(1);
            if (type_text == NULL || name_text == NULL) {
                continue;
            }
            if (*type_text != String("table") || *name_text != String(table_name)) {
                continue;
            }
            std::uint64_t root = 0;
            if (record.Integer(3, root)) {
                result.found = true;
                result.root_page = root;
                return result;
            }
        }
    }
    return result;
}

void WalkTable(DbFileReader& reader, std::uint64_t root_page, Vector<String>& title_ids,
               Vector<String>& titles) {
    std::uint32_t stack[kMaxTreePages];
    int stack_size = 0;
    if (root_page < 1U || root_page > 0xFFFFFFFFULL) {
        return;
    }
    stack[stack_size++] = static_cast<std::uint32_t>(root_page);
    while (stack_size > 0) {
        const std::uint32_t page_number = stack[--stack_size];
        const std::uint8_t* page = reader.Page(page_number);
        if (page == NULL) {
            continue;
        }
        const std::uint32_t header_offset = page_number == 1U ? kPage1HeaderSize : 0U;
        if (header_offset + 12U > reader.page_size()) {
            continue;
        }
        const std::uint8_t page_type = page[header_offset];
        const std::uint32_t cell_count = ReadBe16(page + header_offset + 3U);
        if (page_type == 5U || page_type == 2U) {
            for (std::uint32_t index = 0; index < cell_count; ++index) {
                const std::uint32_t pointer_offset = header_offset + 12U + index * 2U;
                if (pointer_offset + 2U > reader.page_size()) {
                    break;
                }
                const std::uint32_t cell_offset = ReadBe16(page + pointer_offset);
                if (cell_offset + 4U > reader.page_size()) {
                    continue;
                }
                if (stack_size < static_cast<int>(kMaxTreePages)) {
                    stack[stack_size++] = ReadBe32(page + cell_offset);
                }
            }
            const std::uint32_t right_child = ReadBe32(page + header_offset + 8U);
            if (stack_size < static_cast<int>(kMaxTreePages)) {
                stack[stack_size++] = right_child;
            }
            continue;
        }
        if (page_type != 13U && page_type != 10U) {
            continue;
        }
        // 处理 cell 时可能触发溢出页读取，会覆盖内部页缓冲，这里先复制一份本页。
        std::uint8_t page_copy[kPageBufferSize];
        for (std::uint32_t byte = 0; byte < reader.page_size() && byte < kPageBufferSize; ++byte) {
            page_copy[byte] = page[byte];
        }
        page = page_copy;
        for (std::uint32_t index = 0; index < cell_count; ++index) {
            const std::uint32_t pointer_offset = header_offset + 8U + index * 2U;
            if (pointer_offset + 2U > reader.page_size()) {
                break;
            }
            const std::uint32_t cell_offset = ReadBe16(page + pointer_offset);
            std::uint32_t position = cell_offset;
            std::uint64_t payload_length = 0;
            if (!ReadVarint(page, reader.page_size(), position, payload_length)) {
                continue;
            }
            std::uint64_t rowid = 0;
            if (!ReadVarint(page, reader.page_size(), position, rowid)) {
                continue;
            }
            if (payload_length == 0U || payload_length > reader.payload_capacity()) {
                continue;
            }
            const std::uint32_t filled =
                reader.ReadPayload(page_number, cell_offset, static_cast<std::uint32_t>(payload_length));
            if (filled == 0U) {
                continue;
            }
            Record record;
            if (!DecodeRecord(reader.payload_buffer(), filled, record)) {
                continue;
            }
            const String* title = record.Text(3);
            const String* title_id = record.Text(6);
            if (title == NULL || title_id == NULL) {
                continue;
            }
            if (title->empty() || title_id->empty()) {
                continue;
            }
            title_ids.push_back(*title_id);
            titles.push_back(*title);
        }
    }
}

} // namespace

AppDbNames::AppDbNames() {}

void AppDbNames::Reset() {
    title_ids_.clear();
    titles_.clear();
}

std::size_t AppDbNames::size() const {
    return title_ids_.size();
}

bool AppDbNames::Load(const char* db_path) {
    Reset();
    if (db_path == NULL) {
        WriteStatus("appdb names: no db path");
        return false;
    }

    DbFileReader reader;
    if (!reader.Open(db_path)) {
        WriteStatus("appdb names: open/parse header failed");
        return false;
    }

    const TableWalkResult table = FindTableRoot(reader, "tbl_appinfo_icon");
    if (!table.found) {
        WriteStatus("appdb names: tbl_appinfo_icon not found");
        return false;
    }

    WalkTable(reader, table.root_page, title_ids_, titles_);

    char line[96];
    sceClibSnprintf(
        line,
        sizeof(line),
        "appdb names: parsed %d",
        static_cast<int>(title_ids_.size()));
    WriteStatus(line);

    return !title_ids_.empty();
}

const String* AppDbNames::Find(const char* title_id) const {
    if (title_id == NULL) {
        return NULL;
    }
    const String key(title_id);
    for (std::size_t index = 0; index < title_ids_.size(); ++index) {
        if (title_ids_[index] == key) {
            return &titles_[index];
        }
    }
    return NULL;
}

} // namespace livearea_search
